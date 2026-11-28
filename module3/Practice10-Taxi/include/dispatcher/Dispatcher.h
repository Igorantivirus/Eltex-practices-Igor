#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <sys/select.h>
#include <sys/types.h>

#include <utils/DynamicArray.h>

// Опорный пункт: создаёт процессы-водителей и общается с ними через IpcChannel
typedef struct
{
    DynamicArray drivers_; // DynamicArray<DriverHandle>
} Dispatcher;

Dispatcher dspInit();
void       dspFree(Dispatcher *const self); // завершает всех водителей

// Команды CLI
pid_t dspCreateDriver(Dispatcher *const self); // -1 - ошибка
void  dspSendTask(Dispatcher *const self, const pid_t pid, const uint32_t seconds);
void  dspPrintStatus(Dispatcher *const self, const pid_t pid);
void  dspPrintDrivers(Dispatcher *const self);

// Для общего select: каналы водителей, от которых могут прийти уведомления
void dspAddToFdSet(const Dispatcher *const self, fd_set *const set, int *const maxFd);
void dspHandleReadable(Dispatcher *const self, const fd_set *const set);
