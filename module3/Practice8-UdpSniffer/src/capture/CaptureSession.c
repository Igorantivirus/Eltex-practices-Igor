#include <stdio.h>

#include <capture/CaptureSession.h>
#include <capture/UdpDatagram.h>
#include <utils/StopSignal.h>

// private:

#define CAPTURE_POLL_MS 200

static void segmentFree(void *ptr)
{
    CapturedSegment *s = ptr;
    sFree(&s->srcMac);
    sFree(&s->dstMac);
    sFree(&s->srcIp);
    sFree(&s->dstIp);
    sFree(&s->info);
}

static double secondsBetween(const struct timeval *const from, const struct timeval *const to)
{
    return (double)(to->tv_sec - from->tv_sec) + (double)(to->tv_usec - from->tv_usec) / 1e6;
}

static CapturedSegment makeSegment(const UdpDatagram *const d, const unsigned number, const double elapsed)
{
    CapturedSegment s = {
        .number = number,
        .elapsed = elapsed,
        .srcMac = udMacString(d->srcMac),
        .dstMac = udMacString(d->dstMac),
        .srcIp = udIpString(d->srcIp),
        .dstIp = udIpString(d->dstIp),
        .srcPort = d->srcPort,
        .dstPort = d->dstPort,
        .udpLength = d->udpLength,
        .info = udDescribePayload(d),
    };
    return s;
}

static void printShort(const CapturedSegment *const s)
{
    printf("#%-5u %9.6f  %s:%u -> %s:%u  %s\n", s->number, s->elapsed, sCStr(&s->srcIp), s->srcPort,
           sCStr(&s->dstIp), s->dstPort, sCStr(&s->info));
}

static bool limitReached(const CaptureSession *const self, const CaptureLimits *const limits, const double elapsed)
{
    return (limits->maxSegments && self->segments_.size >= limits->maxSegments) ||
           (limits->maxSeconds && elapsed >= limits->maxSeconds);
}

// public:

CaptureSession csInit(const Filter filter)
{
    CaptureSession res;
    res.filter = filter;
    res.segments_ = daInitType(CapturedSegment, segmentFree);
    res.framesSeen_ = res.udpSeen_ = 0;
    res.duration_ = 0;
    return res;
}

void csFree(CaptureSession *const self)
{
    daFree(&self->segments_);
}

void csRun(CaptureSession *const self, const PacketSource *const source, const CaptureLimits *const limits)
{
    // Живой захват: время отсчитывается от запуска сеанса.
    // Файл: от первого кадра - так же, как столбец Time в Wireshark.
    struct timeval start;
    gettimeofday(&start, NULL);
    bool     startKnown = psIsLive(source);
    RawFrame frame; // 64 КБ - кадр максимального размера
    double   elapsed = 0;

    printf("Захват: %s. Остановка - Ctrl+C\n", flDescribe(&self->filter));
    while (!ssIsRequested() && !limitReached(self, limits, elapsed))
    {
        SourceResult result = psNext(source, &frame, CAPTURE_POLL_MS);
        if (result == SourceResultEnd || result == SourceResultError)
            break;
        if (result != SourceResultOk)
        {
            if (psIsLive(source))
            {
                struct timeval now;
                gettimeofday(&now, NULL);
                elapsed = secondsBetween(&start, &now);
            }
            continue; // таймаут или сигнал - проверим условия выхода
        }

        if (!startKnown)
        {
            start = frame.time;
            startKnown = true;
        }
        ++self->framesSeen_;
        elapsed = secondsBetween(&start, &frame.time);

        UdpDatagram datagram;
        if (!udParse(&datagram, frame.data, frame.length))
            continue;
        ++self->udpSeen_;
        if (!flMatches(&self->filter, &datagram))
            continue;

        CapturedSegment segment = makeSegment(&datagram, self->framesSeen_, elapsed);
        printShort(&segment);
        daPushBack(&self->segments_, &segment);
    }
    self->duration_ = elapsed;
}

void csPrintReport(const CaptureSession *const self, FILE *const out)
{
    fprintf(out, "===== Отчёт о захвате =====\n");
    fprintf(out, "Фильтр: %s\n", flDescribe(&self->filter));
    fprintf(out, "Длительность: %.3f с, кадров получено: %u, из них UDP: %u, подошло под фильтр: %zu\n\n",
            self->duration_, self->framesSeen_, self->udpSeen_, self->segments_.size);

    for (size_t i = 0; i < self->segments_.size; ++i)
    {
        const CapturedSegment *s = daGetAt(&self->segments_, i);
        fprintf(out, "Сегмент %zu (кадр №%u)\n", i + 1, s->number);
        fprintf(out, "  Время с начала захвата: %.6f с\n", s->elapsed);
        fprintf(out, "  MAC:  %s -> %s\n", sCStr(&s->srcMac), sCStr(&s->dstMac));
        fprintf(out, "  IP:   %s -> %s\n", sCStr(&s->srcIp), sCStr(&s->dstIp));
        fprintf(out, "  UDP:  порт %u -> порт %u, длина %u\n", s->srcPort, s->dstPort, s->udpLength);
        fprintf(out, "  Данные: %s\n\n", sCStr(&s->info));
    }
}
