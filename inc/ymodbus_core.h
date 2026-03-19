/*
 * Copyright (c) 2006-2025
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-07-12     yiyi         first version
 * 2025-01-31     refactor     split from ymodbus.h as ymodbus_core
 */

/**
 * @file ymodbus_core.h
 * @brief Modbus core types, device structure and slave-side request handling.
 *
 * This header provides:
 * - Protocol constants, function codes, exception codes
 * - PDU structures (request/response)
 * - Modbus device structure and protocol variable (RTU/TCP)
 * - Core API: init/detach/create/delete/find, request_handle, register callbacks
 *
 * For master-side API (serialize, response handle, read/write functions)
 * see ymodbus_master.h.
 */

/**
* @brief Protocol description
*
* @verbatim
   ----------------------------------------------------------
   |               ADU (Application Data Unit)              |
   ----------------------------------------------------------
   |                    | PDU (Protocol Data Unit)|         |
   ----------------------------------------------------------
   | Additional address | Function code | Data    | CRC     |
   ----------------------------------------------------------
   | 1 byte             | 1 byte        | n bytes | 2 bytes |
   ----------------------------------------------------------

 * @endverbatim
* The Modbus protocol data format consists of two main parts:
* 1. ADU (Application Data Unit) - The complete message frame
* 2. PDU (Protocol Data Unit) - The core protocol data
*
* The structure is as follows:
* - Additional address (1 byte): Slave device address
* - Function code (1 byte): Identifies the operation to be performed
* - Data (n bytes): Variable length data payload
* - CRC (2 bytes): Error checking bytes
*
* Total minimum length: 4 bytes (1 + 1 + 0 + 2)
* Maximum data length depends on the specific Modbus implementation
*/

#ifndef __YMODBUS_CORE_H__
#define __YMODBUS_CORE_H__

#include <assert.h>
#include <stdbool.h>
#include <string.h>
#include <sys/errno.h>
#include <ymodbus_port.h>
#include <ymodbus_rtu.h>
#include <ymodbus_tcp.h>

#ifdef __cplusplus
extern "C" {
#endif

/* On RT-Thread, map standard assert to RT_ASSERT to avoid __aeabi_assert linkage. */
#if defined(RTTHREAD)
#undef assert
#define assert(expr) RT_ASSERT(expr)
#endif /* RTTHREAD */

/* Anonymous unions */
#if defined(__CC_ARM)
#pragma anon_unions
#endif

#define YMODBUS_HALFWORD(h, l) (uint16_t)(((uint8_t)(h) << 8) | (uint8_t)(l))
#define YMODBUS_HALFWORD_BYTEH(w) (uint8_t)(((uint16_t)(w) >> 8) & 0xFFU)
#define YMODBUS_HALFWORD_BYTEL(w) (uint8_t)((uint16_t)(w) & 0xFFU)

#define YMODBUS_VERSION (uint32_t)('v' << 24 | '2' << 16 | '1' << 8 | '0')
#define YMODBUS_BROADCAST_ADDRESS 0x00

/* Function codes */
#define YMODBUS_FC_READ_COILS 0x01
#define YMODBUS_FC_READ_DISCRETE_INPUTS 0x02
#define YMODBUS_FC_READ_HOLDING_REGISTERS 0x03
#define YMODBUS_FC_READ_INPUT_REGISTERS 0x04
#define YMODBUS_FC_WRITE_SINGLE_COIL 0x05
#define YMODBUS_FC_WRITE_SINGLE_REGISTER 0x06
#define YMODBUS_FC_WRITE_MULTIPLE_COILS 0x0F
#define YMODBUS_FC_WRITE_MULTIPLE_REGISTERS 0x10
#define YMODBUS_FC_REPORT_SLAVE_ID 0x11
#define YMODBUS_FC_MASK_WRITE_REGISTER 0x16
#define YMODBUS_FC_WRITE_AND_READ_REGISTERS 0x17

enum ymodbus_exception {
    YMODBUS_EXCEPTION_ILLEGAL_FUNCTION = 0x01,
    YMODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS,
    YMODBUS_EXCEPTION_ILLEGAL_DATA_VALUE,
    YMODBUS_EXCEPTION_SLAVE_OR_SERVER_FAILURE,
    YMODBUS_EXCEPTION_ACKNOWLEDGE,
    YMODBUS_EXCEPTION_SLAVE_OR_SERVER_BUSY,
    YMODBUS_EXCEPTION_MEMORY_PARITY = 0x08,
    YMODBUS_EXCEPTION_GATEWAY_PATH = 0x0A,
    YMODBUS_EXCEPTION_GATEWAY_TARGET = 0x0B,
    YMODBUS_EXCEPTION_UNKNOWN = 0xFF,
};

enum ymodbus_type {
    YMODBUS_TYPE_RTU = 0,
    YMODBUS_TYPE_TCP,
    YMODBUS_TYPE_ASCII,
};

/**
 * @brief Modbus request PDU structure
 *
 * This structure represents the Protocol Data Unit (PDU) for Modbus requests.
 * It contains different fields depending on the function code being used.
 *
 * @param function The Modbus function code that determines the type of operation
 * @param read Structure for read operations containing:
 *   - address: Starting address to read from
 *   - quantity: Number of registers/coils to read
 *   - resp_buf: Buffer to store the read data
 * @param write Structure for write operations containing:
 *   - address: Starting address to write to
 *   - quantity/value: Union field for either quantity of registers to write or single value
 *   - req_buf: Buffer containing the data to write
 * @param mask Structure for mask write operations containing:
 *   - address: Register address to apply mask
 *   - and_mask: AND mask value
 *   - or_mask: OR mask value
 */
struct ymodbus_request_pdu {
    uint8_t function;
    struct ymodbus_request_read {
        uint16_t address;
        uint16_t quantity;
        void *resp_buf;
    } read;
    struct ymodbus_request_write {
        uint16_t address;
        union {
            uint16_t quantity;
            uint16_t value;
        };
        void *req_buf;
    } write;
    struct ymodbus_request_mask {
        uint16_t address;
        uint16_t and_mask;
        uint16_t or_mask;
    } mask;
};

/**
 * @brief Modbus response PDU structure
 *
 * This structure represents the Protocol Data Unit (PDU) for Modbus responses.
 * It contains different fields depending on the function code being used.
 *
 * @param function The Modbus function code that determines the type of operation
 * @param read Structure for read operations containing:
 *   - byte_cnt: Number of bytes in the response data
 *   - resp_buf: Buffer containing the read data
 * @param write Structure for write operations containing:
 *   - address: Starting address that was written to
 *   - quantity/value: Union field for either quantity of registers written or single value written
 * @param mask Structure for mask write operations containing:
 *   - address: Register address where mask was applied
 *   - and_mask: AND mask value that was applied
 *   - or_mask: OR mask value that was applied
 */
struct ymodbus_response_pdu {
    uint8_t function;
    struct ymodbus_response_read {
        uint16_t byte_cnt;
        void *resp_buf;
    } read;
    struct ymodbus_response_write {
        uint16_t address;
        union {
            uint16_t quantity;
            uint16_t value;
        };
    } write;
    struct ymodbus_response_mask {
        uint16_t address;
        uint16_t and_mask;
        uint16_t or_mask;
    } mask;
};

/**
 * @brief Modbus receive callback function
 *
 * This function is called when a Modbus message is received.
 *
 * @param data User data
 * @param buf Buffer containing the received message
 * @param bufsz Size of the buffer
 *
 * Note: The receive callback function must be a complete Modbus protocol frame,
 * including the Modbus protocol address, function code, data, and CRC.
 */
typedef int (*ymodbus_rcv_cb)(void *data, void *buf, uint16_t bufsz);
typedef int (*ymodbus_send_cb)(void *data, void *req_buf, uint16_t req_len);

struct ymodbus_variable;
/**
 * @brief Modbus device structure
 *
 * This structure represents a Modbus device instance. It contains all necessary
 * information and resources for Modbus communication.
 */
struct ymodbus {
    char name[YMODBUS_NAME_MAX];
    enum ymodbus_type type;

    uint8_t *buf; /* for buffer */
    uint16_t bufsz; /* for buffer size */

    ymodbus_rcv_cb rcv_cb;
    ymodbus_send_cb send_cb;
    void *cb_data; /* for callback data */

    ymodbus_mutex lock; /* for mutex */
#ifdef YMODBUS_USING_SLAVE
    ymodbus_slist slave_list; /* for list of Modbus slaves */
#endif /* YMODBUS_USING_SLAVE */

    bool is_static;
    ymodbus_slist list; /* for list of Modbus devices */

    const struct ymodbus_variable *var;
    uint16_t t_id; /* for TCP */
};

/**
 * @brief Protocol-specific variable parameters structure
 *
 * This structure defines the protocol-specific parameters and callback functions
 * for different Modbus protocol variants (RTU/TCP). It contains:
 * - Header and CRC lengths for protocol framing
 * - ADU (Application Data Unit) size constraints
 * - Callback functions for protocol-specific operations:
 *   - CRC calculation and verification
 *   - Header manipulation
 *   - Length field handling
 */
struct ymodbus_variable {
    uint8_t header_len;
    uint8_t crc_len;
    uint16_t adu_min_len;
    uint16_t adu_max_len;
    uint16_t (*add_crc)(struct ymodbus *mb, uint16_t length);
    int (*verify_crc)(struct ymodbus *mb, uint16_t length);
    uint16_t (*add_header)(struct ymodbus *mb, uint8_t slave_addr);
    void (*set_length)(struct ymodbus *mb, uint16_t length);
};

int ymodbus_init(char *name, struct ymodbus *mb, enum ymodbus_type type, uint8_t *buf, uint16_t bufsz, ymodbus_rcv_cb rcv_cb, ymodbus_send_cb send_cb,
                 void *cb_data);
int ymodbus_detach(struct ymodbus *mb);
#ifdef YMODBUS_USING_HEAP
struct ymodbus *ymodbus_create(char *name, enum ymodbus_type type, uint16_t bufsz, ymodbus_rcv_cb rcv_cb, ymodbus_send_cb send_cb, void *cb_data);
int ymodbus_delete(struct ymodbus *mb);
#endif /* YMODBUS_USING_HEAP */
struct ymodbus *ymodbus_find_by_name(char *name);

void ymodbus_register_rcv_cb(struct ymodbus *mb, ymodbus_rcv_cb rcv_cb, void *cb_data);
void ymodbus_register_send_cb(struct ymodbus *mb, ymodbus_send_cb send_cb, void *cb_data);

int ymodbus_request_pdu_length(uint8_t function, uint8_t write_cnt, uint16_t *pdu_len);
int ymodbus_verify_crc(struct ymodbus *mb, uint16_t length);
int ymodbus_set_header_length(struct ymodbus *mb, uint16_t adu_len);
static inline int ymodbus_unlock(struct ymodbus *mb, int x)
{
    ymodbus_mutex_unlock(&mb->lock);
    return x;
}

#ifdef __cplusplus
}
#endif

#endif /* __YMODBUS_CORE_H__ */
