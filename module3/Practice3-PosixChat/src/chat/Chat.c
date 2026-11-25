#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include <chat/Chat.h>
#include <utils/StopSignal.h>

// private:

#define CHAT_OPEN_RETRIES 20
#define CHAT_RETRY_DELAY_MS 100

static void sleepMs(const long ms)
{
    struct timespec ts = {.tv_sec = ms / 1000, .tv_nsec = (ms % 1000) * 1000000L};
    nanosleep(&ts, NULL);
}

// "room" или "/room" -> "/room_1"
static bool makeQueueName(const char *const baseName, const int index, String *const out)
{
    const char *name = baseName[0] == '/' ? baseName + 1 : baseName;
    if (name[0] == '\0' || strchr(name, '/') != NULL)
    {
        fprintf(stderr, "Некорректное имя очереди '%s' (не должно быть пустым и содержать '/')\n", baseName);
        return false;
    }
    *out = sInitFormat("/%s_%d", name, index);
    return true;
}

// Вторая сторона могла создать только первую очередь - немного подождём вторую
static bool openWithRetry(PosixQueue *const queue, const String *const name, const bool nonBlocking)
{
    for (int i = 0; i < CHAT_OPEN_RETRIES; ++i)
    {
        if (pqOpen(queue, sCStr(name), nonBlocking))
            return true;
        if (errno != ENOENT)
            break;
        sleepMs(CHAT_RETRY_DELAY_MS);
    }
    fprintf(stderr, "Не удалось открыть очередь %s: %s\n", sCStr(name), strerror(errno));
    return false;
}

static bool chatOpenQueues(Chat *const self, const String *const first, const String *const second)
{
    // Отправка неблокирующая: если собеседник не читает, мы не зависнем на mq_send
    if (pqCreate(&self->receive_, sCStr(first), false))
    {
        self->isCreator_ = true;
        if (pqCreate(&self->send_, sCStr(second), true))
            return true;
        fprintf(stderr, "Не удалось создать очередь %s: %s\n", sCStr(second), strerror(errno));
        return false;
    }
    if (errno != EEXIST)
    {
        fprintf(stderr, "Не удалось создать очередь %s: %s\n", sCStr(first), strerror(errno));
        return false;
    }
    // Очереди уже созданы другой стороной - роли меняются местами
    self->isCreator_ = false;
    return openWithRetry(&self->send_, first, true) && openWithRetry(&self->receive_, second, false);
}

static void setChatSignalsBlocked(const bool blocked)
{
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGINT);
    sigaddset(&set, SIGTERM);
    sigaddset(&set, SIGCHLD);
    sigprocmask(blocked ? SIG_BLOCK : SIG_UNBLOCK, &set, NULL);
}

static void unblockChatSignals()
{
    setChatSignalsBlocked(false);
}

// ===== Дочерний процесс: приём сообщений ===== //
static int runReceiverProcess(Chat *const self)
{
    // SIGTERM оставляем по умолчанию: этим сигналом родитель нас завершает
    signal(SIGINT, SIG_IGN); // Ctrl+C обрабатывает родитель: он уведомит собеседника и завершит нас
    unblockChatSignals();
    pqClose(&self->send_);

    while (true)
    {
        String   text = sInitEmpty();
        unsigned priority = 0;
        PqResult result = pqReceive(&self->receive_, &text, &priority);
        if (result == PqResultInterrupted)
            continue;
        if (result != PqResultOk)
        {
            perror("Ошибка приёма");
            return EXIT_FAILURE;
        }

        bool finished = priority == CHAT_PRIORITY_END;
        if (finished)
            printf("*** Собеседник завершил работу ***\n");
        else
            printf("<< %s\n", sCStr(&text));
        sFree(&text);
        if (finished)
            return EXIT_SUCCESS;
    }
}

// ===== Родительский процесс: ввод и отправка ===== //
static void chatSend(const Chat *const self, const String *const text, const unsigned priority)
{
    switch (pqSend(&self->send_, text, priority))
    {
    case PqResultOk:
        break;
    case PqResultFull:
        fprintf(stderr, "Очередь собеседника переполнена - сообщение не отправлено\n");
        break;
    case PqResultTooLong:
        fprintf(stderr, "Сообщение длиннее %d байт - не отправлено\n", PQ_MESSAGE_SIZE);
        break;
    default:
        perror("Ошибка отправки");
    }
}

// Возвращает true, если пользователь сам решил выйти (а не собеседник ушёл)
static bool chatInputLoop(const Chat *const self)
{
    while (!ssIsRequested())
    {
        String line = sInputC();
        if (ferror(stdin)) // read() прерван сигналом (SIGINT или SIGCHLD)
        {
            clearerr(stdin);
            sFree(&line);
            continue;
        }
        bool exitRequested = (feof(stdin) && sIsEmpty(&line)) || sCompareChars(&line, CHAT_EXIT_COMMAND) == 0;
        if (!exitRequested && !sIsEmpty(&line))
            chatSend(self, &line, CHAT_PRIORITY_TEXT);
        sFree(&line);
        if (exitRequested)
            return true;
    }
    return false;
}

static bool isChildAlive(const pid_t child)
{
    return waitpid(child, NULL, WNOHANG) == 0;
}

static int runSenderProcess(Chat *const self, const pid_t receiver)
{
    // SIGINT/SIGTERM - пользователь выходит, SIGCHLD - приёмник завершился (собеседник ушёл).
    // Обработчики ставятся только в родителе: потомок, унаследовав их, перестал бы
    // реагировать на SIGTERM. Пришедшие за время fork сигналы доставятся после разблокировки.
    ssInstallDefault();
    ssInstall(SIGCHLD);
    unblockChatSignals();

    pqClose(&self->receive_);
    printf("Чат запущен (%s). Пишите сообщения, %s или Ctrl+D - выход\n",
           self->isCreator_ ? "очереди созданы" : "подключение к существующим очередям", CHAT_EXIT_COMMAND);

    chatInputLoop(self);

    // Если приёмник ещё жив, значит собеседник не уходил - уведомляем его.
    if (isChildAlive(receiver))
    {
        String bye = sInitCharArray("bye");
        chatSend(self, &bye, CHAT_PRIORITY_END);
        sFree(&bye);
        kill(receiver, SIGTERM);
    }
    waitpid(receiver, NULL, 0);
    printf("Чат завершён%s\n", self->isCreator_ ? ", очереди удалены" : "");
    return EXIT_SUCCESS;
}

// public:

Chat chatInit()
{
    Chat res;
    res.receive_ = pqInit();
    res.send_ = pqInit();
    res.isCreator_ = false;
    return res;
}

bool chatOpen(Chat *const self, const char *const baseName)
{
    String first = sInitEmpty(), second = sInitEmpty();
    bool   ok = makeQueueName(baseName, 1, &first) && makeQueueName(baseName, 2, &second) && chatOpenQueues(self, &first, &second);
    sFree(&first);
    sFree(&second);
    return ok;
}

int chatRun(Chat *const self)
{
    fflush(stdout);
    setChatSignalsBlocked(true); // до установки обработчиков сигналы подождут

    pid_t pid = fork();
    if (pid < 0)
    {
        perror("fork");
        unblockChatSignals();
        return EXIT_FAILURE;
    }
    if (pid == 0)
    {
        self->isCreator_ = false; // очереди удаляет только родитель
        pqReleaseOwnership(&self->receive_);
        pqReleaseOwnership(&self->send_);
        int code = runReceiverProcess(self);
        chatFree(self);
        fflush(stdout);
        _exit(code);
    }
    return runSenderProcess(self, pid);
}

void chatFree(Chat *const self)
{
    pqDestroy(&self->receive_);
    pqDestroy(&self->send_);
}
