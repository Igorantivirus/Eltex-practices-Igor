#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <utils/ByteBuffer.h>
#include <utils/String.h>

// Пакет в TCP-потоке (все числа - в сетевом порядке байтов):
//   [u8 тип][u16 длина ника][u32 длина тела][ник][тело]
// TCP - поток байтов без границ сообщений, поэтому каждый пакет предваряется длинами.
// Поле "ник" клиент оставляет пустым, сервер подставляет ник отправителя при пересылке.

#define PACKET_HEADER_SIZE 7
#define PACKET_MAX_NICK 32
#define PACKET_MAX_BODY (64 * 1024)
#define PACKET_FILE_CHUNK (16 * 1024)

typedef enum
{
    PacketTypeHello = 1, // клиент -> сервер: представление (ник в теле)
    PacketTypeText,      // текст сообщения
    PacketTypeFileStart, // начало файла: тело = [u64 размер][имя]
    PacketTypeFileChunk, // очередной кусок файла
    PacketTypeFileEnd,   // файл передан целиком
    PacketTypeFileAbort, // передача прервана (отправитель отключился)
    PacketTypeInfo,      // сервер -> клиент: служебное сообщение (кто вошёл/вышел)
    PacketTypeError      // сервер -> клиент: ошибка, после неё соединение закрывается
} PacketType;

typedef enum
{
    PacketDecodeOk,
    PacketDecodeNeedMore, // пакет пришёл не целиком - ждём ещё данных
    PacketDecodeInvalid   // мусор в потоке
} PacketDecodeResult;

typedef struct
{
    PacketType type;
    String     sender;
    ByteBuffer body;
} Packet;

Packet pkInit(const PacketType type, const char *const sender);
Packet pkInitText(const PacketType type, const char *const sender, const char *const text);
void   pkFree(Packet *const self);

bool               pkEncode(const Packet *const self, ByteBuffer *const out); // дописывает в out
PacketDecodeResult pkDecode(Packet *const self, ByteBuffer *const in);        // забирает пакет из начала in

// Тело как строка (для Hello/Text/Info/Error)
String pkBodyText(const Packet *const self);

// Тело FileStart
bool pkInitFileStart(Packet *const self, const char *const fileName, const uint64_t fileSize);
bool pkParseFileStart(const Packet *const self, String *const fileName, uint64_t *const fileSize);

const char *pkTypeName(const PacketType type);
