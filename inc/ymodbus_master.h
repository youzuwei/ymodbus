/*
 * Copyright (c) 2006-2025
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-07-12     yiyi         first version
 * 2025-01-31     refactor     split from ymodbus.h as ymodbus_master
 */

/**
 * @file ymodbus_master.h
 * @brief Modbus master API: serialize request, handle response, read/write functions.
 *
 * Include ymodbus_core.h for core types and device API.
 */

#ifndef __YMODBUS_MASTER_H__
#define __YMODBUS_MASTER_H__

#include <ymodbus_core.h>

#ifdef __cplusplus
extern "C" {
#endif

/* --------------- Master API --------------- */

int ymodbus_master_serialize_request(uint8_t slave_addr, struct ymodbus *mb, const struct ymodbus_request_pdu *pdu, uint16_t *req_len);
int ymodbus_master_response_handle(struct ymodbus *mb, const struct ymodbus_request_pdu *pdu, uint16_t resp_len);

int ymodbus_master_read_coils(uint8_t slave_addr, struct ymodbus *mb, uint16_t address, uint16_t quantity, void *resp_buf);
int ymodbus_master_read_discrete_inputs(uint8_t slave_addr, struct ymodbus *mb, uint16_t address, uint16_t quantity, void *resp_buf);
int ymodbus_master_read_holding_registers(uint8_t slave_addr, struct ymodbus *mb, uint16_t address, uint16_t quantity, void *resp_buf);
int ymodbus_master_read_input_registers(uint8_t slave_addr, struct ymodbus *mb, uint16_t address, uint16_t quantity, void *resp_buf);
int ymodbus_master_write_single_coil(uint8_t slave_addr, struct ymodbus *mb, uint16_t address, uint16_t value);
int ymodbus_master_write_single_register(uint8_t slave_addr, struct ymodbus *mb, uint16_t address, uint16_t value);
int ymodbus_master_write_multiple_coils(uint8_t slave_addr, struct ymodbus *mb, uint16_t address, uint16_t quantity, void *req_buf);
int ymodbus_master_write_multiple_registers(uint8_t slave_addr, struct ymodbus *mb, uint16_t address, uint16_t quantity, void *req_buf);
int ymodbus_master_report_slave_id(uint8_t slave_addr, struct ymodbus *mb, void *resp_buf);
int ymodbus_master_mask_write_register(uint8_t slave_addr, struct ymodbus *mb, uint16_t address, uint16_t and_mask, uint16_t or_mask);
int ymodbus_master_write_and_read_registers(uint8_t slave_addr, struct ymodbus *mb, uint16_t rd_address, uint16_t rd_quantity, void *resp_buf,
                                            uint16_t wr_address, uint16_t wr_quantity, void *req_buf);

#ifdef __cplusplus
}
#endif

#endif /* __YMODBUS_MASTER_H__ */
