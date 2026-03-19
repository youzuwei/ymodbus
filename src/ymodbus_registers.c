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

#define YMODBUS_LOG_TAG "ymodbus.registers"
#include <ymodbus_log.h>

static int ymodbus_registers_check(struct ymodbus_slave *slave, uint16_t start_addr, uint16_t quantity, void *regs, enum ymodbus_registers_type type)
{
    struct ymodbus_registers *reg;
    ymodbus_slist *head;
    uint32_t end_addr;

    end_addr = start_addr + quantity - 1;
    if (!quantity || end_addr > 0xFFFF)
        return -EINVAL;

    switch (type) {
    case YMODBUS_REGISTERS_TYPE_COILS:
        head = &slave->coils;
        break;
    case YMODBUS_REGISTERS_TYPE_DISCRETE_INPUTS:
        head = &slave->discrete_inputs;
        break;
    case YMODBUS_REGISTERS_TYPE_HOLDING_REGISTERS:
        head = &slave->holding_registers;
        break;
    case YMODBUS_REGISTERS_TYPE_INPUT_REGISTERS:
        head = &slave->input_registers;
        break;
    default:
        return -EINVAL;
    }

    if (ymodbus_slist_isempty(head))
        return 0;

    ymodbus_slist_for_each_entry(reg, head, list)
    {
        if (regs == reg->regs)
            return -EINVAL;
        /* New range overlaps or contains existing range */
        if (start_addr >= reg->start_addr && start_addr <= reg->end_addr)
            return -EINVAL;
        if (end_addr >= reg->start_addr && end_addr <= reg->end_addr)
            return -EINVAL;
        if (start_addr <= reg->start_addr && end_addr >= reg->end_addr)
            return -EINVAL;
    }

    return 0;
}

static int ymodbus_registers_read_bits(void *resp_buf, uint16_t index, uint16_t length, void *regs)
{
    uint8_t *dest, *src;
    uint16_t idx, bit, i;

    if (!resp_buf || !regs)
        return YMODBUS_EXCEPTION_SLAVE_OR_SERVER_FAILURE;

    dest = (uint8_t *)resp_buf;
    src = (uint8_t *)regs;
    idx = index / 8;
    bit = index % 8;

    for (i = 0; i < length; i++) {
        if (src[idx] & (1 << bit))
            dest[i / 8] |= (1 << (i % 8));
        else
            dest[i / 8] &= ~(1 << (i % 8));
        bit++;
        if (bit >= 8) {
            bit = 0;
            idx++;
        }
    }

    return 0;
}

static int ymodbus_registers_write_coils(void *req_buf, uint16_t index, uint16_t length, void *regs)
{
    uint8_t *src, *dest;
    uint16_t idx, bit, data, i;

    if (!req_buf || !regs)
        return YMODBUS_EXCEPTION_SLAVE_OR_SERVER_FAILURE;

    src = (uint8_t *)req_buf;
    dest = (uint8_t *)regs;
    idx = index / 8;
    bit = index % 8;

    if (length == 1) {
        data = YMODBUS_HALFWORD(src[0], src[1]);
        if (data == 0xFF00)
            dest[idx] |= (1 << bit);
        else
            dest[idx] &= ~(1 << bit);
    } else {
        for (i = 0; i < length; i++) {
            if (src[i / 8] & (1 << (i % 8)))
                dest[idx] |= (1 << bit);
            else
                dest[idx] &= ~(1 << bit);
            bit++;
            if (bit >= 8) {
                bit = 0;
                idx++;
            }
        }
    }

    return 0;
}

static int ymodbus_registers_read_registers(void *resp_buf, uint16_t index, uint16_t length, void *regs)
{
    uint16_t i, *src;
    uint8_t *dest;

    if (!resp_buf || !regs)
        return YMODBUS_EXCEPTION_SLAVE_OR_SERVER_FAILURE;

    dest = (uint8_t *)resp_buf;
    src = (uint16_t *)regs;

    for (i = 0; i < length; i++) {
        dest[i * 2] = YMODBUS_HALFWORD_BYTEH(src[index + i]);
        dest[i * 2 + 1] = YMODBUS_HALFWORD_BYTEL(src[index + i]);
    }

    return 0;
}

static int ymodbus_registers_write_registers(void *req_buf, uint16_t index, uint16_t length, void *regs)
{
    uint16_t i, *dest;
    uint8_t *src;

    if (!req_buf || !regs)
        return YMODBUS_EXCEPTION_SLAVE_OR_SERVER_FAILURE;

    src = (uint8_t *)req_buf;
    dest = (uint16_t *)regs;
    for (i = 0; i < length; i++) dest[index + i] = YMODBUS_HALFWORD(src[i * 2], src[i * 2 + 1]);

    return 0;
}

static void ymodbus_registers_set_ops(struct ymodbus_slave *slave, struct ymodbus_registers *reg, enum ymodbus_registers_type type)
{
    ymodbus_slist *head_list;

    switch (type) {
    case YMODBUS_REGISTERS_TYPE_COILS:
        if (reg->read == NULL)
            reg->read = ymodbus_registers_read_bits;
        if (reg->write == NULL)
            reg->write = ymodbus_registers_write_coils;
        head_list = &slave->coils;
        break;

    case YMODBUS_REGISTERS_TYPE_DISCRETE_INPUTS:
        if (reg->read == NULL)
            reg->read = ymodbus_registers_read_bits;
        reg->write = NULL;
        head_list = &slave->discrete_inputs;
        break;

    case YMODBUS_REGISTERS_TYPE_HOLDING_REGISTERS:
        if (reg->read == NULL)
            reg->read = ymodbus_registers_read_registers;
        if (reg->write == NULL)
            reg->write = ymodbus_registers_write_registers;
        head_list = &slave->holding_registers;
        break;

    case YMODBUS_REGISTERS_TYPE_INPUT_REGISTERS:
        if (reg->read == NULL)
            reg->read = ymodbus_registers_read_registers;
        reg->write = NULL;
        head_list = &slave->input_registers;
        break;

    default:
        return;
    }

    ymodbus_slist_append(head_list, &reg->list);
}

#ifdef YMODBUS_USING_HEAP
/**
 * @brief Create a new register map in the Modbus slave device
 *
 * This function creates a new register map and adds it to the specified Modbus slave device.
 * The register map can be of type coils, discrete inputs, holding registers or input registers.
 * The function allocates memory for the register map structure and initializes it with the
 * provided parameters. It also sets up the appropriate read/write operations based on the
 * register type.
 *
 * @param slave Pointer to the Modbus slave device
 * @param start_addr Starting address of the register map
 * @param quantity Number of registers in the map
 * @param regs Pointer to the register data
 * @param type Type of registers to create (coils, discrete inputs, holding or input registers)
 *
 * @return 0 on success, negative error code on failure
 */
int ymodbus_registers_create(struct ymodbus_slave *slave, uint16_t start_addr, uint16_t quantity, void *regs, enum ymodbus_registers_type type)
{
    struct ymodbus_registers *reg;
    int ret;

    assert(slave != NULL);
    assert(regs != NULL);

    ret = ymodbus_registers_check(slave, start_addr, quantity, regs, type);
    if (ret) {
        LOG_E("Register map already exists at address 0x%04X with quantity %d, error code: %d", start_addr, quantity, ret);
        return ret;
    }

    reg = (struct ymodbus_registers *)ymodbus_calloc(1, sizeof(*reg));
    if (!reg) {
        LOG_E("Memory allocation failed for register map at address 0x%04X", start_addr);
        return -ENOMEM;
    }

    reg->start_addr = start_addr;
    reg->end_addr = start_addr + quantity - 1;
    reg->regs = regs;
    ymodbus_registers_set_ops(slave, reg, type);

    reg->is_static = false;

    return 0;
}

/**
 * @brief Delete a register map from the Modbus slave device
 *
 * This function deletes a register map from the specified Modbus slave device.
 * It can only delete dynamic register maps, static register maps cannot be deleted.
 * The function searches for the register map in the appropriate list based on the register type
 * (coils, discrete inputs, holding registers or input registers) and deletes it if found.
 *
 * @param slave Pointer to the Modbus slave device
 * @param regs Pointer to the register data to delete
 * @param type Type of registers to delete (coils, discrete inputs, holding or input registers)
 *
 * @return 0 on success, -ENODATA if registers not found, -EPERM if trying to delete static registers
 */
int ymodbus_registers_delete(struct ymodbus_slave *slave, void *regs, enum ymodbus_registers_type type)
{
    struct ymodbus_registers *reg;
    ymodbus_slist *head;

    assert(slave != NULL);
    assert(regs != NULL);

    switch (type) {
    case YMODBUS_REGISTERS_TYPE_COILS:
        head = &slave->coils;
        break;
    case YMODBUS_REGISTERS_TYPE_DISCRETE_INPUTS:
        head = &slave->discrete_inputs;
        break;
    case YMODBUS_REGISTERS_TYPE_HOLDING_REGISTERS:
        head = &slave->holding_registers;
        break;
    case YMODBUS_REGISTERS_TYPE_INPUT_REGISTERS:
        head = &slave->input_registers;
        break;
    default:
        return -EINVAL;
    }

    ymodbus_slist_for_each_entry(reg, head, list) if (reg->regs == regs) break;
    if (!reg) {
        LOG_E("Failed to find register map at address 0x%p", regs);
        return -ENODATA;
    }

    if (reg->is_static) {
        LOG_E("Cannot delete static register map at address 0x%p", regs);
        return -EPERM;
    } else {
        ymodbus_slist_remove(head, &reg->list);
        memset(reg, 0, sizeof(*reg));
        ymodbus_free(reg);
        LOG_I("Successfully deleted register map at address 0x%p", regs);
        return 0;
    }
}
#endif /* YMODBUS_USING_HEAP */

/**
 * @brief Add a register map to the Modbus slave device
 *
 * This function adds a register map to the specified Modbus slave device. It validates the register
 * address range and checks for any existing register conflicts before adding the new register map.
 * The register map is marked as static after being added.
 *
 * @param slave Pointer to the Modbus slave device
 * @param reg Pointer to the register map structure to add
 * @param type Type of registers to add (coils, discrete inputs, holding or input registers)
 *
 * @return 0 on success, -EINVAL if address range is invalid, error code if registers already exist
 */
int ymodbus_registers_add(struct ymodbus_slave *slave, struct ymodbus_registers *reg, enum ymodbus_registers_type type)
{
    uint16_t quantity;
    int ret;

    assert(slave != NULL);
    assert(reg != NULL && reg->regs != NULL);

    if (reg->start_addr > reg->end_addr) {
        LOG_E("Invalid address range: start address (%d) must be less than end address (%d)", reg->start_addr, reg->end_addr);
        return -EINVAL;
    }

    quantity = reg->end_addr - reg->start_addr + 1;
    ret = ymodbus_registers_check(slave, reg->start_addr, quantity, reg->regs, type);
    if (ret) {
        LOG_E("Register map already exists at address 0x%04X with quantity %d, error code: %d", reg->start_addr, quantity, ret);
        return ret;
    }

    ymodbus_registers_set_ops(slave, reg, type);

    reg->is_static = true;

    return 0;
}

/**
 * @brief Remove a register map from the Modbus slave device
 *
 * This function removes a register map from the specified Modbus slave device.
 * It can only remove static register maps, dynamic register maps cannot be removed.
 * The function searches for the register map in the appropriate list based on the register type
 * (coils, discrete inputs, holding registers or input registers) and removes it if found.
 *
 * @param slave Pointer to the Modbus slave device
 * @param reg Pointer to the register map structure to remove
 * @param type Type of registers to remove (coils, discrete inputs, holding or input registers)
 *
 * @return 0 on success, -EPERM if trying to remove dynamic registers, -ENODATA if registers not found
 */
int ymodbus_registers_remove(struct ymodbus_slave *slave, struct ymodbus_registers *reg, enum ymodbus_registers_type type)
{
    struct ymodbus_registers *pos;
    ymodbus_slist *head;

    assert(slave != NULL);
    assert(reg != NULL && reg->regs != NULL);

    if (!reg->is_static) {
        LOG_E("Cannot remove dynamic registers - only static registers can be removed");
        return -EPERM;
    }

    switch (type) {
    case YMODBUS_REGISTERS_TYPE_COILS:
        head = &slave->coils;
        break;
    case YMODBUS_REGISTERS_TYPE_DISCRETE_INPUTS:
        head = &slave->discrete_inputs;
        break;
    case YMODBUS_REGISTERS_TYPE_HOLDING_REGISTERS:
        head = &slave->holding_registers;
        break;
    case YMODBUS_REGISTERS_TYPE_INPUT_REGISTERS:
        head = &slave->input_registers;
        break;
    default:
        return -EINVAL;
    }

    ymodbus_slist_for_each_entry(pos, head, list) if (pos->regs == reg->regs) break;
    if (!pos) {
        LOG_E("Register map not found at specified address");
        return -ENODATA;
    }

    ymodbus_slist_remove(head, &pos->list);
    return 0;
}

/**
 * @brief Clean all registers of specified type from the Modbus slave device
 *
 * This function removes all register maps of the specified type (coils, discrete inputs,
 * holding registers or input registers) from the Modbus slave device. For dynamic registers,
 * it also frees the allocated memory and clears the structure.
 *
 * @param slave Pointer to the Modbus slave device
 * @param type Type of registers to clean (coils, discrete inputs, holding or input registers)
 */
void ymodbus_registers_cleanup(struct ymodbus_slave *slave, enum ymodbus_registers_type type)
{
    struct ymodbus_registers *reg, *n;
    ymodbus_slist *head;

    assert(slave != NULL);

    switch (type) {
    case YMODBUS_REGISTERS_TYPE_COILS:
        head = &slave->coils;
        break;
    case YMODBUS_REGISTERS_TYPE_DISCRETE_INPUTS:
        head = &slave->discrete_inputs;
        break;
    case YMODBUS_REGISTERS_TYPE_HOLDING_REGISTERS:
        head = &slave->holding_registers;
        break;
    case YMODBUS_REGISTERS_TYPE_INPUT_REGISTERS:
        head = &slave->input_registers;
        break;
    default:
        return;
    }

    ymodbus_slist_for_each_entry_safe(reg, n, head, list)
    {
        ymodbus_slist_remove(head, &reg->list);
        if (!reg->is_static) {
            memset(reg, 0, sizeof(*reg));
#ifdef YMODBUS_USING_HEAP
            ymodbus_free(reg);
#endif /* YMODBUS_USING_HEAP */
        }
    }
}
