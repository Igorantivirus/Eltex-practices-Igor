#pragma once

#include <stdbool.h>
#include <sys/types.h>

#include <utils/String.h>

#define BROKER_TYPE 1 // "приоритет" сообщений для брокера

// Форматы текста сообщений:
//   send,<pid>,<topic>,<payload>   издатель -> брокер -> подписчики
//   subscribe,<pid>,<topic>        подписчик -> брокер
//   unsubscribe,<pid>,<topic>      подписчик -> брокер
//   publish,<pid>,<topic>          издатель -> брокер (регистрация, чтобы брокер знал, кого уведомлять)
//   unpublish,<pid>,<topic>        издатель -> брокер (издатель завершился)
typedef enum
{
    CommandTypeSend,
    CommandTypeSubscribe,
    CommandTypeUnsubscribe,
    CommandTypePublish,
    CommandTypeUnpublish
} CommandType;

typedef struct
{
    CommandType type;
    pid_t       pid;
    String      topic;
    String      payload; // только для send
} Command;

Command cmdInit(const CommandType type, const pid_t pid, const char *const topic, const char *const payload);
void    cmdFree(Command *const self);

bool   cmdParse(Command *const self, const String *const text);
String cmdFormat(const Command *const self);

const char *cmdTypeName(const CommandType type);
bool        cmdIsValidTopic(const char *const topic);
