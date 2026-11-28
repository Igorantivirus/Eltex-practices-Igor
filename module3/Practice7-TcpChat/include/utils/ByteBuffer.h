#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Растущий буфер байтов: данные дописываются в конец и забираются с начала.
// Используется для входных/выходных буферов сокетов и тела пакетов.
typedef struct
{
    uint8_t *data_;
    size_t   size;
    size_t   capacity_;
} ByteBuffer;

ByteBuffer bbInit();
void       bbFree(ByteBuffer *const self);
void       bbFreeVoid(void *self);

bool bbAppend(ByteBuffer *const self, const void *const data, const size_t size);
bool bbAppendU8(ByteBuffer *const self, const uint8_t value);
bool bbAppendU16(ByteBuffer *const self, const uint16_t value); // в сетевом порядке байтов
bool bbAppendU32(ByteBuffer *const self, const uint32_t value);
bool bbAppendU64(ByteBuffer *const self, const uint64_t value);

void bbConsume(ByteBuffer *const self, const size_t size); // выбросить size байт с начала
void bbClear(ByteBuffer *const self);

const uint8_t *bbData(const ByteBuffer *const self);
bool           bbIsEmpty(const ByteBuffer *const self);

// Чтение чисел в сетевом порядке по смещению (без извлечения)
uint16_t bbPeekU16(const ByteBuffer *const self, const size_t offset);
uint32_t bbPeekU32(const ByteBuffer *const self, const size_t offset);
uint64_t bbPeekU64(const ByteBuffer *const self, const size_t offset);
