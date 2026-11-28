#pragma once

#include <stddef.h>

#include <utils/DynamicArray.h>

// Обработчик команды. context - объект, которым управляет CLI (здесь - Dispatcher),
// args - DynamicArray<String> аргументов без имени команды (количество уже проверено).
typedef void (*CliCommandHandler)(void *context, const DynamicArray *args);

typedef struct
{
    const char       *name;
    const char       *argsUsage; // "<pid> <task_timer>" - для подсказки
    const char       *description;
    size_t            argCount;
    CliCommandHandler handler;
} CliCommand;
