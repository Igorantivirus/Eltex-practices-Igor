#include <ipc/IpcChannelPair.h>

#include <stdio.h>

#include <fcntl.h>
#include <unistd.h>

// private:

#define PIPE_READ 0
#define PIPE_WRITE 1

// pipe + FD_CLOEXEC: дескрипторы не утекут, если процесс когда-нибудь вызовет exec
static bool createPipe(int fds[2])
{
    return pipe(fds) == 0 && fcntl(fds[0], F_SETFD, FD_CLOEXEC) == 0 && fcntl(fds[1], F_SETFD, FD_CLOEXEC) == 0;
}

static void closeFd(int *const fd)
{
    if (*fd >= 0)
        close(*fd);
    *fd = -1;
}

// public:

IpcChannelPair icpInit()
{
    IpcChannelPair res;
    res.toChild_[0] = res.toChild_[1] = -1;
    res.toParent_[0] = res.toParent_[1] = -1;
    return res;
}

bool icpCreate(IpcChannelPair *const self)
{
    if (createPipe(self->toChild_) && createPipe(self->toParent_))
        return true;
    perror("pipe");
    icpClose(self);
    return false;
}

IpcChannel icpTakeParentSide(IpcChannelPair *const self)
{
    IpcChannel res = icInit();
    res.writeFd_ = self->toChild_[PIPE_WRITE];
    res.readFd_ = self->toParent_[PIPE_READ];
    self->toChild_[PIPE_WRITE] = self->toParent_[PIPE_READ] = -1;
    icpClose(self);
    return res;
}

IpcChannel icpTakeChildSide(IpcChannelPair *const self)
{
    IpcChannel res = icInit();
    res.readFd_ = self->toChild_[PIPE_READ];
    res.writeFd_ = self->toParent_[PIPE_WRITE];
    self->toChild_[PIPE_READ] = self->toParent_[PIPE_WRITE] = -1;
    icpClose(self);
    return res;
}

void icpClose(IpcChannelPair *const self)
{
    for (int i = 0; i < 2; ++i)
    {
        closeFd(&self->toChild_[i]);
        closeFd(&self->toParent_[i]);
    }
}
