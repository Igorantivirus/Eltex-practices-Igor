#include <errno.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/msg.h>

#include <ipc/MessageQueue.h>

// private:

#define MQ_KEY_PATH "/tmp"
#define MQ_KEY_PROJECT 'B'

typedef struct
{
    long mtype;
    char mtext[MQ_TEXT_SIZE];
} MqBuffer;

static MqResult errnoToResult(const int error)
{
    switch (error)
    {
    case EINTR:
        return MqResultInterrupted;
    case EAGAIN:
    case ENOMSG:
        return MqResultEmpty;
    case EIDRM:
    case EINVAL:
        return MqResultGone;
    default:
        return MqResultError;
    }
}

// public:

MessageQueue mqInit()
{
    MessageQueue res;
    res.id_ = -1;
    res.isOwner_ = false;
    return res;
}

key_t mqDefaultKey()
{
    return ftok(MQ_KEY_PATH, MQ_KEY_PROJECT);
}

bool mqCreateExclusive(MessageQueue *const self, const key_t key)
{
    self->id_ = msgget(key, IPC_CREAT | IPC_EXCL | 0666);
    self->isOwner_ = self->id_ >= 0;
    return self->isOwner_;
}

bool mqOpen(MessageQueue *const self, const key_t key)
{
    self->id_ = msgget(key, 0);
    self->isOwner_ = false;
    return self->id_ >= 0;
}

bool mqRemove(MessageQueue *const self)
{
    if (!self || self->id_ < 0 || !self->isOwner_)
        return false;
    bool ok = msgctl(self->id_, IPC_RMID, NULL) == 0;
    self->id_ = -1;
    self->isOwner_ = false;
    return ok;
}

MqResult mqSend(const MessageQueue *const self, const long type, const String *const text, const bool wait)
{
    if (!self || self->id_ < 0)
        return MqResultGone;
    if (text->size >= MQ_TEXT_SIZE)
        return MqResultTooLong;

    MqBuffer buffer;
    buffer.mtype = type;
    memcpy(buffer.mtext, sCStr(text), text->size + 1);
    if (msgsnd(self->id_, &buffer, text->size + 1, wait ? 0 : IPC_NOWAIT) == 0)
        return MqResultOk;
    return errnoToResult(errno);
}

MqResult mqReceive(const MessageQueue *const self, const long type, String *const text, long *const gotType, const bool wait)
{
    if (!self || self->id_ < 0)
        return MqResultGone;

    MqBuffer buffer;
    ssize_t  got = msgrcv(self->id_, &buffer, MQ_TEXT_SIZE, type, wait ? 0 : IPC_NOWAIT);
    if (got < 0)
        return errnoToResult(errno);

    // Текст без '\0' на конце тоже примем
    size_t len = strnlen(buffer.mtext, (size_t)got);
    *text = sInitCharArrayN(buffer.mtext, len);
    if (gotType)
        *gotType = buffer.mtype;
    return MqResultOk;
}

bool mqCount(const MessageQueue *const self, size_t *const count)
{
    struct msqid_ds info;
    if (!self || self->id_ < 0 || msgctl(self->id_, IPC_STAT, &info) != 0)
        return false;
    *count = (size_t)info.msg_qnum;
    return true;
}

bool mqIsAlive(const MessageQueue *const self)
{
    size_t count;
    return mqCount(self, &count);
}
