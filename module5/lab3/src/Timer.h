#pragma once

#include <linux/timer.h>

typedef struct
{
    struct timer_list timer;
    bool isActive;
} Timer;

typedef void (*TimerCallBack)(struct timer_list *);

static void timerInit(Timer* const self, TimerCallBack callBack)
{
    if(!callBack || !self || self->isActive)
        return;
    self->isActive = false;
    timer_setup(&self->timer, callBack, 0);
}
static void timerStart(Timer* const self, unsigned long delay)
{
    if(!self)
        return;
    self->timer.expires = jiffies + delay;
    self->isActive = true;
    add_timer(&self->timer);
}
static void timerStop(Timer* const self)
{
    if(!self || !self->isActive)
        return;
    self->isActive = false;
    timer_delete_sync(&self->timer);
}