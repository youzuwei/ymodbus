/*
 * Copyright (c) 2006-2025
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-07-12     yiyi         first version
 */

#ifndef __YMODBUS_TCP_H__
#define __YMODBUS_TCP_H__

#ifdef __cplusplus
extern "C" {
#endif

#define YMODBUS_TCP_HEADER_LENGTH 7
#define YMODBUS_TCP_CRC_LENGTH 0
#define YMODBUS_TCP_ADU_MIN_LENGTH 8

/**
 * @brief Modbus TCP ADU maximum length
 *
 * This macro defines the maximum length of the Modbus TCP Application Data Unit (ADU).
 * It is calculated as the sum of the Modbus TCP header (7 bytes) and the Modbus TCP data (253 bytes).
 */
#define YMODBUS_TCP_ADU_MAX_LENGTH 260

#ifdef __cplusplus
}
#endif

#endif /* __YMODBUS_TCP_H__ */
