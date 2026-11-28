#include <net/RawUdpSocket.h>

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include <netinet/ip.h>
#include <netinet/udp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <net/InetChecksum.h>

// private:

#define RAW_RECEIVE_BUFFER 65536

// IP-адрес, с которого ядро отправит пакет на destination (нужен для контрольной суммы UDP).
// Трюк: connect() у обычного UDP-сокета ничего не отправляет, но выбирает маршрут,
// а getsockname() возвращает выбранный адрес отправителя.
static bool routeSourceAddress(const struct sockaddr_in *const destination, struct in_addr *const source)
{
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0)
        return false;
    struct sockaddr_in local;
    socklen_t          length = sizeof(local);
    bool               ok =
        connect(fd, (const struct sockaddr *)destination, sizeof(*destination)) == 0 &&
        getsockname(fd, (struct sockaddr *)&local, &length) == 0;
    close(fd);
    if (ok)
        *source = local.sin_addr;
    return ok;
}

static long elapsedMs(const struct timespec *const start)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (now.tv_sec - start->tv_sec) * 1000 + (now.tv_nsec - start->tv_nsec) / 1000000;
}

// Разбор принятого пакета: [struct iphdr][struct udphdr][данные].
// false - пакет не нам (другой порт) или повреждён.
static bool rusParse(const RawUdpSocket *const self, const uint8_t *const packet, const size_t length, UdpDatagram *const datagram)
{
    if (length < sizeof(struct iphdr))
        return false;
    const struct iphdr *ip = (const struct iphdr *)packet;
    const size_t        ipHeader = (size_t)ip->ihl * 4;
    if (ip->protocol != IPPROTO_UDP || length < ipHeader + sizeof(struct udphdr))
        return false;

    const struct udphdr *udp = (const struct udphdr *)(packet + ipHeader);
    if (ntohs(udp->uh_dport) != self->localPort_)
        return false; // raw-сокет получает копии всех UDP-пакетов, нам нужны только свои

    const size_t udpLength = ntohs(udp->uh_ulen);
    const size_t available = length - ipHeader;
    if (udpLength < sizeof(struct udphdr) || udpLength > available)
        return false;

    datagram->source.sin_family = AF_INET;
    datagram->source.sin_addr.s_addr = ip->saddr;
    datagram->source.sin_port = udp->uh_sport;
    datagram->destination.sin_family = AF_INET;
    datagram->destination.sin_addr.s_addr = ip->daddr;
    datagram->destination.sin_port = udp->uh_dport;
    datagram->payload = sInitCharArrayN((const char *)udp + sizeof(struct udphdr), udpLength - sizeof(struct udphdr));
    return true;
}

// public:

RawUdpSocket rusInit()
{
    RawUdpSocket res;
    res.fd_ = -1;
    res.localPort_ = 0;
    return res;
}

bool rusOpen(RawUdpSocket *const self, const uint16_t localPort)
{
    self->fd_ = socket(AF_INET, SOCK_RAW, IPPROTO_UDP);
    if (self->fd_ < 0)
    {
        const int error = errno;
        perror("socket(SOCK_RAW)");
        if (error == EPERM || error == EACCES)
            fprintf(stderr, "Нужны права root: запустите через sudo\n");
        return false;
    }
    self->localPort_ = localPort;
    return true;
}

void rusClose(RawUdpSocket *const self)
{
    if (self->fd_ >= 0)
        close(self->fd_);
    self->fd_ = -1;
}

uint16_t rusLocalPort(const RawUdpSocket *const self)
{
    return self->localPort_;
}

RawResult rusSendTo(const RawUdpSocket *const self, const struct sockaddr_in *const destination, const String *const payload)
{
    if (payload->size > RAW_UDP_MAX_PAYLOAD)
        return RawResultTooLong;

    uint8_t        segment[sizeof(struct udphdr) + RAW_UDP_MAX_PAYLOAD];
    struct udphdr *udp = (struct udphdr *)segment;
    const size_t   length = sizeof(struct udphdr) + payload->size;

    udp->uh_sport = htons(self->localPort_);
    udp->uh_dport = destination->sin_port;
    udp->uh_ulen = htons((uint16_t)length);
    udp->uh_sum = 0;
    memcpy(segment + sizeof(struct udphdr), sCStr(payload), payload->size);

    struct in_addr source;
    if (routeSourceAddress(destination, &source))
        udp->uh_sum = htons(inetUdpChecksum(source, destination->sin_addr, segment, length));
    // иначе остаётся 0 - в IPv4 это допустимое "контрольная сумма не используется"

    ssize_t sent = sendto(self->fd_, segment, length, 0, (const struct sockaddr *)destination, sizeof(*destination));
    if (sent >= 0)
        return RawResultOk;
    return errno == EINTR ? RawResultInterrupted : RawResultError;
}

RawResult rusReceive(const RawUdpSocket *const self, UdpDatagram *const datagram, const int timeoutMs)
{
    uint8_t         packet[RAW_RECEIVE_BUFFER];
    struct timespec start;
    clock_gettime(CLOCK_MONOTONIC, &start);

    while (true)
    {
        int wait = -1;
        if (timeoutMs >= 0)
        {
            long left = timeoutMs - elapsedMs(&start);
            if (left <= 0)
                return RawResultTimeout;
            wait = (int)left;
        }
        struct pollfd pfd = {.fd = self->fd_, .events = POLLIN};
        int           ready = poll(&pfd, 1, wait);
        if (ready < 0)
            return errno == EINTR ? RawResultInterrupted : RawResultError;
        if (ready == 0)
            return RawResultTimeout;

        ssize_t got = recv(self->fd_, packet, sizeof(packet), 0);
        if (got < 0)
            return errno == EINTR ? RawResultInterrupted : RawResultError;
        if (rusParse(self, packet, (size_t)got, datagram))
            return RawResultOk;
        // чужой пакет - ждём дальше в пределах оставшегося времени
    }
}
