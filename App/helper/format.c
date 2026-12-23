/* Copyright 2026 AislanJefferson
 * https://github.com/AislanJefferson/KLEANFW
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 *     Unless required by applicable law or agreed to in writing, software
 *     distributed under the License is distributed on an "AS IS" BASIS,
 *     WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *     See the License for the specific language governing permissions and
 *     limitations under the License.
 */

/*
 * sprintf() and snprintf() of the release image, behind the interface of
 * external/printf/printf.h. Debug builds, which also print to a console, use
 * external/printf/printf.c instead.
 *
 * Conversions: %d %u %X %o %c %s %%, with the flags '-', '0' and ' ', a width
 * and, for %s, a precision; both can be '*' (not negative). There are no length
 * modifiers: every integer has 32 bits. Zero padding stops at 15 characters.
 *
 * tools/tests/run_format_tests.py takes every format the firmware uses from
 * the sources and compares the result with external/printf/printf.c.
 */

#include <stdbool.h>
#include <stdint.h>

#include "external/printf/printf.h"

int vsnprintf_(char *buffer, size_t count, const char *format, va_list va)
{
    int total = 0;

    if (!buffer)
        count = 0;                          // only the length is wanted

    for (char c; (c = *format++) != 0;) {
        char number[16];
        const char *text = number;          // what this step adds to the output
        int length = 1;
        int field[2] = {0, -1};             // width and precision
        bool left = false;

        number[0] = c;                      // a character of the format itself

        if (c == '%') {
            char fill = ' ', sign = 0;

            for (;;) {
                c = *format++;
                if (c == '-')
                    left = true;
                else if (c == '0')
                    fill = c;
                else if (c == ' ')
                    sign = c;
                else
                    break;
            }

            for (int *value = field;; value++) {
                if (c == '*') {
                    *value = va_arg(va, int);
                    c = *format++;
                }
                for (; (unsigned int)(c - '0') < 10u; c = *format++)
                    *value = *value * 10 + (c - '0');
                if (c != '.')
                    break;
                value[1] = 0;
                c = *format++;
            }

            if (c != '%') {
                const uintptr_t argument = va_arg(va, uintptr_t);
                unsigned int value = (unsigned int)argument;

                number[0] = (char)value;

                if (c == 's') {
                    text = (const char *)argument;
                    for (length = 0; length != field[1] && text[length]; length++)
                        ;
                } else if (c != 'c') {
                    const unsigned int base = c == 'X' ? 16u : c == 'o' ? 8u : 10u;
                    char *digit = number + sizeof(number);

                    if (c != 'd') {
                        sign = 0;
                    } else if ((int)value < 0) {
                        value = 0u - value;
                        sign = '-';
                    }

                    do {
                        unsigned int d = value % base;
                        if (d > 9u)
                            d += 'A' - '0' - 10;
                        *--digit = (char)('0' + d);
                        value /= base;
                    } while (value);

                    if (fill == '0')
                        while (number + sizeof(number) - digit < field[0] - (sign != 0) &&
                               digit > number + 1)
                            *--digit = '0';
                    if (sign)
                        *--digit = sign;

                    text = digit;
                    length = (int)(number + sizeof(number) - digit);
                }
            }
        }

        for (int pad = field[0] - length; length > 0 || pad > 0; total++) {
            c = ' ';
            if (length > 0 && (left || pad <= 0)) {
                c = *text++;
                length--;
            } else {
                pad--;
            }
            if (count > 1u) {
                *buffer++ = c;
                count--;
            }
        }
    }

    if (count)
        *buffer = 0;
    return total;
}

int sprintf_(char *buffer, const char *format, ...)
{
    va_list va;
    va_start(va, format);
    const int length = vsnprintf_(buffer, (size_t)-1, format, va);
    va_end(va);
    return length;
}

int snprintf_(char *buffer, size_t count, const char *format, ...)
{
    va_list va;
    va_start(va, format);
    const int length = vsnprintf_(buffer, count, format, va);
    va_end(va);
    return length;
}
