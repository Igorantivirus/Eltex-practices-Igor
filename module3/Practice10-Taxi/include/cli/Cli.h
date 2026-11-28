#pragma once

#include <stddef.h>

#include <cli/CliCommand.h>
#include <cli/CliResult.h>
#include <utils/String.h>

#define CLI_HELP_COMMAND "help"
#define CLI_EXIT_COMMAND "exit"

// Разбор строки и вызов нужной команды из таблицы. Команды help и exit встроены.
typedef struct
{
    const CliCommand *commands_;
    size_t            count_;
    void             *context_;
} Cli;

Cli       cliInit(const CliCommand *const commands, const size_t count, void *const context);
CliResult cliExecute(const Cli *const self, const String *const line);
void      cliPrintHelp(const Cli *const self);
void      cliPrintPrompt(const Cli *const self);
