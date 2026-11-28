#pragma once

#include <stddef.h>

#include <cli/CliCommand.h>

// Таблица команд опорного пункта. Контекст обработчиков - Dispatcher*.
const CliCommand *taxiCommands(size_t *const count);
