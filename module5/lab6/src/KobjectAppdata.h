#pragma once

#include <linux/kobject.h>
#include <linux/sysfs.h>

typedef struct
{
    struct kobj_attribute listAttr;
    struct kobj_attribute addAttr;
    struct kobj_attribute delAttr;
    struct kobject       *kobj;
} KobjectAppdata;

typedef ssize_t (*kobj_show_func)(struct kobject *kobj, struct kobj_attribute *attr, char *buf);
typedef ssize_t (*kobj_store_func)(struct kobject *kobj, struct kobj_attribute *attr, const char *buf, size_t count);

inline static void koInitAttr(
    struct kobj_attribute *const attr,
    const char *const            name,
    const umode_t                mode,
    kobj_show_func               show_func,
    kobj_store_func              store_func)
{
    sysfs_attr_init(&attr->attr);
    attr->attr.name = name;
    attr->attr.mode = mode;
    attr->show = show_func;
    attr->store = store_func;
}

inline static void koReleaseKobj(KobjectAppdata *const self)
{
    if (!self || !self->kobj)
        return;

    kobject_put(self->kobj);
    self->kobj = NULL;
}

inline static int koInit(
    KobjectAppdata *const self,
    const char *const     pathName,
    const char *const     listFileName,
    const char *const     addFileName,
    const char *const     delFileName,
    const umode_t         mode,
    kobj_show_func        list_show,
    kobj_store_func       list_store,
    kobj_store_func       add_store,
    kobj_store_func       del_store)
{
    int err = 0;

    if (!self)
        return -EINVAL;

    self->kobj = kobject_create_and_add(pathName, kernel_kobj);
    if (!self->kobj)
        return -ENOMEM;

    koInitAttr(&self->listAttr, listFileName, mode, list_show, list_store);
    koInitAttr(&self->addAttr, addFileName, mode & 0222, NULL, add_store);
    koInitAttr(&self->delAttr, delFileName, mode & 0222, NULL, del_store);

    err = sysfs_create_file(self->kobj, &self->listAttr.attr);
    if (err)
    {
        koReleaseKobj(self);
        return err;
    }

    err = sysfs_create_file(self->kobj, &self->addAttr.attr);
    if (err)
    {
        sysfs_remove_file(self->kobj, &self->listAttr.attr);
        koReleaseKobj(self);
        return err;
    }

    err = sysfs_create_file(self->kobj, &self->delAttr.attr);
    if (err)
    {
        sysfs_remove_file(self->kobj, &self->addAttr.attr);
        sysfs_remove_file(self->kobj, &self->listAttr.attr);
        koReleaseKobj(self);
        return err;
    }

    return 0;
}

inline static void koFree(KobjectAppdata *const self)
{
    if (!self || !self->kobj)
        return;

    sysfs_remove_file(self->kobj, &self->delAttr.attr);
    sysfs_remove_file(self->kobj, &self->addAttr.attr);
    sysfs_remove_file(self->kobj, &self->listAttr.attr);
    koReleaseKobj(self);
}
