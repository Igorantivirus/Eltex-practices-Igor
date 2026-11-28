#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

typedef struct
{
    char  *str;
    size_t size;
    size_t capacity;
} String;

// Конструкторы

String sInitEmpty();
String sInitCharArray(const char *const string);
String sInitCharArrayN(const char *const string, const size_t size);
String sInitString(const String *const other);
String sInitFormat(const char *const format, ...);

// Деструкторы

void sFree(String *self);
void sFreeVoid(void *self);

// Ввод

String sInput(FILE *, const char stop);
String sInputC();
String sInputCOutput(const char *const output, FILE *out);
String sInputCCO(const char *const output);

// Работа со строкой

const char *sCStr(const String *const self);
bool        sIsEmpty(const String *const self);
bool        sAppendChars(String *const self, const char *const chars);
bool        sAppendCharsN(String *const self, const char *const chars, const size_t size);

int sCompare(const String *const left, const String *const right);
int sCompareChars(const String *const left, const char *const right);
