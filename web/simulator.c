/* SPDX-License-Identifier: GPL-3.0-only */
/* Browser board adapter. Run the same instrument, panel and RGB565 drawing
 * code as the FM-1. No USB, flash access or timer interrupts in this build. */
#include <stdint.h>
#include "../firmware/controls.h"
#include "../firmware/src/libc.c"
#define RING_PUBLISH() ((void)0)
#define CV_MAX (240u * 60u)
static uint32_t fm1_ms, lights, elapsed, saved;
static uint16_t screen[240 * 240];
static int32_t samples[256];
static struct { int32_t octave; uint8_t bytes[240]; } store;
static const int record = 1, dirty = 0;
static void save_record(const void *p, unsigned n)
{
    memcpy(store.bytes, p, n);
    saved = 1;
}
static void lcd_sync(void) {}
static void lcd_blit(unsigned x, unsigned y, unsigned w, unsigned h, const uint16_t *src)
{
    for (unsigned row = 0; row < h; row++)
        memcpy(screen + (y + row)*240 + x, src + row*w, w*2);
}
static void led(unsigned id, unsigned on)
{
    if (id >= 14) return;
    if (on) lights |= 1u << id;
    else lights &= ~(1u << id);
}
static void midi_send(unsigned status, unsigned a, unsigned b) {}
#include "../firmware/src/gfx.c"
#include "../lattice/standalone.c"

#define API __attribute__((visibility("default")))
API void *patch_data(void) { return store.bytes; }
API unsigned patch_size(void) { return sizeof(Patch); }
API unsigned take_save(void) { unsigned v = saved; saved = 0; return v; }
API void start(void)
{
    memcpy(&controls.patch, store.bytes, sizeof(Patch));
    if (!valid_patch(&controls.patch)) controls.patch = factory();
    tuning();
    controls.play = 1;
    publish();
    reset_engine(&audio, &room, &controls);
    ready = 1;
}
API void input(unsigned type, unsigned id, int arg)
{
    if (type == 1 && id <= ENC_PRESETS) turn(id,bound(arg,-100,100));
    if (type == 2 && id < 27) key_event(id,bound(arg,0,127));
    if (type != 0 || id > BTN_REC) return;
    if (id == BTN_HOME) help = !!arg;
    else if (id == BTN_GLO) shift = !!arg;
    else if (id == BTN_FX) { controls.fx = !!arg; publish(); }
    else if (arg) button(id);
}
API int32_t *process(unsigned frames)
{
    if (frames > 128) return 0;
    app_audio(samples,frames);
    elapsed += frames*1000u;
    fm1_ms += elapsed/RATE;
    elapsed %= RATE;
    return samples;
}
API uint16_t *display(void) { panel(); return screen; }
API unsigned indicators(void) { return lights | (help << BTN_HOME) | (shift << BTN_GLO); }
API int steps(void) { return editing ? audio.score.row[lane] : -1; }
API unsigned dial(unsigned i)
{
    const Patch *p = &controls.patch;
    const unsigned positions[] = {
        shift ? p->seed/100 : editing ? cursor*100/15 : (p->bpm-45)*100/155,
        p->algorithm*100/(ALGORITHMS-1),
        shift ? p->glass : p->bass, shift ? p->errors : p->density,
        shift ? p->pulses*100/16 : p->bright, shift ? p->width : p->space,
        shift ? (p->root-24)*100/23 : editing ? lane*100/(LANES-1) : p->scene*100/(SCENES-1)
    };
    return positions[i];
}
