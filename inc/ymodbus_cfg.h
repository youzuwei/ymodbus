/*
 * Copyright (c) 2006-2025
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-07-12     yiyi         first version
 */

#ifndef __YMODBUS_CFG_H__
#define __YMODBUS_CFG_H__

/*
 * Select one platform by defining before including this header, e.g. in Makefile:
 *   -DRTTHREAD   : RT-Thread (log via rtdbg.h / ulog)
 *   -DFREERTOS   : FreeRTOS (log via printf-style, see ymodbus_log.h)
 *   -DLINUX      : Linux (log via printf-style, see ymodbus_log.h)
 *   -DUNDEFINED  : Fallback (printf-style, RT-Thread-like [E][tag] format)
 */
#define UNDEFINED

/* using slave */
#define YMODBUS_USING_SLAVE 

/* using master */
#define YMODBUS_USING_MASTER 

#endif /* __YMODBUS_CFG_H__ */
