#pragma once

#include <stdbool.h>
#include <stddef.h>

#include <utils/String.h>

// Двунаправленный канал между родителем и потомком.
// Внутри это ДВА однонаправленных канала:
//   * родитель -> потомок (данные файлов, команды);
//   * потомок -> родитель (сообщения о готовности).
// Неименованный вариант - два pipe(), именованный - два FIFO:
//   "<name>_down" (родитель -> потомок) и "<name>_up" (потомок -> родитель).
typedef struct
{
    int    readFd_;
    int    writeFd_;
    int    pipes_[2][2]; // [0] - родитель->потомок, [1] - потомок->родитель
    String downPath_;    // путь FIFO родитель->потомок (только для именованного)
    String upPath_;      // путь FIFO потомок->родитель (только для именованного)
    bool   isNamed_;
    bool   isOwner_; // владелец удаляет FIFO из файловой системы
} Channel;

Channel chInit();

// Вызывается ДО fork. name == NULL -> неименованный канал.
bool chCreate(Channel *const self, const char *const name);

// Вызываются ПОСЛЕ fork, каждая сторона открывает/закрывает свои концы.
bool chOpenParentSide(Channel *const self);
bool chOpenChildSide(Channel *const self);

// Гарантированная запись/чтение ровно size байт. false - ошибка или EOF.
bool chWrite(const Channel *const self, const void *const data, const size_t size);
bool chRead(const Channel *const self, void *const data, const size_t size);

bool chIsNamed(const Channel *const self);

void chClose(Channel *const self);   // закрыть дескрипторы
void chDestroy(Channel *const self); // закрыть, удалить FIFO (если владелец), освободить память
