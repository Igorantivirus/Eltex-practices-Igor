#pragma once

#include <linux/kstrtox.h>
#include <linux/vt_kern.h>

#define RESTORE_LEDS 0x100

typedef struct
{
    struct tty_driver *keyBoardDriver;
} Driver;

static void driverReloadLeds(Driver* const self)
{
    if(!self)
        return;
    (self->keyBoardDriver->ops->ioctl)(vc_cons[fg_console].d->port.tty, KDSETLED, 7);
    (self->keyBoardDriver->ops->ioctl)(vc_cons[fg_console].d->port.tty, KDSETLED, 0);
}
static void driverInit(Driver* const self)
{
    if(!self)
        return;
    self->keyBoardDriver = vc_cons[fg_console].d->port.tty->driver;
}
static void driverSetLeds(Driver* const self, int status)
{
    if(!self || !self->keyBoardDriver)
        return;
    (self->keyBoardDriver->ops->ioctl)(vc_cons[fg_console].d->port.tty, KDSETLED, status);
}
static void driverRestoreLeds(Driver* const self)
{
    if(!self || !self->keyBoardDriver)
        return;
    (self->keyBoardDriver->ops->ioctl)(vc_cons[fg_console].d->port.tty, KDSETLED, RESTORE_LEDS);
}