#include <server/EchoServer.h>

#include <stdio.h>

#include <echo/ClientKey.h>
#include <echo/EchoProtocol.h>
#include <utils/StopSignal.h>

// private:

static void esHandleClose(EchoServer *const self, const ClientKey *const key, const String *const name)
{
    if (ctRemove(&self->clients_, key))
        printf("%s закрыл соединение, счётчик сброшен (клиентов: %zu)\n", sCStr(name), ctSize(&self->clients_));
}

static void esHandleMessage(EchoServer *const self, const UdpDatagram *const request, const ClientKey *const key, const String *const name)
{
    uint32_t number = ctNextNumber(&self->clients_, key);
    if (number == 0)
    {
        fprintf(stderr, "Не хватает памяти для нового клиента\n");
        return;
    }
    String reply = sInitFormat("%s %u", sCStr(&request->payload), number);
    printf("%s: \"%s\" -> \"%s\"\n", sCStr(name), sCStr(&request->payload), sCStr(&reply));

    RawResult result = rusSendTo(&self->socket_, &request->source, &reply);
    if (result == RawResultTooLong)
        fprintf(stderr, "Ответ слишком длинный\n");
    else if (result == RawResultError)
        perror("sendto");
    sFree(&reply);
}

static void esHandle(EchoServer *const self, const UdpDatagram *const request)
{
    ClientKey key = ckFromAddress(&request->source);
    String    name = ckToString(&key);
    if (sCompareChars(&request->payload, ECHO_CLOSE_MESSAGE) == 0)
        esHandleClose(self, &key, &name);
    else
        esHandleMessage(self, request, &key, &name);
    sFree(&name);
}

// public:

EchoServer esInit()
{
    EchoServer res;
    res.socket_ = rusInit();
    res.clients_ = ctInit();
    return res;
}

bool esOpen(EchoServer *const self, const uint16_t port)
{
    if (!rusOpen(&self->socket_, port))
        return false;
    printf("Echo-сервер слушает UDP-порт %u (raw-сокет)\n", port);
    return true;
}

void esRun(EchoServer *const self)
{
    while (!ssIsRequested())
    {
        UdpDatagram request = udInit();
        RawResult   result = rusReceive(&self->socket_, &request, -1);
        if (result == RawResultOk)
            esHandle(self, &request);
        udFree(&request);
        if (result == RawResultError)
        {
            perror("recv");
            break;
        }
    }
    printf("Сервер остановлен\n");
}

void esFree(EchoServer *const self)
{
    rusClose(&self->socket_);
    ctFree(&self->clients_);
}
