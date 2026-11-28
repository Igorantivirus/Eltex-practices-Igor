/*
В кросс задании UDP сокеты, а не сырые сокеты
Стандартные структуры для сокетов стандартной библиотеки
*/


#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <net/ethernet.h>
#include <net/if.h>
#include <net/if_arp.h>
#include <netpacket/packet.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include <capture/PacketSource.h>

// private:

#define PCAP_MAGIC_US 0xa1b2c3d4u
#define PCAP_MAGIC_NS 0xa1b23c4du
#define PCAP_LINKTYPE_ETHERNET 1

typedef struct
{
    uint32_t magic;
    uint16_t versionMajor;
    uint16_t versionMinor;
    int32_t  thisZone;
    uint32_t sigFigs;
    uint32_t snapLength;
    uint32_t linkType;
} PcapFileHeader;

typedef struct
{
    uint32_t seconds;
    uint32_t fraction; // микро- или наносекунды
    uint32_t savedLength;
    uint32_t originalLength;
} PcapRecordHeader;

static uint32_t swap32(const uint32_t v)
{
    return (v >> 24) | ((v >> 8) & 0xff00u) | ((v << 8) & 0xff0000u) | (v << 24);
}

static bool readExact(const int fd, void *const buffer, const size_t size)
{
    size_t done = 0;
    while (done < size)
    {
        ssize_t got = read(fd, (uint8_t *)buffer + done, size - done);
        if (got < 0 && errno == EINTR)
            continue;
        if (got <= 0)
            return false;
        done += (size_t)got;
    }
    return true;
}

static SourceResult psNextLive(const PacketSource *const self, RawFrame *const frame, const int timeoutMs)
{
    struct pollfd pfd = {.fd = self->fd_, .events = POLLIN};
    int           ready = poll(&pfd, 1, timeoutMs);
    if (ready < 0)
        return errno == EINTR ? SourceResultInterrupted : SourceResultError;
    if (ready == 0)
        return SourceResultTimeout;

    struct sockaddr_ll from;
    socklen_t          fromLength = sizeof(from);
    ssize_t            got = recvfrom(self->fd_, frame->data, sizeof(frame->data), 0, (struct sockaddr *)&from, &fromLength);
    if (got < 0)
        return errno == EINTR ? SourceResultInterrupted : SourceResultError;
    gettimeofday(&frame->time, NULL);
    frame->length = (size_t)got;

    // На loopback ядро отдаёт каждый пакет дважды (исходящий и входящий),
    // Wireshark показывает его один раз - исходящие копии с lo пропускаем
    if (from.sll_hatype == ARPHRD_LOOPBACK && from.sll_pkttype == PACKET_OUTGOING)
        return SourceResultTimeout;
    return SourceResultOk;
}

static SourceResult psNextPcap(const PacketSource *const self, RawFrame *const frame)
{
    PcapRecordHeader header;
    if (!readExact(self->fd_, &header, sizeof(header)))
        return SourceResultEnd;
    if (self->swapped_)
    {
        header.seconds = swap32(header.seconds);
        header.fraction = swap32(header.fraction);
        header.savedLength = swap32(header.savedLength);
    }
    if (header.savedLength > FRAME_MAX_SIZE || !readExact(self->fd_, frame->data, header.savedLength))
        return SourceResultError;
    frame->length = header.savedLength;
    frame->time.tv_sec = (time_t)header.seconds;
    frame->time.tv_usec = (suseconds_t)(self->nanoseconds_ ? header.fraction / 1000 : header.fraction);
    return SourceResultOk;
}

// public:

PacketSource psInit()
{
    PacketSource res;
    res.kind_ = PacketSourceKindLive;
    res.fd_ = -1;
    res.swapped_ = false;
    res.nanoseconds_ = false;
    return res;
}

bool psOpenLive(PacketSource *const self, const char *const interfaceName)
{
    self->kind_ = PacketSourceKindLive;
    // AF_PACKET + SOCK_RAW: кадры целиком, с Ethernet-заголовком - иначе MAC-адресов не увидеть
    self->fd_ = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ALL));
    if (self->fd_ < 0)
    {
        const int error = errno; // perror может изменить errno
        perror("socket(AF_PACKET)");
        if (error == EPERM || error == EACCES)
            fprintf(stderr, "Нужны права root: sudo ./UdpSniffer ... (или sudo setcap cap_net_raw+ep ./UdpSniffer)\n");
        return false;
    }
    if (!interfaceName)
        return true;

    struct sockaddr_ll addr;
    memset(&addr, 0, sizeof(addr));
    addr.sll_family = AF_PACKET;
    addr.sll_protocol = htons(ETH_P_ALL);
    addr.sll_ifindex = (int)if_nametoindex(interfaceName);
    if (addr.sll_ifindex == 0 || bind(self->fd_, (struct sockaddr *)&addr, sizeof(addr)) != 0)
    {
        fprintf(stderr, "Интерфейс '%s' не найден\n", interfaceName);
        psClose(self);
        return false;
    }
    return true;
}

bool psOpenPcap(PacketSource *const self, const char *const path)
{
    self->kind_ = PacketSourceKindPcap;
    self->fd_ = open(path, O_RDONLY);
    if (self->fd_ < 0)
    {
        fprintf(stderr, "Не удалось открыть '%s': %s\n", path, strerror(errno));
        return false;
    }
    PcapFileHeader header;
    bool           ok = readExact(self->fd_, &header, sizeof(header));
    if (ok)
    {
        uint32_t magic = header.magic;
        self->swapped_ = magic == swap32(PCAP_MAGIC_US) || magic == swap32(PCAP_MAGIC_NS);
        if (self->swapped_)
            magic = swap32(magic);
        self->nanoseconds_ = magic == PCAP_MAGIC_NS;
        uint32_t linkType = self->swapped_ ? swap32(header.linkType) : header.linkType;
        ok = (magic == PCAP_MAGIC_US || magic == PCAP_MAGIC_NS) && linkType == PCAP_LINKTYPE_ETHERNET;
    }
    if (!ok)
    {
        fprintf(stderr, "'%s' - не pcap-файл с Ethernet-кадрами\n"
                        "(в Wireshark: File -> Save As -> Wireshark/tcpdump - pcap)\n",
                path);
        psClose(self);
    }
    return ok;
}

SourceResult psNext(const PacketSource *const self, RawFrame *const frame, const int timeoutMs)
{
    if (self->fd_ < 0)
        return SourceResultError;
    return self->kind_ == PacketSourceKindLive ? psNextLive(self, frame, timeoutMs) : psNextPcap(self, frame);
}

bool psIsLive(const PacketSource *const self)
{
    return self->kind_ == PacketSourceKindLive;
}

void psClose(PacketSource *const self)
{
    if (self->fd_ >= 0)
        close(self->fd_);
    self->fd_ = -1;
}
