#include <errno.h>
#include <fcntl.h>

#include <ipc/Semaphore.h>

// public:

Semaphore semInit()
{
    Semaphore res;
    res.sem_ = SEM_FAILED;
    res.name_ = sInitEmpty();
    res.isOwner_ = false;
    return res;
}

bool semCreate(Semaphore *const self, const char *const name, const unsigned initialValue)
{
    self->sem_ = sem_open(name, O_CREAT | O_EXCL, 0666, initialValue);
    if (self->sem_ == SEM_FAILED)
        return false;
    self->isOwner_ = true;
    self->name_ = sInitCharArray(name);
    return true;
}

bool semOpen(Semaphore *const self, const char *const name)
{
    self->sem_ = sem_open(name, 0);
    self->isOwner_ = false;
    if (self->sem_ == SEM_FAILED)
        return false;
    self->name_ = sInitCharArray(name);
    return true;
}

void semClose(Semaphore *const self)
{
    if (self->sem_ != SEM_FAILED)
        sem_close(self->sem_);
    self->sem_ = SEM_FAILED;
    if (!self->isOwner_) // имя нужно только владельцу - для sem_unlink
        sFree(&self->name_);
}

void semRemove(Semaphore *const self)
{
    semClose(self);
    // Имя исчезает сразу, сам объект - когда его закроют все процессы
    if (self->isOwner_ && !sIsEmpty(&self->name_))
        sem_unlink(sCStr(&self->name_));
    self->isOwner_ = false;
    sFree(&self->name_);
}

bool semLock(const Semaphore *const self)
{
    if (self->sem_ == SEM_FAILED)
        return false;
    int res;
    do
        res = sem_wait(self->sem_);
    while (res < 0 && errno == EINTR);
    return res == 0;
}

bool semUnlock(const Semaphore *const self)
{
    return self->sem_ != SEM_FAILED && sem_post(self->sem_) == 0;
}
