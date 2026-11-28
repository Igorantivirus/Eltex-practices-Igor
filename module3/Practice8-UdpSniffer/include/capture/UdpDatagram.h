#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <utils/String.h>

// Разобранный кадр Ethernet -> IPv4 -> UDP.
// Указатель payload ссылается внутрь исходного кадра (данные не копируются).
typedef struct
{
    uint8_t        dstMac[6];
    uint8_t        srcMac[6];
    uint32_t       srcIp; // в сетевом порядке байтов
    uint32_t       dstIp;
    uint16_t       srcPort;
    uint16_t       dstPort;
    uint16_t       udpLength; // длина UDP-сегмента из заголовка (заголовок + данные)
    const uint8_t *payload;
    size_t         payloadLength;
} UdpDatagram;

// false - кадр не является UDP поверх IPv4 (или повреждён/фрагментирован)
bool udParse(UdpDatagram *const self, const uint8_t *const frame, const size_t length);

String udMacString(const uint8_t mac[6]);
String udIpString(const uint32_t ip);

// Человекочитаемое описание данных: текст чата, имя из DNS-запроса или начало данных
String udDescribePayload(const UdpDatagram *const self);
