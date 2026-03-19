/*
 * Copyright (c) 2006-2025
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2025-02-10     port         platform-specific log: RT-Thread/FreeRTOS/Linux/fallback
 */

#ifndef __YMODBUS_LOG_H__
#define __YMODBUS_LOG_H__

#include <ymodbus_cfg.h>

/*
 * Before including this header, define YMODBUS_LOG_TAG in the .c file, e.g.:
 *   #define YMODBUS_LOG_TAG "ymodbus.core"
 * Optionally define YMODBUS_LOG_LVL (DBG_ERROR/DBG_WARNING/DBG_INFO/DBG_LOG) for RT-Thread.
 */

#ifndef YMODBUS_LOG_TAG
#define YMODBUS_LOG_TAG "ymodbus"
#endif

#ifdef __cplusplus
extern "C" {
#endif

#if defined(RTTHREAD)

/* RT-Thread: use ulog/rtdbg (same style as LOG_E/LOG_W/LOG_I/LOG_D) */
#ifndef DBG_TAG
#define DBG_TAG YMODBUS_LOG_TAG
#endif
#ifndef DBG_LVL
#define DBG_LVL DBG_INFO
#endif
#include <rtdbg.h>

#elif defined(FREERTOS)

/* FreeRTOS: no standard log; use simple printf-style (RT-Thread-like format) */
#include <stdio.h>
#ifndef YMODBUS_LOG_PRINTF
#define YMODBUS_LOG_PRINTF(fmt, ...) printf(fmt, ##__VA_ARGS__)
#endif
#define LOG_E(fmt, ...) YMODBUS_LOG_PRINTF("[E][" YMODBUS_LOG_TAG "] " fmt "\n", ##__VA_ARGS__)
#define LOG_W(fmt, ...) YMODBUS_LOG_PRINTF("[W][" YMODBUS_LOG_TAG "] " fmt "\n", ##__VA_ARGS__)
#define LOG_I(fmt, ...) YMODBUS_LOG_PRINTF("[I][" YMODBUS_LOG_TAG "] " fmt "\n", ##__VA_ARGS__)
#define LOG_D(fmt, ...) YMODBUS_LOG_PRINTF("[D][" YMODBUS_LOG_TAG "] " fmt "\n", ##__VA_ARGS__)

#elif defined(LINUX)

/* Linux: use printf-style (RT-Thread-like format); can be overridden to syslog etc. */
#include <stdio.h>
#ifndef YMODBUS_LOG_PRINTF
#define YMODBUS_LOG_PRINTF(fmt, ...) printf(fmt, ##__VA_ARGS__)
#endif
#define LOG_E(fmt, ...) YMODBUS_LOG_PRINTF("[E][" YMODBUS_LOG_TAG "] " fmt "\n", ##__VA_ARGS__)
#define LOG_W(fmt, ...) YMODBUS_LOG_PRINTF("[W][" YMODBUS_LOG_TAG "] " fmt "\n", ##__VA_ARGS__)
#define LOG_I(fmt, ...) YMODBUS_LOG_PRINTF("[I][" YMODBUS_LOG_TAG "] " fmt "\n", ##__VA_ARGS__)
#define LOG_D(fmt, ...) YMODBUS_LOG_PRINTF("[D][" YMODBUS_LOG_TAG "] " fmt "\n", ##__VA_ARGS__)

#else

/* Fallback (bare metal / other OS): same as FreeRTOS/Linux, RT-Thread-like format */
#include <stdio.h>
#ifndef YMODBUS_LOG_PRINTF
#define YMODBUS_LOG_PRINTF(fmt, ...) printf(fmt, ##__VA_ARGS__)
#endif
#define LOG_E(fmt, ...) YMODBUS_LOG_PRINTF("[E][" YMODBUS_LOG_TAG "] " fmt "\n", ##__VA_ARGS__)
#define LOG_W(fmt, ...) YMODBUS_LOG_PRINTF("[W][" YMODBUS_LOG_TAG "] " fmt "\n", ##__VA_ARGS__)
#define LOG_I(fmt, ...) YMODBUS_LOG_PRINTF("[I][" YMODBUS_LOG_TAG "] " fmt "\n", ##__VA_ARGS__)
#define LOG_D(fmt, ...) YMODBUS_LOG_PRINTF("[D][" YMODBUS_LOG_TAG "] " fmt "\n", ##__VA_ARGS__)

#endif /* RTTHREAD / FREERTOS / LINUX / else */

#ifdef __cplusplus
}
#endif

#endif /* __YMODBUS_LOG_H__ */
