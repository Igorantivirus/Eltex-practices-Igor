#include <driver/Driver.h>

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#include <sys/select.h>

#include <protocol/TaxiMessage.h>

// private:

typedef enum
{
    DriverStepContinue,
    DriverStepStop
} DriverStep;

static DriverStep drvReply(const Driver *const self, const TaxiMessageType type, const uint32_t seconds)
{
    TaxiMessage reply = tmMake(type, seconds);
    return tmSend(&reply, &self->channel_) == IpcResultOk ? DriverStepContinue : DriverStepStop;
}

static DriverStep drvHandleSendTask(Driver *const self, const uint32_t seconds)
{
    if (ttIsRunning(&self->timer_))
        return drvReply(self, TaxiMessageTypeBusy, ttRemainingSeconds(&self->timer_));
    if (!ttStart(&self->timer_, seconds))
    {
        perror("timerfd_settime");
        return drvReply(self, TaxiMessageTypeAvailable, 0);
    }
    self->taskSeconds_ = seconds;
    return drvReply(self, TaxiMessageTypeTaskAccepted, seconds);
}

static DriverStep drvHandleCommand(Driver *const self)
{
    TaxiMessage command;
    if (tmReceive(&command, &self->channel_) != IpcResultOk)
        return DriverStepStop; // опорный пункт закрыл канал

    switch (tmType(&command))
    {
    case TaxiMessageTypeSendTask:
        return drvHandleSendTask(self, command.seconds);
    case TaxiMessageTypeGetStatus:
        if (ttIsRunning(&self->timer_))
            return drvReply(self, TaxiMessageTypeBusy, ttRemainingSeconds(&self->timer_));
        return drvReply(self, TaxiMessageTypeAvailable, 0);
    case TaxiMessageTypeShutdown:
        return DriverStepStop;
    default:
        return DriverStepContinue; // ответы водителю не приходят - игнорируем
    }
}

static DriverStep drvHandleTimer(const Driver *const self)
{
    ttAcknowledge(&self->timer_);
    return drvReply(self, TaxiMessageTypeTaskFinished, self->taskSeconds_);
}

// public:

Driver drvInit(const IpcChannel channel)
{
    Driver res;
    res.channel_ = channel;
    res.timer_ = ttInit();
    res.taskSeconds_ = 0;
    return res;
}

int drvRun(Driver *const self)
{
    if (!ttCreate(&self->timer_))
        return EXIT_FAILURE;

    const int channelFd = icReadFd(&self->channel_);
    const int timerFd = ttFd(&self->timer_);
    const int maxFd = channelFd > timerFd ? channelFd : timerFd;

    DriverStep step = DriverStepContinue;
    while (step == DriverStepContinue)
    {
        fd_set readSet;
        FD_ZERO(&readSet);
        FD_SET(channelFd, &readSet);
        FD_SET(timerFd, &readSet);

        // Без таймаута: процесс спит, пока не придёт команда или не истечёт задача
        if (select(maxFd + 1, &readSet, NULL, NULL, NULL) < 0)
        {
            if (errno == EINTR)
                continue;
            perror("select");
            return EXIT_FAILURE;
        }
        if (FD_ISSET(timerFd, &readSet))
            step = drvHandleTimer(self);
        if (step == DriverStepContinue && FD_ISSET(channelFd, &readSet))
            step = drvHandleCommand(self);
    }
    return EXIT_SUCCESS;
}

void drvFree(Driver *const self)
{
    ttClose(&self->timer_);
    icClose(&self->channel_);
}
