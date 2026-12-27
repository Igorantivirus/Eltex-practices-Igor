#pragma once

#include <linux/inet.h>
#include <linux/kernel.h>
#include <linux/slab.h>
#include <linux/spinlock.h>
#include <linux/types.h>

#define BL_NEXT_CAPACITY(c) ((c) * 3 / 2 + 4)

typedef struct
{
    __be32    *ips;
    size_t     size;
    size_t     capacity;
    spinlock_t lock;
} IpBlacklist;

inline static void blInit(IpBlacklist *const self)
{
    if (!self)
        return;

    self->ips = NULL;
    self->size = 0;
    self->capacity = 0;
    spin_lock_init(&self->lock);
}

inline static void blFree(IpBlacklist *const self)
{
    unsigned long flags;
    __be32       *old_ips = NULL;

    if (!self)
        return;

    spin_lock_irqsave(&self->lock, flags);
    old_ips = self->ips;
    self->ips = NULL;
    self->size = 0;
    self->capacity = 0;
    spin_unlock_irqrestore(&self->lock, flags);

    kfree(old_ips);
}

inline static void blClear(IpBlacklist *const self)
{
    unsigned long flags;

    if (!self)
        return;

    spin_lock_irqsave(&self->lock, flags);
    self->size = 0;
    spin_unlock_irqrestore(&self->lock, flags);
}

inline static bool blContains(IpBlacklist *const self, const __be32 ip)
{
    unsigned long flags;
    size_t        i;
    bool          found = false;

    if (!self)
        return false;

    spin_lock_irqsave(&self->lock, flags);
    for (i = 0; i < self->size; ++i)
    {
        if (self->ips[i] == ip)
        {
            found = true;
            break;
        }
    }
    spin_unlock_irqrestore(&self->lock, flags);

    return found;
}

inline static int blAdd(IpBlacklist *const self, const __be32 ip)
{
    unsigned long flags;
    size_t        i;
    size_t        new_capacity = 0;
    __be32       *new_ips = NULL;
    __be32       *old_ips = NULL;

    if (!self)
        return -EINVAL;

    spin_lock_irqsave(&self->lock, flags);
    for (i = 0; i < self->size; ++i)
    {
        if (self->ips[i] == ip)
        {
            spin_unlock_irqrestore(&self->lock, flags);
            return -EEXIST;
        }
    }
    if (self->size >= self->capacity)
        new_capacity = BL_NEXT_CAPACITY(self->capacity);
    spin_unlock_irqrestore(&self->lock, flags);

    if (new_capacity > 0)
    {
        new_ips = kmalloc_array(new_capacity, sizeof(__be32), GFP_KERNEL);
        if (!new_ips)
            return -ENOMEM;
    }

    spin_lock_irqsave(&self->lock, flags);
    for (i = 0; i < self->size; ++i)
    {
        if (self->ips[i] == ip)
        {
            spin_unlock_irqrestore(&self->lock, flags);
            kfree(new_ips);
            return -EEXIST;
        }
    }

    if (self->size >= self->capacity)
    {
        if (!new_ips || new_capacity <= self->size)
        {
            spin_unlock_irqrestore(&self->lock, flags);
            kfree(new_ips);
            return -ENOMEM;
        }
        if (self->ips)
            memcpy(new_ips, self->ips, self->size * sizeof(__be32));

        old_ips = self->ips;
        self->ips = new_ips;
        self->capacity = new_capacity;
        new_ips = NULL;
    }

    self->ips[self->size++] = ip;
    spin_unlock_irqrestore(&self->lock, flags);

    kfree(old_ips);
    kfree(new_ips);
    return 0;
}

inline static int blRemove(IpBlacklist *const self, const __be32 ip)
{
    unsigned long flags;
    size_t        i;

    if (!self)
        return -EINVAL;

    spin_lock_irqsave(&self->lock, flags);
    for (i = 0; i < self->size; ++i)
    {
        if (self->ips[i] == ip)
        {
            if (i + 1 < self->size)
            {
                memmove(&self->ips[i], &self->ips[i + 1], (self->size - i - 1) * sizeof(__be32));
            }
            --self->size;
            spin_unlock_irqrestore(&self->lock, flags);
            return 0;
        }
    }
    spin_unlock_irqrestore(&self->lock, flags);

    return -ENOENT;
}

inline static bool blParseIp(const char *const str, __be32 *const out_ip)
{
    const char *end = NULL;

    if (!str || !out_ip)
        return false;

    if (in4_pton(str, -1, (u8 *)out_ip, -1, &end) != 1)
        return false;

    if (end && *end != '\0' && *end != '\n' && *end != '\r' && *end != ' ' && *end != '\t')
        return false;

    return true;
}

inline static ssize_t blFormatList(IpBlacklist *const self, char *const buf)
{
    unsigned long flags;
    size_t        i;
    ssize_t       len = 0;

    if (!self || !buf)
        return 0;

    spin_lock_irqsave(&self->lock, flags);
    if (self->size == 0)
    {
        len = scnprintf(buf, PAGE_SIZE, "Список пуст\n");
    }
    else
    {
        for (i = 0; i < self->size; ++i)
        {
            if (len >= PAGE_SIZE - 20)
                break;
            len += scnprintf(buf + len, PAGE_SIZE - len, "%pI4\n", &self->ips[i]);
        }
    }
    spin_unlock_irqrestore(&self->lock, flags);

    return len;
}
