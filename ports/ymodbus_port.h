/*
 * Copyright (c) 2006-2025
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-07-12     yiyi         first version
 * 2025-02-10     port         add FreeRTOS/uCOS/Windows, fix Linux/RT-Thread
 */

#ifndef __YMODBUS_PORT_H__
#define __YMODBUS_PORT_H__

#include <ymodbus_utils.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(RTTHREAD)

#include <rtthread.h>
#define YMODBUS_NAME_MAX RT_NAME_MAX
/* Mutex */
typedef struct rt_mutex ymodbus_mutex;
#define ymodbus_mutex_init(mutex, name, flag) rt_mutex_init(mutex, name, flag)
#define ymodbus_mutex_lock(mutex) rt_mutex_take(mutex, RT_WAITING_FOREVER)
#define ymodbus_mutex_trylock(mutex) rt_mutex_trytake(mutex)
#define ymodbus_mutex_unlock(mutex) rt_mutex_release(mutex)
#define ymodbus_mutex_destroy(mutex) rt_mutex_detach(mutex)
/* list: minimal slist */
typedef struct rt_slist_node ymodbus_slist;
#define ymodbus_slist_init(list) rt_slist_init(list)
#define ymodbus_slist_append(list, node) rt_slist_append(list, node)
#define ymodbus_slist_remove(list, node) rt_slist_remove(list, node)
#define ymodbus_slist_isempty(list) rt_slist_isempty(list)
#define ymodbus_slist_for_each_entry(pos, head, member) rt_slist_for_each_entry(pos, head, member)
#define ymodbus_slist_for_each_entry_safe(pos, tmp, head, member) rt_slist_for_each_entry_safe(pos, tmp, head, member)
/* dynamic memory management */
#if defined(RT_USING_HEAP)
#define YMODBUS_USING_HEAP
#define ymodbus_malloc(size) rt_malloc(size)
#define ymodbus_calloc(count, size) rt_calloc(count, size)
#define ymodbus_free(ptr) rt_free(ptr)
#endif /* RT_USING_HEAP */

#elif defined(FREERTOS)

#include <FreeRTOS.h>
#include <semphr.h>
#include <stddef.h>
#include <stdlib.h>

#define YMODBUS_NAME_MAX configMAX_TASK_NAME_LEN
/* Mutex: store SemaphoreHandle_t (pointer), init returns 0 or -1 */
typedef SemaphoreHandle_t ymodbus_mutex;
#define ymodbus_mutex_init(mutex, name, flag) (*(mutex) = xSemaphoreCreateMutex(), (*(mutex) != NULL ? 0 : -1))
#define ymodbus_mutex_lock(mutex) xSemaphoreTake(*(mutex), portMAX_DELAY)
#define ymodbus_mutex_trylock(mutex) (xSemaphoreTake(*(mutex), 0) == pdTRUE ? 0 : -1)
#define ymodbus_mutex_unlock(mutex) xSemaphoreGive(*(mutex))
#define ymodbus_mutex_destroy(mutex) vSemaphoreDelete(*(mutex))
/* list: minimal slist */
typedef struct ymodbus_utils_slist_node ymodbus_slist;
#define ymodbus_slist_init(list) ymodbus_utils_slist_init(list)
#define ymodbus_slist_append(list, node) ymodbus_utils_slist_append(list, node)
#define ymodbus_slist_remove(list, node) ymodbus_utils_slist_remove(list, node)
#define ymodbus_slist_isempty(list) ymodbus_utils_slist_isempty(list)
#define ymodbus_slist_for_each_entry(pos, head, member) ymodbus_utils_slist_for_each_entry(pos, head, member)
#define ymodbus_slist_for_each_entry_safe(pos, tmp, head, member) ymodbus_utils_slist_for_each_entry_safe(pos, tmp, head, member)
/* heap: use FreeRTOS heap when configSUPPORT_DYNAMIC_ALLOCATION is 1 */
#if (configSUPPORT_DYNAMIC_ALLOCATION == 1)
#define YMODBUS_USING_HEAP
#define ymodbus_malloc(size) pvPortMalloc(size)
#define ymodbus_calloc(count, size) pvPortMalloc((count) * (size)) /* no zeroing; use and set manually or extend */
#define ymodbus_free(ptr) vPortFree(ptr)
#endif

#elif defined(LINUX)

#include <pthread.h>
#include <stddef.h>
#include <stdlib.h>
#define YMODBUS_NAME_MAX 32
/* Mutex */
typedef pthread_mutex_t ymodbus_mutex;
#define ymodbus_mutex_init(mutex, name, flag) pthread_mutex_init(mutex, NULL)
#define ymodbus_mutex_lock(mutex) pthread_mutex_lock(mutex)
#define ymodbus_mutex_trylock(mutex) (pthread_mutex_trylock(mutex) == 0 ? 0 : -1)
#define ymodbus_mutex_unlock(mutex) pthread_mutex_unlock(mutex)
#define ymodbus_mutex_destroy(mutex) pthread_mutex_destroy(mutex)
/* list: minimal slist */
typedef struct ymodbus_utils_slist_node ymodbus_slist;
#define ymodbus_slist_init(list) ymodbus_utils_slist_init(list)
#define ymodbus_slist_append(list, node) ymodbus_utils_slist_append(list, node)
#define ymodbus_slist_remove(list, node) ymodbus_utils_slist_remove(list, node)
#define ymodbus_slist_isempty(list) ymodbus_utils_slist_isempty(list)
#define ymodbus_slist_for_each_entry(pos, head, member) ymodbus_utils_slist_for_each_entry(pos, head, member)
#define ymodbus_slist_for_each_entry_safe(pos, tmp, head, member) ymodbus_utils_slist_for_each_entry_safe(pos, tmp, head, member)
/* dynamic memory management */
#define YMODBUS_USING_HEAP
#define ymodbus_malloc(size) malloc(size)
#define ymodbus_calloc(count, size) calloc(count, size)
#define ymodbus_free(ptr) free(ptr)

#else

#define YMODBUS_NAME_MAX 8
/* Mutex: no mutex */
typedef void* ymodbus_mutex;
#define ymodbus_mutex_init(mutex, name, flag) (void)(mutex)
#define ymodbus_mutex_lock(mutex) (void)(mutex)
#define ymodbus_mutex_trylock(mutex) (void)(mutex)
#define ymodbus_mutex_unlock(mutex) (void)(mutex)
#define ymodbus_mutex_destroy(mutex) (void)(mutex)
/* list: minimal slist */
typedef struct ymodbus_utils_slist_node ymodbus_slist;
#define ymodbus_slist_init(list) ymodbus_utils_slist_init(list)
#define ymodbus_slist_append(list, node) ymodbus_utils_slist_append(list, node)
#define ymodbus_slist_remove(list, node) ymodbus_utils_slist_remove(list, node)
#define ymodbus_slist_isempty(list) ymodbus_utils_slist_isempty(list)
#define ymodbus_slist_for_each_entry(pos, head, member) ymodbus_utils_slist_for_each_entry(pos, head, member)
#define ymodbus_slist_for_each_entry_safe(pos, tmp, head, member) ymodbus_utils_slist_for_each_entry_safe(pos, tmp, head, member)
/* unused dynamic memory management */

#endif /* RTTHREAD / FREERTOS / ... */

#ifdef __cplusplus
}
#endif

#endif /* __YMODBUS_PORT_H__ */
