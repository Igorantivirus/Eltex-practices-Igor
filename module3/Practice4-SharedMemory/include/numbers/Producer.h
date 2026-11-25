#pragma once

#include <stdbool.h>
#include <stddef.h>

#include <ipc/Semaphore.h>
#include <ipc/SharedMemory.h>
#include <numbers/BlockList.h>

typedef struct
{
    size_t   memorySize; // размер сегмента в байтах
    unsigned intervalMs; // период генерации
    unsigned maxCount;   // максимум чисел в наборе
} ProducerConfig;

typedef struct
{
    ProducerConfig config;
    SharedMemory   memory_;
    Semaphore      semaphore_;
    BlockList      list_;
} Producer;

Producer prInit(const ProducerConfig config);

bool prStart(Producer *const self);         // создать сегмент и семафор
void prGenerate(Producer *const self);      // генерировать наборы, пока есть место
void prWaitProcessed(Producer *const self); // ждать, пока потребители всё обработают
void prStop(Producer *const self);          // удалить сегмент и семафор
