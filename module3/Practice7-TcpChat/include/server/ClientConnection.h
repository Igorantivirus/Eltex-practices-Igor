#pragma once

#include <stdbool.h>

#include <net/TcpSocket.h>
#include <utils/ByteBuffer.h>
#include <utils/String.h>

// Состояние одного клиента на сервере
typedef struct
{
    TcpSocket  socket;
    String     address;     // ip:port для логов
    String     nick;        // пусто, пока клиент не прислал Hello
    ByteBuffer input;       // принятые, но ещё не разобранные байты
    ByteBuffer output;      // байты, которые ещё не удалось отправить
    bool       sendingFile; // клиент сейчас передаёт файл (для FileAbort при обрыве)
    bool       closing;     // закрыть после отправки output (например, после Error)
} ClientConnection;

ClientConnection *ccCreate(const TcpSocket socket, const String *const address);
void              ccDestroy(ClientConnection *self);
void              ccDestroyVoid(void *self); // для DynamicArray<ClientConnection*>

bool        ccIsRegistered(const ClientConnection *const self);
const char *ccName(const ClientConnection *const self); // ник или адрес
