#pragma once

#include <stdbool.h>

#include <ipc/Semaphore.h>
#include <ipc/SharedMemory.h>
#include <numbers/BlockList.h>

typedef struct
{
    unsigned intervalMs;   // пауза после обработки набора
    unsigned waitStartSec; // сколько ждать появления производителя
} ConsumerConfig;

typedef struct
{
    ConsumerConfig config;
    SharedMemory   memory_;
    Semaphore      semaphore_;
    BlockList      list_;
    unsigned       processed;
} Consumer;

Consumer cnInit(const ConsumerConfig config);

bool cnStart(Consumer *const self); // подключиться к сегменту производителя
void cnRun(Consumer *const self);   // обрабатывать наборы, пока всё не обработано
void cnStop(Consumer *const self);  // отключить разделяемую память
