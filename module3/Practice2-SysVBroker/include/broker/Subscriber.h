#pragma once

#include <stdbool.h>
#include <sys/types.h>

#include <ipc/MessageQueue.h>
#include <utils/DynamicArray.h>

typedef struct
{
    MessageQueue queue_;
    DynamicArray topics_; // DynamicArray<String>
    pid_t        pid_;
} Subscriber;

Subscriber subInit();
void       subFree(Subscriber *const self);

bool subAddTopic(Subscriber *const self, const char *const topic);
bool subStart(Subscriber *const self); // открыть очередь и отправить subscribe по всем темам
void subRun(Subscriber *const self);   // приём до сигнала или удаления очереди
void subStop(Subscriber *const self);  // unsubscribe по всем темам
