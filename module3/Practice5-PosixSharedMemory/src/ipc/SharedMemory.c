#include <errno.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <ipc/SharedMemory.h>

// private:

// Отображает объект в память; дескриптор после mmap больше не нужен
static bool shmMap(SharedMemory *const self, const int fd, const size_t size)
{
    void *ptr = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    if (ptr == MAP_FAILED)
        return false;
    self->base_ = ptr;
    self->size_ = size;
    return true;
}

// public:

SharedMemory shmInit()
{
    SharedMemory res;
    res.base_ = NULL;
    res.size_ = 0;
    res.name_ = sInitEmpty();
    res.isOwner_ = false;
    return res;
}

bool shmCreate(SharedMemory *const self, const char *const name, const size_t size)
{
    int fd = shm_open(name, O_RDWR | O_CREAT | O_EXCL, 0666);
    if (fd < 0)
        return false;
    self->isOwner_ = true;
    self->name_ = sInitCharArray(name);
    if (ftruncate(fd, (off_t)size) != 0) // новый объект имеет размер 0
    {
        close(fd);
        return false;
    }
    return shmMap(self, fd, size); // память заполнена нулями
}

bool shmOpen(SharedMemory *const self, const char *const name)
{
    self->isOwner_ = false;
    int fd = shm_open(name, O_RDWR, 0);
    if (fd < 0)
        return false;
    struct stat st;
    if (fstat(fd, &st) != 0 || st.st_size == 0) // производитель ещё не задал размер
    {
        close(fd);
        errno = ENOENT;
        return false;
    }
    self->name_ = sInitCharArray(name);
    return shmMap(self, fd, (size_t)st.st_size);
}

void shmDetach(SharedMemory *const self)
{
    if (self->base_)
        munmap(self->base_, self->size_);
    self->base_ = NULL;
    self->size_ = 0;
    if (!self->isOwner_) // имя нужно только владельцу - для shm_unlink
        sFree(&self->name_);
}

void shmRemove(SharedMemory *const self)
{
    shmDetach(self);
    if (self->isOwner_ && !sIsEmpty(&self->name_))
        shm_unlink(sCStr(&self->name_));
    self->isOwner_ = false;
    sFree(&self->name_);
}

void *shmBase(const SharedMemory *const self)
{
    return self->base_;
}

size_t shmSize(const SharedMemory *const self)
{
    return self->size_;
}
