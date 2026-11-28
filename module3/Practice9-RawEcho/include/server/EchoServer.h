#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <echo/ClientTable.h>
#include <net/RawUdpSocket.h>

// Echo-сервер: отвечает тем же текстом + порядковым номером сообщения от этого клиента
typedef struct
{
    RawUdpSocket socket_;
    ClientTable  clients_;
} EchoServer;

EchoServer esInit();
bool       esOpen(EchoServer *const self, const uint16_t port);
void       esRun(EchoServer *const self); // до SIGINT/SIGTERM
void       esFree(EchoServer *const self);
