/*
 * Copyright (c) 2006-2025
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-07-12     yiyi         first version
 */

#ifndef __YMODBUS_REGISTERS_H__
#define __YMODBUS_REGISTERS_H__

#include <ymodbus_slave.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Modbus register types
 *
 * This enumeration defines the four types of Modbus registers:
 * - COILS: Digital outputs (read/write)
 * - DISCRETE_INPUTS: Digital inputs (read-only)
 * - HOLDING_REGISTERS: Analog outputs (read/write)
 * - INPUT_REGISTERS: Analog inputs (read-only)
 */
enum ymodbus_registers_type {
    YMODBUS_REGISTERS_TYPE_COILS = 0,
    YMODBUS_REGISTERS_TYPE_DISCRETE_INPUTS,
    YMODBUS_REGISTERS_TYPE_HOLDING_REGISTERS,
    YMODBUS_REGISTERS_TYPE_INPUT_REGISTERS,
};

/**
 * @brief Modbus registers structure
 *
 * This structure represents a block of Modbus registers with the following components:
 * - start_addr: Starting address of the register block
 * - end_addr: Ending address of the register block
 * - regs: Pointer to the actual register data
 * - read: Function pointer for reading register values
 * - write: Function pointer for writing register values
 * - is_static: Flag indicating if the register block is statically allocated
 * - list: List node for managing multiple register blocks
 */
struct ymodbus_registers {
    uint16_t start_addr;
    uint16_t end_addr;
    void *regs;
    int (*read)(void *resp_buf, uint16_t index, uint16_t length, void *regs);
    int (*write)(void *req_buf, uint16_t index, uint16_t length, void *regs);

    bool is_static;
    ymodbus_slist list; /* for list of Modbus registers */
};

#ifdef YMODBUS_USING_HEAP
int ymodbus_registers_create(struct ymodbus_slave *slave, uint16_t start_addr, uint16_t quantity, void *regs, enum ymodbus_registers_type type);
int ymodbus_registers_delete(struct ymodbus_slave *slave, void *regs, enum ymodbus_registers_type type);
#endif /* YMODBUS_USING_HEAP */

int ymodbus_registers_add(struct ymodbus_slave *slave, struct ymodbus_registers *reg, enum ymodbus_registers_type type);
int ymodbus_registers_remove(struct ymodbus_slave *slave, struct ymodbus_registers *reg, enum ymodbus_registers_type type);

void ymodbus_registers_cleanup(struct ymodbus_slave *slave, enum ymodbus_registers_type type);

#ifdef __cplusplus
}
#endif

#endif /* __YMODBUS_REGISTERS_H__ */
