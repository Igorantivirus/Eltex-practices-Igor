#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <channel/Channel.h>
#include <utils/String.h>

#define MESSAGE_MAX_PAYLOAD 4096u

typedef enum
{
    MessageTypeReady,    // потомок -> родитель: готов принять файл
    MessageTypeFileInfo, // родитель -> потомок: имя файла + размер
    MessageTypeData,     // родитель -> потомок: очередной блок файла
    MessageTypeAbort,    // родитель -> потомок: передача файла прервана
    MessageTypeFinish    // родитель -> потомок: файлов больше нет, завершайся
} MessageType;

// То, что реально уходит в канал перед полезной нагрузкой
typedef struct
{
    uint32_t type;
    uint32_t size; // размер полезной нагрузки в байтах
} MessageHeader;

// Полезная нагрузка MessageTypeFileInfo: [FileInfoHeader][имя файла без '\0']
typedef struct
{
    uint64_t fileSize;
    uint32_t nameLength;
} FileInfoHeader;

typedef struct
{
    MessageHeader header;
    uint8_t       payload[MESSAGE_MAX_PAYLOAD];
} Message;

// Конструкторы
Message msgInit(const MessageType type);
bool    msgInitFileInfo(Message *const self, const char *const fileName, const uint64_t fileSize);
bool    msgInitData(Message *const self, const void *const data, const uint32_t size);

// Передача
bool msgSend(const Message *const self, const Channel *const channel);
bool msgReceive(Message *const self, const Channel *const channel);

// Доступ к полям
MessageType    msgType(const Message *const self);
uint32_t       msgSize(const Message *const self);
const uint8_t *msgData(const Message *const self);
bool           msgParseFileInfo(const Message *const self, String *const fileName, uint64_t *const fileSize);

const char *msgTypeName(const MessageType type);
