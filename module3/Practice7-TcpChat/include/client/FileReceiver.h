#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <protocol/Packet.h>
#include <utils/DynamicArray.h>
#include <utils/String.h>

// Принимаемый файл: одновременно файлы могут слать несколько участников,
// поэтому куски сопоставляются по нику отправителя.
typedef struct
{
    String   sender;
    String   path;
    int      fd;
    uint64_t expected;
    uint64_t received;
} IncomingFile;

typedef struct
{
    String       directory_;
    DynamicArray files_; // DynamicArray<IncomingFile>
} FileReceiver;

FileReceiver frInit(const char *const directory);
void         frFree(FileReceiver *const self); // недокачанные файлы удаляются

// Обрабатывает FileStart / FileChunk / FileEnd / FileAbort
void frHandle(FileReceiver *const self, const Packet *const packet);
