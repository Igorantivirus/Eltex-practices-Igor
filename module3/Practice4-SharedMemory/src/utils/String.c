#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <utils/String.h>

// private:

#define STRING_NEXT_SIZE(s) ((s) * 3 / 2 + 1)

static size_t charArrayLen(const char *const string)
{
    if (!string)
        return 0;
    size_t size = 0;
    while (string[size] != '\0')
        ++size;
    return size;
}
static void charArrayCopy(char *to, const char *const from, const size_t size)
{
    if (!to || !from)
        return;
    for (size_t i = 0; i < size; ++i)
        to[i] = from[i];
}
static void charArraySet(char *to, const char symbol, const size_t size)
{
    if (!to)
        return;
    for (size_t i = 0; i < size; ++i)
        to[i] = symbol;
}
static bool sReserve(String *const self, const size_t newCapacity)
{
    if (self->capacity >= newCapacity)
        return true;
    char *newStr = realloc(self->str, newCapacity * sizeof(char));
    if (!newStr)
        return false;
    self->str = newStr;
    self->capacity = newCapacity;
    return true;
}

// public:

String sInitEmpty()
{
    String res;
    res.size = res.capacity = 0;
    res.str = NULL;
    return res;
}

String sInitCharArray(const char *const string)
{
    return sInitCharArrayN(string, charArrayLen(string));
}

String sInitCharArrayN(const char *const string, const size_t size)
{
    String res = sInitEmpty();
    if (!string || size == 0)
        return res;
    res.size = size;
    res.capacity = size + 1;
    res.str = malloc(res.capacity * sizeof(char));
    if (!res.str)
        return sInitEmpty();
    res.str[size] = '\0';
    charArrayCopy(res.str, string, size);
    return res;
}

String sInitString(const String *const other)
{
    if (!other)
        return sInitEmpty();
    return sInitCharArrayN(other->str, other->size);
}

String sInitFormat(const char *const format, ...)
{
    String res = sInitEmpty();
    if (!format)
        return res;

    va_list args;
    va_start(args, format);
    va_list argsCopy;
    va_copy(argsCopy, args);
    const int len = vsnprintf(NULL, 0, format, args);
    va_end(args);

    if (len > 0 && sReserve(&res, (size_t)len + 1))
    {
        vsnprintf(res.str, (size_t)len + 1, format, argsCopy);
        res.size = (size_t)len;
    }
    va_end(argsCopy);
    return res;
}

void sFree(String *self)
{
    if (!self)
        return;
    free(self->str);
    self->str = NULL;
    self->capacity = self->size = 0;
}
void sFreeVoid(void *self)
{
    sFree(self);
}

String sInput(FILE *in, const char stop)
{
    String res = sInitEmpty();
    if (!in)
        return res;
    res.size = 0;
    res.capacity = 5;
    res.str = malloc(res.capacity * sizeof(char));
    if (!res.str)
        return sInitEmpty();
    for (int symbol = fgetc(in); symbol != stop && symbol != EOF; symbol = fgetc(in))
    {
        res.str[res.size++] = (char)symbol;
        if (res.size == res.capacity && !sReserve(&res, STRING_NEXT_SIZE(res.capacity)))
        {
            sFree(&res);
            return res;
        }
    }
    charArraySet(res.str + res.size, '\0', res.capacity - res.size);
    return res;
}

String sInputC()
{
    return sInput(stdin, '\n');
}
String sInputCOutput(const char *const output, FILE *out)
{
    fprintf(out, "%s", output);
    fflush(out);
    return sInputC();
}

String sInputCCO(const char *const output)
{
    return sInputCOutput(output, stdout);
}

const char *sCStr(const String *const self)
{
    return (self && self->str) ? self->str : "";
}

bool sIsEmpty(const String *const self)
{
    return !self || self->size == 0;
}

bool sAppendChars(String *const self, const char *const chars)
{
    return sAppendCharsN(self, chars, charArrayLen(chars));
}

bool sAppendCharsN(String *const self, const char *const chars, const size_t size)
{
    if (!self)
        return false;
    if (!chars || size == 0)
        return true;
    if (!sReserve(self, self->size + size + 1))
        return false;
    charArrayCopy(self->str + self->size, chars, size);
    self->size += size;
    self->str[self->size] = '\0';
    return true;
}

int sCompare(const String *const left, const String *const right)
{
    if (left == right)
        return 0;
    if (left == NULL)
        return -1;
    if (right == NULL)
        return 1;

    size_t leftLen = left->str ? left->size : 0;
    size_t rightLen = right->str ? right->size : 0;
    size_t len = leftLen < rightLen ? leftLen : rightLen;

    if (len > 0)
    {
        int cmp = memcmp(left->str, right->str, len);
        if (cmp != 0)
            return cmp < 0 ? -1 : 1;
    }

    if (leftLen < rightLen)
        return -1;
    if (leftLen > rightLen)
        return 1;
    return 0;
}

int sCompareChars(const String *const left, const char *const right)
{
    if (left == NULL && right == NULL)
        return 0;
    if (left == NULL)
        return -1;
    if (right == NULL)
        return 1;

    size_t leftLen = left->str ? left->size : 0;
    size_t rightLen = strlen(right);
    size_t len = leftLen < rightLen ? leftLen : rightLen;

    if (len > 0)
    {
        int cmp = memcmp(left->str, right, len);
        if (cmp != 0)
            return cmp < 0 ? -1 : 1;
    }

    if (leftLen < rightLen)
        return -1;
    if (leftLen > rightLen)
        return 1;
    return 0;
}
