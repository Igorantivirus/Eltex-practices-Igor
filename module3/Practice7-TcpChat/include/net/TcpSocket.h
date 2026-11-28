#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <utils/ByteBuffer.h>
#include <utils/String.h>

typedef enum
{
    TcpIoOk,         // что-то прочитано/записано
    TcpIoWouldBlock, // неблокирующий сокет: данных/места пока нет
    TcpIoClosed,     // другая сторона закрыла соединение
    TcpIoError
} TcpIoResult;

typedef struct
{
    int fd_;
} TcpSocket;

TcpSocket tsInit();
TcpSocket tsFromFd(const int fd);

bool tsListen(TcpSocket *const self, const uint16_t port);
bool tsAccept(const TcpSocket *const self, TcpSocket *const client, String *const address);
bool tsConnect(TcpSocket *const self, const char *const host, const uint16_t port);

bool tsSetNonBlocking(const TcpSocket *const self);
int  tsFd(const TcpSocket *const self);

// Прочитать всё доступное и дописать в buffer (один или несколько read)
TcpIoResult tsReadAvailable(const TcpSocket *const self, ByteBuffer *const buffer);
// Записать сколько получится из buffer и убрать записанное
TcpIoResult tsWriteSome(const TcpSocket *const self, ByteBuffer *const buffer);
// Блокирующая запись всего буфера
bool        tsWriteAll(const TcpSocket *const self, const ByteBuffer *const buffer);

void tsClose(TcpSocket *const self);
