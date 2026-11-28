#pragma once

#include <stdbool.h>

// Строка целиком должна быть десятичным числом в диапазоне [min, max]
bool parseUnsigned(const char *const text, const unsigned long min, const unsigned long max, unsigned long *const out);
