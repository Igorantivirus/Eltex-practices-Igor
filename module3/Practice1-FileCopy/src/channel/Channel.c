#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <channel/Channel.h>

// private:

#define CH_DOWN 0
#define CH_UP 1
#define CH_READ_END 0
#define CH_WRITE_END 1

static void closeFd(int *const fd)
{
    if (*fd >= 0)
        close(*fd);
    *fd = -1;
}

static bool makeFifo(const String *const path)
{
    if (mkfifo(sCStr(path), 0600) == 0)
        return true;
    if (errno != EEXIST)
    {
        fprintf(stderr, "Не удалось создать канал '%s': %s\n", sCStr(path), strerror(errno));
        return false;
    }
    // Файл уже есть: подойдёт, только если это действительно FIFO (остался от прошлого запуска)
    struct stat st;
    if (stat(sCStr(path), &st) == 0 && S_ISFIFO(st.st_mode))
        return true;
    fprintf(stderr, "Файл '%s' уже существует и не является каналом\n", sCStr(path));
    return false;
}

static int openFifo(const String *const path, const int flags)
{
    int fd;
    do
        fd = open(sCStr(path), flags);
    while (fd < 0 && errno == EINTR);
    if (fd < 0)
        fprintf(stderr, "Не удалось открыть канал '%s': %s\n", sCStr(path), strerror(errno));
    return fd;
}

static void closePipes(Channel *const self)
{
    for (int i = 0; i < 2; ++i)
        for (int j = 0; j < 2; ++j)
            closeFd(&self->pipes_[i][j]);
}

// public:

Channel chInit()
{
    Channel res;
    res.readFd_ = res.writeFd_ = -1;
    for (int i = 0; i < 2; ++i)
        res.pipes_[i][0] = res.pipes_[i][1] = -1;
    res.downPath_ = sInitEmpty();
    res.upPath_ = sInitEmpty();
    res.isNamed_ = false;
    res.isOwner_ = false;
    return res;
}

bool chCreate(Channel *const self, const char *const name)
{
    if (!self)
        return false;
    self->isOwner_ = true;
    self->isNamed_ = (name != NULL);

    if (!self->isNamed_)
    {
        if (pipe(self->pipes_[CH_DOWN]) == 0 && pipe(self->pipes_[CH_UP]) == 0)
            return true;
        perror("pipe");
        closePipes(self);
        return false;
    }

    self->downPath_ = sInitFormat("%s_down", name);
    self->upPath_ = sInitFormat("%s_up", name);
    if (makeFifo(&self->downPath_) && makeFifo(&self->upPath_))
        return true;
    unlink(sCStr(&self->downPath_));
    return false;
}

bool chOpenParentSide(Channel *const self)
{
    if (!self)
        return false;
    if (!self->isNamed_)
    {
        self->writeFd_ = self->pipes_[CH_DOWN][CH_WRITE_END];
        self->readFd_ = self->pipes_[CH_UP][CH_READ_END];
        self->pipes_[CH_DOWN][CH_WRITE_END] = self->pipes_[CH_UP][CH_READ_END] = -1;
        closePipes(self); // ненужные родителю концы
        return true;
    }
    // Порядок открытия совпадает у обеих сторон (сначала down, потом up),
    // поэтому блокирующие open() не приводят к взаимной блокировке.
    self->writeFd_ = openFifo(&self->downPath_, O_WRONLY);
    if (self->writeFd_ < 0)
        return false;
    self->readFd_ = openFifo(&self->upPath_, O_RDONLY);
    return self->readFd_ >= 0;
}

bool chOpenChildSide(Channel *const self)
{
    if (!self)
        return false;
    self->isOwner_ = false; // потомок FIFO не удаляет
    if (!self->isNamed_)
    {
        self->readFd_ = self->pipes_[CH_DOWN][CH_READ_END];
        self->writeFd_ = self->pipes_[CH_UP][CH_WRITE_END];
        self->pipes_[CH_DOWN][CH_READ_END] = self->pipes_[CH_UP][CH_WRITE_END] = -1;
        closePipes(self);
        return true;
    }
    self->readFd_ = openFifo(&self->downPath_, O_RDONLY);
    if (self->readFd_ < 0)
        return false;
    self->writeFd_ = openFifo(&self->upPath_, O_WRONLY);
    return self->writeFd_ >= 0;
}

bool chWrite(const Channel *const self, const void *const data, const size_t size)
{
    if (!self || self->writeFd_ < 0)
        return false;
    const char *ptr = data;
    size_t      left = size;
    while (left > 0)
    {
        ssize_t written = write(self->writeFd_, ptr, left);
        if (written < 0)
        {
            if (errno == EINTR)
                continue;
            return false;
        }
        ptr += written;
        left -= (size_t)written;
    }
    return true;
}

bool chRead(const Channel *const self, void *const data, const size_t size)
{
    if (!self || self->readFd_ < 0)
        return false;
    char  *ptr = data;
    size_t left = size;
    while (left > 0)
    {
        ssize_t got = read(self->readFd_, ptr, left);
        if (got < 0 && errno == EINTR)
            continue;
        if (got <= 0) // ошибка или другая сторона закрыла канал
            return false;
        ptr += got;
        left -= (size_t)got;
    }
    return true;
}

bool chIsNamed(const Channel *const self)
{
    return self && self->isNamed_;
}

void chClose(Channel *const self)
{
    if (!self)
        return;
    closeFd(&self->readFd_);
    closeFd(&self->writeFd_);
    closePipes(self);
}

void chDestroy(Channel *const self)
{
    if (!self)
        return;
    chClose(self);
    if (self->isNamed_ && self->isOwner_)
    {
        unlink(sCStr(&self->downPath_));
        unlink(sCStr(&self->upPath_));
    }
    sFree(&self->downPath_);
    sFree(&self->upPath_);
}
