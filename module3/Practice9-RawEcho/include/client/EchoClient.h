#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <netinet/in.h>

#include <net/RawUdpSocket.h>

#define ECHO_CLIENT_EXIT_COMMAND "/exit"

typedef struct
{
    const char *serverIp;
    uint16_t    serverPort;
    uint16_t    localPort; // свой UDP-порт: вместе с IP идентифицирует клиента на сервере
    int         replyTimeoutMs;
} EchoClientConfig;

typedef struct
{
    RawUdpSocket       socket_;
    struct sockaddr_in server_;
    int                replyTimeoutMs_;
} EchoClient;

EchoClient ecInit();
bool       ecOpen(EchoClient *const self, const EchoClientConfig *const config);
void       ecRun(EchoClient *const self);   // ввод с клавиатуры до /exit, Ctrl+D или сигнала
void       ecClose(EchoClient *const self); // сообщение о закрытии серверу
void       ecFree(EchoClient *const self);
