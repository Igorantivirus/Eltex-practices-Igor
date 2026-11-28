#pragma once

#include <stdbool.h>
#include <stdint.h>

// Однократный таймер на основе timerfd: истечение времени - это просто
// "дескриптор стал читаемым", поэтому таймер ждётся в том же select, что и команды.
// Никаких циклов ожидания и sleep.
typedef struct
{
    int fd_;
} TaskTimer;

TaskTimer ttInit();
bool      ttCreate(TaskTimer *const self);
void      ttClose(TaskTimer *const self);

bool     ttStart(const TaskTimer *const self, const uint32_t seconds);
bool     ttIsRunning(const TaskTimer *const self);
uint32_t ttRemainingSeconds(const TaskTimer *const self); // с округлением вверх
void     ttAcknowledge(const TaskTimer *const self);      // прочитать срабатывание, иначе select будет будить снова

int ttFd(const TaskTimer *const self);
