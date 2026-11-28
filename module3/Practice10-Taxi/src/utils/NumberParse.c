#include <utils/NumberParse.h>

#include <errno.h>
#include <stdlib.h>

bool parseUnsigned(const char *const text, const unsigned long min, const unsigned long max, unsigned long *const out)
{
    if (!text || *text < '0' || *text > '9') // strtoul пропустил бы пробелы и '-'
        return false;
    char *end = NULL;
    errno = 0;
    unsigned long value = strtoul(text, &end, 10);
    if (errno != 0 || *end != '\0' || value < min || value > max)
        return false;
    *out = value;
    return true;
}
