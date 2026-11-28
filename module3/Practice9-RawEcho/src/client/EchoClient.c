#include <client/EchoClient.h>

#include <stdio.h>
#include <string.h>

#include <arpa/inet.h>

#include <echo/EchoProtocol.h>
#include <utils/StopSignal.h>

// private:

static bool isFromServer(const EchoClient *const self, const UdpDatagram *const datagram)
{
    return datagram->source.sin_addr.s_addr == self->server_.sin_addr.s_addr && datagram->source.sin_port == self->server_.sin_port;
}

// Ждёт ответ именно от сервера (чужие датаграммы на наш порт пропускаются)
static void ecWaitReply(const EchoClient *const self)
{
    while (!ssIsRequested())
    {
        UdpDatagram reply = udInit();
        RawResult   result = rusReceive(&self->socket_, &reply, self->replyTimeoutMs_);
        bool        done = true;
        if (result == RawResultOk && isFromServer(self, &reply))
            printf("<< %s\n", sCStr(&reply.payload));
        else if (result == RawResultOk || result == RawResultInterrupted)
            done = false;
        else if (result == RawResultTimeout)
            printf("Сервер не ответил за %d мс\n", self->replyTimeoutMs_);
        else
            perror("recv");
        udFree(&reply);
        if (done)
            return;
    }
}

static void ecSend(const EchoClient *const self, const String *const text)
{
    RawResult result = rusSendTo(&self->socket_, &self->server_, text);
    if (result == RawResultOk)
        ecWaitReply(self);
    else if (result == RawResultTooLong)
        fprintf(stderr, "Сообщение длиннее %d байт\n", RAW_UDP_MAX_PAYLOAD);
    else
        perror("sendto");
}

// public:

EchoClient ecInit()
{
    EchoClient res;
    res.socket_ = rusInit();
    memset(&res.server_, 0, sizeof(res.server_));
    res.replyTimeoutMs_ = 0;
    return res;
}

bool ecOpen(EchoClient *const self, const EchoClientConfig *const config)
{
    self->server_.sin_family = AF_INET;
    self->server_.sin_port = htons(config->serverPort);
    if (inet_pton(AF_INET, config->serverIp, &self->server_.sin_addr) != 1)
    {
        fprintf(stderr, "Некорректный адрес сервера '%s'\n", config->serverIp);
        return false;
    }
    self->replyTimeoutMs_ = config->replyTimeoutMs;
    if (!rusOpen(&self->socket_, config->localPort))
        return false;
    printf("Клиент: свой порт %u, сервер %s:%u. Вводите сообщения, %s или Ctrl+D - выход\n",
           config->localPort, config->serverIp, config->serverPort, ECHO_CLIENT_EXIT_COMMAND);
    return true;
}

void ecRun(EchoClient *const self)
{
    while (!ssIsRequested())
    {
        String line = sInputC();
        if (ferror(stdin)) // чтение прервано сигналом - проверим флаг
        {
            clearerr(stdin);
            sFree(&line);
            continue;
        }
        bool exitRequested = (feof(stdin) && sIsEmpty(&line)) || sCompareChars(&line, ECHO_CLIENT_EXIT_COMMAND) == 0;
        if (!exitRequested && !sIsEmpty(&line))
            ecSend(self, &line);
        sFree(&line);
        if (exitRequested)
            return;
    }
}

void ecClose(EchoClient *const self)
{
    String close = sInitCharArray(ECHO_CLOSE_MESSAGE);
    if (rusSendTo(&self->socket_, &self->server_, &close) == RawResultOk)
        printf("Серверу отправлено сообщение о закрытии\n");
    sFree(&close);
}

void ecFree(EchoClient *const self)
{
    rusClose(&self->socket_);
}
