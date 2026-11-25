#pragma once

#include <stdbool.h>

#include <channel/Channel.h>

#define FILE_RECEIVER_SUFFIX ".copy"

// Дочерняя сторона: принимает файлы и пишет их в "<имя>.copy"
typedef struct
{
    const Channel *channel_;
    unsigned       filesReceived;
    unsigned       filesFailed;
} FileReceiver;

FileReceiver frInit(const Channel *const channel);

// Главный цикл потомка: READY -> файл -> READY -> ... -> FINISH.
// false - канал оборвался без команды FINISH.
bool frRun(FileReceiver *const self);
