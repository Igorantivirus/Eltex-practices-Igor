#include <stdlib.h>
#include <string.h>

#include <utils/ByteBuffer.h>

// private:

#define BYTE_BUFFER_NEXT_SIZE(s) ((s) * 3 / 2 + 64)

static bool bbReserve(ByteBuffer *const self, const size_t capacity)
{
    if (self->capacity_ >= capacity)
        return true;
    size_t newCapacity = BYTE_BUFFER_NEXT_SIZE(self->capacity_);
    if (newCapacity < capacity)
        newCapacity = capacity;
    uint8_t *newData = realloc(self->data_, newCapacity);
    if (!newData)
        return false;
    self->data_ = newData;
    self->capacity_ = newCapacity;
    return true;
}

// public:

ByteBuffer bbInit()
{
    ByteBuffer res;
    res.data_ = NULL;
    res.size = 0;
    res.capacity_ = 0;
    return res;
}

void bbFree(ByteBuffer *const self)
{
    free(self->data_);
    *self = bbInit();
}

void bbFreeVoid(void *self)
{
    bbFree(self);
}

bool bbAppend(ByteBuffer *const self, const void *const data, const size_t size)
{
    if (size == 0)
        return true;
    if (!bbReserve(self, self->size + size))
        return false;
    memcpy(self->data_ + self->size, data, size);
    self->size += size;
    return true;
}

bool bbAppendU8(ByteBuffer *const self, const uint8_t value)
{
    return bbAppend(self, &value, 1);
}

bool bbAppendU16(ByteBuffer *const self, const uint16_t value)
{
    uint8_t bytes[2] = {(uint8_t)(value >> 8), (uint8_t)value};
    return bbAppend(self, bytes, sizeof(bytes));
}

bool bbAppendU32(ByteBuffer *const self, const uint32_t value)
{
    return bbAppendU16(self, (uint16_t)(value >> 16)) && bbAppendU16(self, (uint16_t)value);
}

bool bbAppendU64(ByteBuffer *const self, const uint64_t value)
{
    return bbAppendU32(self, (uint32_t)(value >> 32)) && bbAppendU32(self, (uint32_t)value);
}

void bbConsume(ByteBuffer *const self, const size_t size)
{
    if (size >= self->size)
    {
        self->size = 0;
        return;
    }
    memmove(self->data_, self->data_ + size, self->size - size);
    self->size -= size;
}

void bbClear(ByteBuffer *const self)
{
    self->size = 0;
}

const uint8_t *bbData(const ByteBuffer *const self)
{
    return self->data_;
}

bool bbIsEmpty(const ByteBuffer *const self)
{
    return self->size == 0;
}

uint16_t bbPeekU16(const ByteBuffer *const self, const size_t offset)
{
    const uint8_t *p = self->data_ + offset;
    return (uint16_t)((p[0] << 8) | p[1]);
}

uint32_t bbPeekU32(const ByteBuffer *const self, const size_t offset)
{
    return ((uint32_t)bbPeekU16(self, offset) << 16) | bbPeekU16(self, offset + 2);
}

uint64_t bbPeekU64(const ByteBuffer *const self, const size_t offset)
{
    return ((uint64_t)bbPeekU32(self, offset) << 32) | bbPeekU32(self, offset + 4);
}
