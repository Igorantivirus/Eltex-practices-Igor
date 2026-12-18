#pragma once

#include <linux/types.h>

typedef struct
{
    char   *data;
    ssize_t size;
    ssize_t capacity;
} String;

String sInit(void);
void sFree(String *const self);
bool sReserve(String *const self, const ssize_t new_capacity);
bool sCopyFromUser(String *const self, const char *const src, const ssize_t count);
bool sCopyToUser(const String *const self, char *const dst, const ssize_t count);