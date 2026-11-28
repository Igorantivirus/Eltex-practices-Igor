#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <net/TcpSocket.h>
#include <utils/DynamicArray.h>

// TCP-сервер чата. Мультиплексирование - epoll: один поток обслуживает
// слушающий сокет и всех клиентов, все сокеты неблокирующие.
typedef struct
{
    TcpSocket    listener_;
    int          epollFd_;
    DynamicArray clients_; // DynamicArray<ClientConnection*>
} ChatServer;

ChatServer csInit();
bool       csStart(ChatServer *const self, const uint16_t port);
void       csRun(ChatServer *const self); // до SIGINT/SIGTERM
void       csFree(ChatServer *const self);
