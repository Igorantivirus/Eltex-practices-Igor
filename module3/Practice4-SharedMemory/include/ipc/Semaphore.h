#pragma once

#include <stdbool.h>
#include <sys/types.h>

// Двоичный семафор System V (мьютекс) по схеме "0 - свободно, 1 - занято":
//   lock   = { {0, 0, 0}, {0, +1, 0} }  - дождаться нуля и сразу увеличить (атомарно)
//   unlock = { 0, -1, 0 }
typedef struct
{
    int  id_;
    bool isOwner_;
} Semaphore;

Semaphore semInit();

bool semCreate(Semaphore *const self, const key_t key); // false + errno == EEXIST, если уже есть
bool semOpen(Semaphore *const self, const key_t key);
bool semRemove(Semaphore *const self);

bool semLock(const Semaphore *const self); // false - семафор удалён
bool semUnlock(const Semaphore *const self);
