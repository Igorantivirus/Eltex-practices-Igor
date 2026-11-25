#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <utils/DynamicArray.h>
#include <utils/String.h>

typedef enum
{
    ArgsParseResultOk,
    ArgsParseResultHelp,
    ArgsParseResultNoFiles,
    ArgsParseResultInvalidArg
} ArgsParseResult;

typedef struct
{
    String       pipeName;  // пусто -> неименованный канал
    uint32_t     blockSize; // размер блока передачи
    DynamicArray files;     // DynamicArray<const char*> - указывают в argv
} CopyConfig;

CopyConfig      ccInit();
void            ccFree(CopyConfig *const self);
ArgsParseResult ccParse(CopyConfig *const self, int argc, char **argv);
void            ccPrintUsage(const char *const programName);

// Создаёт канал, порождает потомка, передаёт файлы. Возвращает код выхода.
int copyAppRun(const CopyConfig *const config);
