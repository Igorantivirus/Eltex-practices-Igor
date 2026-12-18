#pragma once

#include <linux/kobject.h>

typedef struct
{
    struct kobj_attribute attributes;
    struct kobject *kobj;
} KobjectAppdata;

typedef ssize_t (*kobj_show_func)(struct kobject *kobj, struct kobj_attribute *attr, char *buf);
typedef ssize_t (*kobj_store_func)(struct kobject *kobj, struct kobj_attribute *attr, const char *buf, size_t count);

static int koInit(KobjectAppdata* const self, const char* const pathName, const char*const fileName, const int mode, kobj_show_func show_func, kobj_store_func store_func)
{
    if(!self)
        return -EINVAL;

    self->attributes.attr.name = fileName;
    self->attributes.attr.mode = mode;
    self->attributes.show = show_func;
    self->attributes.store = store_func;
    self->kobj = kobject_create_and_add(pathName, kernel_kobj);
    if(!self->kobj)
        return -ENOMEM;
    
    return sysfs_create_file(self->kobj, &self->attributes.attr);
}
static void koFree(KobjectAppdata* const self)
{
    if(!self)
        return;
    sysfs_remove_file(self->kobj, &self->attributes.attr);
    kobject_put(self->kobj);
}