#include <net/InetChecksum.h>

#include <netinet/ip.h>

// private:

static uint32_t sumWords(uint32_t sum, const void *const data, const size_t length)
{
    const uint8_t *bytes = data;
    size_t         i = 0;
    for (; i + 1 < length; i += 2)
        sum += (uint32_t)((bytes[i] << 8) | bytes[i + 1]);
    if (i < length) // нечётный хвост дополняется нулевым байтом
        sum += (uint32_t)(bytes[i] << 8);
    return sum;
}

// public:

uint16_t inetUdpChecksum(const struct in_addr source, const struct in_addr destination, const void *const udpSegment, const size_t length)
{
    // Псевдозаголовок: адреса (уже в сетевом порядке), ноль, протокол, длина UDP
    uint32_t sum = 0;
    sum = sumWords(sum, &source.s_addr, sizeof(source.s_addr));
    sum = sumWords(sum, &destination.s_addr, sizeof(destination.s_addr));
    sum += IPPROTO_UDP;
    sum += (uint32_t)length;
    sum = sumWords(sum, udpSegment, length);

    while (sum >> 16)
        sum = (sum & 0xFFFFu) + (sum >> 16);
    uint16_t result = (uint16_t)~sum;
    return result == 0 ? 0xFFFFu : result; // 0 в UDP означает "сумма не считалась"
}
