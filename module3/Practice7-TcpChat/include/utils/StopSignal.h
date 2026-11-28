#pragma once

#include <stdbool.h>

// Глобальный флаг "пора завершаться", который выставляется обработчиком сигнала.
// Обработчик ставится БЕЗ SA_RESTART: блокирующие вызовы (read, msgrcv,
// mq_receive, sleep, ...) прерываются с EINTR, и программа успевает проверить флаг.

bool ssInstall(const int signum);
bool ssInstallDefault(); // SIGINT + SIGTERM
bool ssIsRequested();
void ssRequest();
