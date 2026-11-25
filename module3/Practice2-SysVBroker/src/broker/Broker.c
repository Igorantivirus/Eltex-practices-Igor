#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

#include <broker/Broker.h>
#include <broker/Command.h>
#include <utils/StopSignal.h>

// private:

#define BROKER_POLL_MS 100

static void subscriptionFree(void *ptr)
{
    sFree(&((Subscription *)ptr)->topic);
}

static void sleepMs(const long ms)
{
    struct timespec ts = {.tv_sec = ms / 1000, .tv_nsec = (ms % 1000) * 1000000L};
    nanosleep(&ts, NULL);
}

static bool isProcessAlive(const pid_t pid)
{
    return kill(pid, 0) == 0 || errno != ESRCH;
}

// ----- Подписчики ----- //

static long brFindSubscription(const Broker *const self, const pid_t pid, const String *const topic)
{
    for (size_t i = 0; i < self->subscriptions_.size; ++i)
    {
        const Subscription *sub = daGetAt(&self->subscriptions_, i);
        if (sub->pid == pid && sCompare(&sub->topic, topic) == 0)
            return (long)i;
    }
    return -1;
}

static void brSubscribe(Broker *const self, const Command *const cmd)
{
    if (brFindSubscription(self, cmd->pid, &cmd->topic) >= 0)
        return;
    Subscription sub = {.pid = cmd->pid, .topic = sInitString(&cmd->topic)};
    daPushBack(&self->subscriptions_, &sub);
    printf("Брокер: %d подписался на '%s'\n", (int)cmd->pid, sCStr(&cmd->topic));
}

static void brUnsubscribe(Broker *const self, const Command *const cmd)
{
    long index = brFindSubscription(self, cmd->pid, &cmd->topic);
    if (index < 0)
        return;
    daRemove(&self->subscriptions_, (size_t)index);
    printf("Брокер: %d отписался от '%s'\n", (int)cmd->pid, sCStr(&cmd->topic));
}

static void brRemoveSubscriber(Broker *const self, const pid_t pid)
{
    for (size_t i = self->subscriptions_.size; i-- > 0;)
        if (((Subscription *)daGetAt(&self->subscriptions_, i))->pid == pid)
            daRemove(&self->subscriptions_, i);
    printf("Брокер: подписчик %d больше не существует, подписки удалены\n", (int)pid);
}

// ----- Издатели ----- //

static long brFindPublisher(const Broker *const self, const pid_t pid)
{
    for (size_t i = 0; i < self->publishers_.size; ++i)
        if (*(pid_t *)daGetAt(&self->publishers_, i) == pid)
            return (long)i;
    return -1;
}

static void brAddPublisher(Broker *const self, const pid_t pid)
{
    if (brFindPublisher(self, pid) >= 0)
        return;
    daPushBack(&self->publishers_, (void *)&pid);
    printf("Брокер: зарегистрирован издатель %d\n", (int)pid);
}

static void brRemovePublisher(Broker *const self, const pid_t pid)
{
    long index = brFindPublisher(self, pid);
    if (index < 0)
        return;
    daRemove(&self->publishers_, (size_t)index);
    printf("Брокер: издатель %d завершился\n", (int)pid);
}

// ----- Пересылка ----- //

// Подписчики, которые завершились без unsubscribe (например, по kill -9)
static void brPruneDeadSubscribers(Broker *const self)
{
    for (size_t i = self->subscriptions_.size; i-- > 0;)
    {
        if (i >= self->subscriptions_.size) // brRemoveSubscriber мог удалить несколько элементов
            continue;
        pid_t pid = ((Subscription *)daGetAt(&self->subscriptions_, i))->pid;
        if (!isProcessAlive(pid))
            brRemoveSubscriber(self, pid);
    }
}

static void brForward(Broker *const self, const Command *const cmd, const String *const text)
{
    brAddPublisher(self, cmd->pid);
    brPruneDeadSubscribers(self);

    unsigned delivered = 0;
    for (size_t i = 0; i < self->subscriptions_.size; ++i)
    {
        const Subscription *sub = daGetAt(&self->subscriptions_, i);
        if (sCompare(&sub->topic, &cmd->topic) != 0)
            continue;
        // IPC_NOWAIT: зависший подписчик не должен блокировать брокера
        if (mqSend(&self->queue_, sub->pid, text, false) == MqResultOk)
            ++delivered;
        else
            fprintf(stderr, "Брокер: не удалось доставить сообщение подписчику %d\n", (int)sub->pid);
    }
    printf("Брокер: [%s] от %d -> подписчиков: %u\n", sCStr(&cmd->topic), (int)cmd->pid, delivered);
}

static void brHandle(Broker *const self, const String *const text, const bool shuttingDown)
{
    Command cmd;
    if (!cmdParse(&cmd, text))
    {
        fprintf(stderr, "Брокер: некорректное сообщение '%s'\n", sCStr(text));
        return;
    }
    switch (cmd.type)
    {
    case CommandTypeSend:
        if (!shuttingDown) // при завершении в очередь больше ничего не рассылаем
            brForward(self, &cmd, text);
        break;
    case CommandTypeSubscribe:
        if (!shuttingDown)
            brSubscribe(self, &cmd);
        break;
    case CommandTypeUnsubscribe:
        brUnsubscribe(self, &cmd);
        break;
    case CommandTypePublish:
        if (!shuttingDown)
            brAddPublisher(self, cmd.pid);
        break;
    case CommandTypeUnpublish:
        brRemovePublisher(self, cmd.pid);
        break;
    }
    cmdFree(&cmd);
}

// Каждому процессу (подписчику и издателю) - ровно один SIGINT
static void brNotifyAll(const Broker *const self)
{
    DynamicArray notified = daInitType(pid_t, NULL);
    for (size_t i = 0; i < self->subscriptions_.size + self->publishers_.size; ++i)
    {
        pid_t pid = i < self->subscriptions_.size
                        ? ((Subscription *)daGetAt(&self->subscriptions_, i))->pid
                        : *(pid_t *)daGetAt(&self->publishers_, i - self->subscriptions_.size);
        bool  already = false;
        for (size_t j = 0; j < notified.size && !already; ++j)
            already = *(pid_t *)daGetAt(&notified, j) == pid;
        if (already)
            continue;
        daPushBack(&notified, &pid);
        if (kill(pid, SIGINT) == 0)
            printf("Брокер: SIGINT -> %d\n", (int)pid);
    }
    daFree(&notified);
}

// public:

Broker brInit(const unsigned shutdownTimeoutSec)
{
    Broker res;
    res.queue_ = mqInit();
    res.subscriptions_ = daInitType(Subscription, subscriptionFree);
    res.publishers_ = daInitType(pid_t, NULL);
    res.shutdownTimeoutSec = shutdownTimeoutSec;
    return res;
}

void brFree(Broker *const self)
{
    if (!self)
        return;
    daFree(&self->subscriptions_);
    daFree(&self->publishers_);
}

bool brStart(Broker *const self)
{
    key_t key = mqDefaultKey();
    if (key == -1)
    {
        perror("ftok");
        return false;
    }
    if (mqCreateExclusive(&self->queue_, key))
    {
        printf("Брокер: запущен (pid %d), очередь создана\n", (int)getpid());
        return true;
    }
    if (errno == EEXIST)
        fprintf(stderr, "Брокер уже запущен (очередь сообщений существует). Завершение.\n");
    else
        perror("msgget");
    return false;
}

void brRun(Broker *const self)
{
    while (!ssIsRequested())
    {
        String   text = sInitEmpty();
        MqResult result = mqReceive(&self->queue_, BROKER_TYPE, &text, NULL, true);
        if (result == MqResultOk)
            brHandle(self, &text, false);
        sFree(&text);

        if (result == MqResultGone || result == MqResultError)
        {
            fprintf(stderr, "Брокер: очередь стала недоступна\n");
            return;
        }
    }
}

void brShutdown(Broker *const self)
{
    printf("Брокер: завершение работы, уведомляем процессы\n");
    brNotifyAll(self);

    // Ждём, пока все отпишутся и очередь опустеет, но не дольше таймаута.
    // Читаем сообщения любого типа: рассылки больше не будет, нужны только unsubscribe/unpublish.
    const long totalMs = (long)self->shutdownTimeoutSec * 1000;
    for (long waited = 0; waited < totalMs; waited += BROKER_POLL_MS)
    {
        String text = sInitEmpty();
        while (mqReceive(&self->queue_, 0, &text, NULL, false) == MqResultOk)
        {
            brHandle(self, &text, true);
            sFree(&text);
        }
        size_t count = 0;
        if (!mqCount(&self->queue_, &count))
            break; // очередь уже удалена
        if (count == 0 && self->subscriptions_.size == 0 && self->publishers_.size == 0)
        {
            printf("Брокер: очередь освобождена\n");
            break;
        }
        sleepMs(BROKER_POLL_MS);
    }
    if (self->subscriptions_.size != 0 || self->publishers_.size != 0)
        printf("Брокер: таймаут ожидания, часть процессов не ответила\n");

    mqRemove(&self->queue_);
    printf("Брокер: очередь удалена\n");
}
