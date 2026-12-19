/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../lattice/engine.h"

static Engine e;
static Space s;
static Controls c;
static int32_t reference[2 * RATE], actual[2 * RATE];

static void fresh(void)
{
    c = (Controls){.patch=factory(), .play=1};
    reset_engine(&e, &s, &c);
}

static double play(unsigned frames)
{
    double power = 0;
    int32_t out[512];
    for (unsigned left = frames; left;) {
        unsigned n = left < 256 ? left : 256;
        render(&e, &s, &c, out, n);
        for (unsigned i = 0; i < n*2; i++) {
            assert(out[i] > -32767 && out[i] < 32767);
            power += (double)out[i] * out[i];
        }
        left -= n;
    }
    return sqrt(power / (2 * frames));
}

static void transport(void)
{
    fresh();
    render(&e,&s,&c,reference,RATE);
    c.restart++;
    for (unsigned i = 0; i < RATE; i += 100)
        render(&e,&s,&c,actual+2*i,100);
    assert(!memcmp(reference,actual,sizeof actual));
    c.patch.seed++;
    c.restart++;
    render(&e,&s,&c,actual,RATE);
    assert(memcmp(reference,actual,sizeof actual));
    c.freeze = 1;
    uint32_t first = e.score.word[7];
    play(RATE*6);
    assert(e.bar == 0 && e.score.word[7] == first && e.step == 7);
    c.play = 0;
    unsigned clock = e.clock;
    play(RATE);
    assert(e.clock == clock);
    c.play = 1;
    c.freeze = 0;
    play(RATE + 1);
    assert(e.bar == 1 && e.step == 0 && e.score.word[7] != first);
    c.fx = 1;
    play(RATE/2);
    assert(e.cut > 0.9f);
    c.fx = 0;
    play(1000);
    assert(e.cut < 0.001f);
    c.play = 0;
    c.restart++;
    assert(play(RATE) == 0);
    puts("PASS  restart, block-size independence, seed, hold, pause, FX release and silent panic");
}

static void keys(void)
{
    fresh();
    c.play = 0;
    c.patch.space = 0;
    reset_engine(&e,&s,&c);
    live_note(&e,&c.patch,69,100,CARRIER);
    render(&e,&s,&c,actual,RATE);
    unsigned crossings = 0;
    for (unsigned i = 1; i < RATE; i++)
        if (actual[i*2-2] <= 0 && actual[i*2] > 0) crossings++;
    assert(crossings >= 439 && crossings <= 441);
    live_note(&e,&c.patch,69,0,PACKET);
    play(2 * RATE);
    assert(play(RATE/2) == 0);
    for (unsigned k = 0; k < 128; k++) live_note(&e,&c.patch,k,127,CARRIER);
    assert(play(RATE/4) > 500);
    for (unsigned k = 0; k < 128; k++) live_note(&e,&c.patch,k,0,IMPULSE);
    play(2 * RATE);
    assert(play(RATE/2) == 0);
    puts("PASS  live A4 at 440 Hz, key priority, voice changes and note release while paused");
}

static void scores(void)
{
    Patch p = factory();
    assert(valid_patch(&p));
    p.algorithm = 255;
    assert(!valid_patch(&p));
    p = factory();
    p.locked = 1u << PACKET;
    p.row[PACKET] = 0x1254;
    for (unsigned a = 0; a < ALGORITHMS; a++) {
        p.algorithm = a;
        unsigned diff = 0;
        Bar b = {0};
        for (unsigned i = 0; i < 2048; i++) {
            uint32_t prev = b.word[0];
            p.seed = i / 256u;
            p.bright = i & 1 ? 100 : 0;
            p.root = i & 2 ? 47 : 24;
            compose(&b,&p,i);
            diff += prev != b.word[0];
            assert(b.row[PACKET] == 0x1254);
            for (unsigned j = 0; j < 16; j++) assert(b.note[j] <= 120);
        }
        assert(diff > 1000);
    }
    puts("PASS  six generators over 12,288 bars, extreme registers, locked rows and corrupt patch rejection");
}

static void levels(void)
{
    fresh();
    c.patch.muted = 63;
    c.revision++;
    assert(play(3 * RATE) == 0);
    for (unsigned j = 0; j < LANES; j++) {
        fresh();
        c.patch.muted = 63 ^ (1u << j);
        c.patch.locked = 63;
        c.patch.row[j] = 0x5555;
        c.patch.errors = 100;
        c.revision++;
        double rms = play(2 * RATE);
        assert(rms > 4);
        printf("PASS  isolated lane %u  %.1f dBFS\n", j, 20 * log10(rms / 32768));
    }
    for (unsigned scene = 0; scene < SCENES; scene++) {
        fresh();
        select_scene(&c.patch, scene);
        c.patch.bpm = scene & 1 ? 45 : 200;
        c.revision++;
        assert(play(8 * RATE) > 100);
        c.patch.space = c.patch.bright = c.patch.errors = c.patch.density = 100;
        c.patch.root = 47;
        c.patch.bpm = 200;
        c.revision++;
        for (unsigned j = 0; j < 5; j++) live_note(&e,&c.patch,72+j,127,CARRIER);
        assert(play(16 * RATE) > 100);
    }
    puts("PASS  eight scenes, tempo extremes, maximum feedback and five simultaneous live keys");
}

static void suite(void)
{
    fresh();
    c.patch.mode = SUITE;
    c.restart++;
    unsigned movements = 0;
    for (unsigned bar = 0; bar < 300; bar++) {
        double rms = play(RATE * 2);
        assert(!e.done && e.bar == bar);
        movements |= 1u << e.score.movement;
        if (bar == 119) assert(rms > 1000);
        if (bar == 239) assert(rms < 1200);
    }
    assert(movements == 511);
    play(1);
    assert(e.done && e.bar == 299);
    play(RATE * 9);
    assert(play(RATE) < 1);
    puts("PASS  all nine movements, 26,460,000 frames to coda, clean room decay");
}

int main(void)
{
    tuning();
    transport();
    keys();
    scores();
    levels();
    suite();
}
