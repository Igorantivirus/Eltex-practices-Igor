#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/time.h>

#include <capture/Filter.h>
#include <capture/PacketSource.h>
#include <utils/DynamicArray.h>
#include <utils/String.h>

// Один захваченный сегмент - уже в человекочитаемом виде
typedef struct
{
    unsigned number;  // номер кадра среди всех полученных (как "No." в Wireshark)
    double   elapsed; // секунд с начала захвата
    String   srcMac;
    String   dstMac;
    String   srcIp;
    String   dstIp;
    uint16_t srcPort;
    uint16_t dstPort;
    uint16_t udpLength;
    String   info;
} CapturedSegment;

typedef struct
{
    unsigned maxSegments; // 0 - без ограничения
    unsigned maxSeconds;  // 0 - без ограничения (только живой захват)
} CaptureLimits;

typedef struct
{
    Filter       filter;
    DynamicArray segments_; // DynamicArray<CapturedSegment>
    unsigned     framesSeen_;
    unsigned     udpSeen_;
    double       duration_;
} CaptureSession;

CaptureSession csInit(const Filter filter);
void           csFree(CaptureSession *const self);

// Захват до Ctrl+C, лимита или конца файла. Найденные сегменты сразу печатаются кратко.
void csRun(CaptureSession *const self, const PacketSource *const source, const CaptureLimits *const limits);

// Итоговый отчёт: на экран и/или в файл
void csPrintReport(const CaptureSession *const self, FILE *const out);
