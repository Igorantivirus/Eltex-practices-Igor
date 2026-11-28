#pragma once

#include <stdbool.h>

#include <ipc/IpcChannel.h>

// Заготовка канала: создаётся ДО fork, после fork каждый процесс забирает свою сторону.
// Забирающий получает свои дескрипторы, а чужие закрываются - иначе конец передачи
// (EOF) никогда не наступит.
typedef struct
{
    int toChild_[2];  // pipe родитель -> потомок
    int toParent_[2]; // pipe потомок -> родитель
} IpcChannelPair;

IpcChannelPair icpInit();
bool           icpCreate(IpcChannelPair *const self);

IpcChannel icpTakeParentSide(IpcChannelPair *const self);
IpcChannel icpTakeChildSide(IpcChannelPair *const self);

void icpClose(IpcChannelPair *const self); // если fork не состоялся
