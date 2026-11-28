#include <dispatcher/DriverHandle.h>

DriverHandle dhMake(const pid_t pid, const IpcChannel channel)
{
    DriverHandle res;
    res.pid = pid;
    res.channel = channel;
    return res;
}

void dhFree(DriverHandle *const self)
{
    icClose(&self->channel);
}

void dhFreeVoid(void *self)
{
    dhFree(self);
}
