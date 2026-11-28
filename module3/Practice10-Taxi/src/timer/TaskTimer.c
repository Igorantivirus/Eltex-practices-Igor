#include <timer/TaskTimer.h>

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include <sys/timerfd.h>
#include <unistd.h>

// private:

static bool ttGetValue(const TaskTimer *const self, struct timespec *const value)
{
    struct itimerspec current;
    if (timerfd_gettime(self->fd_, &current) != 0)
        return false;
    *value = current.it_value; // 0 - таймер не взведён (или уже сработал)
    return true;
}

// public:

TaskTimer ttInit()
{
    TaskTimer res;
    res.fd_ = -1;
    return res;
}

bool ttCreate(TaskTimer *const self)
{
    // CLOCK_MONOTONIC не прыгает при переводе системных часов
    self->fd_ = timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC);
    if (self->fd_ < 0)
        perror("timerfd_create");
    return self->fd_ >= 0;
}

void ttClose(TaskTimer *const self)
{
    if (self->fd_ >= 0)
        close(self->fd_);
    self->fd_ = -1;
}

bool ttStart(const TaskTimer *const self, const uint32_t seconds)
{
    struct itimerspec spec;
    memset(&spec, 0, sizeof(spec)); // it_interval = 0: однократный
    spec.it_value.tv_sec = (time_t)seconds;
    return timerfd_settime(self->fd_, 0, &spec, NULL) == 0;
}

bool ttIsRunning(const TaskTimer *const self)
{
    struct timespec value;
    return ttGetValue(self, &value) && (value.tv_sec != 0 || value.tv_nsec != 0);
}

uint32_t ttRemainingSeconds(const TaskTimer *const self)
{
    struct timespec value;
    if (!ttGetValue(self, &value))
        return 0;
    return (uint32_t)value.tv_sec + (value.tv_nsec > 0 ? 1u : 0u);
}

void ttAcknowledge(const TaskTimer *const self)
{
    uint64_t expirations = 0;
    ssize_t  got;
    do
        got = read(self->fd_, &expirations, sizeof(expirations));
    while (got < 0 && errno == EINTR);
}

int ttFd(const TaskTimer *const self)
{
    return self->fd_;
}
