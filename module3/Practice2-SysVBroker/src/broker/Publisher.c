#include <errno.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

#include <broker/Command.h>
#include <broker/Publisher.h>
#include <utils/StopSignal.h>

// private:

static MqResult pubSendCommand(const Publisher *const self, const CommandType type, const char *const payload, const bool wait)
{
    Command  cmd = cmdInit(type, self->pid_, sCStr(&self->topic_), payload);
    String   text = cmdFormat(&cmd);
    MqResult result = mqSend(&self->queue_, BROKER_TYPE, &text, wait);
    sFree(&text);
    cmdFree(&cmd);
    return result;
}

// true - можно продолжать
static bool pubPublish(const Publisher *const self, const char *const payload)
{
    MqResult result = pubSendCommand(self, CommandTypeSend, payload, true);
    switch (result)
    {
    case MqResultOk:
        printf("Издатель %d: [%s] отправлено: %s\n", (int)self->pid_, sCStr(&self->topic_), payload);
        return true;
    case MqResultTooLong:
        fprintf(stderr, "Издатель: сообщение слишком длинное, пропущено\n");
        return true;
    case MqResultInterrupted:
        return !ssIsRequested();
    default:
        printf("Издатель %d: очередь стала недоступна\n", (int)self->pid_);
        return false;
    }
}

static void pubRunAuto(const Publisher *const self)
{
    for (unsigned number = 1; !ssIsRequested(); ++number)
    {
        String payload = sInitFormat("автосообщение #%u", number);
        bool   ok = pubPublish(self, sCStr(&payload));
        sFree(&payload);
        if (!ok)
            return;
        struct timespec ts = {.tv_sec = self->intervalMs / 1000, .tv_nsec = (long)(self->intervalMs % 1000) * 1000000L};
        nanosleep(&ts, NULL); // прерывается сигналом
    }
}

static void pubRunInteractive(const Publisher *const self)
{
    printf("Издатель %d: вводите сообщения для темы '%s' (Ctrl+D - выход)\n", (int)self->pid_, sCStr(&self->topic_));
    while (!ssIsRequested())
    {
        String line = sInputC();
        if (ferror(stdin)) // read() прерван сигналом
        {
            sFree(&line);
            clearerr(stdin);
            continue;
        }
        bool eof = feof(stdin) && sIsEmpty(&line);
        bool ok = eof || sIsEmpty(&line) || pubPublish(self, sCStr(&line));
        sFree(&line);
        if (eof || !ok)
            return;
    }
}

// public:

Publisher pubInit(const unsigned intervalMs)
{
    Publisher res;
    res.queue_ = mqInit();
    res.topic_ = sInitEmpty();
    res.pid_ = getpid();
    res.intervalMs = intervalMs;
    return res;
}

void pubFree(Publisher *const self)
{
    if (self)
        sFree(&self->topic_);
}

bool pubSetTopic(Publisher *const self, const char *const topic)
{
    if (!cmdIsValidTopic(topic))
    {
        fprintf(stderr, "Некорректная тема '%s' (пустая или содержит запятую)\n", topic);
        return false;
    }
    sFree(&self->topic_);
    self->topic_ = sInitCharArray(topic);
    return true;
}

bool pubStart(Publisher *const self)
{
    key_t key = mqDefaultKey();
    if (key == -1 || !mqOpen(&self->queue_, key))
    {
        fprintf(stderr, "Очередь не найдена: брокер не запущен\n");
        return false;
    }
    return pubSendCommand(self, CommandTypePublish, NULL, true) == MqResultOk;
}

void pubRun(Publisher *const self)
{
    if (self->intervalMs > 0)
        pubRunAuto(self);
    else
        pubRunInteractive(self);
    if (ssIsRequested())
        printf("Издатель %d: получен сигнал завершения\n", (int)self->pid_);
}

void pubStop(Publisher *const self)
{
    if (mqIsAlive(&self->queue_))
        pubSendCommand(self, CommandTypeUnpublish, NULL, false);
}
