#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <sys/types.h>

// Сегмент разделяемой памяти System V
typedef struct
{
    int    id_;
    void  *base_;
    size_t size_;
    bool   isOwner_;
} SharedMemory;

SharedMemory shmInit();

bool shmCreate(SharedMemory *const self, const key_t key, const size_t size); // создать и подключить
bool shmOpen(SharedMemory *const self, const key_t key);                      // подключить существующий
void shmDetach(SharedMemory *const self);
bool shmRemove(SharedMemory *const self); // отключить и пометить на удаление (только владелец)

bool   shmAttachedCount(const SharedMemory *const self, size_t *const count); // сколько процессов подключено
void  *shmBase(const SharedMemory *const self);
size_t shmSize(const SharedMemory *const self);
