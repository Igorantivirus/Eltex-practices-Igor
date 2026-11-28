#include <protocol/TaxiMessage.h>

TaxiMessage tmMake(const TaxiMessageType type, const uint32_t seconds)
{
    TaxiMessage res;
    res.type = (uint32_t)type;
    res.seconds = seconds;
    return res;
}

TaxiMessageType tmType(const TaxiMessage *const self)
{
    return (TaxiMessageType)self->type;
}

IpcResult tmSend(const TaxiMessage *const self, const IpcChannel *const channel)
{
    return icSend(channel, self, sizeof(*self));
}

IpcResult tmReceive(TaxiMessage *const self, const IpcChannel *const channel)
{
    return icReceive(channel, self, sizeof(*self));
}
