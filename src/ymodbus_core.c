/*
 * Copyright (c) 2006-2025
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-07-12     yiyi         first version
 * 2025-01-31     refactor     split from ymodbus.c as ymodbus_core
 */

#include <ymodbus_core.h>
#include <ymodbus_slave.h>
#include <ymodbus_utils.h>

#define YMODBUS_LOG_TAG "ymodbus.core"
#include <ymodbus_log.h>

static ymodbus_slist ymodbus_list = {NULL};

/* Keil ARMClang: provide local __aeabi_assert to satisfy assert linkage */
#if defined(__ARMCC_VERSION)
void __aeabi_assert(const char *expr, const char *file, int line)
{
    (void)expr;
    (void)file;
    (void)line;
    while (1) {
        /* trap here on failed assert */
    }
}
#endif /* __ARMCC_VERSION */

/**
 * @brief Get the PDU length in bytes for a given Modbus function code.
 *
 * @param function Modbus function code.
 * @param write_cnt Byte count for write operations (used by FC 0x0F, 0x10, 0x17).
 * @param pdu_len  Output PDU length in bytes.
 * @return 0 on success, -EINVAL if function code is invalid.
 */
int ymodbus_request_pdu_length(uint8_t function, uint8_t write_cnt, uint16_t *pdu_len)
{
    switch (function) {
    case YMODBUS_FC_READ_COILS:
    case YMODBUS_FC_READ_DISCRETE_INPUTS:
    case YMODBUS_FC_READ_HOLDING_REGISTERS:
    case YMODBUS_FC_READ_INPUT_REGISTERS:
    case YMODBUS_FC_WRITE_SINGLE_COIL:
    case YMODBUS_FC_WRITE_SINGLE_REGISTER:
        /* for FC_READ_COILS. */
        /* Function code[1] + Starting Address[2] + Quantity of coils[2] */
        /* for READ_DISCRETE_INPUTS. */
        /* Function code[1] + Starting Address[2] + Quantity of Inputs[2] */
        /* for READ_HOLDING_REGISTERS. */
        /* Function code[1] + Starting Address[2] + Quantity of Registers[2] */
        /* for READ_INPUT_REGISTERS. */
        /* Function code[1] + Starting Address[2] + Quantity of Input
         * Registers[2] */
        /* for WRITE_SINGLE_COIL. */
        /* Function code[1] + Starting Address[2] + Output Value [2] */
        /* for WRITE_SINGLE_REGISTER. */
        /* Function code[1] + Starting Address[2] + Register Value [2] */
        *pdu_len = 5;
        break;

    case YMODBUS_FC_WRITE_MULTIPLE_COILS:
    case YMODBUS_FC_WRITE_MULTIPLE_REGISTERS:
        /* for WRITE_MULTIPLE_COILS. Function code[1] + Starting Address[2] +
         * Quantity of Outputs[2]  + Byte Count[1] + Outputs Value[N* x 1] */
        /* for WRITE_MULTIPLE_REGISTERS. Function code[1] + Starting Address[2]
         * + Quantity of Outputs[2]  + Byte Count[1] + Registers Value[N* x 2]
         */
        *pdu_len = 6 + write_cnt;
        break;

    case YMODBUS_FC_REPORT_SLAVE_ID:
        *pdu_len = 1; /* Function code[1] */
        break;

    case YMODBUS_FC_MASK_WRITE_REGISTER:
        /* Function code[1] + Reference Address[2] + And_Mask[2] + Or_Mask[2] */
        *pdu_len = 7;
        break;

    case YMODBUS_FC_WRITE_AND_READ_REGISTERS:
        /* Function code[1] + Read Starting Address[2] + Quantity to Read[2]  +
         * Write Starting Address[2] + Quantity to Write[2] + Write Byte
         * Count[1] + Write Registers Value[N* x 2] */
        *pdu_len = 10 + write_cnt;
        break;

    default:
        LOG_E("Invalid Modbus function code: 0x%02x", function);
        return -EINVAL;
    }

    return 0;
}

/**
 * @brief Verify CRC of the message in the Modbus buffer.
 *
 * @param mb     Modbus context.
 * @param length Length of the ADU to verify (including CRC bytes).
 * @return 0 on success, -ENOSYS if verify_crc not set, -EBADMSG if CRC mismatch.
 */
int ymodbus_verify_crc(struct ymodbus *mb, uint16_t length)
{
    if (!mb->var->verify_crc) {
        LOG_E("Verify CRC function is not implemented");
        return -ENOSYS;
    }
    return mb->var->verify_crc(mb, length);
}

/**
 * @brief Set the length field in the protocol header (e.g. Modbus TCP length).
 *
 * @param mb      Modbus context.
 * @param adu_len Total ADU length.
 * @return 0 on success, -ENOSYS if set_length not set.
 */
int ymodbus_set_header_length(struct ymodbus *mb, uint16_t adu_len)
{
    uint16_t len;

    if (!mb->var->set_length) {
        LOG_E("Set length function is not implemented");
        return -ENOSYS;
    }

    len = adu_len;
    len -= (mb->var->header_len - 1);
    mb->var->set_length(mb, len);

    return 0;
}

/* --------------- RTU / TCP protocol variable --------------- */
static uint16_t ymodbus_rtu_add_crc(struct ymodbus *mb, uint16_t length)
{
    uint16_t crc, len = length;

    crc = ymodbus_utils_crc(mb->buf, len);
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEH(crc);
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEL(crc);

    return len;
}

static int ymodbus_rtu_verify_crc(struct ymodbus *mb, const uint16_t length)
{
    uint16_t crc_calc, crc_rcv, len = length;

    crc_calc = ymodbus_utils_crc(mb->buf, len - 2);
    crc_rcv = YMODBUS_HALFWORD(mb->buf[len - 2], mb->buf[len - 1]);
    if (crc_calc != crc_rcv) {
        LOG_E("CRC verification failed: calculated CRC(0x%04X) != received CRC(0x%04X)", crc_calc, crc_rcv);
        return -EBADMSG;
    }

    return 0;
}

static uint16_t ymodbus_rtu_add_header(struct ymodbus *mb, uint8_t slave_addr)
{
    uint16_t len = 0;
    mb->buf[len++] = slave_addr;
    return len;
}

static void ymodbus_rtu_set_length(struct ymodbus *mb, uint16_t length)
{
    (void)mb;
    (void)length;
}

static const struct ymodbus_variable ymodbus_rtu_var = {
    .header_len = YMODBUS_RTU_HEADER_LENGTH,
    .crc_len = YMODBUS_RTU_CRC_LENGTH,
    .adu_min_len = YMODBUS_RTU_ADU_MIN_LENGTH,
    .adu_max_len = YMODBUS_RTU_ADU_MAX_LENGTH,
    .add_crc = ymodbus_rtu_add_crc,
    .verify_crc = ymodbus_rtu_verify_crc,
    .add_header = ymodbus_rtu_add_header,
    .set_length = ymodbus_rtu_set_length,
};

static uint16_t ymodbus_tcp_add_crc(struct ymodbus *mb, uint16_t length)
{
    (void)mb;
    return length;
}

static int ymodbus_tcp_verify_crc(struct ymodbus *mb, const uint16_t length)
{
    (void)mb;
    (void)length;
    return 0;
}

static uint16_t ymodbus_tcp_add_header(struct ymodbus *mb, uint8_t slave_addr)
{
    uint16_t len = 0;

    if (mb->t_id < UINT16_MAX)
        mb->t_id++;
    else
        mb->t_id = 0;

    mb->buf[len++] = YMODBUS_HALFWORD_BYTEH(mb->t_id);
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEL(mb->t_id);
    mb->buf[len++] = 0;
    mb->buf[len++] = 0;
    mb->buf[len++] = 0;
    mb->buf[len++] = 0;
    mb->buf[len++] = slave_addr;

    return len;
}

static void ymodbus_tcp_set_length(struct ymodbus *mb, uint16_t length)
{
    mb->buf[4] = YMODBUS_HALFWORD_BYTEH(length);
    mb->buf[5] = YMODBUS_HALFWORD_BYTEL(length);
}

static const struct ymodbus_variable ymodbus_tcp_var = {
    .header_len = YMODBUS_TCP_HEADER_LENGTH,
    .crc_len = YMODBUS_TCP_CRC_LENGTH,
    .adu_min_len = YMODBUS_TCP_ADU_MIN_LENGTH,
    .adu_max_len = YMODBUS_TCP_ADU_MAX_LENGTH,
    .add_crc = ymodbus_tcp_add_crc,
    .verify_crc = ymodbus_tcp_verify_crc,
    .add_header = ymodbus_tcp_add_header,
    .set_length = ymodbus_tcp_set_length,
};

static int ymodbus_init_impl(char *name, struct ymodbus *mb, enum ymodbus_type type, uint8_t *buf, uint16_t bufsz, ymodbus_rcv_cb rcv_cb,
                             ymodbus_send_cb send_cb, void *cb_data)
{
    int ret;

    switch (type) {
    case YMODBUS_TYPE_RTU:
        mb->var = &ymodbus_rtu_var;
        break;
    case YMODBUS_TYPE_TCP:
        mb->var = &ymodbus_tcp_var;
        break;
    default:
        mb->var = NULL;
        LOG_E("Invalid Modbus type: %d", type);
        break;
    }

    if (!mb->var)
        return -EINVAL;
    if (bufsz < mb->var->adu_min_len) {
        LOG_E("Buffer size(%d) is less than minimum ADU length(%d)", bufsz, mb->var->adu_min_len);
        return -EINVAL;
    }

    ret = ymodbus_mutex_init(&mb->lock, name, 0x00);
    if (ret) {
        LOG_E("Failed to initialize mutex for %s, error code: %d", name, ret);
        return ret;
    }

    strncpy(mb->name, name, YMODBUS_NAME_MAX);
    mb->name[YMODBUS_NAME_MAX - 1] = '\0';

    mb->buf = buf;
    mb->bufsz = bufsz;

    mb->type = type;

    mb->rcv_cb = rcv_cb;
    mb->send_cb = send_cb;
    mb->cb_data = cb_data;

#ifdef YMODBUS_USING_SLAVE
    ymodbus_slist_init(&mb->slave_list);
#endif /* YMODBUS_USING_SLAVE */
    ymodbus_slist_append(&ymodbus_list, &mb->list);

    return 0;
}

/* --------------- Init / Detach / Create / Delete / Find / Register --------------- */
/**
 * @brief Initialize a Modbus device (static instance).
 *
 * @param name    Device name.
 * @param mb      Modbus structure to initialize (caller-allocated).
 * @param type    YMODBUS_TYPE_RTU or YMODBUS_TYPE_TCP.
 * @param buf     Communication buffer (caller-owned).
 * @param bufsz   Buffer size in bytes.
 * @param rcv_cb  Receive callback; can be NULL.
 * @param send_cb Send callback; can be NULL.
 * @param cb_data User context for callbacks.
 * @return 0 on success, negative errno on failure.
 */
int ymodbus_init(char *name, struct ymodbus *mb, enum ymodbus_type type, uint8_t *buf, uint16_t bufsz, ymodbus_rcv_cb rcv_cb, ymodbus_send_cb send_cb,
                 void *cb_data)
{
    int ret;

    assert((name != NULL) && (mb != NULL) && (buf != NULL));

    ret = ymodbus_init_impl(name, mb, type, buf, bufsz, rcv_cb, send_cb, cb_data);
    if (ret)
        return ret;

    mb->is_static = true;
    LOG_I("Modbus device %s initialized successfully", name);

    return 0;
}

/**
 * @brief Detach a statically allocated Modbus device.
 *
 * Removes all slaves, detaches mutex, and removes the device from the list.
 * Does not free mb or buf (caller allocated).
 *
 * @param mb Modbus context (must have been initialized with ymodbus_init).
 * @return 0 on success.
 */
int ymodbus_detach(struct ymodbus *mb)
{
    struct ymodbus_slave *slave, *n;

    assert((mb != NULL) && (mb->is_static != false));

#ifdef YMODBUS_USING_SLAVE
    ymodbus_slist_for_each_entry_safe(slave, n, &mb->slave_list, list) { ymodbus_slave_remove(slave); }
#endif /* YMODBUS_USING_SLAVE */

    ymodbus_mutex_destroy(&mb->lock);
    ymodbus_slist_remove(&ymodbus_list, &mb->list);

    return 0;
}

#ifdef YMODBUS_USING_HEAP
/**
 * @brief Create and initialize a Modbus device (dynamic allocation).
 *
 * Allocates mb and buffer, then initializes with ymodbus_init.
 *
 * @param name    Device name.
 * @param type    YMODBUS_TYPE_RTU or YMODBUS_TYPE_TCP.
 * @param bufsz   Buffer size in bytes.
 * @param rcv_cb  Receive callback; can be NULL.
 * @param send_cb Send callback; can be NULL.
 * @param cb_data User context for callbacks.
 * @return Pointer to Modbus device on success, NULL on failure.
 */
struct ymodbus *ymodbus_create(char *name, enum ymodbus_type type, uint16_t bufsz, ymodbus_rcv_cb rcv_cb, ymodbus_send_cb send_cb, void *cb_data)
{
    struct ymodbus *mb;
    uint8_t *buf;
    int ret;

    mb = (struct ymodbus *)ymodbus_calloc(1, sizeof(*mb));
    if (!mb) {
        LOG_E("Memory allocation failed for Modbus structure");
        return NULL;
    }
    buf = (uint8_t *)ymodbus_calloc(1, bufsz);
    if (!buf) {
        LOG_E("Memory allocation failed for Modbus buffer");
        ymodbus_free(mb);
        return NULL;
    }

    ret = ymodbus_init_impl(name, mb, type, buf, bufsz, rcv_cb, send_cb, cb_data);
    if (ret) {
        LOG_E("Failed to initialize Modbus device, error code: %d", ret);
        ymodbus_free(buf);
        ymodbus_free(mb);
        return NULL;
    }

    mb->is_static = false;
    LOG_I("Modbus device %s created successfully", name);

    return mb;
}

/**
 * @brief Delete a dynamically allocated Modbus device and free resources.
 *
 * Removes slaves, detaches mutex, frees buffer and mb. Only for devices
 * created with ymodbus_create.
 *
 * @param mb Modbus context.
 * @return 0 on success.
 */
int ymodbus_delete(struct ymodbus *mb)
{
    struct ymodbus_slave *slave, *n;

    assert((mb != NULL) && (mb->is_static == false));

#ifdef YMODBUS_USING_SLAVE
    ymodbus_slist_for_each_entry_safe(slave, n, &mb->slave_list, list) { ymodbus_slave_remove(slave); }
#endif /* YMODBUS_USING_SLAVE */

    ymodbus_mutex_destroy(&mb->lock);
    memset(mb->buf, 0, mb->bufsz);
    ymodbus_free(mb->buf);
    ymodbus_slist_remove(&ymodbus_list, &mb->list);
    memset(mb, 0, sizeof(*mb));
    ymodbus_free(mb);

    return 0;
}
#endif /* YMODBUS_USING_HEAP */

/**
 * @brief Find a Modbus device by name.
 *
 * @param name Device name (case-sensitive).
 * @return Pointer to Modbus device if found, otherwise NULL (or end of list; caller should check name).
 */
struct ymodbus *ymodbus_find_by_name(char *name)
{
    struct ymodbus *mb;

    assert(name != NULL);

    ymodbus_slist_for_each_entry(mb, &ymodbus_list, list) if (!strcmp(mb->name, name)) break;
    return mb;
}

/**
 * @brief Register or update the receive callback for a Modbus device.
 *
 * @param mb      Modbus context.
 * @param rcv_cb  Callback to read received data into mb->buf; return byte count or negative errno.
 * @param cb_data User context passed to the callback.
 */
void ymodbus_register_rcv_cb(struct ymodbus *mb, ymodbus_rcv_cb rcv_cb, void *cb_data)
{
    assert(mb != NULL);

    mb->rcv_cb = rcv_cb;
    mb->cb_data = cb_data;
}

/**
 * @brief Register or update the send callback for a Modbus device.
 *
 * @param mb      Modbus context.
 * @param send_cb Callback to send data from mb->buf; return bytes sent or negative errno.
 * @param cb_data User context passed to the callback.
 */
void ymodbus_register_send_cb(struct ymodbus *mb, ymodbus_send_cb send_cb, void *cb_data)
{
    assert(mb != NULL);

    mb->send_cb = send_cb;
    mb->cb_data = cb_data;
}
