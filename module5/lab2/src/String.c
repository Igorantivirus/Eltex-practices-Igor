#include "String.h"

#include <linux/module.h>
#include <linux/slab.h>
#include <linux/stddef.h>
#include <linux/uaccess.h>

MODULE_LICENSE("EWHISM");
MODULE_AUTHOR("Igorantivirus");

String sInit(void)
{
    String str;
    str.data = NULL;
    str.size = 0;
    str.capacity = 0;
    return str;
}
bool sReserve(String *const self, const ssize_t new_capacity)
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
bool sCopyFromUser(String *const self, const char *const src, const ssize_t count)
{
    if (!sReserve(self, count + 1))
        return false;

    if (copy_from_user(self->data, src, count) != 0)
        return false;

    self->size = count;
    self->data[self->size] = '\0';
    return true;
}
bool sCopyToUser(const String *const self, char *const dst, const ssize_t count)
{
    if (count > self->size)
        return false;

    if (copy_to_user(dst, self->data, count) != 0)
        return false;

    return true;
}
void sFree(String *const self)
{
    if (self->data)
    {
        kfree(self->data);
        self->data = NULL;
    }
    self->size = 0;
    self->capacity = 0;
}

EXPORT_SYMBOL(sInit);
EXPORT_SYMBOL(sFree);
EXPORT_SYMBOL(sCopyFromUser);
EXPORT_SYMBOL(sCopyToUser);