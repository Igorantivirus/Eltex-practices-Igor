#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>

#include <ipc/PosixQueue.h>

// private:

#define PQ_INVALID ((mqd_t) - 1)

static bool pqOpenImpl(PosixQueue *const self, const char *const name, const int flags)
{
    struct mq_attr attr = {.mq_flags = 0, .mq_maxmsg = PQ_MAX_MESSAGES, .mq_msgsize = PQ_MESSAGE_SIZE, .mq_curmsgs = 0};
    self->mqd_ = mq_open(name, flags, 0600, &attr);
    if (self->mqd_ == PQ_INVALID)
        return false;
    sFree(&self->name_);
    self->name_ = sInitCharArray(name);
    return true;
}

// public:

PosixQueue pqInit()
{
    PosixQueue res;
    res.mqd_ = PQ_INVALID;
    res.name_ = sInitEmpty();
    res.isOwner_ = false;
    return res;
}

bool pqCreate(PosixQueue *const self, const char *const name, const bool nonBlocking)
{
    int flags = O_RDWR | O_CREAT | O_EXCL | (nonBlocking ? O_NONBLOCK : 0);
    self->isOwner_ = pqOpenImpl(self, name, flags);
    return self->isOwner_;
}

bool pqOpen(PosixQueue *const self, const char *const name, const bool nonBlocking)
{
    self->isOwner_ = false;
    return pqOpenImpl(self, name, O_RDWR | (nonBlocking ? O_NONBLOCK : 0));
}

PqResult pqSend(const PosixQueue *const self, const String *const text, const unsigned priority)
{
    if (text->size > PQ_MESSAGE_SIZE)
        return PqResultTooLong;
    if (mq_send(self->mqd_, sCStr(text), text->size, priority) == 0)
        return PqResultOk;
    if (errno == EAGAIN)
        return PqResultFull;
    return errno == EINTR ? PqResultInterrupted : PqResultError;
}

PqResult pqReceive(const PosixQueue *const self, String *const text, unsigned *const priority)
{
    char    buffer[PQ_MESSAGE_SIZE];
    ssize_t got = mq_receive(self->mqd_, buffer, sizeof(buffer), priority);
    if (got < 0)
        return errno == EINTR ? PqResultInterrupted : PqResultError;
    *text = sInitCharArrayN(buffer, (size_t)got);
    return PqResultOk;
}

const char *pqName(const PosixQueue *const self)
{
    return sCStr(&self->name_);
}

bool pqIsOwner(const PosixQueue *const self)
{
    return self->isOwner_;
}

void pqReleaseOwnership(PosixQueue *const self)
{
    self->isOwner_ = false;
}

void pqClose(PosixQueue *const self)
{
    if (self->mqd_ != PQ_INVALID)
        mq_close(self->mqd_);
    self->mqd_ = PQ_INVALID;
}

void pqDestroy(PosixQueue *const self)
{
    pqClose(self);
    if (self->isOwner_ && !sIsEmpty(&self->name_))
        mq_unlink(sCStr(&self->name_));
    self->isOwner_ = false;
    sFree(&self->name_);
}
