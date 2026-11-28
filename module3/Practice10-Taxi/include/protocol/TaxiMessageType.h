#pragma once

typedef enum
{
    // Опорный пункт -> водитель
    TaxiMessageTypeSendTask, // seconds - длительность задачи
    TaxiMessageTypeGetStatus,
    TaxiMessageTypeShutdown,

    // Водитель -> опорный пункт
    TaxiMessageTypeTaskAccepted, // seconds - длительность принятой задачи
    TaxiMessageTypeBusy,         // seconds - сколько ещё осталось
    TaxiMessageTypeAvailable,
    TaxiMessageTypeTaskFinished // асинхронно: задача выполнена, водитель снова свободен
} TaxiMessageType;
