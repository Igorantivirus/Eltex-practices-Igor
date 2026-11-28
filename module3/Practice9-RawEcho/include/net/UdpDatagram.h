#pragma once

#include <netinet/in.h>

#include <utils/String.h>

// Полученная UDP-датаграмма: откуда, куда и данные.
typedef struct
{
    struct sockaddr_in source;
    struct sockaddr_in destination;
    String             payload;
} UdpDatagram;

UdpDatagram udInit();
void        udFree(UdpDatagram *const self);
