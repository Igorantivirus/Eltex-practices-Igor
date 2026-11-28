#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <echo/ClientKey.h>

typedef struct ClientNode ClientNode; // элемент цепочки, детали - в ClientTable.c

// Хеш-таблица "клиент -> количество его сообщений" с разрешением коллизий цепочками.
// При заполнении больше чем на 75% число корзин удваивается.
typedef struct
{
    ClientNode **buckets_;
    size_t       bucketCount_;
    size_t       size_;
} ClientTable;

ClientTable ctInit();
void        ctFree(ClientTable *const self);

// Увеличивает счётчик клиента (новый клиент начинает с 1) и возвращает новое значение. 0 - нет памяти.
uint32_t ctNextNumber(ClientTable *const self, const ClientKey *const key);
bool     ctRemove(ClientTable *const self, const ClientKey *const key); // false - такого клиента не было
size_t   ctSize(const ClientTable *const self);
