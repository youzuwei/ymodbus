/*
 * Copyright (c) 2006-2025
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-07-12     yiyi         first version
 * 2025-01-31     refactor     split from ymodbus.c as ymodbus_master
 */

#include <ymodbus_master.h>

#define YMODBUS_LOG_TAG "ymodbus.master"
#include <ymodbus_log.h>

/* --------------- Request PDU check and serialize helpers --------------- */

static int ymodbus_master_request_pdu_check(const struct ymodbus_request_pdu *pdu)
{
    switch (pdu->function) {
    case YMODBUS_FC_READ_COILS:
    case YMODBUS_FC_READ_DISCRETE_INPUTS:
        if ((pdu->read.quantity > 2000) || (pdu->read.quantity < 1)) {
            LOG_E("Request quantity is out of range");
            return -EINVAL;
        }
        if ((pdu->read.address + pdu->read.quantity - 1) > 0xFFFF) {
            LOG_E("Request address is out of range");
            return -ERANGE;
        }
        break;

    case YMODBUS_FC_READ_HOLDING_REGISTERS:
    case YMODBUS_FC_READ_INPUT_REGISTERS:
        if ((pdu->read.quantity > 125) || (pdu->read.quantity < 1)) {
            LOG_E("Request quantity is out of range");
            return -EINVAL;
        }
        if ((pdu->read.address + pdu->read.quantity - 1) > 0xFFFF) {
            LOG_E("Request address is out of range");
            return -ERANGE;
        }
        break;

    case YMODBUS_FC_WRITE_SINGLE_COIL:
        if ((pdu->write.value != 0x0000) && (pdu->write.value != 0xFF00)) {
            LOG_E("Request value is out of range");
            return -EINVAL;
        }
        break;

    case YMODBUS_FC_WRITE_SINGLE_REGISTER:
        break;

    case YMODBUS_FC_WRITE_MULTIPLE_COILS:
        if (!pdu->write.req_buf) {
            LOG_E("Request request buffer is NULL");
            return -EINVAL;
        }
        if ((pdu->write.quantity > 1968) || (pdu->write.quantity < 1)) {
            LOG_E("Request quantity is out of range");
            return -EINVAL;
        }
        if ((pdu->write.address + pdu->write.quantity - 1) > 0xFFFF) {
            LOG_E("Request address is out of range");
            return -ERANGE;
        }
        break;

    case YMODBUS_FC_WRITE_MULTIPLE_REGISTERS:
        if (!pdu->write.req_buf) {
            LOG_E("Request request buffer is NULL");
            return -EINVAL;
        }
        if ((pdu->write.quantity > 123) || (pdu->write.quantity < 1)) {
            LOG_E("Request quantity is out of range");
            return -EINVAL;
        }
        if ((pdu->write.address + pdu->write.quantity - 1) > 0xFFFF) {
            LOG_E("Request address is out of range");
            return -ERANGE;
        }
        break;

    case YMODBUS_FC_REPORT_SLAVE_ID:
    case YMODBUS_FC_MASK_WRITE_REGISTER:
        break;

    case YMODBUS_FC_WRITE_AND_READ_REGISTERS:
        if (!pdu->write.req_buf) {
            LOG_E("Request request buffer is NULL");
            return -EINVAL;
        }
        if ((pdu->write.quantity > 121) || (pdu->write.quantity < 1)) {
            LOG_E("Request quantity is out of range");
            return -EINVAL;
        }
        if ((pdu->write.address + pdu->write.quantity - 1) > 0xFFFF) {
            LOG_E("Request address is out of range");
            return -ERANGE;
        }
        if ((pdu->read.quantity > 125) || (pdu->read.quantity < 1)) {
            LOG_E("Request quantity is out of range");
            return -EINVAL;
        }
        if ((pdu->read.address + pdu->read.quantity - 1) > 0xFFFF) {
            LOG_E("Request address is out of range");
            return -ERANGE;
        }
        break;

    default:
        LOG_E("Unknown function code 0x%02X", pdu->function);
        return -EINVAL;
    }

    return 0;
}

static uint16_t ymodbus_master_request_read(uint8_t slave_addr, struct ymodbus *mb, const struct ymodbus_request_pdu *pdu)
{
    uint16_t len;

    len = mb->var->add_header(mb, slave_addr);
    mb->buf[len++] = pdu->function;
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEH(pdu->read.address);
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEL(pdu->read.address);
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEH(pdu->read.quantity);
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEL(pdu->read.quantity);
    len = mb->var->add_crc(mb, len);

    return len;
}

static uint16_t ymodbus_master_request_write_single(uint8_t slave_addr, struct ymodbus *mb, const struct ymodbus_request_pdu *pdu)
{
    uint16_t len;

    len = mb->var->add_header(mb, slave_addr);
    mb->buf[len++] = pdu->function;
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEH(pdu->write.address);
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEL(pdu->write.address);
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEH(pdu->write.value);
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEL(pdu->write.value);
    len = mb->var->add_crc(mb, len);

    return len;
}

static uint16_t ymodbus_master_request_write_multiple_coils(uint8_t slave_addr, struct ymodbus *mb, const struct ymodbus_request_pdu *pdu, uint8_t byte_cnt)
{
    uint8_t i, *req_buf;
    uint16_t len;

    req_buf = (uint8_t *)pdu->write.req_buf;

    len = mb->var->add_header(mb, slave_addr);
    mb->buf[len++] = pdu->function;
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEH(pdu->write.address);
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEL(pdu->write.address);
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEH(pdu->write.quantity);
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEL(pdu->write.quantity);
    mb->buf[len++] = byte_cnt;
    for (i = 0; i < byte_cnt; i++) mb->buf[len++] = req_buf[i];
    len = mb->var->add_crc(mb, len);

    return len;
}

static uint16_t ymodbus_master_request_write_multiple_registers(uint8_t slave_addr, struct ymodbus *mb, const struct ymodbus_request_pdu *pdu, uint8_t byte_cnt)
{
    uint16_t len, *req_buf;
    uint8_t i;

    req_buf = (uint16_t *)pdu->write.req_buf;

    len = mb->var->add_header(mb, slave_addr);
    mb->buf[len++] = pdu->function;
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEH(pdu->write.address);
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEL(pdu->write.address);
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEH(pdu->write.quantity);
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEL(pdu->write.quantity);
    mb->buf[len++] = byte_cnt;
    for (i = 0; i < pdu->write.quantity; i++) {
        mb->buf[len++] = YMODBUS_HALFWORD_BYTEH(req_buf[i]);
        mb->buf[len++] = YMODBUS_HALFWORD_BYTEL(req_buf[i]);
    }
    len = mb->var->add_crc(mb, len);

    return len;
}

static uint16_t ymodbus_master_request_report_slave_id(uint8_t slave_addr, struct ymodbus *mb, uint8_t function)
{
    uint16_t len;

    len = mb->var->add_header(mb, slave_addr);
    mb->buf[len++] = function;
    len = mb->var->add_crc(mb, len);

    return len;
}

static uint16_t ymodbus_master_request_mask_write_register(uint8_t slave_addr, struct ymodbus *mb, const struct ymodbus_request_pdu *pdu)
{
    uint16_t len;

    len = mb->var->add_header(mb, slave_addr);
    mb->buf[len++] = pdu->function;
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEH(pdu->mask.address);
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEL(pdu->mask.address);
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEH(pdu->mask.and_mask);
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEL(pdu->mask.and_mask);
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEH(pdu->mask.or_mask);
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEL(pdu->mask.or_mask);
    len = mb->var->add_crc(mb, len);

    return len;
}

static uint16_t ymodbus_master_request_write_and_read_registers(uint8_t slave_addr, struct ymodbus *mb, const struct ymodbus_request_pdu *pdu, uint8_t byte_cnt)
{
    uint16_t len, *req_buf;
    uint8_t i;

    req_buf = (uint16_t *)pdu->write.req_buf;

    len = mb->var->add_header(mb, slave_addr);
    mb->buf[len++] = pdu->function;
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEH(pdu->read.address);
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEL(pdu->read.address);
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEH(pdu->read.quantity);
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEL(pdu->read.quantity);
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEH(pdu->write.address);
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEL(pdu->write.address);
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEH(pdu->write.quantity);
    mb->buf[len++] = YMODBUS_HALFWORD_BYTEL(pdu->write.quantity);
    mb->buf[len++] = byte_cnt;
    for (i = 0; i < pdu->write.quantity; i++) {
        mb->buf[len++] = YMODBUS_HALFWORD_BYTEH(req_buf[i]);
        mb->buf[len++] = YMODBUS_HALFWORD_BYTEL(req_buf[i]);
    }
    len = mb->var->add_crc(mb, len);

    return len;
}

static int ymodbus_master_serialize_check(struct ymodbus *mb, uint8_t write_cnt, uint8_t function)
{
    uint16_t pdu_len, adu_len;
    int ret;

    ret = ymodbus_request_pdu_length(function, write_cnt, &pdu_len);
    if (ret)
        return ret;

    adu_len = pdu_len + mb->var->header_len + mb->var->crc_len;
    if (mb->bufsz < adu_len) {
        LOG_E("Buffer size (%d) is too small for ADU length (%d)", mb->bufsz, adu_len);
        return -ENOBUFS;
    }

    return 0;
}

static int ymodbus_master_serialize_adu(uint8_t slave_addr, struct ymodbus *mb, const struct ymodbus_request_pdu *pdu, uint16_t *req_len)
{
    uint8_t byte_cnt;
    uint16_t len;
    int ret;

    if (!mb->var->add_header || !mb->var->add_crc) {
        LOG_E("YModbus ADU serialization failed: Required callback functions (add_header/add_crc) are not initialized");
        return -EINVAL;
    }

    switch (pdu->function) {
    case YMODBUS_FC_WRITE_MULTIPLE_COILS:
        byte_cnt = (uint8_t)((pdu->write.quantity / 8) + ((pdu->write.quantity % 8) ? 1 : 0));
        break;

    case YMODBUS_FC_WRITE_MULTIPLE_REGISTERS:
    case YMODBUS_FC_WRITE_AND_READ_REGISTERS:
        byte_cnt = (uint8_t)(pdu->write.quantity * 2);
        break;

    default:
        byte_cnt = 0;
        break;
    }

    ret = ymodbus_master_serialize_check(mb, byte_cnt, pdu->function);
    if (ret)
        return ret;

    switch (pdu->function) {
    case YMODBUS_FC_READ_COILS:
    case YMODBUS_FC_READ_DISCRETE_INPUTS:
    case YMODBUS_FC_READ_HOLDING_REGISTERS:
    case YMODBUS_FC_READ_INPUT_REGISTERS:
        len = ymodbus_master_request_read(slave_addr, mb, pdu);
        break;

    case YMODBUS_FC_WRITE_SINGLE_COIL:
    case YMODBUS_FC_WRITE_SINGLE_REGISTER:
        len = ymodbus_master_request_write_single(slave_addr, mb, pdu);
        break;

    case YMODBUS_FC_WRITE_MULTIPLE_COILS:
        len = ymodbus_master_request_write_multiple_coils(slave_addr, mb, pdu, byte_cnt);
        break;

    case YMODBUS_FC_WRITE_MULTIPLE_REGISTERS:
        len = ymodbus_master_request_write_multiple_registers(slave_addr, mb, pdu, byte_cnt);
        break;

    case YMODBUS_FC_REPORT_SLAVE_ID:
        len = ymodbus_master_request_report_slave_id(slave_addr, mb, pdu->function);
        break;

    case YMODBUS_FC_MASK_WRITE_REGISTER:
        len = ymodbus_master_request_mask_write_register(slave_addr, mb, pdu);
        break;

    case YMODBUS_FC_WRITE_AND_READ_REGISTERS:
        len = ymodbus_master_request_write_and_read_registers(slave_addr, mb, pdu, byte_cnt);
        break;

    default:
        LOG_E("YModbus ADU serialization failed: Unknown function code 0x%02X", pdu->function);
        return -EINVAL;
    }

    *req_len = len;
    return 0;
}

#define err(mb, x) ymodbus_unlock((mb), (x))

/**
 * @brief Serialize a Modbus request PDU into ADU and send it (master side).
 *
 * Validates the PDU, builds the ADU in mb->buf, sets header length, and calls send_cb.
 * Uses mutex; blocks until lock is taken.
 *
 * @param slave_addr Slave device address.
 * @param mb         Modbus context.
 * @param pdu        Request PDU (function code and parameters).
 * @param req_len    Optional output request length in bytes; can be NULL.
 * @return 0 on success, negative errno on failure.
 */
int ymodbus_master_serialize_request(uint8_t slave_addr, struct ymodbus *mb, const struct ymodbus_request_pdu *pdu, uint16_t *req_len)
{
    uint16_t adu_len;
    int ret;

    assert((mb != NULL) && (pdu != NULL));

    ret = ymodbus_mutex_lock(&mb->lock);
    if (ret)
        return ret;

    ret = ymodbus_master_request_pdu_check(pdu);
    if (ret)
        return err(mb, ret);

    ret = ymodbus_master_serialize_adu(slave_addr, mb, pdu, &adu_len);
    if (ret)
        return err(mb, ret);

    ret = ymodbus_set_header_length(mb, adu_len);
    if (ret)
        return err(mb, ret);

    if (mb->send_cb) {
        ret = mb->send_cb(mb->cb_data, mb->buf, adu_len);
        if (ret < 0)
            return err(mb, ret);
    }
    if (req_len)
        *req_len = adu_len;

    return err(mb, 0);
}

/* --------------- Response check and parse --------------- */

static int ymodbus_master_response_pdu_length(uint8_t function, uint8_t byte_cnt, uint16_t *pdu_len)
{
    switch (function) {
    case YMODBUS_FC_READ_COILS:
    case YMODBUS_FC_READ_DISCRETE_INPUTS:
    case YMODBUS_FC_READ_HOLDING_REGISTERS:
    case YMODBUS_FC_READ_INPUT_REGISTERS:
    case YMODBUS_FC_REPORT_SLAVE_ID:
    case YMODBUS_FC_WRITE_AND_READ_REGISTERS:
        *pdu_len = 2 + byte_cnt;
        break;

    case YMODBUS_FC_WRITE_SINGLE_COIL:
    case YMODBUS_FC_WRITE_SINGLE_REGISTER:
    case YMODBUS_FC_WRITE_MULTIPLE_COILS:
    case YMODBUS_FC_WRITE_MULTIPLE_REGISTERS:
        *pdu_len = 5;
        break;

    case YMODBUS_FC_MASK_WRITE_REGISTER:
        *pdu_len = 7;
        break;

    default:
        return -EINVAL;
    }

    return 0;
}

static int ymodbus_master_response_check(struct ymodbus *mb, uint16_t resp_len, uint16_t *adu_len)
{
    uint16_t cnt_idx, pdu_len, need_len;
    uint8_t function, byte_cnt;
    int ret;

    if (resp_len < mb->var->adu_min_len) {
        LOG_E("Response length (%d) is less than minimum ADU length (%d)", resp_len, mb->var->adu_min_len);
        return -EINVAL;
    } else if (resp_len > mb->var->adu_max_len) {
        LOG_E("Response length (%d) exceeds maximum ADU length (%d)", resp_len, mb->var->adu_max_len);
        return -EINVAL;
    } else if (resp_len > mb->bufsz) {
        LOG_E("Response length (%d) exceeds buffer size (%d)", resp_len, mb->bufsz);
        return -EINVAL;
    }

    function = mb->buf[mb->var->header_len];

    switch (function) {
    case YMODBUS_FC_READ_COILS:
    case YMODBUS_FC_READ_DISCRETE_INPUTS:
    case YMODBUS_FC_READ_HOLDING_REGISTERS:
    case YMODBUS_FC_READ_INPUT_REGISTERS:
    case YMODBUS_FC_REPORT_SLAVE_ID:
    case YMODBUS_FC_WRITE_AND_READ_REGISTERS:
        cnt_idx = mb->var->header_len + 1;
        if (cnt_idx >= resp_len) {
            LOG_E("Byte count index (%d) exceeds response length (%d)", cnt_idx, resp_len);
            return -EINVAL;
        }
        byte_cnt = mb->buf[cnt_idx];
        break;

    default:
        byte_cnt = 0;
        break;
    }

    ret = ymodbus_master_response_pdu_length(function, byte_cnt, &pdu_len);
    if (ret) {
        LOG_E("Failed to calculate PDU length for function code 0x%02X", function);
        return ret;
    }
    need_len = pdu_len + mb->var->header_len + mb->var->crc_len;
    if (resp_len < need_len) {
        LOG_E("Response length (%d) is less than calculated ADU length (%d)", resp_len, need_len);
        return -EINVAL;
    }

    *adu_len = need_len;

    return 0;
}

static inline void _response_read_byte(const struct ymodbus_request_pdu *req_pdu, struct ymodbus_response_pdu *resp_pdu)
{
    uint8_t *dest, *src;

    dest = (uint8_t *)req_pdu->read.resp_buf;
    src = (uint8_t *)resp_pdu->read.resp_buf;

    memcpy(dest, src, resp_pdu->read.byte_cnt);
}

static inline void _response_read_halfword(const struct ymodbus_request_pdu *req_pdu, struct ymodbus_response_pdu *resp_pdu)
{
    uint16_t i, *dest;
    uint8_t *src;

    dest = (uint16_t *)req_pdu->read.resp_buf;
    src = (uint8_t *)resp_pdu->read.resp_buf;

    for (i = 0; i < req_pdu->read.quantity; i++) dest[i] = YMODBUS_HALFWORD(src[i * 2], src[i * 2 + 1]);
}

static int ymodbus_master_response_parse(struct ymodbus *mb, const struct ymodbus_request_pdu *req_pdu, struct ymodbus_response_pdu *resp_pdu)
{
    uint16_t offset = mb->var->header_len;
    uint8_t byte_cnt;

    resp_pdu->function = mb->buf[offset];

    if (resp_pdu->function & 0x80) {
        LOG_E("Modbus response function code 0x%02X is a exception code", resp_pdu->function);
        return (int)(resp_pdu->function & 0x7F);
    }
    if (req_pdu->function != resp_pdu->function) {
        LOG_E("Modbus response function code 0x%02X does not match request function code 0x%02X", resp_pdu->function, req_pdu->function);
        return -EINVAL;
    }

    switch (resp_pdu->function) {
    case YMODBUS_FC_READ_COILS:
    case YMODBUS_FC_READ_DISCRETE_INPUTS:
        if (!req_pdu->read.resp_buf) {
            LOG_E("Request response buffer is NULL");
            return -EINVAL;
        }
        byte_cnt = (uint8_t)((req_pdu->read.quantity / 8) + ((req_pdu->read.quantity % 8) ? 1 : 0));
        resp_pdu->read.byte_cnt = mb->buf[offset + 1];
        if (resp_pdu->read.byte_cnt != byte_cnt) {
            LOG_E("Response byte count 0x%02X does not match request byte count 0x%02X", resp_pdu->read.byte_cnt, byte_cnt);
            return -EINVAL;
        }

        resp_pdu->read.resp_buf = &mb->buf[offset + 2];
        _response_read_byte(req_pdu, resp_pdu);
        break;

    case YMODBUS_FC_READ_HOLDING_REGISTERS:
    case YMODBUS_FC_READ_INPUT_REGISTERS:
    case YMODBUS_FC_WRITE_AND_READ_REGISTERS:
        if (!req_pdu->read.resp_buf) {
            LOG_E("Request response buffer is NULL");
            return -EINVAL;
        }
        byte_cnt = (uint8_t)(req_pdu->read.quantity * 2);
        resp_pdu->read.byte_cnt = mb->buf[offset + 1];
        if (resp_pdu->read.byte_cnt != byte_cnt) {
            LOG_E("Response byte count 0x%02X does not match request byte count 0x%02X", resp_pdu->read.byte_cnt, byte_cnt);
            return -EINVAL;
        }

        resp_pdu->read.resp_buf = &mb->buf[offset + 2];
        _response_read_halfword(req_pdu, resp_pdu);
        break;

    case YMODBUS_FC_WRITE_SINGLE_COIL:
    case YMODBUS_FC_WRITE_SINGLE_REGISTER:
        resp_pdu->write.address = YMODBUS_HALFWORD(mb->buf[offset + 1], mb->buf[offset + 2]);
        if (req_pdu->write.address != resp_pdu->write.address) {
            LOG_E("Response address 0x%04X does not match request address 0x%04X", resp_pdu->write.address, req_pdu->write.address);
            return -EINVAL;
        }

        resp_pdu->write.value = YMODBUS_HALFWORD(mb->buf[offset + 3], mb->buf[offset + 4]);
        if (req_pdu->write.value != resp_pdu->write.value) {
            LOG_E("Response value 0x%04X does not match request value 0x%04X", resp_pdu->write.value, req_pdu->write.value);
            return -EINVAL;
        }
        break;

    case YMODBUS_FC_WRITE_MULTIPLE_COILS:
    case YMODBUS_FC_WRITE_MULTIPLE_REGISTERS:
        resp_pdu->write.address = YMODBUS_HALFWORD(mb->buf[offset + 1], mb->buf[offset + 2]);
        if (req_pdu->write.address != resp_pdu->write.address) {
            LOG_E("Response address 0x%04X does not match request address 0x%04X", resp_pdu->write.address, req_pdu->write.address);
            return -EINVAL;
        }

        resp_pdu->write.quantity = YMODBUS_HALFWORD(mb->buf[offset + 3], mb->buf[offset + 4]);
        if (req_pdu->write.quantity != resp_pdu->write.quantity) {
            LOG_E("Response quantity 0x%04X does not match request quantity 0x%04X", resp_pdu->write.quantity, req_pdu->write.quantity);
            return -EINVAL;
        }
        break;

    case YMODBUS_FC_REPORT_SLAVE_ID:
        if (!req_pdu->read.resp_buf) {
            LOG_E("Request response buffer is NULL");
            return -EINVAL;
        }
        resp_pdu->read.byte_cnt = mb->buf[offset + 1];
        resp_pdu->read.resp_buf = &mb->buf[offset + 2];
        _response_read_byte(req_pdu, resp_pdu);
        break;

    case YMODBUS_FC_MASK_WRITE_REGISTER:
        resp_pdu->mask.address = YMODBUS_HALFWORD(mb->buf[offset + 1], mb->buf[offset + 2]);
        if (req_pdu->mask.address != resp_pdu->mask.address) {
            LOG_E("Response address 0x%04X does not match request address 0x%04X", resp_pdu->mask.address, req_pdu->mask.address);
            return -EINVAL;
        }

        resp_pdu->mask.and_mask = YMODBUS_HALFWORD(mb->buf[offset + 3], mb->buf[offset + 4]);
        if (req_pdu->mask.and_mask != resp_pdu->mask.and_mask) {
            LOG_E("Response and mask 0x%04X does not match request and mask 0x%04X", resp_pdu->mask.and_mask, req_pdu->mask.and_mask);
            return -EINVAL;
        }

        resp_pdu->mask.or_mask = YMODBUS_HALFWORD(mb->buf[offset + 5], mb->buf[offset + 6]);
        if (req_pdu->mask.or_mask != resp_pdu->mask.or_mask) {
            LOG_E("Response or mask 0x%04X does not match request or mask 0x%04X", resp_pdu->mask.or_mask, req_pdu->mask.or_mask);
            return -EINVAL;
        }
        break;

    default:
        LOG_E("Unsupported function code 0x%02X", resp_pdu->function);
        return -EINVAL;
    }

    return 0;
}

/**
 * @brief Receive and parse the Modbus response for a previous request (master side).
 *
 * Reads response (via rcv_cb or resp_len), checks length and CRC, parses into
 * the buffers provided in pdu (e.g. pdu->read.resp_buf). Uses mutex (trytake).
 *
 * @param mb        Modbus context.
 * @param pdu       Original request PDU (used to validate and fill resp_buf).
 * @param resp_len  Response length when not using rcv_cb; 0 if rcv_cb is used.
 * @return 0 on success, negative errno on failure,
 *         If the value is greater than 0, return the slave machine exception code
 */
int ymodbus_master_response_handle(struct ymodbus *mb, const struct ymodbus_request_pdu *pdu, uint16_t resp_len)
{
    struct ymodbus_response_pdu resp_pdu = {0};
    uint16_t len, adu_len;
    int ret;

    assert((mb != NULL) && (pdu != NULL));

    ret = ymodbus_mutex_trylock(&mb->lock);
    if (ret)
        return ret;

    ret = ymodbus_master_request_pdu_check(pdu);
    if (ret)
        return err(mb, ret);

    if (mb->rcv_cb) {
        ret = mb->rcv_cb(mb->cb_data, mb->buf, mb->bufsz);
        len = ret <= 0 ? 0 : (uint16_t)ret;
    } else
        len = resp_len;
    if (len == 0) {
        LOG_E("No data available for processing");
        return err(mb, -ENODATA);
    }

    ret = ymodbus_master_response_check(mb, len, &adu_len);
    if (ret)
        return err(mb, ret);
    ret = ymodbus_verify_crc(mb, adu_len);
    if (ret)
        return err(mb, ret);

    ret = ymodbus_master_response_parse(mb, pdu, &resp_pdu);
    return err(mb, ret);
}

/* --------------- Master read/write API --------------- */

/**
 * @brief Read coils from a slave (FC 0x01).
 *
 * @param slave_addr Slave address.
 * @param mb         Modbus context.
 * @param address    Starting coil address.
 * @param quantity   Number of coils (1–2000).
 * @param resp_buf   Buffer for coil bits (packed bytes).
 * @return 0 on success, negative errno on failure.
 *
 * @note For non-blocking/custom timeout scenarios, the API should be split into two steps, and the API cannot be used.
 *      1. First call ymodbus_master_serialize_request to send the request
 *      2. Then call ymodbus_master_response_handle to handle the response
 */
int ymodbus_master_read_coils(uint8_t slave_addr, struct ymodbus *mb, uint16_t address, uint16_t quantity, void *resp_buf)
{
    struct ymodbus_request_pdu pdu = {0};
    int ret;

    pdu.function = YMODBUS_FC_READ_COILS;
    pdu.read.address = address;
    pdu.read.quantity = quantity;
    pdu.read.resp_buf = resp_buf;

    ret = ymodbus_master_serialize_request(slave_addr, mb, &pdu, NULL);
    if (ret)
        return ret;
    return ymodbus_master_response_handle(mb, &pdu, 0);
}

/**
 * @brief Read discrete inputs from a slave (FC 0x02).
 *
 * @param slave_addr Slave address.
 * @param mb         Modbus context.
 * @param address    Starting discrete input address.
 * @param quantity   Number of inputs (1–2000).
 * @param resp_buf   Buffer for input bits (packed bytes).
 * @return 0 on success, negative errno on failure.
 *
 * @note For non-blocking/custom timeout scenarios, the API should be split into two steps, and the API cannot be used.
 *      1. First call ymodbus_master_serialize_request to send the request
 *      2. Then call ymodbus_master_response_handle to handle the response
 */
int ymodbus_master_read_discrete_inputs(uint8_t slave_addr, struct ymodbus *mb, uint16_t address, uint16_t quantity, void *resp_buf)
{
    struct ymodbus_request_pdu pdu = {0};
    int ret;

    pdu.function = YMODBUS_FC_READ_DISCRETE_INPUTS;
    pdu.read.address = address;
    pdu.read.quantity = quantity;
    pdu.read.resp_buf = resp_buf;

    ret = ymodbus_master_serialize_request(slave_addr, mb, &pdu, NULL);
    if (ret)
        return ret;
    return ymodbus_master_response_handle(mb, &pdu, 0);
}

/**
 * @brief Read holding registers from a slave (FC 0x03).
 *
 * @param slave_addr Slave address.
 * @param mb         Modbus context.
 * @param address    Starting register address.
 * @param quantity   Number of registers (1–125).
 * @param resp_buf   Buffer for 16-bit register values.
 * @return 0 on success, negative errno on failure.
 *
 * @note For non-blocking/custom timeout scenarios, the API should be split into two steps, and the API cannot be used.
 *      1. First call ymodbus_master_serialize_request to send the request
 *      2. Then call ymodbus_master_response_handle to handle the response
 */
int ymodbus_master_read_holding_registers(uint8_t slave_addr, struct ymodbus *mb, uint16_t address, uint16_t quantity, void *resp_buf)
{
    struct ymodbus_request_pdu pdu = {0};
    int ret;

    pdu.function = YMODBUS_FC_READ_HOLDING_REGISTERS;
    pdu.read.address = address;
    pdu.read.quantity = quantity;
    pdu.read.resp_buf = resp_buf;

    ret = ymodbus_master_serialize_request(slave_addr, mb, &pdu, NULL);
    if (ret)
        return ret;
    return ymodbus_master_response_handle(mb, &pdu, 0);
}

/**
 * @brief Read input registers from a slave (FC 0x04).
 *
 * @param slave_addr Slave address.
 * @param mb         Modbus context.
 * @param address    Starting register address.
 * @param quantity   Number of registers (1–125).
 * @param resp_buf   Buffer for 16-bit register values.
 * @return 0 on success, negative errno on failure.
 *
 * @note For non-blocking/custom timeout scenarios, the API should be split into two steps, and the API cannot be used.
 *      1. First call ymodbus_master_serialize_request to send the request
 *      2. Then call ymodbus_master_response_handle to handle the response
 */
int ymodbus_master_read_input_registers(uint8_t slave_addr, struct ymodbus *mb, uint16_t address, uint16_t quantity, void *resp_buf)
{
    struct ymodbus_request_pdu pdu = {0};
    int ret;

    pdu.function = YMODBUS_FC_READ_INPUT_REGISTERS;
    pdu.read.address = address;
    pdu.read.quantity = quantity;
    pdu.read.resp_buf = resp_buf;

    ret = ymodbus_master_serialize_request(slave_addr, mb, &pdu, NULL);
    if (ret)
        return ret;
    return ymodbus_master_response_handle(mb, &pdu, 0);
}

/**
 * @brief Write a single coil on a slave (FC 0x05). Value: 0 = OFF, non-zero = ON (0xFF00).
 *
 * @param slave_addr Slave address.
 * @param mb         Modbus context.
 * @param address    Coil address.
 * @param value      0 for OFF, non-zero for ON.
 * @return 0 on success, negative errno on failure.
 *
 * @note For non-blocking/custom timeout scenarios, the API should be split into two steps, and the API cannot be used.
 *      1. First call ymodbus_master_serialize_request to send the request
 *      2. Then call ymodbus_master_response_handle to handle the response
 */
int ymodbus_master_write_single_coil(uint8_t slave_addr, struct ymodbus *mb, uint16_t address, uint16_t value)
{
    struct ymodbus_request_pdu pdu = {0};
    int ret;

    pdu.function = YMODBUS_FC_WRITE_SINGLE_COIL;
    pdu.write.address = address;
    pdu.write.value = (value != 0) ? 0xFF00u : 0x0000u;
    pdu.write.req_buf = NULL;

    ret = ymodbus_master_serialize_request(slave_addr, mb, &pdu, NULL);
    if (ret)
        return ret;
    return ymodbus_master_response_handle(mb, &pdu, 0);
}

/**
 * @brief Write a single holding register on a slave (FC 0x06).
 *
 * @param slave_addr Slave address.
 * @param mb         Modbus context.
 * @param address    Register address.
 * @param value      16-bit value to write.
 * @return 0 on success, negative errno on failure.
 *
 * @note For non-blocking/custom timeout scenarios, the API should be split into two steps, and the API cannot be used.
 *      1. First call ymodbus_master_serialize_request to send the request
 *      2. Then call ymodbus_master_response_handle to handle the response
 */
int ymodbus_master_write_single_register(uint8_t slave_addr, struct ymodbus *mb, uint16_t address, uint16_t value)
{
    struct ymodbus_request_pdu pdu = {0};
    int ret;

    pdu.function = YMODBUS_FC_WRITE_SINGLE_REGISTER;
    pdu.write.address = address;
    pdu.write.value = value;
    pdu.write.req_buf = NULL;

    ret = ymodbus_master_serialize_request(slave_addr, mb, &pdu, NULL);
    if (ret)
        return ret;
    return ymodbus_master_response_handle(mb, &pdu, 0);
}

/**
 * @brief Write multiple coils on a slave (FC 0x0F).
 *
 * @param slave_addr Slave address.
 * @param mb         Modbus context.
 * @param address    Starting coil address.
 * @param quantity   Number of coils.
 * @param req_buf    Buffer of coil values (packed bytes).
 * @return 0 on success, negative errno on failure.
 *
 * @note For non-blocking/custom timeout scenarios, the API should be split into two steps, and the API cannot be used.
 *      1. First call ymodbus_master_serialize_request to send the request
 *      2. Then call ymodbus_master_response_handle to handle the response
 */
int ymodbus_master_write_multiple_coils(uint8_t slave_addr, struct ymodbus *mb, uint16_t address, uint16_t quantity, void *req_buf)
{
    struct ymodbus_request_pdu pdu = {0};
    int ret;

    pdu.function = YMODBUS_FC_WRITE_MULTIPLE_COILS;
    pdu.write.address = address;
    pdu.write.quantity = quantity;
    pdu.write.req_buf = req_buf;

    ret = ymodbus_master_serialize_request(slave_addr, mb, &pdu, NULL);
    if (ret)
        return ret;
    return ymodbus_master_response_handle(mb, &pdu, 0);
}

/**
 * @brief Write multiple holding registers on a slave (FC 0x10).
 *
 * @param slave_addr Slave address.
 * @param mb         Modbus context.
 * @param address    Starting register address.
 * @param quantity   Number of registers.
 * @param req_buf    Buffer of 16-bit values to write.
 * @return 0 on success, negative errno on failure.
 *
 * @note For non-blocking/custom timeout scenarios, the API should be split into two steps, and the API cannot be used.
 *      1. First call ymodbus_master_serialize_request to send the request
 *      2. Then call ymodbus_master_response_handle to handle the response
 */
int ymodbus_master_write_multiple_registers(uint8_t slave_addr, struct ymodbus *mb, uint16_t address, uint16_t quantity, void *req_buf)
{
    struct ymodbus_request_pdu pdu = {0};
    int ret;

    pdu.function = YMODBUS_FC_WRITE_MULTIPLE_REGISTERS;
    pdu.write.address = address;
    pdu.write.quantity = quantity;
    pdu.write.req_buf = req_buf;

    ret = ymodbus_master_serialize_request(slave_addr, mb, &pdu, NULL);
    if (ret)
        return ret;
    return ymodbus_master_response_handle(mb, &pdu, 0);
}

/**
 * @brief Request slave ID and run status (FC 0x11).
 *
 * @param slave_addr Slave address.
 * @param mb         Modbus context.
 * @param resp_buf   Buffer for slave ID data (run status + optional data).
 * @return 0 on success, negative errno on failure.
 *
 * @note For non-blocking/custom timeout scenarios, the API should be split into two steps, and the API cannot be used.
 *      1. First call ymodbus_master_serialize_request to send the request
 *      2. Then call ymodbus_master_response_handle to handle the response
 */
int ymodbus_master_report_slave_id(uint8_t slave_addr, struct ymodbus *mb, void *resp_buf)
{
    struct ymodbus_request_pdu pdu = {0};
    int ret;

    pdu.function = YMODBUS_FC_REPORT_SLAVE_ID;
    pdu.read.resp_buf = resp_buf;

    ret = ymodbus_master_serialize_request(slave_addr, mb, &pdu, NULL);
    if (ret)
        return ret;
    return ymodbus_master_response_handle(mb, &pdu, 0);
}

/**
 * @brief Mask write a single register (FC 0x16): new = (old & and_mask) | or_mask.
 *
 * @param slave_addr Slave address.
 * @param mb         Modbus context.
 * @param address    Register address.
 * @param and_mask   AND mask.
 * @param or_mask    OR mask.
 * @return 0 on success, negative errno on failure.
 *
 * @note For non-blocking/custom timeout scenarios, the API should be split into two steps, and the API cannot be used.
 *      1. First call ymodbus_master_serialize_request to send the request
 *      2. Then call ymodbus_master_response_handle to handle the response
 */
int ymodbus_master_mask_write_register(uint8_t slave_addr, struct ymodbus *mb, uint16_t address, uint16_t and_mask, uint16_t or_mask)
{
    struct ymodbus_request_pdu pdu = {0};
    int ret;

    pdu.function = YMODBUS_FC_MASK_WRITE_REGISTER;
    pdu.mask.address = address;
    pdu.mask.and_mask = and_mask;
    pdu.mask.or_mask = or_mask;

    ret = ymodbus_master_serialize_request(slave_addr, mb, &pdu, NULL);
    if (ret)
        return ret;
    return ymodbus_master_response_handle(mb, &pdu, 0);
}

/**
 * @brief Write holding registers and read holding registers in one transaction (FC 0x17).
 *
 * @param slave_addr  Slave address.
 * @param mb          Modbus context.
 * @param rd_address  Starting address for read.
 * @param rd_quantity Number of registers to read (1–125).
 * @param resp_buf    Buffer for read register values.
 * @param wr_address  Starting address for write.
 * @param wr_quantity Number of registers to write (1–121).
 * @param req_buf     Buffer of 16-bit values to write.
 * @return 0 on success, negative errno on failure.
 *
 * @note For non-blocking/custom timeout scenarios, the API should be split into two steps, and the API cannot be used.
 *      1. First call ymodbus_master_serialize_request to send the request
 *      2. Then call ymodbus_master_response_handle to handle the response
 */
int ymodbus_master_write_and_read_registers(uint8_t slave_addr, struct ymodbus *mb, uint16_t rd_address, uint16_t rd_quantity, void *resp_buf,
                                            uint16_t wr_address, uint16_t wr_quantity, void *req_buf)
{
    struct ymodbus_request_pdu pdu = {0};
    int ret;

    pdu.function = YMODBUS_FC_WRITE_AND_READ_REGISTERS;
    pdu.read.address = rd_address;
    pdu.read.quantity = rd_quantity;
    pdu.read.resp_buf = resp_buf;
    pdu.write.address = wr_address;
    pdu.write.quantity = wr_quantity;
    pdu.write.req_buf = req_buf;

    ret = ymodbus_master_serialize_request(slave_addr, mb, &pdu, NULL);
    if (ret)
        return ret;
    return ymodbus_master_response_handle(mb, &pdu, 0);
}
