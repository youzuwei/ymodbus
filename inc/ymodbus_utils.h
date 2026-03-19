/*
 * Copyright (c) 2006-2025
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-07-12     yiyi         first version
 */

#ifndef __YMODBUS_UTILS_H__
#define __YMODBUS_UTILS_H__

#include <stddef.h>
#include <stdint.h>
#include <ymodbus_cfg.h>

#ifdef __cplusplus
extern "C"
{
#endif

#if !defined(RTTHREAD)

/* list: minimal slist */
struct ymodbus_utils_slist_node
{
    struct ymodbus_utils_slist_node *next;
};

/* __typeof__ works in GCC/Clang in -std=c11; typeof is GNU extension and may be parsed as function in strict C */
#define YMODBUS_TYPEOF(expr) __typeof__(expr)

static inline void ymodbus_utils_slist_init(struct ymodbus_utils_slist_node *list) { list->next = NULL; }
static inline void ymodbus_utils_slist_append(struct ymodbus_utils_slist_node *list, struct ymodbus_utils_slist_node *node)
{
    struct ymodbus_utils_slist_node *tmp = list;
    while (tmp->next)
        tmp = tmp->next;
    tmp->next = node;
    node->next = NULL;
}
static inline void ymodbus_utils_slist_remove(struct ymodbus_utils_slist_node *list, struct ymodbus_utils_slist_node *node)
{
    if (list->next == node)
        list->next = node->next;
    else
    {
        struct ymodbus_utils_slist_node *tmp = list->next;
        while (tmp->next != node)
            tmp = tmp->next;
        if (tmp)
            tmp->next = node->next;
    }
    node->next = NULL;
}
static inline int ymodbus_utils_slist_isempty(struct ymodbus_utils_slist_node *list) { return list->next == NULL; }
#define ymodbus_utils_container_of(ptr, type, member) ((type *)((char *)(ptr) - offsetof(type, member)))
#define ymodbus_utils_slist_entry(node, type, member) ((node) ? ymodbus_utils_container_of(node, type, member) : NULL)
#define ymodbus_utils_slist_for_each_entry(pos, head, member)                           \
    for (pos = ymodbus_utils_slist_entry((head)->next, YMODBUS_TYPEOF(*(pos)), member); \
         pos != NULL;                                                                   \
         pos = ymodbus_utils_slist_entry((pos)->member.next, YMODBUS_TYPEOF(*(pos)), member))
#define ymodbus_utils_slist_for_each_entry_safe(pos, tmp, head, member)                                           \
    for (pos = ymodbus_utils_slist_entry((head)->next, YMODBUS_TYPEOF(*(pos)), member);                           \
         pos != NULL && (tmp = ymodbus_utils_slist_entry((pos)->member.next, YMODBUS_TYPEOF(*(pos)), member), 1); \
         pos = tmp)
         
#endif /* RTTHREAD */

uint16_t ymodbus_utils_crc(const uint8_t *buf, uint16_t length);

#ifdef __cplusplus
}
#endif

#endif /* __YMODBUS_UTILS_H__ */
