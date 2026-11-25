#pragma once

#include <sys/ipc.h>

// Общий ключ для сегмента памяти и семафора (у них разные пространства имён)
#define IPC_KEY_PATH "/tmp"
#define IPC_KEY_PROJECT 'S'

static inline key_t ipcDefaultKey()
{
    return ftok(IPC_KEY_PATH, IPC_KEY_PROJECT);
}
