#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#include <utils/DynamicArray.h>

// Разметка разделяемой памяти - "односвязный список" наборов чисел:
//
//   [BlockListHeader][ShmBlock 1: count, next, numbers...][ShmBlock 2]...[свободно]
//
// Вместо указателей храним смещения от начала сегмента: у каждого процесса сегмент
// подключён по своему адресу. Смещение 0 занято заголовком, поэтому next == 0
// однозначно означает "последний блок".
// count == 0 - набор уже обработан потребителем.

#define BL_MAX_CONSUMERS 32

// В POSIX нет аналога shm_nattch (сколько процессов подключено к памяти),
// поэтому потребители сами записываются в таблицу pid в заголовке.
typedef struct
{
    uint32_t firstBlock;                  // смещение первого блока (0 - блоков нет)
    uint32_t lastBlock;                   // смещение последнего блока (для быстрого добавления)
    uint32_t freeOffset;                  // начало свободного места
    uint32_t blocksTotal;                 // сколько наборов записано
    uint8_t generationDone;              // производитель закончил генерацию
    uint32_t producerExited;              // производитель завершился (например, по Ctrl+C) - потребителям пора выходить
    int32_t  consumers[BL_MAX_CONSUMERS]; // pid подключённых потребителей, 0 - свободная ячейка
} BlockListHeader;

typedef struct
{
    int32_t  count; // количество чисел; 0 - набор обработан
    uint32_t next;  // смещение следующего блока; 0 - последний
    int32_t  numbers[];
} ShmBlock;

// Объект-"вид" на сегмент: сам память не выделяет и не освобождает.
// Все методы нужно вызывать под семафором.
typedef struct
{
    uint8_t *base_;
    size_t   size_;
} BlockList;

BlockList blInit(void *const base, const size_t size);
void      blFormat(const BlockList *const self); // разметить пустой список (производитель)

size_t blMaxFittingCount(const BlockList *const self);                           // сколько чисел ещё поместится в новый блок
bool   blAppend(const BlockList *const self, const DynamicArray *const numbers); // DynamicArray<int32_t>

// Найти первый необработанный набор, скопировать числа в out и пометить обработанным
bool blTakeUnprocessed(const BlockList *const self, DynamicArray *const out, uint32_t *const blockNumber);

bool     blIsAllProcessed(const BlockList *const self);
bool     blIsGenerationDone(const BlockList *const self);
void     blSetGenerationDone(const BlockList *const self);
uint32_t blBlocksTotal(const BlockList *const self);

bool blIsProducerExited(const BlockList *const self);
void blSetProducerExited(const BlockList *const self);

// Учёт потребителей
bool   blRegisterConsumer(const BlockList *const self, const pid_t pid); // false - нет свободных ячеек
void   blUnregisterConsumer(const BlockList *const self, const pid_t pid);
size_t blAliveConsumers(const BlockList *const self); // ячейки убитых процессов освобождаются
