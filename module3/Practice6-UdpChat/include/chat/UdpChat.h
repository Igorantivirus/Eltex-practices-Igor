#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <net/UdpSocket.h>
#include <utils/String.h>

#define UDP_CHAT_EXIT_COMMAND "/exit"

typedef struct
{
    uint16_t    port;
    const char *broadcastIp;
    const char *nick;
} UdpChatConfig;

// Равноправный клиент группового чата на широковещательных UDP-датаграммах
typedef struct
{
    UdpSocket socket_;
    String    nick_;
    uint32_t  id_;
} UdpChat;

UdpChat ucInit();
bool    ucOpen(UdpChat *const self, const UdpChatConfig *const config);
int     ucRun(UdpChat *const self); // fork: потомок принимает, родитель читает клавиатуру и отправляет
void    ucFree(UdpChat *const self);
