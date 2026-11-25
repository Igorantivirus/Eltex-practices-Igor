#include <errno.h>
#include <signal.h>
#include <string.h>

#include <numbers/BlockList.h>

// private:

static BlockListHeader *blHeader(const BlockList *const self)
{
    return (BlockListHeader *)self->base_;
}

static ShmBlock *blBlockAt(const BlockList *const self, const uint32_t offset)
{
    if (offset == 0 || offset + sizeof(ShmBlock) > self->size_)
        return NULL;
    return (ShmBlock *)(self->base_ + offset);
}

static size_t blockBytes(const size_t count)
{
    return sizeof(ShmBlock) + count * sizeof(int32_t);
}

// public:

BlockList blInit(void *const base, const size_t size)
{
    BlockList res;
    res.base_ = base;
    res.size_ = size;
    return res;
}

void blFormat(const BlockList *const self)
{
    BlockListHeader *header = blHeader(self);
    memset(header, 0, sizeof(*header));
    header->freeOffset = sizeof(BlockListHeader);
}

size_t blMaxFittingCount(const BlockList *const self)
{
    const size_t used = blHeader(self)->freeOffset;
    if (used + blockBytes(1) > self->size_)
        return 0;
    return (self->size_ - used - sizeof(ShmBlock)) / sizeof(int32_t);
}

bool blAppend(const BlockList *const self, const DynamicArray *const numbers)
{
    if (numbers->size == 0 || numbers->size > blMaxFittingCount(self))
        return false;

    BlockListHeader *header = blHeader(self);
    const uint32_t   offset = header->freeOffset;
    ShmBlock        *block = blBlockAt(self, offset);

    block->next = 0;
    for (size_t i = 0; i < numbers->size; ++i)
        block->numbers[i] = *(int32_t *)daGetAt(numbers, i);
    block->count = (int32_t)numbers->size; // count - последним: набор становится виден целиком

    // Подцепляем новый блок к концу списка
    ShmBlock *last = blBlockAt(self, header->lastBlock);
    if (last)
        last->next = offset;
    else
        header->firstBlock = offset;
    header->lastBlock = offset;
    header->freeOffset = offset + (uint32_t)blockBytes(numbers->size);
    ++header->blocksTotal;
    return true;
}

bool blTakeUnprocessed(const BlockList *const self, DynamicArray *const out, uint32_t *const blockNumber)
{
    uint32_t number = 1;
    for (ShmBlock *block = blBlockAt(self, blHeader(self)->firstBlock); block; block = blBlockAt(self, block->next), ++number)
    {
        if (block->count == 0)
            continue;
        daClear(out);
        for (int32_t i = 0; i < block->count; ++i)
            daPushBack(out, &block->numbers[i]);
        block->count = 0; // помечаем набор как обработанный
        *blockNumber = number;
        return true;
    }
    return false;
}

bool blIsAllProcessed(const BlockList *const self)
{
    for (ShmBlock *block = blBlockAt(self, blHeader(self)->firstBlock); block; block = blBlockAt(self, block->next))
        if (block->count != 0)
            return false;
    return true;
}

bool blIsGenerationDone(const BlockList *const self)
{
    return blHeader(self)->generationDone != 0;
}

void blSetGenerationDone(const BlockList *const self)
{
    blHeader(self)->generationDone = 1;
}

uint32_t blBlocksTotal(const BlockList *const self)
{
    return blHeader(self)->blocksTotal;
}

bool blIsProducerExited(const BlockList *const self)
{
    return blHeader(self)->producerExited != 0;
}

void blSetProducerExited(const BlockList *const self)
{
    blHeader(self)->producerExited = 1;
}

bool blRegisterConsumer(const BlockList *const self, const pid_t pid)
{
    BlockListHeader *header = blHeader(self);
    for (size_t i = 0; i < BL_MAX_CONSUMERS; ++i)
        if (header->consumers[i] == 0)
        {
            header->consumers[i] = (int32_t)pid;
            return true;
        }
    return false;
}

void blUnregisterConsumer(const BlockList *const self, const pid_t pid)
{
    BlockListHeader *header = blHeader(self);
    for (size_t i = 0; i < BL_MAX_CONSUMERS; ++i)
        if (header->consumers[i] == (int32_t)pid)
            header->consumers[i] = 0;
}

size_t blAliveConsumers(const BlockList *const self)
{
    BlockListHeader *header = blHeader(self);
    size_t           alive = 0;
    for (size_t i = 0; i < BL_MAX_CONSUMERS; ++i)
    {
        if (header->consumers[i] == 0)
            continue;
        if (kill((pid_t)header->consumers[i], 0) == 0 || errno != ESRCH)
            ++alive;
        else
            header->consumers[i] = 0; // процесс убит, не успев отписаться
    }
    return alive;
}
