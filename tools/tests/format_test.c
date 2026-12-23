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

/* Runs App/helper/format.c and external/printf/printf.c side by side on every
 * format of the firmware, with random arguments and buffer sizes. Built by
 * run_format_tests.py, which writes the formats to formats.inc. */

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int vsnprintf_(char *buffer, size_t count, const char *format, va_list va);
int library_vsnprintf(char *buffer, size_t count, const char *format, va_list va);

void _putchar(char c) { (void)c; }      /* only the library's console output */

/* One letter per argument: i integer, c character, s string, w '*' width,
 * p '*' precision. */
static const struct { const char *format, *arguments; } FORMATS[] = {
#include "formats.inc"
};

enum { SIZE = 256, STRINGS = 6 };
static const size_t COUNTS[] = {0, 1, 2, 3, 5, 8, 16, 40, SIZE, (size_t)-1};

static uint32_t seed = 20261223u;
static uint32_t rnd(void)               /* xorshift32: the same run everywhere */
{
    seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
    return seed;
}

static uint32_t integer(void)
{
    const uint32_t r = rnd();
    switch (rnd() % 9u) {
    case 0: return r;
    case 1: return r & 0xFFFFu;
    case 2: return r & 0xFFu;
    case 3: return r % 10u;
    case 4: return 0u - (r & 0xFFFu);
    case 5: return 0u;
    case 6: return (r & 1u) ? 0x80000000u : 0x7FFFFFFFu;
    case 7: return 0u - (r % 10u);
    default: return r % 1000000u;
    }
}

static int run(int library, char *buffer, size_t count, const char *format, ...)
{
    va_list va;
    va_start(va, format);
    const int length = library ? library_vsnprintf(buffer, count, format, va)
                               : vsnprintf_(buffer, count, format, va);
    va_end(va);
    return length;
}

int main(void)
{
    static char text[STRINGS][40];
    unsigned long runs = 0, bad = 0;

    for (unsigned f = 0; f < sizeof(FORMATS) / sizeof(FORMATS[0]); f++) {
        const char *const format = FORMATS[f].format, *const kinds = FORMATS[f].arguments;
        for (unsigned round = 0; round < ROUNDS; round++) {
            uintptr_t a[8] = {0};
            for (unsigned i = 0; kinds[i]; i++) {
                if (kinds[i] == 's') {
                    char *const s = text[i % STRINGS];
                    const unsigned length = rnd() % 36u;
                    for (unsigned k = 0; k < length; k++)
                        s[k] = (char)(1u + rnd() % 255u);
                    s[length] = 0;
                    a[i] = (uintptr_t)s;
                } else {
                    a[i] = kinds[i] == 'w' ? rnd() % 11u : kinds[i] == 'p' ? rnd() % 41u :
                           kinds[i] == 'c' ? 1u + rnd() % 255u : integer();
                }
            }

            const size_t count = COUNTS[rnd() % (sizeof(COUNTS) / sizeof(COUNTS[0]))];
            const int nowhere = rnd() % 16u == 0;
            char expected[SIZE], got[SIZE];
            memset(expected, 0xA5, SIZE);
            memset(got, 0xA5, SIZE);
            const int le = run(1, nowhere ? NULL : expected, count, format,
                               a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]);
            const int lg = run(0, nowhere ? NULL : got, count, format,
                               a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]);
            runs++;
            /* Up to the terminator the text must be equal; past the size given
             * (or everywhere, without a buffer) nothing may be written. */
            const size_t limit = nowhere ? 0 : count < SIZE ? count : SIZE;
            const size_t used = limit ? strnlen(expected, limit) + 1u : 0;
            if (le != lg || used > limit || memcmp(expected, got, used) ||
                memcmp(expected + limit, got + limit, SIZE - limit)) {
                if (bad++ < 10)
                    printf("  \"%s\" size %zu: library %d \"%.*s\", compact %d \"%.*s\"\n", format, count,
                           le, (int)used, expected, lg, (int)used, got);
            }
        }
    }
    printf("%u formats, %lu comparisons, %lu differences\n",
           (unsigned)(sizeof(FORMATS) / sizeof(FORMATS[0])), runs, bad);
    return bad != 0;
}
