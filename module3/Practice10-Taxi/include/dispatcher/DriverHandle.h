#pragma once

#include <sys/types.h>

#include <ipc/IpcChannel.h>

// Водитель глазами опорного пункта: pid и канал связи с ним
typedef struct
{
    pid_t      pid;
    IpcChannel channel;
} DriverHandle;

DriverHandle dhMake(const pid_t pid, const IpcChannel channel);
void         dhFree(DriverHandle *const self);
void         dhFreeVoid(void *self); // для DynamicArray<DriverHandle>
