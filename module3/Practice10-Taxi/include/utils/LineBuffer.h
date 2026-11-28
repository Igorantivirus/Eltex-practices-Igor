#pragma once

#include <stdbool.h>
#include <stddef.h>

#include <utils/String.h>

// Накопитель ввода: байты приходят кусками (read() после select), строки выдаются целиком.
// stdio здесь не подходит: fgets может забрать в свой буфер несколько строк сразу,
// и select о них уже не узнает.
typedef struct
{
    String pending_;
} LineBuffer;

LineBuffer lbInit();
void       lbFree(LineBuffer *const self);

bool lbAppend(LineBuffer *const self, const char *const data, const size_t size);
bool lbNextLine(LineBuffer *const self, String *const line); // false - полной строки пока нет
