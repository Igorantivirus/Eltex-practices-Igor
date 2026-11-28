#include <arpa/inet.h>
#include <string.h>

#include <capture/UdpDatagram.h>

// private:

#define ETHERNET_HEADER 14
#define ETHERTYPE_IPV4 0x0800
#define ETHERTYPE_VLAN 0x8100
#define IP_PROTOCOL_UDP 17
#define UDP_HEADER 8
#define DNS_PORT 53
#define DNS_HEADER 12
#define PREVIEW_BYTES 40
#define CHAT_MAGIC "ELTEXCHAT|"

static uint16_t read16(const uint8_t *const p)
{
    return (uint16_t)((p[0] << 8) | p[1]);
}

// Имя из первого вопроса DNS: метки вида [3]www[6]google[3]com[0]
static bool parseDnsName(const UdpDatagram *const self, String *const name)
{
    if (self->payloadLength < DNS_HEADER + 1 || read16(self->payload + 4) == 0) // нет вопросов
        return false;
    size_t pos = DNS_HEADER;
    while (pos < self->payloadLength)
    {
        uint8_t label = self->payload[pos++];
        if (label == 0)
            return true;
        if ((label & 0xC0) != 0 || pos + label > self->payloadLength) // сжатие в вопросе не ожидается
            return false;
        if (name->size > 0)
            sAppendChars(name, ".");
        sAppendCharsN(name, (const char *)self->payload + pos, label);
        pos += label;
    }
    return false;
}

static String describeDns(const UdpDatagram *const self)
{
    String name = sInitEmpty();
    if (!parseDnsName(self, &name))
    {
        sFree(&name);
        return sInitCharArray("DNS (не удалось разобрать)");
    }
    bool   response = (self->payload[2] & 0x80) != 0;
    String res = sInitFormat("DNS %s id=0x%04x: %s", response ? "ответ" : "запрос", read16(self->payload), sCStr(&name));
    sFree(&name);
    return res;
}

// Печатные символы как есть, остальные - точкой (как в правой колонке hex-дампа Wireshark)
static String describeBytes(const UdpDatagram *const self)
{
    size_t length = self->payloadLength < PREVIEW_BYTES ? self->payloadLength : PREVIEW_BYTES;
    String res = sInitCharArray("\"");
    for (size_t i = 0; i < length; ++i)
    {
        char c = (self->payload[i] >= 0x20 && self->payload[i] < 0x7f) ? (char)self->payload[i] : '.';
        sAppendCharsN(&res, &c, 1);
    }
    sAppendChars(&res, self->payloadLength > PREVIEW_BYTES ? "\"..." : "\"");
    return res;
}

// public:

bool udParse(UdpDatagram *const self, const uint8_t *const frame, const size_t length)
{
    if (length < ETHERNET_HEADER)
        return false;
    memcpy(self->dstMac, frame, 6);
    memcpy(self->srcMac, frame + 6, 6);
    size_t   offset = 12;
    uint16_t etherType = read16(frame + offset);
    offset += 2;
    if (etherType == ETHERTYPE_VLAN) // тег 802.1Q: 4 байта перед настоящим EtherType
    {
        if (length < offset + 4)
            return false;
        etherType = read16(frame + offset + 2);
        offset += 4;
    }
    if (etherType != ETHERTYPE_IPV4 || length < offset + 20)
        return false;

    // IPv4
    const uint8_t *ip = frame + offset;
    const size_t   ipHeader = (size_t)(ip[0] & 0x0F) * 4;
    const uint16_t ipTotal = read16(ip + 2);
    const uint16_t fragment = read16(ip + 6) & 0x1FFF;
    if ((ip[0] >> 4) != 4 || ipHeader < 20 || ip[9] != IP_PROTOCOL_UDP || fragment != 0 ||
        length < offset + ipHeader + UDP_HEADER)
        return false; // не IPv4, не UDP, или не первый фрагмент (в нём нет UDP-заголовка)
    memcpy(&self->srcIp, ip + 12, 4);
    memcpy(&self->dstIp, ip + 16, 4);

    // UDP
    const uint8_t *udp = ip + ipHeader;
    self->srcPort = read16(udp);
    self->dstPort = read16(udp + 2);
    self->udpLength = read16(udp + 4);
    self->payload = udp + UDP_HEADER;

    // Границу данных берём из заголовков, а не из длины кадра: Ethernet дополняет
    // короткие кадры нулями до 60 байт
    size_t available = length - offset - ipHeader - UDP_HEADER;
    size_t declared = self->udpLength >= UDP_HEADER ? self->udpLength - UDP_HEADER : 0;
    if (ipTotal >= ipHeader + UDP_HEADER && ipTotal - ipHeader - UDP_HEADER < declared)
        declared = ipTotal - ipHeader - UDP_HEADER;
    self->payloadLength = declared < available ? declared : available;
    return true;
}

String udMacString(const uint8_t mac[6])
{
    return sInitFormat("%02x:%02x:%02x:%02x:%02x:%02x", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

String udIpString(const uint32_t ip)
{
    char text[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &ip, text, sizeof(text));
    return sInitCharArray(text);
}

String udDescribePayload(const UdpDatagram *const self)
{
    const size_t magicLength = strlen(CHAT_MAGIC);
    if (self->payloadLength >= magicLength && memcmp(self->payload, CHAT_MAGIC, magicLength) == 0)
    {
        String res = sInitCharArray("Чат: ");
        sAppendCharsN(&res, (const char *)self->payload + magicLength, self->payloadLength - magicLength);
        return res;
    }
    if (self->srcPort == DNS_PORT || self->dstPort == DNS_PORT)
        return describeDns(self);
    if (self->payloadLength == 0)
        return sInitCharArray("(нет данных)");
    return describeBytes(self);
}
