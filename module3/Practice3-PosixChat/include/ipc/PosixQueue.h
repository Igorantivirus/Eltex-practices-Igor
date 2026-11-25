#pragma once

#include <mqueue.h>
#include <stdbool.h>

#include <utils/String.h>

#define PQ_MAX_MESSAGES 10
#define PQ_MESSAGE_SIZE 256

typedef enum
{
    PqResultOk,
    PqResultInterrupted, // прервано сигналом
    PqResultFull,        // очередь переполнена (неблокирующая отправка)
    PqResultTooLong,
    PqResultError
} PqResult;

// Обёртка над очередью сообщений POSIX (mq_*)
typedef struct
{
    mqd_t  mqd_;
    String name_;
    bool   isOwner_; // создатель удаляет очередь (mq_unlink)
} PosixQueue;

PosixQueue pqInit();

// Создать новую очередь. false + errno == EEXIST, если она уже есть.
bool pqCreate(PosixQueue *const self, const char *const name, const bool nonBlocking);
bool pqOpen(PosixQueue *const self, const char *const name, const bool nonBlocking);

PqResult pqSend(const PosixQueue *const self, const String *const text, const unsigned priority);
PqResult pqReceive(const PosixQueue *const self, String *const text, unsigned *const priority);

const char *pqName(const PosixQueue *const self);
bool        pqIsOwner(const PosixQueue *const self);
void        pqReleaseOwnership(PosixQueue *const self); // после fork: удалять очередь будет другой процесс

void pqClose(PosixQueue *const self);   // закрыть дескриптор
void pqDestroy(PosixQueue *const self); // закрыть, удалить (если владелец), освободить память
