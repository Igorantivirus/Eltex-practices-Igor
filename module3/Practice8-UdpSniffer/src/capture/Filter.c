#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <capture/Filter.h>

#define DNS_PORT 53

bool flParse(Filter *const self, const char *const text)
{
    self->port = 0;
    if (strcmp(text, "chat") == 0)
        self->kind = FilterKindChat;
    else if (strcmp(text, "dns") == 0)
        self->kind = FilterKindDns;
    else if (strcmp(text, "all") == 0)
        self->kind = FilterKindAll;
    else if (strncmp(text, "port:", 5) == 0)
    {
        char         *end = NULL;
        unsigned long port = strtoul(text + 5, &end, 10);
        if (text[5] == '\0' || *end != '\0' || port == 0 || port > 65535)
            return false;
        self->kind = FilterKindPort;
        self->port = (uint16_t)port;
    }
    else
        return false;
    return true;
}

bool flMatches(const Filter *const self, const UdpDatagram *const datagram)
{
    switch (self->kind)
    {
    case FilterKindChat:
    {
        const size_t length = strlen(FILTER_CHAT_MAGIC);
        return datagram->payloadLength >= length && memcmp(datagram->payload, FILTER_CHAT_MAGIC, length) == 0;
    }
    case FilterKindDns:
        return datagram->srcPort == DNS_PORT || datagram->dstPort == DNS_PORT;
    case FilterKindPort:
        return datagram->srcPort == self->port || datagram->dstPort == self->port;
    case FilterKindAll:
        return true;
    }
    return false;
}

const char *flDescribe(const Filter *const self)
{
    static char buffer[64];
    switch (self->kind)
    {
    case FilterKindChat:
        return "сообщения чата (задание 6)";
    case FilterKindDns:
        return "DNS (UDP-порт 53)";
    case FilterKindPort:
        snprintf(buffer, sizeof(buffer), "UDP-порт %u", self->port);
        return buffer;
    case FilterKindAll:
        return "все UDP-сегменты";
    }
    return "?";
}
