#pragma once

#include <netinet/in.h>
#include <stdbool.h>
#include <stdint.h>

#include <utils/String.h>

#define UDP_MAX_DATAGRAM 1024

typedef enum
{
    UdpResultOk,
    UdpResultInterrupted, // прервано сигналом
    UdpResultTooLong,
    UdpResultError
} UdpResult;

// UDP-сокет для широковещательной рассылки: привязан к порту на всех интерфейсах,
// отправляет на широковещательный адрес этого же порта.
typedef struct
{
    int                fd_;
    struct sockaddr_in broadcast_;
} UdpSocket;

UdpSocket usInit();

// SO_REUSEADDR позволяет запустить несколько клиентов на одной машине (все слушают один порт),
// SO_BROADCAST разрешает отправку на широковещательный адрес.
bool usOpenBroadcast(UdpSocket *const self, const uint16_t port, const char *const broadcastIp);

UdpResult usSendBroadcast(const UdpSocket *const self, const String *const data);
UdpResult usReceive(const UdpSocket *const self, String *const data, struct sockaddr_in *const from);

void usClose(UdpSocket *const self);
