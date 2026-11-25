#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>

#include <app/CopyApp.h>
#include <copy/Message.h>

#define DEFAULT_BLOCK_SIZE 64u

CopyConfig ccInit()
{
    CopyConfig res;
    res.pipeName = sInitEmpty();
    res.blockSize = DEFAULT_BLOCK_SIZE;
    res.files = daInitType(const char *, NULL);
    return res;
}

void ccFree(CopyConfig *const self)
{
    if (!self)
        return;
    sFree(&self->pipeName);
    daFree(&self->files);
}

static bool parseBlockSize(const char *const text, uint32_t *const out)
{
    char         *end = NULL;
    unsigned long value = strtoul(text, &end, 10);
    if (*text == '\0' || *end != '\0' || value == 0 || value > MESSAGE_MAX_PAYLOAD)
        return false;
    *out = (uint32_t)value;
    return true;
}

ArgsParseResult ccParse(CopyConfig *const self, int argc, char **argv)
{
    opterr = 0; // сообщения об ошибках печатаем сами
    int opt;
    while ((opt = getopt(argc, argv, ":p:b:h")) != -1)
    {
        switch (opt)
        {
        case 'p':
            if (!sIsEmpty(&self->pipeName))
            {
                fprintf(stderr, "Ошибка: ключ -p указан несколько раз\n");
                return ArgsParseResultInvalidArg;
            }
            self->pipeName = sInitCharArray(optarg);
            if (sIsEmpty(&self->pipeName))
            {
                fprintf(stderr, "Ошибка: пустое имя канала\n");
                return ArgsParseResultInvalidArg;
            }
            break;
        case 'b':
            if (!parseBlockSize(optarg, &self->blockSize))
            {
                fprintf(stderr, "Ошибка: размер блока должен быть числом от 1 до %u\n", MESSAGE_MAX_PAYLOAD);
                return ArgsParseResultInvalidArg;
            }
            break;
        case 'h':
            return ArgsParseResultHelp;
        case ':':
            fprintf(stderr, "Ошибка: для ключа -%c нужно значение\n", optopt);
            return ArgsParseResultInvalidArg;
        default:
            fprintf(stderr, "Ошибка: неизвестный ключ -%c\n", optopt);
            return ArgsParseResultInvalidArg;
        }
    }
    for (int i = optind; i < argc; ++i)
        daPushBack(&self->files, &argv[i]);
    return self->files.size == 0 ? ArgsParseResultNoFiles : ArgsParseResultOk;
}

void ccPrintUsage(const char *const programName)
{
    fprintf(stderr,
            "Использование: %s [-p имя_канала] [-b размер_блока] файл1 [файл2 ...]\n"
            "  -p имя  использовать именованные каналы <имя>_down и <имя>_up\n"
            "          (без ключа - неименованные каналы pipe)\n"
            "  -b N    размер блока передачи в байтах (1..%u, по умолчанию %u)\n"
            "Для каждого файла создаётся копия <файл>.copy\n",
            programName, MESSAGE_MAX_PAYLOAD, DEFAULT_BLOCK_SIZE);
}
