#pragma once

#include <semaphore.h>
#include <stdbool.h>

#include <utils/String.h>

// Именованный семафор POSIX, используется как мьютекс:
//   1 - свободно, 0 - занято;  lock = sem_wait (ждать > 0 и уменьшить), unlock = sem_post.
typedef struct
{
    sem_t *sem_;
    String name_;
    bool   isOwner_; // владелец удаляет имя семафора (sem_unlink)
} Semaphore;

Semaphore semInit();

// Создать новый семафор с начальным значением. false + errno == EEXIST, если уже есть.
bool semCreate(Semaphore *const self, const char *const name, const unsigned initialValue);
bool semOpen(Semaphore *const self, const char *const name);
void semClose(Semaphore *const self);  // закрыть у себя
void semRemove(Semaphore *const self); // закрыть и удалить имя (только владелец)

bool semLock(const Semaphore *const self);
bool semUnlock(const Semaphore *const self);
