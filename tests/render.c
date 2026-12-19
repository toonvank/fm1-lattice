/* SPDX-License-Identifier: GPL-3.0-only */
/* Produce little-endian interleaved stereo for the listening tests. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../lattice/engine.h"

static Engine e;
static Space s;

int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    Controls c = {.patch=factory(), .play=1};
    Patch *p = &c.patch;
    if (!strcmp(argv[1], "sub")) p->muted = 62;
    else if (!strcmp(argv[1], "micro")) p->muted = (1<<SUB)|(1<<CARRIER)|(1<<SPECTRUM);
    else if (!strcmp(argv[1], "glass")) p->muted = 39;
    else if (!strcmp(argv[1], "suite")) p->mode = SUITE;
    else if (strlen(argv[1]) == 1 && *argv[1] >= '0' && *argv[1] <= '7')
        select_scene(p, *argv[1] - '0');
    else if (strcmp(argv[1], "matrix")) return 2;
    int seconds = atoi(argv[2]);
    if (seconds < 1 || seconds > 3600) return 2;
    tuning();
    reset_engine(&e, &s, &c);
    for (unsigned left = seconds * RATE; left;) {
        int32_t buf[512];
        int16_t pcm[512];
        unsigned n = left > 256 ? 256 : left;
        render(&e, &s, &c, buf, n);
        for (unsigned i = 0; i < 2*n; i++) pcm[i] = (int16_t)buf[i];
        if (fwrite(pcm, 4, n, stdout) != n) return 1;
        left -= n;
    }
    return 0;
}
