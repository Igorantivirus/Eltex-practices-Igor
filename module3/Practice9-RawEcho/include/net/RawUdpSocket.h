#pragma once

#include <stddef.h>
#include <stdint.h>

#include <netinet/in.h>

#include <net/RawResult.h>
#include <net/UdpDatagram.h>
#include <utils/String.h>

#define RAW_UDP_MAX_PAYLOAD 1400

// UDP поверх raw-сокета: socket(AF_INET, SOCK_RAW, IPPROTO_UDP).
// IP-заголовок формирует ядро, UDP-заголовок (struct udphdr) - мы.
// У raw-сокета нет портов, поэтому "свой" порт хранится здесь, а входящие
// датаграммы с другим портом назначения отбрасываются.
typedef struct
{
    int      fd_;
    uint16_t localPort_; // в порядке байтов хоста
} RawUdpSocket;

RawUdpSocket rusInit();
bool         rusOpen(RawUdpSocket *const self, const uint16_t localPort); // нужен root / CAP_NET_RAW
void         rusClose(RawUdpSocket *const self);

uint16_t rusLocalPort(const RawUdpSocket *const self);

RawResult rusSendTo(const RawUdpSocket *const self, const struct sockaddr_in *const destination, const String *const payload);

// Ждёт датаграмму на свой порт. timeoutMs < 0 - без ограничения.
RawResult rusReceive(const RawUdpSocket *const self, UdpDatagram *const datagram, const int timeoutMs);
