#include <sys/ipc.h>
#include <sys/shm.h>

#include <ipc/SharedMemory.h>

// private:

static bool shmAttach(SharedMemory *const self)
{
    void *ptr = shmat(self->id_, NULL, 0);
    if (ptr == (void *)-1)
        return false;
    self->base_ = ptr;
    return true;
}

// public:

SharedMemory shmInit()
{
    SharedMemory res;
    res.id_ = -1;
    res.base_ = NULL;
    res.size_ = 0;
    res.isOwner_ = false;
    return res;
}

bool shmCreate(SharedMemory *const self, const key_t key, const size_t size)
{
    self->id_ = shmget(key, size, IPC_CREAT | IPC_EXCL | 0666);
    if (self->id_ < 0)
        return false;
    self->isOwner_ = true;
    self->size_ = size;
    return shmAttach(self);
}

bool shmOpen(SharedMemory *const self, const key_t key)
{
    self->id_ = shmget(key, 0, 0);
    self->isOwner_ = false;
    struct shmid_ds info;
    if (self->id_ < 0 || shmctl(self->id_, IPC_STAT, &info) != 0)
        return false;
    self->size_ = info.shm_segsz;
    return shmAttach(self);
}

void shmDetach(SharedMemory *const self)
{
    if (!self || !self->base_)
        return;
    shmdt(self->base_);
    self->base_ = NULL;
}

bool shmRemove(SharedMemory *const self)
{
    if (!self || self->id_ < 0 || !self->isOwner_)
        return false;
    shmDetach(self);
    bool ok = shmctl(self->id_, IPC_RMID, NULL) == 0; // удалится после отключения всех процессов
    self->id_ = -1;
    self->isOwner_ = false;
    return ok;
}

bool shmAttachedCount(const SharedMemory *const self, size_t *const count)
{
    struct shmid_ds info;
    if (!self || self->id_ < 0 || shmctl(self->id_, IPC_STAT, &info) != 0)
        return false;
    *count = (size_t)info.shm_nattch;
    return true;
}

void *shmBase(const SharedMemory *const self)
{
    return self->base_;
}

size_t shmSize(const SharedMemory *const self)
{
    return self->size_;
}
