#include <ipc/IpcChannel.h>

#include <errno.h>
#include <stdint.h>

#include <unistd.h>

// private:

static void closeFd(int *const fd)
{
    if (*fd >= 0)
        close(*fd);
    *fd = -1;
}

// public:

IpcChannel icInit()
{
    IpcChannel res;
    res.readFd_ = res.writeFd_ = -1;
    return res;
}

IpcResult icSend(const IpcChannel *const self, const void *const data, const size_t size)
{
    const uint8_t *ptr = data;
    size_t         left = size;
    while (left > 0)
    {
        ssize_t written = write(self->writeFd_, ptr, left);
        if (written < 0 && errno == EINTR)
            continue;
        if (written < 0)
            return errno == EPIPE ? IpcResultClosed : IpcResultError;
        ptr += written;
        left -= (size_t)written;
    }
    return IpcResultOk;
}

IpcResult icReceive(const IpcChannel *const self, void *const data, const size_t size)
{
    uint8_t *ptr = data;
    size_t   left = size;
    while (left > 0)
    {
        ssize_t got = read(self->readFd_, ptr, left);
        if (got < 0 && errno == EINTR)
            continue;
        if (got == 0)
            return IpcResultClosed;
        if (got < 0)
            return IpcResultError;
        ptr += got;
        left -= (size_t)got;
    }
    return IpcResultOk;
}

int icReadFd(const IpcChannel *const self)
{
    return self->readFd_;
}

bool icIsOpen(const IpcChannel *const self)
{
    return self->readFd_ >= 0 && self->writeFd_ >= 0;
}

void icClose(IpcChannel *const self)
{
    closeFd(&self->readFd_);
    closeFd(&self->writeFd_);
}
