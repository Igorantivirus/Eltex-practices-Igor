#pragma once

#include <stdbool.h>
#include <sys/types.h>

#include <ipc/PosixQueue.h>
#include <utils/String.h>

#define CHAT_PRIORITY_TEXT 1
#define CHAT_PRIORITY_END 10 // заранее известный приоритет "собеседник завершил работу"
#define CHAT_EXIT_COMMAND "/exit"

// p2p-чат на двух очередях POSIX:
//   создатель:   принимает из <name>_1, отправляет в <name>_2
//   подключённый: отправляет в <name>_1, принимает из <name>_2
typedef struct
{
    PosixQueue receive_;
    PosixQueue send_;
    bool       isCreator_;
} Chat;

Chat chatInit();
bool chatOpen(Chat *const self, const char *const baseName);
int  chatRun(Chat *const self); // fork: потомок принимает, родитель отправляет. Возвращает код выхода.
void chatFree(Chat *const self);
