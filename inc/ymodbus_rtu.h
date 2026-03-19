/*
 * Copyright (c) 2006-2025
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-07-12     yiyi         first version
 */

#ifndef __YMODBUS_RTU_H__
#define __YMODBUS_RTU_H__

#ifdef __cplusplus
extern "C" {
#endif

#define YMODBUS_RTU_HEADER_LENGTH 1
#define YMODBUS_RTU_CRC_LENGTH 2
#define YMODBUS_RTU_ADU_MIN_LENGTH 4

/**
 * @brief Modbus RTU ADU maximum length
 *
 * This macro defines the maximum length of the Modbus RTU Application Data Unit (ADU).
 * It is calculated as the sum of the Modbus RTU data (253 bytes), slave address (1 byte),
 * and CRC (2 bytes).
 */
#define YMODBUS_RTU_ADU_MAX_LENGTH 256

#ifdef __cplusplus
}
#endif

#endif /* __YMODBUS_RTU_H__ */
