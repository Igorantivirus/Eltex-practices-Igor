#pragma once

#include <stdint.h>

#include <ipc/IpcChannel.h>
#include <timer/TaskTimer.h>

// Процесс-водитель. Ждёт в select одно из двух событий:
//   * команда от опорного пункта (канал);
//   * окончание задачи (timerfd).
// Занят, пока взведён таймер.
typedef struct
{
    IpcChannel channel_;
    TaskTimer  timer_;
    uint32_t   taskSeconds_; // длительность текущей задачи - для уведомления о завершении
} Driver;

Driver drvInit(const IpcChannel channel);
int    drvRun(Driver *const self); // возвращает код выхода процесса
void   drvFree(Driver *const self);
