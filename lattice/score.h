/* SPDX-License-Identifier: GPL-3.0-only */
/* A bar is a pure function of the scene, seed and address. The panel can
 * pin any of its six rows without consuming the composer's random stream. */
#pragma once
#include <stdint.h>

enum { SUB, IMPULSE, PACKET, CARRIER, SPECTRUM, ERROR_BUS, LANES };
enum { COUNTER, PRIME, FIBONACCI, CELLS, EUCLID, CHAOS, ALGORITHMS };
enum { FLOW, SUITE };
enum { INITIALIZE, CLOCK_IN, TRANSMIT, STRUCTURE, DENSITY, OVERFLOW, VOID_SPACE, RETURN, ENDING };
enum { SCENES = 8, SUITE_BARS = 300 };

typedef struct {
    uint32_t version, seed;
    uint16_t bpm, row[LANES];
    uint8_t scene, algorithm, mode, root, bass, density, bright, space;
    uint8_t locked, muted, glass, errors, pulses, width;
} Patch;

typedef struct {
    const char *name;
    uint8_t algorithm, root, bass, density, bright, space, glass, errors, pulses, width;
} Scene;

static const Scene scenes[SCENES] = {
    /*             rule      MIDI sub data air wet sine err hits pan */
    {"MATRIX",     PRIME,     29, 86, 62, 54, 46, 68, 23, 4, 82},
    {"BINARY",     COUNTER,   33, 38, 29, 82,  8, 24, 10, 2, 94},
    {"PARTICLE",   CELLS,     31, 48, 91, 73, 62, 38, 54, 5, 96},
    {"VECTOR",     FIBONACCI, 26, 52, 33, 41, 79, 94,  6, 3, 73},
    {"MAINFRAME",  EUCLID,    28, 99, 67, 25, 29, 45, 37, 4, 55},
    {"OVERFLOW",   CHAOS,     32, 75, 96, 65, 36, 36, 97, 7, 85},
    {"VACUUM",     PRIME,     30, 45, 19, 34, 96, 86,  0, 1, 73},
    {"INFINITY",   CELLS,     29, 80, 57, 48, 68, 72, 33, 4, 90}
};

static void select_scene(Patch *p, unsigned id)
{
    const Scene *s = &scenes[id];
    p->scene = id;
    p->algorithm = s->algorithm;
    p->root = s->root;
    p->bass = s->bass;
    p->density = s->density;
    p->bright = s->bright;
    p->space = s->space;
    p->glass = s->glass;
    p->errors = s->errors;
    p->pulses = s->pulses;
    p->width = s->width;
    p->locked = p->muted = 0;
}

static Patch factory(void)
{
    Patch p = {.version = 1, .seed = 901, .bpm = 120};
    select_scene(&p, 0);
    return p;
}

static int valid_patch(const Patch *p)
{
    return p->version == 1 && p->seed <= 9999 && p->bpm >= 45 && p->bpm <= 200 &&
           p->scene < SCENES && p->algorithm < ALGORITHMS && p->mode <= SUITE &&
           p->root >= 24 && p->root <= 47 && p->bass <= 100 && p->density <= 100 &&
           p->bright <= 100 && p->space <= 100 && p->glass <= 100 && p->errors <= 100 &&
           p->pulses <= 16 && p->width <= 100 && p->muted < 64 && p->locked < 64;
}

static uint32_t scatter(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    return x ^ (x >> 16);
}

/* Each generator supplies a real bit stream. The same words drive the
 * matrix display, transient position, spectral colour and packet length. */
static uint32_t data_word(unsigned rule, uint32_t seed, uint32_t n)
{
    uint32_t x = scatter(seed + 1u), y = 1, bits = 0;
    switch (rule) {
    case COUNTER:
        return (n + seed) * 0x01010101u ^ ((n + seed) << 13);
    case PRIME:
        /* Three independent residues drift past the 16-step clock. */
        return scatter(((n + seed) % 17u) | (((n + seed) % 23u) << 8) | ((n % 31u) << 16));
    case FIBONACCI:
        for (unsigned k = 0; k < 5u + n % 34u; k++) {
            uint32_t z = x + y;
            x = y;
            y = z;
        }
        return y;
    case CELLS:
        for (unsigned k = 0; k <= n % 64u; k++) {
            uint32_t left = (x << 1) | (x >> 31), right = (x >> 1) | (x << 31);
            x = left ^ (x | right); /* Rule 30 on a ring */
        }
        return x;
    case EUCLID:
        for (unsigned k = 0; k < 32; k++)
            if (((k + n + seed) * 11u) % 32u < 11u) bits |= 1u << k;
        return bits;
    default:
        /* Logistic map in Q15, r just below 4. */
        x = 1u + x % 32766u;
        for (unsigned k = 0; k < 8u + n % 48u; k++) {
            x = (x * (32768u - x)) >> 13;
            x -= x >> 8;
            bits = bits * 2u + (x >> 14);
        }
        return bits;
    }
}

typedef struct {
    uint32_t word[16];
    uint16_t row[LANES];
    uint8_t movement, bass_note, note[16], chord[3], algorithm;
    float level[LANES];
} Bar;

static unsigned movement_at(unsigned mode, uint32_t bar)
{
    static const uint16_t ends[] = {15, 60, 105, 150, 195, 225, 240, 285};
    static const uint8_t flow[] = {STRUCTURE, TRANSMIT, DENSITY, OVERFLOW,
                                   VOID_SPACE, RETURN, CLOCK_IN, STRUCTURE};
    if (mode == FLOW) return flow[(bar / 8u) % 8u];
    for (unsigned i = 0; i < 8; i++) if (bar < ends[i]) return i;
    return ENDING;
}

static void compose(Bar *b, const Patch *p, uint32_t bar)
{
    static const uint8_t arc[][LANES] = {
        {  0, 76, 52, 33, 38,  0}, {100, 82, 40, 38, 42, 10},
        { 94, 92,100, 57, 38, 50}, { 96, 76, 80, 97, 79, 23},
        {100, 98,100, 85, 62, 78}, { 86, 86, 93, 46, 43,100},
        {  0, 24, 12, 45, 76,  0}, {100, 79, 86,100, 91, 25},
        { 48, 46, 42, 69, 80, 10}
    };
    /* A minor ninth with an open fifth; keep a common note across changes. */
    static const uint8_t roots[] = {0, 0, 3, 0, 5, 3, 7, 0};
    static const uint8_t intervals[][6] = {
        {0, 2, 3, 7, 10, 14}, {0, 4, 7, 9, 12, 16},
        {0, 2, 5, 7, 10, 14}, {0, 3, 5, 7, 10, 15}
    };
    static const uint8_t motif[] = {0, 3, 4, 1, 2, 3, 5, 1};
    unsigned m = b->movement = movement_at(p->mode, bar);
    unsigned part = m == RETURN ? (bar / 4u) % 2u : (bar / 4u) % 8u;
    unsigned root = p->root + roots[part];
    unsigned quality = roots[part] == 3 ? 1 : roots[part] == 5 ? 2 : roots[part] == 7 ? 3 : 0;
    const uint8_t *scale = intervals[quality];
    b->bass_note = root;
    b->algorithm = (p->algorithm + (p->scene == 7 ? bar / 8u : 0)) % ALGORITHMS;
    for (unsigned j = 0; j < 3; j++) b->chord[j] = root + 24 + scale[j * 2] + (j == 1 ? 12 : 0);
    for (unsigned j = 0; j < LANES; j++) {
        b->level[j] = arc[m][j] * 0.01f;
        if (m == ENDING) b->level[j] *= (float)(SUITE_BARS - bar) / 15.0f;
        b->row[j] = 0;
    }
    /* A distant pulse emerges under the high tones in the opening. Leave
     * a breath before the return, then let the downbeat through in full. */
    if (p->mode == SUITE && m == INITIALIZE && bar >= 7)
        b->level[SUB] = (bar - 6) * 0.073f;
    if (p->mode == SUITE && m == CLOCK_IN && bar < 23)
        b->level[SUB] = 0.63f + (bar - 15) * 0.046f;
    if (m == VOID_SPACE && (p->mode == FLOW ? bar % 8 == 7 : bar == 239))
        for (unsigned j = 0; j < LANES; j++) b->level[j] = 0;
    unsigned density = p->density;
    if (m == VOID_SPACE || m == INITIALIZE) density /= 2;
    if (m == DENSITY || m == OVERFLOW) density += (100 - density) / 2;
    for (unsigned i = 0; i < 16; i++) {
        uint32_t n = bar * 16u + i;
        uint32_t word = b->word[i] = data_word(b->algorithm, p->seed, n);
        uint32_t tint = scatter(word ^ (p->seed + i));
        unsigned degree = motif[(i / 2 + bar * 3u + p->seed) & 7u];
        if ((bar & 3u) == 3 && m != RETURN) degree = (tint >> 8) % 6;
        unsigned octave = ((word >> 20) & 127) < p->bright ? 12 : 0;
        if (p->bright > 75 && (word & 8)) octave += 12;
        unsigned note = root + 36 + scale[degree] + octave;
        /* Fold the top octave down at C9 rather than push pure, sustained
         * carriers towards Nyquist with high roots and AIR at maximum. */
        while (note > 120) note -= 12;
        b->note[i] = note;
        unsigned bit = 1u << i;
        if ((i * p->pulses) % 16 < p->pulses) b->row[SUB] |= bit;
        if (density && ((i % 4 == 2 && density >= 35) || (word & 255) < density * 2u))
            b->row[IMPULSE] |= bit;
        if (density && ((n % 17 == 3) || ((word >> 8) & 255) < density))
            b->row[PACKET] |= bit;
        if ((i == 0 && !(bar & 1u)) || (i % 3 != 1 && (tint & 255) < 18u + density / 2u))
            b->row[CARRIER] |= bit;
        if (i == 0 && !(bar & 1u)) b->row[SPECTRUM] |= bit;
        if (((word >> 16) & 255) < p->errors * (m == OVERFLOW ? 2u : 1u) / 2u)
            b->row[ERROR_BUS] |= bit;
    }
    if ((bar & 7) == 7 && (m == STRUCTURE || m == TRANSMIT || m == DENSITY)) {
        b->row[SUB] &= 0x0fff;
        b->row[CARRIER] &= 0x0fff;
        if (density) b->row[PACKET] |= 0xa000;
    }
    for (unsigned j = 0; j < LANES; j++) {
        if (p->locked & (1u << j)) b->row[j] = p->row[j];
        if (p->muted & (1u << j)) b->level[j] = 0;
    }
}
