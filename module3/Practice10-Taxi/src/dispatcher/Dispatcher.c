#include <dispatcher/Dispatcher.h>

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>

#include <sys/wait.h>
#include <unistd.h>

#include <dispatcher/DriverHandle.h>
#include <driver/Driver.h>
#include <ipc/IpcChannelPair.h>
#include <protocol/TaxiMessage.h>

// private:

#define REPLY_TIMEOUT_SEC 2

static DriverHandle *dspAt(const Dispatcher *const self, const size_t index)
{
    return daGetAt(&self->drivers_, index);
}

static long dspFind(const Dispatcher *const self, const pid_t pid)
{
    for (size_t i = 0; i < self->drivers_.size; ++i)
        if (dspAt(self, i)->pid == pid)
            return (long)i;
    return -1;
}

static void dspRemove(Dispatcher *const self, const size_t index)
{
    const pid_t pid = dspAt(self, index)->pid;
    daRemove(&self->drivers_, index); // dhFreeVoid закроет канал
    waitpid(pid, NULL, 0);            // забрать статус, чтобы не осталось зомби
}

// ----- Процесс-водитель ----- //

static void setSignalsBlocked(const bool blocked)
{
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGINT);
    sigaddset(&set, SIGTERM);
    sigprocmask(blocked ? SIG_BLOCK : SIG_UNBLOCK, &set, NULL);
}

static int runDriverProcess(Dispatcher *const inherited, IpcChannelPair *const pair)
{
    // Ctrl+C приходит всей группе процессов: водителей завершает опорный пункт.
    // Обработчики родителя унаследованы - возвращаем SIGTERM действие по умолчанию.
    signal(SIGINT, SIG_IGN);
    signal(SIGTERM, SIG_DFL);
    setSignalsBlocked(false);

    // Каналы к другим водителям, унаследованные через fork, этому процессу не нужны.
    // Если их не закрыть, опорный пункт не увидит EOF, когда другой водитель завершится.
    daFree(&inherited->drivers_);

    Driver driver = drvInit(icpTakeChildSide(pair));
    int    code = drvRun(&driver);
    drvFree(&driver);
    return code;
}

// ----- Запрос-ответ ----- //

static void dspPrintNotification(const pid_t pid, const TaxiMessage *const message)
{
    printf("\n*** Водитель %d выполнил задачу (%u с) и снова Available\n", (int)pid, message->seconds);
}

// Отправляет команду и ждёт ответ. Уведомления о завершении задач, пришедшие
// раньше ответа, печатаются по ходу. false - водитель недоступен (и удалён из списка).
static bool dspRequest(Dispatcher *const self, const size_t index, const TaxiMessage *const request, TaxiMessage *const reply)
{
    DriverHandle *driver = dspAt(self, index);
    const pid_t   pid = driver->pid;
    IpcResult     result = tmSend(request, &driver->channel);

    while (result == IpcResultOk)
    {
        fd_set set;
        FD_ZERO(&set);
        FD_SET(icReadFd(&driver->channel), &set);
        struct timeval timeout = {.tv_sec = REPLY_TIMEOUT_SEC, .tv_usec = 0};
        int            ready = select(icReadFd(&driver->channel) + 1, &set, NULL, NULL, &timeout);
        if (ready < 0 && errno == EINTR)
            continue;
        if (ready <= 0)
        {
            result = IpcResultError;
            break;
        }
        result = tmReceive(reply, &driver->channel);
        if (result == IpcResultOk && tmType(reply) == TaxiMessageTypeTaskFinished)
        {
            dspPrintNotification(pid, reply);
            continue;
        }
        if (result == IpcResultOk)
            return true;
    }
    printf("Водитель %d не отвечает и удалён из списка\n", (int)pid);
    dspRemove(self, index);
    return false;
}

static long dspFindOrReport(const Dispatcher *const self, const pid_t pid)
{
    long index = dspFind(self, pid);
    if (index < 0)
        printf("Водитель %d не найден (см. get_drivers)\n", (int)pid);
    return index;
}

static void printStatusLine(const pid_t pid, const TaxiMessage *const status)
{
    if (tmType(status) == TaxiMessageTypeBusy)
        printf("%-8d Busy %u\n", (int)pid, status->seconds);
    else
        printf("%-8d Available\n", (int)pid);
}

// public:

Dispatcher dspInit()
{
    Dispatcher res;
    res.drivers_ = daInitType(DriverHandle, dhFreeVoid);
    return res;
}

void dspFree(Dispatcher *const self)
{
    TaxiMessage shutdown = tmMake(TaxiMessageTypeShutdown, 0);
    for (size_t i = 0; i < self->drivers_.size; ++i)
        tmSend(&shutdown, &dspAt(self, i)->channel);
    while (self->drivers_.size > 0)
        dspRemove(self, self->drivers_.size - 1);
    daFree(&self->drivers_);
}

pid_t dspCreateDriver(Dispatcher *const self)
{
    IpcChannelPair pair = icpInit();
    if (!icpCreate(&pair))
        return -1;

    fflush(stdout);
    setSignalsBlocked(true); // пока потомок не настроил сигналы, они подождут
    pid_t pid = fork();
    if (pid < 0)
    {
        perror("fork");
        setSignalsBlocked(false);
        icpClose(&pair);
        return -1;
    }
    if (pid == 0)
        _exit(runDriverProcess(self, &pair));

    setSignalsBlocked(false);
    DriverHandle driver = dhMake(pid, icpTakeParentSide(&pair));
    daPushBack(&self->drivers_, &driver);
    printf("Создан водитель %d\n", (int)pid);
    return pid;
}

void dspSendTask(Dispatcher *const self, const pid_t pid, const uint32_t seconds)
{
    long index = dspFindOrReport(self, pid);
    if (index < 0)
        return;
    TaxiMessage request = tmMake(TaxiMessageTypeSendTask, seconds);
    TaxiMessage reply;
    if (!dspRequest(self, (size_t)index, &request, &reply))
        return;
    if (tmType(&reply) == TaxiMessageTypeBusy)
        printf("Ошибка: водитель %d Busy %u\n", (int)pid, reply.seconds);
    else if (tmType(&reply) == TaxiMessageTypeTaskAccepted)
        printf("Водитель %d принял задачу на %u с\n", (int)pid, reply.seconds);
    else
        printf("Водитель %d не смог принять задачу\n", (int)pid);
}

void dspPrintStatus(Dispatcher *const self, const pid_t pid)
{
    long index = dspFindOrReport(self, pid);
    if (index < 0)
        return;
    TaxiMessage request = tmMake(TaxiMessageTypeGetStatus, 0);
    TaxiMessage reply;
    if (dspRequest(self, (size_t)index, &request, &reply))
        printStatusLine(pid, &reply);
}

void dspPrintDrivers(Dispatcher *const self)
{
    if (self->drivers_.size == 0)
    {
        printf("Водителей нет (create_driver)\n");
        return;
    }
    printf("%-8s Статус\n", "PID");
    TaxiMessage request = tmMake(TaxiMessageTypeGetStatus, 0);
    for (size_t i = 0; i < self->drivers_.size;)
    {
        const pid_t pid = dspAt(self, i)->pid;
        TaxiMessage reply;
        if (dspRequest(self, i, &request, &reply))
        {
            printStatusLine(pid, &reply);
            ++i;
        } // иначе водитель удалён, на его место сдвинулся следующий
    }
}

void dspAddToFdSet(const Dispatcher *const self, fd_set *const set, int *const maxFd)
{
    for (size_t i = 0; i < self->drivers_.size; ++i)
    {
        const int fd = icReadFd(&dspAt(self, i)->channel);
        FD_SET(fd, set);
        if (fd > *maxFd)
            *maxFd = fd;
    }
}

void dspHandleReadable(Dispatcher *const self, const fd_set *const set)
{
    for (size_t i = 0; i < self->drivers_.size;)
    {
        DriverHandle *driver = dspAt(self, i);
        if (!FD_ISSET(icReadFd(&driver->channel), set))
        {
            ++i;
            continue;
        }
        TaxiMessage message;
        if (tmReceive(&message, &driver->channel) == IpcResultOk)
        {
            if (tmType(&message) == TaxiMessageTypeTaskFinished)
                dspPrintNotification(driver->pid, &message);
            ++i;
            continue;
        }
        printf("\n*** Водитель %d завершился\n", (int)driver->pid);
        dspRemove(self, i);
    }
}
