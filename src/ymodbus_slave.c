/*
 * Copyright (c) 2006-2025
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-07-12     yiyi         first version
 */

#include <ymodbus_registers.h>

#define YMODBUS_LOG_TAG "ymodbus.slave"
#include <ymodbus_log.h>

static int ymodbus_slave_request_check(struct ymodbus *mb, uint16_t req_len, uint16_t *adu_len)
{
    uint16_t cnt_idx, pdu_len, need_len;
    uint8_t function, write_cnt;
    int ret;

    if (req_len < mb->var->adu_min_len) {
        LOG_E("Request length(%d) is less than minimum ADU length(%d)", req_len, mb->var->adu_min_len);
        return -EINVAL;
    } else if (req_len > mb->var->adu_max_len) {
        LOG_E("Request length(%d) exceeds maximum ADU length(%d)", req_len, mb->var->adu_max_len);
        return -EINVAL;
    } else if (req_len > mb->bufsz) {
        LOG_E("Request length(%d) exceeds buffer size(%d)", req_len, mb->bufsz);
        return -EINVAL;
    }

    function = mb->buf[mb->var->header_len];

    switch (function) {
    case YMODBUS_FC_WRITE_MULTIPLE_COILS:
    case YMODBUS_FC_WRITE_MULTIPLE_REGISTERS:
        cnt_idx = mb->var->header_len + 5;
        if (cnt_idx >= req_len) {
            LOG_E("Count index(%d) exceeds request length(%d) for write multiple operation", cnt_idx, req_len);
            return -EINVAL;
        }
        write_cnt = mb->buf[cnt_idx];
        break;

    case YMODBUS_FC_WRITE_AND_READ_REGISTERS:
        cnt_idx = mb->var->header_len + 9;
        if (cnt_idx >= req_len) {
            LOG_E("Count index(%d) exceeds request length(%d) for write and read operation", cnt_idx, req_len);
            return -EINVAL;
        }
        write_cnt = mb->buf[cnt_idx];
        break;

    default:
        write_cnt = 0;
        break;
    }

    ret = ymodbus_request_pdu_length(function, write_cnt, &pdu_len);
    if (ret)
        return ret;
    need_len = pdu_len + mb->var->header_len + mb->var->crc_len;
    if (req_len < need_len) {
        LOG_E("Request length(%d) is less than calculated ADU length(%d)", req_len, need_len);
        return -EINVAL;
    }

    *adu_len = need_len;

    return 0;
}

static int ymodbus_slave_request_parser(struct ymodbus *mb, struct ymodbus_request_pdu *pdu, uint16_t *len)
{
    uint16_t addr, nbr, data, offset, and_mask, or_mask;

    offset = mb->var->header_len;
    pdu->function = mb->buf[offset];

    switch (pdu->function) {
    case YMODBUS_FC_READ_COILS:
    case YMODBUS_FC_READ_DISCRETE_INPUTS:
        nbr = YMODBUS_HALFWORD(mb->buf[offset + 3], mb->buf[offset + 4]);
        if ((nbr > 2000) || (nbr < 1))
            return YMODBUS_EXCEPTION_ILLEGAL_DATA_VALUE;
        pdu->read.quantity = nbr;

        addr = YMODBUS_HALFWORD(mb->buf[offset + 1], mb->buf[offset + 2]);
        if ((addr + nbr - 1) > 0xFFFF)
            return YMODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS;

        nbr = (nbr / 8) + ((nbr % 8) ? 1 : 0);
        mb->buf[offset + 1] = (uint8_t)nbr;
        nbr += (offset + 2 + mb->var->crc_len);
        if (mb->bufsz < nbr)
            return YMODBUS_EXCEPTION_SLAVE_OR_SERVER_FAILURE;

        pdu->read.address = addr;
        pdu->read.resp_buf = &mb->buf[offset + 2];
        *len = nbr - mb->var->crc_len;
        break;

    case YMODBUS_FC_READ_HOLDING_REGISTERS:
    case YMODBUS_FC_READ_INPUT_REGISTERS:
        nbr = YMODBUS_HALFWORD(mb->buf[offset + 3], mb->buf[offset + 4]);
        if ((nbr > 125) || (nbr < 1))
            return YMODBUS_EXCEPTION_ILLEGAL_DATA_VALUE;
        pdu->read.quantity = nbr;

        addr = YMODBUS_HALFWORD(mb->buf[offset + 1], mb->buf[offset + 2]);
        if ((addr + nbr - 1) > 0xFFFF)
            return YMODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS;

        nbr *= 2;
        mb->buf[offset + 1] = (uint8_t)nbr;
        nbr += (offset + 2 + mb->var->crc_len);
        if (mb->bufsz < nbr)
            return YMODBUS_EXCEPTION_SLAVE_OR_SERVER_FAILURE;

        pdu->read.address = addr;
        pdu->read.resp_buf = &mb->buf[offset + 2];
        *len = nbr - mb->var->crc_len;
        break;

    case YMODBUS_FC_WRITE_SINGLE_COIL:
        data = YMODBUS_HALFWORD(mb->buf[offset + 3], mb->buf[offset + 4]);
        if ((data != 0x0000) && (data != 0xFF00))
            return YMODBUS_EXCEPTION_ILLEGAL_DATA_VALUE;
        pdu->write.quantity = 1;

        addr = YMODBUS_HALFWORD(mb->buf[offset + 1], mb->buf[offset + 2]);

        pdu->write.address = addr;
        pdu->write.req_buf = &mb->buf[offset + 3];
        *len = offset + 5;
        break;

    case YMODBUS_FC_WRITE_SINGLE_REGISTER:
        pdu->write.quantity = 1;

        addr = YMODBUS_HALFWORD(mb->buf[offset + 1], mb->buf[offset + 2]);

        pdu->write.address = addr;
        pdu->write.req_buf = &mb->buf[offset + 3];
        *len = offset + 5;
        break;

    case YMODBUS_FC_WRITE_MULTIPLE_COILS:
        nbr = YMODBUS_HALFWORD(mb->buf[offset + 3], mb->buf[offset + 4]);
        /* Byte count must equal ceil(nbr/8) per Modbus spec */
        if ((nbr > 1968) || (nbr < 1) || (mb->buf[offset + 5] != (uint8_t)((nbr + 7) / 8)))
            return YMODBUS_EXCEPTION_ILLEGAL_DATA_VALUE;
        pdu->write.quantity = nbr;

        addr = YMODBUS_HALFWORD(mb->buf[offset + 1], mb->buf[offset + 2]);
        if ((addr + nbr - 1) > 0xFFFF)
            return YMODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS;

        pdu->write.address = addr;
        pdu->write.req_buf = &mb->buf[offset + 6];
        *len = offset + 5;
        break;

    case YMODBUS_FC_WRITE_MULTIPLE_REGISTERS:
        nbr = YMODBUS_HALFWORD(mb->buf[offset + 3], mb->buf[offset + 4]);
        if ((nbr > 123) || (nbr < 1) || (mb->buf[offset + 5] != (nbr * 2)))
            return YMODBUS_EXCEPTION_ILLEGAL_DATA_VALUE;
        pdu->write.quantity = nbr;

        addr = YMODBUS_HALFWORD(mb->buf[offset + 1], mb->buf[offset + 2]);
        if ((addr + nbr - 1) > 0xFFFF)
            return YMODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS;

        pdu->write.address = addr;
        pdu->write.req_buf = &mb->buf[offset + 6];
        *len = offset + 5;
        break;

    case YMODBUS_FC_REPORT_SLAVE_ID:
        nbr = sizeof(uint32_t);
        mb->buf[offset + 1] = nbr + 2;
        nbr += (offset + 4 + mb->var->crc_len);
        if (mb->bufsz < nbr)
            return YMODBUS_EXCEPTION_SLAVE_OR_SERVER_FAILURE;

        addr = mb->buf[mb->var->header_len - 1];
        mb->buf[offset + 2] = (uint8_t)(addr & 0xFF);
        mb->buf[offset + 3] = 0xFF;
        mb->buf[offset + 4] = (uint8_t)((YMODBUS_VERSION >> 24) & 0xFF);
        mb->buf[offset + 5] = (uint8_t)((YMODBUS_VERSION >> 16) & 0xFF);
        mb->buf[offset + 6] = (uint8_t)((YMODBUS_VERSION >> 8) & 0xFF);
        mb->buf[offset + 7] = (uint8_t)(YMODBUS_VERSION & 0xFF);

        *len = nbr - mb->var->crc_len;
        break;

    case YMODBUS_FC_MASK_WRITE_REGISTER:
        addr = YMODBUS_HALFWORD(mb->buf[offset + 1], mb->buf[offset + 2]);
        pdu->mask.address = addr;
        and_mask = YMODBUS_HALFWORD(mb->buf[offset + 3], mb->buf[offset + 4]);
        pdu->mask.and_mask = and_mask;
        or_mask = YMODBUS_HALFWORD(mb->buf[offset + 5], mb->buf[offset + 6]);
        pdu->mask.or_mask = or_mask;

        *len = offset + 7;
        break;

    case YMODBUS_FC_WRITE_AND_READ_REGISTERS:
        nbr = YMODBUS_HALFWORD(mb->buf[offset + 3], mb->buf[offset + 4]);
        if ((nbr > 125) || (nbr < 1))
            return YMODBUS_EXCEPTION_ILLEGAL_DATA_VALUE;
        pdu->read.quantity = nbr;

        addr = YMODBUS_HALFWORD(mb->buf[offset + 1], mb->buf[offset + 2]);
        if ((addr + nbr - 1) > 0xFFFF)
            return YMODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS;

        nbr *= 2;
        mb->buf[offset + 1] = (uint8_t)nbr;
        nbr += (offset + 2 + mb->var->crc_len);
        if (mb->bufsz < nbr)
            return YMODBUS_EXCEPTION_SLAVE_OR_SERVER_FAILURE;

        pdu->read.address = addr;
        pdu->read.resp_buf = &mb->buf[offset + 2];
        *len = nbr - mb->var->crc_len;

        nbr = YMODBUS_HALFWORD(mb->buf[offset + 7], mb->buf[offset + 8]);
        if ((nbr > 121) || (nbr < 1) || (mb->buf[offset + 9] != (nbr * 2)))
            return YMODBUS_EXCEPTION_ILLEGAL_DATA_VALUE;
        pdu->write.quantity = nbr;

        addr = YMODBUS_HALFWORD(mb->buf[offset + 5], mb->buf[offset + 6]);
        if ((addr + nbr - 1) > 0xFFFF)
            return YMODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS;
        pdu->write.address = addr;
        pdu->write.req_buf = &mb->buf[offset + 10];
        break;

    default:
        return YMODBUS_EXCEPTION_ILLEGAL_FUNCTION;
    }

    return 0;
}

static int ymodbus_slave_read_bits(struct ymodbus_slave *slave, struct ymodbus_request_pdu *pdu)
{
    struct ymodbus_registers *reg;
    ymodbus_slist *head;
    uint8_t byte_cnt, eff_bits, rsv_bits;
    uint8_t *resp_buf, *start;
    uint16_t addr, len, idx, end, total;
    int ret;

    head = pdu->function == YMODBUS_FC_READ_COILS ? &slave->coils : &slave->discrete_inputs;
    if (ymodbus_slist_isempty(head))
        return YMODBUS_EXCEPTION_SLAVE_OR_SERVER_FAILURE;

    ret = YMODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS;
    eff_bits = 0, rsv_bits = 0, total = 0;
    start = resp_buf = (uint8_t *)pdu->read.resp_buf;
    end = pdu->read.address + pdu->read.quantity;

    for (addr = pdu->read.address; addr < end; addr++) {
        reg = NULL;
        ymodbus_slist_for_each_entry(reg, head, list)
        {
            if ((addr >= reg->start_addr) && (addr <= reg->end_addr))
                break;
        }
        if (!reg || addr < reg->start_addr || addr > reg->end_addr)
            return YMODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS;
        if (!reg->read)
            return YMODBUS_EXCEPTION_SLAVE_OR_SERVER_FAILURE;

        len = reg->end_addr - addr + 1;
        len = len > pdu->read.quantity ? pdu->read.quantity : len;
        idx = addr - reg->start_addr;
        byte_cnt = (uint8_t)((len / 8) + ((len % 8) ? 1 : 0));
        memset(resp_buf, 0, byte_cnt);
        ret = reg->read(resp_buf, idx, len, reg->regs);
        if (ret)
            return ret;
        if ((addr != pdu->read.address) && (rsv_bits != 0)) {
            resp_buf -= 1;
            for (idx = 0; idx < byte_cnt; idx++) {
                resp_buf[idx] |= (resp_buf[idx + 1] << eff_bits);
                resp_buf[idx + 1] >>= rsv_bits;
            }
            resp_buf += 1;
        }
        addr += (len - 1);
        pdu->read.quantity -= len;

        total += len;
        eff_bits = total % 8;
        rsv_bits = eff_bits == 0 ? 0 : 8 - eff_bits;
        idx = total / 8 + (eff_bits ? 1 : 0);
        resp_buf = start + idx;
    }

    return ret;
}

static int ymodbus_slave_read_registers(struct ymodbus_slave *slave, struct ymodbus_request_pdu *pdu)
{
    struct ymodbus_registers *reg;
    ymodbus_slist *head;
    uint16_t addr, len, idx, end, *resp_buf;
    int ret;

    head = pdu->function == YMODBUS_FC_READ_HOLDING_REGISTERS ? &slave->holding_registers : &slave->input_registers;
    if (ymodbus_slist_isempty(head))
        return YMODBUS_EXCEPTION_SLAVE_OR_SERVER_FAILURE;

    ret = YMODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS;
    resp_buf = (uint16_t *)pdu->read.resp_buf;
    end = pdu->read.address + pdu->read.quantity;

    for (addr = pdu->read.address; addr < end; addr++) {
        reg = NULL;
        ymodbus_slist_for_each_entry(reg, head, list)
        {
            if ((addr >= reg->start_addr) && (addr <= reg->end_addr))
                break;
        }
        if (!reg || addr < reg->start_addr || addr > reg->end_addr)
            return YMODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS;
        if (!reg->read)
            return YMODBUS_EXCEPTION_SLAVE_OR_SERVER_FAILURE;

        len = reg->end_addr - addr + 1;
        len = len > pdu->read.quantity ? pdu->read.quantity : len;
        idx = addr - reg->start_addr;
        ret = reg->read(resp_buf, idx, len, reg->regs);
        if (ret)
            return ret;
        addr += (len - 1);
        pdu->read.quantity -= len;
        resp_buf += len;
    }

    return ret;
}

static int ymodbus_slave_write_coils(struct ymodbus_slave *slave, struct ymodbus_request_pdu *pdu)
{
    struct ymodbus_registers *reg;
    ymodbus_slist *head;
    uint8_t byte_cnt, total_cnt, eff_bits, loe_bits, rsv_bits;
    uint8_t *req_buf;
    uint16_t addr, len, idx, end;
    int ret;

    head = &slave->coils;
    if (ymodbus_slist_isempty(head))
        return YMODBUS_EXCEPTION_SLAVE_OR_SERVER_FAILURE;

    ret = YMODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS;
    total_cnt = (uint8_t)(pdu->write.quantity / 8);
    rsv_bits = (uint8_t)(pdu->write.quantity % 8);
    total_cnt += (rsv_bits ? 1 : 0);
    rsv_bits = 8 - rsv_bits;
    req_buf = (uint8_t *)pdu->write.req_buf;
    end = pdu->write.address + pdu->write.quantity;

    for (addr = pdu->write.address; addr < end; addr++) {
        reg = NULL;
        ymodbus_slist_for_each_entry(reg, head, list)
        {
            if ((addr >= reg->start_addr) && (addr <= reg->end_addr))
                break;
        }
        if (!reg || addr < reg->start_addr || addr > reg->end_addr)
            return YMODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS;
        if (!reg->write)
            return YMODBUS_EXCEPTION_SLAVE_OR_SERVER_FAILURE;

        len = reg->end_addr - addr + 1;
        len = len > pdu->write.quantity ? pdu->write.quantity : len;
        idx = addr - reg->start_addr;
        ret = reg->write(req_buf, idx, len, reg->regs);
        if (ret)
            return ret;
        addr += (len - 1);
        pdu->write.quantity -= len;
        byte_cnt = (uint8_t)(len / 8);
        req_buf += byte_cnt;
        loe_bits = len % 8;
        total_cnt = total_cnt > byte_cnt ? total_cnt - byte_cnt : 0;
        if (!loe_bits || !total_cnt)
            continue;
        eff_bits = (8 - loe_bits);
        for (idx = 0; idx < total_cnt; idx++) {
            req_buf[idx] >>= loe_bits;
            if (idx < total_cnt - 1)
                req_buf[idx] |= (req_buf[idx + 1] << eff_bits);
        }
        rsv_bits += loe_bits;
        if (rsv_bits >= 8) {
            total_cnt -= 1;
            rsv_bits -= 8;
        }
    }

    return ret;
}

static int ymodbus_slave_write_registers(struct ymodbus_slave *slave, struct ymodbus_request_pdu *pdu)
{
    struct ymodbus_registers *reg;
    ymodbus_slist *head;
    uint16_t addr, len, idx, end, *req_buf;
    int ret;

    head = &slave->holding_registers;
    if (ymodbus_slist_isempty(head))
        return YMODBUS_EXCEPTION_SLAVE_OR_SERVER_FAILURE;

    ret = YMODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS;
    req_buf = (uint16_t *)pdu->write.req_buf;
    end = pdu->write.address + pdu->write.quantity;

    for (addr = pdu->write.address; addr < end; addr++) {
        reg = NULL;
        ymodbus_slist_for_each_entry(reg, head, list)
        {
            if ((addr >= reg->start_addr) && (addr <= reg->end_addr))
                break;
        }
        if (!reg || addr < reg->start_addr || addr > reg->end_addr)
            return YMODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS;
        if (!reg->write)
            return YMODBUS_EXCEPTION_SLAVE_OR_SERVER_FAILURE;

        len = reg->end_addr - addr + 1;
        len = len > pdu->write.quantity ? pdu->write.quantity : len;
        idx = addr - reg->start_addr;
        ret = reg->write(req_buf, idx, len, reg->regs);
        if (ret)
            return ret;
        addr += (len - 1);
        pdu->write.quantity -= len;
        req_buf += len;
    }

    return ret;
}

/* Result = (Current Contents AND And_Mask) OR (Or_Mask AND (NOT And_Mask)) */
static int ymodbus_slave_mask_write_register(struct ymodbus_slave *slave, struct ymodbus_request_pdu *pdu)
{
    struct ymodbus_registers *reg;
    ymodbus_slist *head;
    uint16_t addr, idx, data;
    int ret;

    head = &slave->holding_registers;
    if (ymodbus_slist_isempty(head))
        return YMODBUS_EXCEPTION_SLAVE_OR_SERVER_FAILURE;

    addr = pdu->mask.address;
    reg = NULL;
    ymodbus_slist_for_each_entry(reg, head, list)
    {
        if (addr >= reg->start_addr && addr <= reg->end_addr)
            break;
    }
    if (!reg || addr < reg->start_addr || addr > reg->end_addr)
        return YMODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS;
    if (!reg->read || !reg->write)
        return YMODBUS_EXCEPTION_SLAVE_OR_SERVER_FAILURE;

    idx = addr - reg->start_addr;
    ret = reg->read(&data, idx, 1, reg->regs);
    if (ret)
        return ret;

    data = (data & pdu->mask.and_mask) | (pdu->mask.or_mask & (~(pdu->mask.and_mask)));

    ret = reg->write(&data, idx, 1, reg->regs);
    if (ret)
        return ret;

    return 0;
}

static int ymodbus_slave_write_and_read_registers(struct ymodbus_slave *slave, struct ymodbus_request_pdu *pdu)
{
    struct ymodbus_registers *reg;
    ymodbus_slist *head;
    uint16_t addr, len, end, idx;
    uint16_t *req_buf, *resp_buf;
    int ret;

    head = &slave->holding_registers;
    if (ymodbus_slist_isempty(head))
        return YMODBUS_EXCEPTION_SLAVE_OR_SERVER_FAILURE;

    ret = YMODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS;
    req_buf = (uint16_t *)pdu->write.req_buf;
    end = pdu->write.address + pdu->write.quantity;

    for (addr = pdu->write.address; addr < end; addr++) {
        reg = NULL;
        ymodbus_slist_for_each_entry(reg, head, list)
        {
            if ((addr >= reg->start_addr) && (addr <= reg->end_addr))
                break;
        }
        if (!reg || addr < reg->start_addr || addr > reg->end_addr)
            return YMODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS;
        if (!reg->write)
            return YMODBUS_EXCEPTION_SLAVE_OR_SERVER_FAILURE;

        len = reg->end_addr - addr + 1;
        len = len > pdu->write.quantity ? pdu->write.quantity : len;
        idx = addr - reg->start_addr;
        ret = reg->write(req_buf, idx, len, reg->regs);
        if (ret)
            return ret;
        addr += (len - 1);
        pdu->write.quantity -= len;
        req_buf += len;
    }

    if (ret)
        return ret;
    ret = YMODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS;

    resp_buf = (uint16_t *)pdu->read.resp_buf;
    end = pdu->read.address + pdu->read.quantity;
    for (addr = pdu->read.address; addr < end; addr++) {
        reg = NULL;
        ymodbus_slist_for_each_entry(reg, head, list)
        {
            if ((addr >= reg->start_addr) && (addr <= reg->end_addr))
                break;
        }
        if (!reg || addr < reg->start_addr || addr > reg->end_addr)
            return YMODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS;
        if (!reg->read)
            return YMODBUS_EXCEPTION_SLAVE_OR_SERVER_FAILURE;

        len = reg->end_addr - addr + 1;
        len = len > pdu->read.quantity ? pdu->read.quantity : len;
        idx = addr - reg->start_addr;
        ret = reg->read(resp_buf, idx, len, reg->regs);
        if (ret)
            return ret;
        addr += (len - 1);
        pdu->read.quantity -= len;
        resp_buf += len;
    }

    return ret;
}

static int ymodbus_slave_handle(struct ymodbus_slave *slave, struct ymodbus_request_pdu *pdu)
{
    int ret;

    assert((slave != NULL) && (pdu != NULL));

    switch (pdu->function) {
    case YMODBUS_FC_READ_COILS:
    case YMODBUS_FC_READ_DISCRETE_INPUTS:
        ret = ymodbus_slave_read_bits(slave, pdu);
        break;

    case YMODBUS_FC_READ_HOLDING_REGISTERS:
    case YMODBUS_FC_READ_INPUT_REGISTERS:
        ret = ymodbus_slave_read_registers(slave, pdu);
        break;

    case YMODBUS_FC_WRITE_SINGLE_COIL:
    case YMODBUS_FC_WRITE_MULTIPLE_COILS:
        ret = ymodbus_slave_write_coils(slave, pdu);
        break;

    case YMODBUS_FC_WRITE_SINGLE_REGISTER:
    case YMODBUS_FC_WRITE_MULTIPLE_REGISTERS:
        ret = ymodbus_slave_write_registers(slave, pdu);
        break;

    case YMODBUS_FC_MASK_WRITE_REGISTER:
        ret = ymodbus_slave_mask_write_register(slave, pdu);
        break;

    case YMODBUS_FC_WRITE_AND_READ_REGISTERS:
        ret = ymodbus_slave_write_and_read_registers(slave, pdu);
        break;

    default:
        ret = 0;
        break;
    }

    return ret;
}

static int ymodbus_slave_add_crc(struct ymodbus *mb, uint16_t len, uint16_t *adu_len)
{
    if (!mb->var->add_crc) {
        LOG_E("Add CRC function is not implemented");
        return -ENOSYS;
    }
    *adu_len = mb->var->add_crc(mb, len);
    return 0;
}

static int ymodbus_slave_add_exception(struct ymodbus *mb, struct ymodbus_request_pdu *pdu, int exception, uint16_t *adu_len)
{
    uint16_t len, offset;
    int ret;

    offset = mb->var->header_len;
    len = offset + mb->var->crc_len + 2;
    if (mb->bufsz < len) {
        LOG_E("Buffer is too small");
        return -ENOBUFS;
    }

    mb->buf[offset++] = pdu->function | 0x80;
    mb->buf[offset++] = (uint8_t)(exception & 0xFF);

    ret = ymodbus_slave_add_crc(mb, offset, adu_len);
    if (ret)
        return ret;

    return 0;
}

#define err(mb, x) ymodbus_unlock((mb), (x))

/**
 * @brief Handle an incoming Modbus request and generate a response (slave side).
 *
 * Receives request (via rcv_cb or req_len), checks and parses it, dispatches to
 * the matching slave handler, then builds and sends the response (or exception).
 * Uses mutex for thread safety.
 *
 * @param mb       Modbus context.
 * @param req_len  Request length when not using rcv_cb; ignored if rcv_cb is set.
 * @param resp_len Optional output response length; can be NULL.
 * @return 0 on success, negative errno on failure.
 */
int ymodbus_slave_request_handle(struct ymodbus *mb, uint16_t req_len, uint16_t *resp_len)
{
    struct ymodbus_request_pdu tmp, pdu = {0};
    uint16_t adu_len, len;
    uint8_t addr;
    struct ymodbus_slave *slave;
    int ret;

    assert(mb != NULL);
    assert((mb->send_cb != NULL) || (resp_len != NULL));

    ret = ymodbus_mutex_trylock(&mb->lock);
    if (ret)
        return ret;

    if (mb->rcv_cb) {
        ret = mb->rcv_cb(mb->cb_data, mb->buf, mb->bufsz);
        len = ret <= 0 ? 0 : (uint16_t)ret;
    } else
        len = req_len;
    if (len == 0) {
        LOG_D("No data available for processing");
        return err(mb, -ENODATA);
    }

    ret = ymodbus_slave_request_check(mb, len, &adu_len);
    if (ret)
        return err(mb, ret);
    ret = ymodbus_verify_crc(mb, adu_len);
    if (ret)
        return err(mb, ret);

    addr = mb->buf[mb->var->header_len - 1];
    if (addr != YMODBUS_BROADCAST_ADDRESS) {
        slave = ymodbus_slave_find_by_addr(mb, addr);
        if (!slave)
            return err(mb, -EPERM);
    } else
        slave = NULL;

    ret = ymodbus_slave_request_parser(mb, &pdu, &len);
    if (!ret) {
        if (slave)
            ret = ymodbus_slave_handle(slave, &pdu);
        else {
            ymodbus_slist_for_each_entry(slave, &mb->slave_list, list)
            {
                tmp = pdu;
                ymodbus_slave_handle(slave, &tmp);
            }
        }
    }
    if ((mb->type == YMODBUS_TYPE_RTU) && (!slave))
        return err(mb, 0);

    if (ret)
        ret = ymodbus_slave_add_exception(mb, &pdu, ret, &adu_len);
    else
        ret = ymodbus_slave_add_crc(mb, len, &adu_len);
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
    if (resp_len)
        *resp_len = adu_len;

    return err(mb, 0);
}

static int ymodbus_slave_init_impl(struct ymodbus_slave *slave, char *name, struct ymodbus *mb, uint8_t addr)
{
    strncpy(slave->name, name, YMODBUS_NAME_MAX);
    slave->name[YMODBUS_NAME_MAX - 1] = '\0';

    slave->mb = mb;
    slave->addr = addr;

    ymodbus_slist_init(&slave->coils);
    ymodbus_slist_init(&slave->discrete_inputs);
    ymodbus_slist_init(&slave->holding_registers);
    ymodbus_slist_init(&slave->input_registers);

    ymodbus_slist_append(&mb->slave_list, &slave->list);

    return 0;
}

/**
 * @brief Initialize a Modbus slave device
 *
 * This function initializes a Modbus slave device with the given name, Modbus master reference,
 * and slave address. It sets up the data structures for coils, discrete inputs, holding registers,
 * and input registers. The slave is marked as static and added to the master's slave list.
 *
 * @param slave Pointer to the Modbus slave device structure to initialize
 * @param name Name identifier for the slave device
 * @param mb Pointer to the Modbus master device this slave belongs to
 * @param addr Slave device address (must not be broadcast address)
 *
 * @return 0 on success, -EADDRNOTAVAIL if broadcast address is specified
 */
int ymodbus_slave_init(struct ymodbus_slave *slave, char *name, struct ymodbus *mb, uint8_t addr)
{
    int ret;

    assert(slave != NULL);
    assert((name != NULL) && (mb != NULL));

    if (addr == YMODBUS_BROADCAST_ADDRESS) {
        LOG_E("Broadcast address is not allowed");
        return -EADDRNOTAVAIL;
    }

    ret = ymodbus_slave_init_impl(slave, name, mb, addr);
    if (ret)
        return ret;

    slave->is_static = true;

    return 0;
}

/**
 * @brief Detach a static Modbus slave from its master
 *
 * This function detaches a static Modbus slave device from its master by cleaning up all register resources
 * and removing it from the master's slave list. The slave structure itself is preserved since it is static.
 * This function should only be called for static slaves that were initialized using ymodbus_slave_init().
 *
 * @param slave Pointer to the static Modbus slave device to detach
 *
 * @return 0 on success
 */
int ymodbus_slave_detach(struct ymodbus_slave *slave)
{
    assert(slave != NULL);
    assert(slave->is_static != false);

    ymodbus_registers_cleanup(slave, YMODBUS_REGISTERS_TYPE_COILS);
    ymodbus_registers_cleanup(slave, YMODBUS_REGISTERS_TYPE_DISCRETE_INPUTS);
    ymodbus_registers_cleanup(slave, YMODBUS_REGISTERS_TYPE_HOLDING_REGISTERS);
    ymodbus_registers_cleanup(slave, YMODBUS_REGISTERS_TYPE_INPUT_REGISTERS);

    ymodbus_slist_remove(&slave->mb->slave_list, &slave->list);

    return 0;
}

#ifdef YMODBUS_USING_HEAP
/**
 * @brief Create a new Modbus slave device
 *
 * This function dynamically allocates and initializes a new Modbus slave device with the specified name,
 * master, and address. The slave is created as a non-static device, meaning it will be automatically
 * freed when deleted. This is in contrast to static slaves which must be manually managed.
 *
 * @param name Name identifier for the slave device
 * @param mb Pointer to the Modbus master device this slave belongs to
 * @param addr Slave address (must not be broadcast address)
 *
 * @return Pointer to the newly created slave device, or NULL if allocation failed
 */
struct ymodbus_slave *ymodbus_slave_create(char *name, struct ymodbus *mb, uint8_t addr)
{
    struct ymodbus_slave *slave;
    int ret;

    slave = (struct ymodbus_slave *)ymodbus_calloc(1, sizeof(*slave));
    if (!slave) {
        LOG_E("Failed to allocate memory for slave");
        return NULL;
    }

    ret = ymodbus_slave_init_impl(slave, name, mb, addr);
    if (ret) {
        ymodbus_free(slave);
        return NULL;
    }

    slave->is_static = false;

    return slave;
}

/**
 * @brief Delete a dynamically allocated Modbus slave device
 *
 * This function deletes a non-static Modbus slave device that was created using ymodbus_slave_create().
 * It cleans up all register resources, removes the slave from the master's slave list, and frees the
 * allocated memory. This function should only be called for dynamically allocated slaves.
 *
 * @param slave Pointer to the Modbus slave device to delete
 *
 * @return 0 on success
 */
int ymodbus_slave_delete(struct ymodbus_slave *slave)
{
    assert(slave != NULL);
    assert(slave->is_static == false);

    ymodbus_registers_cleanup(slave, YMODBUS_REGISTERS_TYPE_COILS);
    ymodbus_registers_cleanup(slave, YMODBUS_REGISTERS_TYPE_DISCRETE_INPUTS);
    ymodbus_registers_cleanup(slave, YMODBUS_REGISTERS_TYPE_HOLDING_REGISTERS);
    ymodbus_registers_cleanup(slave, YMODBUS_REGISTERS_TYPE_INPUT_REGISTERS);

    ymodbus_slist_remove(&slave->mb->slave_list, &slave->list);

    memset(slave, 0, sizeof(*slave));
    ymodbus_free(slave);

    return 0;
}
#endif /* YMODBUS_USING_HEAP */

/**
 * @brief Remove a Modbus slave device from the system
 *
 * This function removes a Modbus slave device from the system by cleaning up all its register resources
 * and removing it from the master's slave list. For dynamically allocated slaves, it also frees the
 * allocated memory. This function can be used for both static and dynamic slaves.
 *
 * @param slave Pointer to the Modbus slave device to remove
 *
 * @return 0 on success
 */
int ymodbus_slave_remove(struct ymodbus_slave *slave)
{
    assert(slave != NULL);

    ymodbus_registers_cleanup(slave, YMODBUS_REGISTERS_TYPE_COILS);
    ymodbus_registers_cleanup(slave, YMODBUS_REGISTERS_TYPE_DISCRETE_INPUTS);
    ymodbus_registers_cleanup(slave, YMODBUS_REGISTERS_TYPE_HOLDING_REGISTERS);
    ymodbus_registers_cleanup(slave, YMODBUS_REGISTERS_TYPE_INPUT_REGISTERS);

    ymodbus_slist_remove(&slave->mb->slave_list, &slave->list);

    if (!slave->is_static) {
        memset(slave, 0, sizeof(*slave));
#ifdef YMODBUS_USING_HEAP
        ymodbus_free(slave);
#endif /* YMODBUS_USING_HEAP */
    }

    return 0;
}

int ymodbus_slave_set_addr(struct ymodbus_slave *slave, uint8_t addr)
{
    assert(slave != NULL);

    if (addr == YMODBUS_BROADCAST_ADDRESS) {
        LOG_E("Broadcast address is not allowed");
        return -EADDRNOTAVAIL;
    }

    slave->addr = addr;
    return 0;
}

/**
 * @brief Attach a Modbus slave to a Modbus master
 *
 * This function associates a Modbus slave device with a Modbus master device.
 * If the slave is already attached to another master, it will be detached first.
 * The slave will be added to the master's slave list for management.
 *
 * @param slave Pointer to the Modbus slave device
 * @param mb Pointer to the Modbus master device
 *
 * @return 0 on success
 */
int ymodbus_slave_attach_mb(struct ymodbus_slave *slave, struct ymodbus *mb)
{
    assert(slave != NULL);
    assert(mb != NULL);

    if (slave->mb == mb)
        return 0;

    if (slave->mb)
        ymodbus_slist_remove(&slave->mb->slave_list, &slave->list);

    slave->mb = mb;
    ymodbus_slist_append(&mb->slave_list, &slave->list);

    return 0;
}

/**
 * @brief Find a Modbus slave device by address
 *
 * This function searches for a Modbus slave device in the given master's slave list
 * by its address. If the address is the broadcast address, it returns NULL.
 *
 * @param mb Pointer to the Modbus master device
 * @param addr Slave address to search for
 * @return Pointer to the found slave device, or NULL if not found
 */
struct ymodbus_slave *ymodbus_slave_find_by_addr(struct ymodbus *mb, uint8_t addr)
{
    struct ymodbus_slave *slave;

    assert(mb != NULL);

    if (addr == YMODBUS_BROADCAST_ADDRESS) {
        LOG_E("Broadcast address is not allowed");
        return NULL;
    }

    ymodbus_slist_for_each_entry(slave, &mb->slave_list, list) if (slave->addr == addr) break;
    return slave;
}

/**
 * @brief Find a Modbus slave device by name
 *
 * This function searches for a Modbus slave device in the given master's slave list
 * by its name.
 *
 * @param mb Pointer to the Modbus master device
 * @param name Name of the slave device to search for
 * @return Pointer to the found slave device, or NULL if not found
 */
struct ymodbus_slave *ymodbus_slave_find_by_name(struct ymodbus *mb, char *name)
{
    struct ymodbus_slave *slave;

    assert(mb != NULL);
    assert(name != NULL);

    ymodbus_slist_for_each_entry(slave, &mb->slave_list, list) if (!strcmp(slave->name, name)) break;
    return slave;
}
