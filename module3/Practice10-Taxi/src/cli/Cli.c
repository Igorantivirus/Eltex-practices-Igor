#include <cli/Cli.h>

#include <stdio.h>
#include <string.h>

// private:

// Делит строку на слова по пробелам и табуляциям: DynamicArray<String>
static DynamicArray splitWords(const String *const line)
{
    DynamicArray words = daInitType(String, sFreeVoid);
    const char  *ptr = sCStr(line);
    const char  *end = ptr + line->size;
    while (ptr < end)
    {
        while (ptr < end && (*ptr == ' ' || *ptr == '\t'))
            ++ptr;
        const char *begin = ptr;
        while (ptr < end && *ptr != ' ' && *ptr != '\t')
            ++ptr;
        if (ptr > begin)
        {
            String word = sInitCharArrayN(begin, (size_t)(ptr - begin));
            daPushBack(&words, &word);
        }
    }
    return words;
}

static const CliCommand *cliFind(const Cli *const self, const String *const name)
{
    for (size_t i = 0; i < self->count_; ++i)
        if (sCompareChars(name, self->commands_[i].name) == 0)
            return &self->commands_[i];
    return NULL;
}

// Аргументы без имени команды
static DynamicArray argsOnly(const DynamicArray *const words)
{
    DynamicArray args = daInitType(String, sFreeVoid);
    for (size_t i = 1; i < words->size; ++i)
    {
        String copy = sInitString(daGetAt(words, i));
        daPushBack(&args, &copy);
    }
    return args;
}

static CliResult cliDispatch(const Cli *const self, const DynamicArray *const words)
{
    const String *name = daGetAt(words, 0);
    if (sCompareChars(name, CLI_EXIT_COMMAND) == 0)
        return CliResultExit;
    if (sCompareChars(name, CLI_HELP_COMMAND) == 0)
    {
        cliPrintHelp(self);
        return CliResultOk;
    }

    const CliCommand *command = cliFind(self, name);
    if (!command)
    {
        printf("Неизвестная команда '%s' (help - список команд)\n", sCStr(name));
        return CliResultUnknown;
    }
    if (words->size - 1 != command->argCount)
    {
        printf("Использование: %s %s\n", command->name, command->argsUsage);
        return CliResultWrongArgs;
    }
    DynamicArray args = argsOnly(words);
    command->handler(self->context_, &args);
    daFree(&args);
    return CliResultOk;
}

// public:

Cli cliInit(const CliCommand *const commands, const size_t count, void *const context)
{
    Cli res;
    res.commands_ = commands;
    res.count_ = count;
    res.context_ = context;
    return res;
}

CliResult cliExecute(const Cli *const self, const String *const line)
{
    DynamicArray words = splitWords(line);
    CliResult    result = words.size == 0 ? CliResultEmpty : cliDispatch(self, &words);
    daFree(&words);
    return result;
}

void cliPrintHelp(const Cli *const self)
{
    printf("Команды:\n");
    for (size_t i = 0; i < self->count_; ++i)
    {
        char usage[64];
        snprintf(usage, sizeof(usage), "%s %s", self->commands_[i].name, self->commands_[i].argsUsage);
        printf("  %-30s %s\n", usage, self->commands_[i].description);
    }
    printf("  %-30s %s\n", CLI_HELP_COMMAND, "эта справка");
    printf("  %-30s %s\n", CLI_EXIT_COMMAND, "завершить всех водителей и выйти");
}

void cliPrintPrompt(const Cli *const self)
{
    (void)self;
    printf("> ");
    fflush(stdout);
}
