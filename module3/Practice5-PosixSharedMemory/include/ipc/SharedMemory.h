#pragma once

#include <stdbool.h>
#include <stddef.h>

#include <utils/String.h>

// Разделяемая память POSIX: shm_open + ftruncate + mmap
typedef struct
{
    void  *base_;
    size_t size_;
    String name_;
    bool   isOwner_; // владелец удаляет имя сегмента (shm_unlink)
} SharedMemory;

SharedMemory shmInit();

bool shmCreate(SharedMemory *const self, const char *const name, const size_t size); // создать и отобразить
bool shmOpen(SharedMemory *const self, const char *const name);                      // отобразить существующий
void shmDetach(SharedMemory *const self);                                            // munmap (сам объект остаётся)
void shmRemove(SharedMemory *const self);                                            // munmap + shm_unlink (только владелец)

void  *shmBase(const SharedMemory *const self);
size_t shmSize(const SharedMemory *const self);
