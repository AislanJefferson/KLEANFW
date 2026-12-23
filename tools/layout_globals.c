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
 * Helper of layout_globals.py: finds an order of variables that keeps those
 * each function uses close together, by simulated annealing.
 *
 *   layout_globals SEED STEPS < problem > order
 *
 * The problem: the number of variables and of functions; the size and the
 * alignment of each variable; then, per function, how many variables it uses
 * and which ones. The order is one variable index per line.
 *
 * The cost follows how a Thumb-1 function reaches a variable: through one base
 * address per 128-byte window (a literal and a load each), then a short load,
 * whose offset reaches 31 for bytes, 62 for halfwords and 124 for words; past
 * that it takes one more instruction.
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { VARIABLES = 2048, FUNCTIONS = 8192, WINDOW = 128, COST_WINDOW = 8, COST_FAR = 2 };

static int count, functions;
static int size[VARIABLES], alignment[VARIABLES], order[VARIABLES], place[VARIABLES];
static int *uses[FUNCTIONS], used[FUNCTIONS];

static int cost(void)
{
    int offset = 0, total = 0;

    for (int i = 0; i < count; i++) {
        const int v = order[i];
        offset = (offset + alignment[v] - 1) & -alignment[v];
        place[v] = offset;
        offset += size[v];
    }

    for (int f = 0; f < functions; f++) {
        unsigned long long windows = 0;
        for (int i = 0; i < used[f]; i++) {
            const int v = uses[f][i], reach = alignment[v] * 32;
            windows |= 1ull << (place[v] / WINDOW % 64);
            if (place[v] % WINDOW >= reach)
                total += COST_FAR;
        }
        total += COST_WINDOW * __builtin_popcountll(windows);
    }
    return total;
}

int main(int argc, char **argv)
{
    static int best_order[VARIABLES], before[VARIABLES];

    if (argc != 3)
        return 2;
    srand((unsigned)atoi(argv[1]));
    const long steps = atol(argv[2]);

    if (scanf("%d %d", &count, &functions) != 2 || count < 2 || count > VARIABLES || functions > FUNCTIONS)
        return 1;
    for (int i = 0; i < count; i++) {
        if (scanf("%d %d", &size[i], &alignment[i]) != 2)
            return 1;
        order[i] = i;
    }
    for (int f = 0; f < functions; f++) {
        if (scanf("%d", &used[f]) != 1 || used[f] < 1 || used[f] > count)
            return 1;
        uses[f] = malloc(sizeof(int) * (size_t)used[f]);
        for (int i = 0; i < used[f]; i++)
            if (scanf("%d", &uses[f][i]) != 1 || uses[f][i] < 0 || uses[f][i] >= count)
                return 1;
    }

    const size_t bytes = sizeof(int) * (size_t)count;
    int current = cost(), best = current;
    memcpy(best_order, order, bytes);

    for (long step = 0; step < steps; step++) {
        const double temperature = 30.0 * pow(0.002, (double)step / (double)steps);
        const int from = rand() % count, to = rand() % count, moved = order[from];
        if (from == to)
            continue;

        memcpy(before, order, bytes);
        if (rand() & 1) {                       /* swap two variables */
            order[from] = order[to];
        } else {                                /* or move one elsewhere */
            const int step_to = from < to ? 1 : -1;
            for (int i = from; i != to; i += step_to)
                order[i] = order[i + step_to];
        }
        order[to] = moved;

        const int next = cost();
        if (next <= current || exp((current - next) / temperature) > rand() / (double)RAND_MAX) {
            current = next;
            if (current < best) {
                best = current;
                memcpy(best_order, order, bytes);
            }
        } else {
            memcpy(order, before, bytes);
        }
    }

    for (int i = 0; i < count; i++)
        printf("%d\n", best_order[i]);
    return 0;
}
