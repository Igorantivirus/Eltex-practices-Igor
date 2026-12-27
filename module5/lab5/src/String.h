#pragma once

#include <linux/module.h>
#include <linux/slab.h>
#include <linux/stddef.h>
#include <linux/types.h>
#include <linux/uaccess.h>

typedef struct
{
    char   *data;
    ssize_t size;
    ssize_t capacity;
} String;

inline static String sInit(void)
{
    String str;
    str.data = NULL;
    str.size = 0;
    str.capacity = 0;
    return str;
}
inline static void sClear(String *const self)
{
    self->size = 0;
    if (self->data)
        self->data[0] = '\0';
}
inline static void sFree(String *const self)
{
    if (self->data)
    {
        kfree(self->data);
        self->data = NULL;
    }
    self->size = 0;
    self->capacity = 0;
}
inline static bool sReserve(String *const self, const ssize_t new_capacity)
{
    if (new_capacity <= self->capacity)
        return true;

    char *new_data = kmalloc(new_capacity * sizeof(char), GFP_KERNEL);
    if (!new_data)
        return false;

    if (self->data)
    {
        memcpy(new_data, self->data, self->size);
        new_data[self->size] = '\0';
        kfree(self->data);
    }

    self->data = new_data;
    self->capacity = new_capacity;
    return true;
}
inline static bool sCopyFrom(String *const self, const char *const str, const size_t sizeNullable)
{
    if (!self)
        return false;
    const size_t strSize = str ? (sizeNullable ? sizeNullable : strlen(str)) : 0;
    if (!str || strSize == 0)
    {
        sClear(self);
        return true;
    }
    if (!sReserve(self, strSize + 1))
        return false;
    memcpy(self->data, str, strSize);
    self->data[strSize] = '\0';
    self->size = strSize;
    return true;
}
inline static bool sCopyFromUser(String *const self, const char *const src, const ssize_t count, const ssize_t offset)
{
    if (offset > self->size)
        return false;
    if (count == 0)
        return true;
    if (!sReserve(self, offset + count + 1))
        return false;
    if (copy_from_user(self->data + offset, src, count) != 0)
        return false;
    self->size = offset + count;
    self->data[self->size] = '\0';
    return true;
}
inline static bool sCopyToUser(const String *const self, char *const dst, const ssize_t count, const ssize_t offset)
{
    if ((size_t)offset + (size_t)count > (size_t)self->size)
        return false;

    if (copy_to_user(dst, self->data + offset, count) != 0)
        return false;

    return true;
}