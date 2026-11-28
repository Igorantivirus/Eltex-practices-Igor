#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <capture/UdpDatagram.h>

#define FILTER_CHAT_MAGIC "ELTEXCHAT|" // начало каждой датаграммы чата из задания 6

typedef enum
{
    FilterKindChat, // датаграммы чата из задания 6 (по сигнатуре в данных)
    FilterKindDns,  // DNS: порт 53 у отправителя или получателя
    FilterKindPort, // произвольный UDP-порт
    FilterKindAll   // любые UDP
} FilterKind;

typedef struct
{
    FilterKind kind;
    uint16_t   port; // для FilterKindPort
} Filter;

bool        flParse(Filter *const self, const char *const text); // chat | dns | all | port:N
bool        flMatches(const Filter *const self, const UdpDatagram *const datagram);
const char *flDescribe(const Filter *const self);
