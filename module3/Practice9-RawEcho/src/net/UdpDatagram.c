#include <net/UdpDatagram.h>

#include <string.h>

UdpDatagram udInit()
{
    UdpDatagram res;
    memset(&res.source, 0, sizeof(res.source));
    memset(&res.destination, 0, sizeof(res.destination));
    res.payload = sInitEmpty();
    return res;
}

void udFree(UdpDatagram *const self)
{
    sFree(&self->payload);
}
