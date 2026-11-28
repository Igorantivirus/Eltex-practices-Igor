#pragma once

#include <stdbool.h>
#include <stddef.h>

#include <ipc/IpcResult.h>

// Двунаправленный канал между двумя процессами - одна сторона связи.
// Остальной код работает только через эти методы и не знает, что внутри.
// Сейчас реализация - два pipe; чтобы перейти, например, на socketpair,
// достаточно переписать IpcChannel.c и IpcChannelPair.c.
typedef struct
{
    int readFd_;
    int writeFd_;
} IpcChannel;

IpcChannel icInit();

// Отправить/принять ровно size байт (сообщения меньше PIPE_BUF пишутся атомарно)
IpcResult icSend(const IpcChannel *const self, const void *const data, const size_t size);
IpcResult icReceive(const IpcChannel *const self, void *const data, const size_t size);

int  icReadFd(const IpcChannel *const self); // дескриптор для select: "пришли данные"
bool icIsOpen(const IpcChannel *const self);
void icClose(IpcChannel *const self);
