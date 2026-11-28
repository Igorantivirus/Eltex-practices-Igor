#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/time.h>

#define FRAME_MAX_SIZE 65536

// Кадр канального уровня (Ethernet) вместе со временем получения
typedef struct
{
    uint8_t        data[FRAME_MAX_SIZE];
    size_t         length;
    struct timeval time;
} RawFrame;

typedef enum
{
    SourceResultOk,
    SourceResultTimeout,     // за отведённое время кадров не было (только живой захват)
    SourceResultInterrupted, // прервано сигналом
    SourceResultEnd,         // файл закончился
    SourceResultError
} SourceResult;

typedef enum
{
    PacketSourceKindLive, // сокет AF_PACKET: копии всех кадров на интерфейсе
    PacketSourceKindPcap  // файл .pcap (например, сохранённый Wireshark)
} PacketSourceKind;

typedef struct
{
    PacketSourceKind kind_;
    int              fd_;
    bool             swapped_;     // pcap записан с другим порядком байтов
    bool             nanoseconds_; // pcap с наносекундными метками времени
} PacketSource;

PacketSource psInit();

// interfaceName == NULL - все интерфейсы. Нужны права root или CAP_NET_RAW.
bool psOpenLive(PacketSource *const self, const char *const interfaceName);
bool psOpenPcap(PacketSource *const self, const char *const path);

SourceResult psNext(const PacketSource *const self, RawFrame *const frame, const int timeoutMs);

bool psIsLive(const PacketSource *const self);
void psClose(PacketSource *const self);
