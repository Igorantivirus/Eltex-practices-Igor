#pragma once

#include <stdbool.h>
#include <sys/types.h>

#include <ipc/MessageQueue.h>
#include <utils/String.h>

typedef struct
{
    MessageQueue queue_;
    String       topic_;
    pid_t        pid_;
    unsigned     intervalMs; // 0 - сообщения вводятся с stdin, иначе генерируются автоматически
} Publisher;

Publisher pubInit(const unsigned intervalMs);
void      pubFree(Publisher *const self);

bool pubSetTopic(Publisher *const self, const char *const topic);
bool pubStart(Publisher *const self); // открыть очередь, зарегистрироваться у брокера
void pubRun(Publisher *const self);   // отправка до сигнала / EOF / удаления очереди
void pubStop(Publisher *const self);  // сообщить брокеру о завершении
