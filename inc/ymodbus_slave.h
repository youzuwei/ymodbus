/*
 * Copyright (c) 2006-2025
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-07-12     yiyi         first version
 */

#ifndef __YMODBUS_SLAVE_H__
#define __YMODBUS_SLAVE_H__

#include <ymodbus_core.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Modbus slave structure
 *
 * This structure represents a Modbus slave device with the following components:
 * - name: Device name with maximum length defined by YMODBUS_NAME_MAX
 * - mb: Pointer to the parent Modbus instance
 * - addr: Slave device address (1-247)
 * - coils: List of coil registers (digital outputs)
 * - discrete_inputs: List of discrete input registers (digital inputs)
 * - holding_registers: List of holding registers (analog outputs)
 * - input_registers: List of input registers (analog inputs)
 * - is_static: Flag indicating if the slave is statically allocated
 * - list: List node for managing multiple slaves
 */
struct ymodbus_slave {
    char name[YMODBUS_NAME_MAX];

    struct ymodbus *mb;
    uint8_t addr; /* Slave address */

    ymodbus_slist coils;
    ymodbus_slist discrete_inputs;
    ymodbus_slist holding_registers;
    ymodbus_slist input_registers;

    bool is_static;
    ymodbus_slist list; /* for list of Modbus slaves */
};

int ymodbus_slave_request_handle(struct ymodbus *mb, uint16_t req_len, uint16_t *resp_len);

int ymodbus_slave_init(struct ymodbus_slave *slave, char *name, struct ymodbus *mb, uint8_t addr);
int ymodbus_slave_detach(struct ymodbus_slave *slave);

#ifdef YMODBUS_USING_HEAP
struct ymodbus_slave *ymodbus_slave_create(char *name, struct ymodbus *mb, uint8_t addr);
int ymodbus_slave_delete(struct ymodbus_slave *slave);
#endif /* YMODBUS_USING_HEAP */

int ymodbus_slave_remove(struct ymodbus_slave *slave);

int ymodbus_slave_set_addr(struct ymodbus_slave *slave, uint8_t addr);
int ymodbus_slave_attach_mb(struct ymodbus_slave *slave, struct ymodbus *mb);

struct ymodbus_slave *ymodbus_slave_find_by_addr(struct ymodbus *mb, uint8_t addr);
struct ymodbus_slave *ymodbus_slave_find_by_name(struct ymodbus *mb, char *name);

#ifdef __cplusplus
}
#endif

#endif /* __YMODBUS_SLAVE_H__ */
