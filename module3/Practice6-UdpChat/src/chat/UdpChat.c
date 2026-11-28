#include <arpa/inet.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include <chat/ChatMessage.h>
#include <chat/UdpChat.h>
#include <utils/StopSignal.h>

// private:

static void setChatSignalsBlocked(const bool blocked)
{
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGINT);
    sigaddset(&set, SIGTERM);
    sigaddset(&set, SIGCHLD);
    sigprocmask(blocked ? SIG_BLOCK : SIG_UNBLOCK, &set, NULL);
}

static bool ucBroadcast(const UdpChat *const self, const ChatMessageType type, const char *const text)
{
    ChatMessage msg = cmInit(type, self->id_, sCStr(&self->nick_), text);
    String      data = cmFormat(&msg);
    UdpResult   result = usSendBroadcast(&self->socket_, &data);
    sFree(&data);
    cmFree(&msg);

    if (result == UdpResultTooLong)
        fprintf(stderr, "Сообщение слишком длинное (максимум %d байт)\n", UDP_MAX_DATAGRAM);
    else if (result == UdpResultError)
        perror("sendto");
    return result == UdpResultOk;
}

//  Дочерний процесс: приём датаграмм  //
static void ucPrintMessage(const UdpChat *const self, const ChatMessage *const msg, const struct sockaddr_in *const from)
{
    if (msg->senderId == self->id_)
        return; // широковещательная датаграмма приходит и самому отправителю
    char ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &from->sin_addr, ip, sizeof(ip));

    switch (msg->type)
    {
    case ChatMessageTypeJoin:
        printf("*** В сети новый участник: %s (%s:%u)\n", sCStr(&msg->nick), ip, ntohs(from->sin_port));
        break;
    case ChatMessageTypeText:
        printf("[%s] %s\n", sCStr(&msg->nick), sCStr(&msg->text));
        break;
    case ChatMessageTypeLeave:
        printf("*** %s больше не в сети\n", sCStr(&msg->nick));
        break;
    }
}

static int runReceiverProcess(const UdpChat *const self)
{
    signal(SIGINT, SIG_IGN); // Ctrl+C обрабатывает родитель, нас он завершит через SIGTERM
    setChatSignalsBlocked(false);

    while (true)
    {
        String             data = sInitEmpty();
        struct sockaddr_in from;
        UdpResult          result = usReceive(&self->socket_, &data, &from);
        if (result == UdpResultInterrupted)
            continue;
        if (result != UdpResultOk)
        {
            perror("recvfrom");
            return EXIT_FAILURE;
        }
        ChatMessage msg;
        if (cmParse(&msg, &data)) // чужие датаграммы на этом порту молча пропускаем
            ucPrintMessage(self, &msg, &from);
        cmFree(&msg);
        sFree(&data);
    }
}

//  Родительский процесс: ввод и отправка  //
static void ucInputLoop(const UdpChat *const self)
{
    while (!ssIsRequested())
    {
        String line = sInputC();
        if (ferror(stdin)) // чтение прервано сигналом
        {
            clearerr(stdin);
            sFree(&line);
            continue;
        }
        bool exitRequested = (feof(stdin) && sIsEmpty(&line)) || sCompareChars(&line, UDP_CHAT_EXIT_COMMAND) == 0;
        if (!exitRequested && !sIsEmpty(&line))
            ucBroadcast(self, ChatMessageTypeText, sCStr(&line));
        sFree(&line);
        if (exitRequested)
            return;
    }
}

static int runSenderProcess(const UdpChat *const self, const pid_t receiver)
{
    // SIGINT/SIGTERM - выход пользователя, SIGCHLD - приёмник неожиданно упал
    ssInstallDefault();
    ssInstall(SIGCHLD);
    setChatSignalsBlocked(false);

    printf("Вы в чате как '%s'. Пишите сообщения, %s или Ctrl+D - выход\n", sCStr(&self->nick_), UDP_CHAT_EXIT_COMMAND);
    ucBroadcast(self, ChatMessageTypeJoin, "");

    ucInputLoop(self);

    ucBroadcast(self, ChatMessageTypeLeave, "");
    kill(receiver, SIGTERM);
    waitpid(receiver, NULL, 0);
    printf("Вы вышли из чата\n");
    return EXIT_SUCCESS;
}

// public:

UdpChat ucInit()
{
    UdpChat res;
    res.socket_ = usInit();
    res.nick_ = sInitEmpty();
    res.id_ = 0;
    return res;
}

bool ucOpen(UdpChat *const self, const UdpChatConfig *const config)
{
    if (!cmIsValidNick(config->nick))
    {
        fprintf(stderr, "Некорректный ник '%s' (1..%d символов, без '|')\n", config->nick, CHAT_MAX_NICK);
        return false;
    }
    if (!usOpenBroadcast(&self->socket_, config->port, config->broadcastIp))
        return false;
    self->nick_ = sInitCharArray(config->nick);
    srand((unsigned)time(NULL) ^ ((unsigned)getpid() << 16));
    self->id_ = ((uint32_t)rand() << 16) ^ (uint32_t)rand() ^ (uint32_t)getpid();
    return true;
}

int ucRun(UdpChat *const self)
{
    fflush(stdout);
    setChatSignalsBlocked(true); // сигналы подождут, пока каждая сторона поставит свои обработчики

    pid_t pid = fork();
    if (pid < 0)
    {
        perror("fork");
        setChatSignalsBlocked(false);
        return EXIT_FAILURE;
    }
    if (pid == 0)
    {
        int code = runReceiverProcess(self);
        ucFree(self);
        fflush(stdout);
        _exit(code);
    }
    return runSenderProcess(self, pid);
}

void ucFree(UdpChat *const self)
{
    usClose(&self->socket_);
    sFree(&self->nick_);
}
