#pragma once

#include <stdint.h>

#include <ipc/IpcChannel.h>
#include <ipc/IpcResult.h>
#include <protocol/TaxiMessageType.h>

// Сообщение фиксированного размера: читается одним icReceive, границы не теряются
typedef struct
{
    uint32_t type; // TaxiMessageType
    uint32_t seconds;
} TaxiMessage;

TaxiMessage     tmMake(const TaxiMessageType type, const uint32_t seconds);
TaxiMessageType tmType(const TaxiMessage *const self);

IpcResult tmSend(const TaxiMessage *const self, const IpcChannel *const channel);
IpcResult tmReceive(TaxiMessage *const self, const IpcChannel *const channel);
