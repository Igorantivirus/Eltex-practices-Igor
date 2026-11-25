#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <sys/types.h>

#include <utils/String.h>

#define MQ_TEXT_SIZE 1024 // максимальная длина текста сообщения

typedef enum
{
    MqResultOk,
    MqResultInterrupted, // вызов прерван сигналом
    MqResultEmpty,       // IPC_NOWAIT, а сообщений нет / очередь переполнена
    MqResultGone,        // очередь удалена
    MqResultTooLong,     // текст не помещается в сообщение
    MqResultError
} MqResult;

// Обёртка над очередью сообщений System V.
// "Приоритет" из задания - это поле mtype сообщения.
typedef struct
{
    int  id_;
    bool isOwner_; // владелец удаляет очередь
} MessageQueue;

MessageQueue mqInit();
key_t        mqDefaultKey();

bool mqCreateExclusive(MessageQueue *const self, const key_t key); // false + errno == EEXIST, если уже есть
bool mqOpen(MessageQueue *const self, const key_t key);
bool mqRemove(MessageQueue *const self);

MqResult mqSend(const MessageQueue *const self, const long type, const String *const text, const bool wait);
MqResult mqReceive(const MessageQueue *const self, const long type, String *const text, long *const gotType, const bool wait);
bool     mqCount(const MessageQueue *const self, size_t *const count);
bool     mqIsAlive(const MessageQueue *const self);
