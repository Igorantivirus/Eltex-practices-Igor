#pragma once

#include <stdbool.h>
#include <sys/types.h>

#include <ipc/MessageQueue.h>
#include <utils/DynamicArray.h>
#include <utils/String.h>

typedef struct
{
    pid_t  pid;
    String topic;
} Subscription;

typedef struct
{
    MessageQueue queue_;
    DynamicArray subscriptions_; // DynamicArray<Subscription>
    DynamicArray publishers_;    // DynamicArray<pid_t>
    unsigned     shutdownTimeoutSec;
} Broker;

Broker brInit(const unsigned shutdownTimeoutSec);
void   brFree(Broker *const self);

bool brStart(Broker *const self);    // создаёт очередь; false - брокер уже запущен или ошибка
void brRun(Broker *const self);      // пересылка сообщений до сигнала завершения
void brShutdown(Broker *const self); // SIGINT всем, ожидание освобождения очереди, удаление
