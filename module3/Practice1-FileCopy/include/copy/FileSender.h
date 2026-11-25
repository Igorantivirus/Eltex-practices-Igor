#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <channel/Channel.h>

typedef enum
{
    SendResultOk,          // файл передан
    SendResultFileError,   // файл не открылся/не прочитался (диагностика уже в stderr)
    SendResultChannelError // канал сломан - продолжать бессмысленно
} SendResult;

// Родительская сторона: читает файлы и отправляет их потомку
typedef struct
{
    const Channel *channel_;
    uint32_t       blockSize;
} FileSender;

FileSender fsInit(const Channel *const channel, const uint32_t blockSize);

SendResult fsSendFile(const FileSender *const self, const char *const path);
bool       fsFinish(const FileSender *const self);
