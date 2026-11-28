#include <echo/ClientKey.h>

#include <arpa/inet.h>

ClientKey ckFromAddress(const struct sockaddr_in *const address)
{
    ClientKey res;
    res.ip = address->sin_addr.s_addr;
    res.port = address->sin_port;
    return res;
}

bool ckEquals(const ClientKey *const left, const ClientKey *const right)
{
    return left->ip == right->ip && left->port == right->port;
}

uint32_t ckHash(const ClientKey *const self)
{
    // FNV-1a по 6 байтам ключа: простое и хорошо перемешивающее хеширование
    const uint8_t *bytes[2] = {(const uint8_t *)&self->ip, (const uint8_t *)&self->port};
    const size_t   sizes[2] = {sizeof(self->ip), sizeof(self->port)};
    uint32_t       hash = 2166136261u;
    for (size_t part = 0; part < 2; ++part)
        for (size_t i = 0; i < sizes[part]; ++i)
        {
            hash ^= bytes[part][i];
            hash *= 16777619u;
        }
    return hash;
}

String ckToString(const ClientKey *const self)
{
    char           ip[INET_ADDRSTRLEN];
    struct in_addr address = {.s_addr = self->ip};
    inet_ntop(AF_INET, &address, ip, sizeof(ip));
    return sInitFormat("%s:%u", ip, ntohs(self->port));
}
