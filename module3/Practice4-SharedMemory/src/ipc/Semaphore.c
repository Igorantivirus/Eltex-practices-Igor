#include <errno.h>
#include <sys/ipc.h>
#include <sys/sem.h>

#include <ipc/Semaphore.h>

// private:

// semctl требует, чтобы union semun объявила сама программа
union semun
{
    int              val;
    struct semid_ds *buf;
    unsigned short  *array;
};

// SEM_UNDO: если процесс умрёт внутри критической секции, ядро откатит его +1
// и семафор не останется навсегда занятым.
static struct sembuf lockOps_[2] = {
    {0, 0, 0       }, // ждём, пока семафор станет равным 0
    {0, 1, SEM_UNDO}  // и сразу занимаем его
};
static struct sembuf unlockOps_ = {0, -1, SEM_UNDO};

static bool semOperate(const Semaphore *const self, struct sembuf *ops, const size_t count)
{
    if (!self || self->id_ < 0)
        return false;
    int res;
    do
        res = semop(self->id_, ops, count);
    while (res < 0 && errno == EINTR);
    return res == 0;
}

// public:

Semaphore semInit()
{
    Semaphore res;
    res.id_ = -1;
    res.isOwner_ = false;
    return res;
}

bool semCreate(Semaphore *const self, const key_t key)
{
    self->id_ = semget(key, 1, IPC_CREAT | IPC_EXCL | 0666);
    if (self->id_ < 0)
        return false;
    self->isOwner_ = true;
    union semun arg = {.val = 0}; // 0 - свободно
    return semctl(self->id_, 0, SETVAL, arg) == 0;
}

bool semOpen(Semaphore *const self, const key_t key)
{
    self->id_ = semget(key, 1, 0);
    self->isOwner_ = false;
    return self->id_ >= 0;
}

bool semRemove(Semaphore *const self)
{
    if (!self || self->id_ < 0 || !self->isOwner_)
        return false;
    bool ok = semctl(self->id_, 0, IPC_RMID) == 0;
    self->id_ = -1;
    self->isOwner_ = false;
    return ok;
}

bool semLock(const Semaphore *const self)
{
    return semOperate(self, lockOps_, 2);
}

bool semUnlock(const Semaphore *const self)
{
    return semOperate(self, &unlockOps_, 1);
}
