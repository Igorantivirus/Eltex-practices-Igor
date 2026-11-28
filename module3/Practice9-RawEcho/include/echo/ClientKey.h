#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <netinet/in.h>

#include <utils/String.h>

// Идентификатор клиента: пара ip:port (оба поля - в сетевом порядке байтов)
typedef struct
{
    in_addr_t ip;
    in_port_t port;
} ClientKey;

ClientKey ckFromAddress(const struct sockaddr_in *const address);
bool      ckEquals(const ClientKey *const left, const ClientKey *const right);
uint32_t  ckHash(const ClientKey *const self);
String    ckToString(const ClientKey *const self); // "127.0.0.1:40000"
