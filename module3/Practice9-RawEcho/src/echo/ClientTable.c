#include <echo/ClientTable.h>

#include <stdlib.h>

// private:

#define CLIENT_TABLE_INITIAL_BUCKETS 16
#define CLIENT_TABLE_MAX_LOAD_NUM 3 // коэффициент заполнения 3/4
#define CLIENT_TABLE_MAX_LOAD_DEN 4

struct ClientNode
{
    ClientKey   key;
    uint32_t    counter;
    ClientNode *next;
};

static size_t ctIndex(const size_t bucketCount, const ClientKey *const key)
{
    return ckHash(key) & (bucketCount - 1); // число корзин - степень двойки
}

static ClientNode *ctFind(const ClientTable *const self, const ClientKey *const key)
{
    if (!self->buckets_)
        return NULL;
    for (ClientNode *node = self->buckets_[ctIndex(self->bucketCount_, key)]; node; node = node->next)
        if (ckEquals(&node->key, key))
            return node;
    return NULL;
}

// Переносит узлы в новый массив корзин (сами узлы не копируются)
static bool ctRehash(ClientTable *const self, const size_t newBucketCount)
{
    ClientNode **newBuckets = calloc(newBucketCount, sizeof(ClientNode *));
    if (!newBuckets)
        return false;
    for (size_t i = 0; i < self->bucketCount_; ++i)
    {
        ClientNode *node = self->buckets_[i];
        while (node)
        {
            ClientNode *next = node->next;
            size_t      index = ctIndex(newBucketCount, &node->key);
            node->next = newBuckets[index];
            newBuckets[index] = node;
            node = next;
        }
    }
    free(self->buckets_);
    self->buckets_ = newBuckets;
    self->bucketCount_ = newBucketCount;
    return true;
}

static bool ctEnsureCapacity(ClientTable *const self)
{
    if (!self->buckets_)
        return ctRehash(self, CLIENT_TABLE_INITIAL_BUCKETS);
    if ((self->size_ + 1) * CLIENT_TABLE_MAX_LOAD_DEN > self->bucketCount_ * CLIENT_TABLE_MAX_LOAD_NUM)
        return ctRehash(self, self->bucketCount_ * 2);
    return true;
}

// public:

ClientTable ctInit()
{
    ClientTable res;
    res.buckets_ = NULL;
    res.bucketCount_ = 0;
    res.size_ = 0;
    return res;
}

void ctFree(ClientTable *const self)
{
    for (size_t i = 0; i < self->bucketCount_; ++i)
    {
        ClientNode *node = self->buckets_[i];
        while (node)
        {
            ClientNode *next = node->next;
            free(node);
            node = next;
        }
    }
    free(self->buckets_);
    *self = ctInit();
}

uint32_t ctNextNumber(ClientTable *const self, const ClientKey *const key)
{
    ClientNode *node = ctFind(self, key);
    if (node)
        return ++node->counter;

    if (!ctEnsureCapacity(self))
        return 0;
    node = malloc(sizeof(ClientNode));
    if (!node)
        return 0;
    size_t index = ctIndex(self->bucketCount_, key);
    node->key = *key;
    node->counter = 1;
    node->next = self->buckets_[index];
    self->buckets_[index] = node;
    ++self->size_;
    return node->counter;
}

bool ctRemove(ClientTable *const self, const ClientKey *const key)
{
    if (!self->buckets_)
        return false;
    ClientNode **link = &self->buckets_[ctIndex(self->bucketCount_, key)];
    while (*link)
    {
        if (ckEquals(&(*link)->key, key))
        {
            ClientNode *removed = *link;
            *link = removed->next;
            free(removed);
            --self->size_;
            return true;
        }
        link = &(*link)->next;
    }
    return false;
}

size_t ctSize(const ClientTable *const self)
{
    return self->size_;
}
