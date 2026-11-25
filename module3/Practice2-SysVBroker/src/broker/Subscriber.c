#include <stdio.h>
#include <unistd.h>

#include <broker/Command.h>
#include <broker/Subscriber.h>
#include <utils/StopSignal.h>

// private:

static bool subSendForAllTopics(const Subscriber *const self, const CommandType type, const bool wait)
{
    bool ok = true;
    for (size_t i = 0; i < self->topics_.size; ++i)
    {
        Command cmd = cmdInit(type, self->pid_, sCStr(daGetAt(&self->topics_, i)), NULL);
        String  text = cmdFormat(&cmd);
        ok = mqSend(&self->queue_, BROKER_TYPE, &text, wait) == MqResultOk && ok;
        sFree(&text);
        cmdFree(&cmd);
    }
    return ok;
}

static void subPrint(const String *const text)
{
    Command cmd;
    if (cmdParse(&cmd, text) && cmd.type == CommandTypeSend)
        printf("Подписчик %d: [%s] от %d: %s\n", (int)getpid(), sCStr(&cmd.topic), (int)cmd.pid, sCStr(&cmd.payload));
    else
        printf("Подписчик %d: непонятное сообщение '%s'\n", (int)getpid(), sCStr(text));
    cmdFree(&cmd);
}

// public:

Subscriber subInit()
{
    Subscriber res;
    res.queue_ = mqInit();
    res.topics_ = daInitType(String, sFreeVoid);
    res.pid_ = getpid();
    return res;
}

void subFree(Subscriber *const self)
{
    if (self)
        daFree(&self->topics_);
}

bool subAddTopic(Subscriber *const self, const char *const topic)
{
    if (!cmdIsValidTopic(topic))
    {
        fprintf(stderr, "Некорректная тема '%s' (пустая или содержит запятую)\n", topic);
        return false;
    }
    String str = sInitCharArray(topic);
    daPushBack(&self->topics_, &str);
    return true;
}

bool subStart(Subscriber *const self)
{
    key_t key = mqDefaultKey();
    if (key == -1 || !mqOpen(&self->queue_, key))
    {
        fprintf(stderr, "Очередь не найдена: брокер не запущен\n");
        return false;
    }
    if (!subSendForAllTopics(self, CommandTypeSubscribe, true))
    {
        fprintf(stderr, "Не удалось отправить подписку\n");
        return false;
    }
    printf("Подписчик %d: подписан на %zu тем(ы)\n", (int)self->pid_, self->topics_.size);
    return true;
}

void subRun(Subscriber *const self)
{
    while (!ssIsRequested())
    {
        String   text = sInitEmpty();
        MqResult result = mqReceive(&self->queue_, self->pid_, &text, NULL, true);
        if (result == MqResultOk)
            subPrint(&text);
        sFree(&text);

        if (result == MqResultGone || result == MqResultError)
        {
            printf("Подписчик %d: очередь стала недоступна\n", (int)self->pid_);
            return;
        }
    }
    printf("Подписчик %d: получен сигнал завершения\n", (int)self->pid_);
}

void subStop(Subscriber *const self)
{
    if (mqIsAlive(&self->queue_))
        subSendForAllTopics(self, CommandTypeUnsubscribe, false);
}
