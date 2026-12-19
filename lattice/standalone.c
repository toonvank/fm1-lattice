/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef __wasm__
#include "board.h"
#endif
#include "engine.h"

static Engine audio;
static Space room __attribute__((section(".pool")));
static Controls controls, mailbox[2];
static volatile uint32_t ready, published;
static unsigned keyboard = CARRIER, editing, lane, cursor, help, shift;
static const char *notice;
static uint32_t until;
static char message[30];
static const char *const voices[] = {"SUB","IMPULSE","PACKET","CARRIER","SPECTRUM","ERROR"};

static void announce(const char *text)
{
    notice = text;
    until = fm1_ms + 1200u;
}

static void value(const char *name, int v)
{
    str_cpy(message, name, 16);
    unsigned n = str_len(message);
    message[n] = ' ';
    fmt_int(message + n + 1, v);
    announce(message);
}

/* The audio interrupt always preempts the writer, never the other way
 * round. Flip buffers only after all parameters have been copied. */
static void publish(void)
{
    unsigned next = published ^ 1;
    controls.revision++;
    mailbox[next] = controls;
    RING_PUBLISH();
    published = next;
}

typedef struct { uint16_t key; uint8_t velocity, voice; } Note;
static Note notes[64];
static volatile uint32_t read_pos, write_pos, overflow;
static void enqueue(unsigned key, unsigned velocity)
{
    unsigned w = write_pos;
    if (w - read_pos >= 64) { overflow = 1; return; }
    notes[w & 63] = (Note){key, velocity, keyboard};
    RING_PUBLISH();
    write_pos = w + 1;
}

static void app_audio(int32_t *out, uint32_t n)
{
    if (!ready) return;
    const Controls *c = &mailbox[published];
    if (audio.restart != c->restart) reset_engine(&audio, &room, c);
    if (overflow) {
        read_pos = write_pos;
        overflow = 0;
        for (unsigned j = 3; j < TONES; j++) audio.tone[j].gate = 0;
    }
    while (read_pos != write_pos) {
        Note v = notes[read_pos & 63];
        read_pos++;
        live_note(&audio, &c->patch, v.key, v.velocity, v.voice);
    }
    render(&audio, &room, c, out, n);
}

static void midi_event(uint8_t st, uint8_t a, uint8_t b)
{
    if (a > 127 || b > 127) return;
    switch (st & 0xf0u) {
    case 0x80: enqueue(a, 0); break;
    case 0x90: enqueue(a, b); break;
    case 0xb0:
        if (a == 123 || a == 120) overflow = 1;
        else if (a >= 20 && a <= 23) {
            Patch *p = &controls.patch;
            uint8_t *knobs[] = {&p->bass, &p->density, &p->bright, &p->space};
            *knobs[a-20] = b * 100u / 127u;
            publish();
        }
        break;
    }
}

static int bound(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }

static void edit_step(unsigned step)
{
    Patch *p = &controls.patch;
    if (!(p->locked & (1u << lane))) p->row[lane] = audio.score.row[lane];
    p->locked |= 1u << lane;
    p->row[lane] ^= 1u << step;
    cursor = step;
    publish();
}

static uint8_t held[27];
static void key_event(uint32_t k, uint32_t velocity)
{
    if (!!held[k] == !!velocity) return;
    if (velocity && editing && k < 16) {
        held[k] = 255;
        edit_step(k);
        return;
    }
    if (velocity) held[k] = (uint8_t)(53 + 12 * store.octave + (int32_t)k);
    if (held[k] != 255) {
        enqueue(held[k] + 128u, velocity);
        midi_send(velocity ? 0x90 : 0x80, held[k], velocity);
    }
    if (!velocity) held[k] = 0;
}

static void turn(unsigned enc, int amount)
{
    Patch *p = &controls.patch;
    if (enc == ENC_SELECT) {
        if (shift) {
            p->seed = bound((int)p->seed + amount, 0, 9999);
            value("SEED", p->seed);
        } else if (editing) cursor = bound((int)cursor + amount, 0, 15);
        else p->bpm = bound(p->bpm + amount, 45, 200);
    } else if (enc == ENC_PRESETS) {
        if (shift) {
            p->root = bound(p->root + amount, 24, 47);
            value("ROOT MIDI", p->root);
        } else if (editing) lane = bound((int)lane + amount, 0, LANES-1);
        else select_scene(p, bound(p->scene + amount, 0, SCENES-1));
    } else if (enc == ENC_ALGORITHM) {
        p->algorithm = bound(p->algorithm + amount, 0, ALGORITHMS-1);
    } else {
        uint8_t *params[] = {&p->bass,&p->density,&p->bright,&p->space,
                             &p->glass,&p->errors,&p->pulses,&p->width};
        static const char *const names[] = {"SUB","DATA","BRIGHT","SPACE","GLASS","ERROR","PULSES","WIDTH"};
        unsigned j = enc - ENC_KNOB1 + shift * 4;
        *params[j] = bound(*params[j] + amount * (j == 6 ? 1 : 2), 0, j == 6 ? 16 : 100);
        value(names[j], *params[j]);
    }
    publish();
}

static void button(unsigned id)
{
    Patch *p = &controls.patch;
    switch (id) {
    case BTN_OCT_DOWN: case BTN_OCT_UP:
        store.octave = bound(store.octave + (id == BTN_OCT_DOWN ? -1 : 1), -2, 2);
        value("OCTAVE", store.octave);
        break;
    case BTN_PLAY:
        if (audio.done || shift) {
            controls.restart++;
            controls.play = 1;
            controls.freeze = 0;
        } else controls.play ^= 1;
        break;
    case BTN_ARP:
        controls.restart++;
        controls.freeze = 0;
        if (help) {
            controls.play = controls.fx = 0;
            overflow = 1;
            announce("ALL STOP");
        } else {
            p->mode ^= 1;
            controls.play = 1;
            announce(p->mode ? "SUITE / 300 BARS" : "INFINITE FLOW");
        }
        break;
    case BTN_ENV: keyboard = (keyboard + 1) % 4; announce(voices[keyboard]); break;
    case BTN_LFO: controls.freeze ^= 1; break;
    case BTN_SEQ: editing ^= 1; break;
    case BTN_EDIT: edit_step(cursor); editing = 1; return;
    case BTN_SEL: p->muted ^= 1u << lane; editing = 1; break;
    case BTN_REC:
        if (!editing) {
            if (p->locked == 63) p->locked = 0;
            else {
                Bar b;
                compose(&b, p, audio.bar);
                memcpy(p->row, b.row, sizeof p->row);
                p->locked = 63;
            }
            announce(p->locked ? "RHYTHM PINNED" : "RHYTHM FREE");
        } else {
            if (!(p->locked & (1u << lane))) p->row[lane] = audio.score.row[lane];
            p->locked ^= 1u << lane;
        }
        break;
    case BTN_SAVE:
        if (!record) announce("SAVE UNAVAILABLE");
        else {
            save_record(p, sizeof *p);
            announce(dirty ? "SAVING" : "PATCH SAVED");
        }
        break;
    default: return;
    }
    publish();
}

#include "panel.h"

#ifndef __wasm__
static void app_main(void)
{
    uint32_t sensed = 0, previous = 0, draw_at = 0;
    load_store();
    if (load_record(&controls.patch, sizeof(Patch)) || !valid_patch(&controls.patch))
        controls.patch = factory();
    for (unsigned c = 0; c < FM1_NCOL; c++)
        for (unsigned r = 3; r <= 4; r++)
            if (FM1_KEYMAP[r][c] >= 14) sensed |= 1u << (FM1_KEYMAP[r][c] - 14);
    sn_cfg.drive = 2;
    sense_init(sensed);
    sense_cal_reset();
    fm1_an.drive = sn_cfg.drive;
    fm1_an.con = 1;
    tuning();
    controls.play = 1;
    publish();
    reset_engine(&audio, &room, &controls);
    RING_PUBLISH();
    ready = 1;
    for (;;) {
        uint8_t st, a, b;
        uint32_t rel;
        sense_ev_t ev;
        platform_poll();
        while (midi_get(&st, &a, &b)) midi_event(st, a, b);
        read_din();
        uint32_t buttons = fm1_input_edges(&rel);
        if (buttons & (1u << BTN_GLO)) shift = 1;
        if (buttons & (1u << BTN_HOME)) help = 1;
        if (rel & (1u << BTN_GLO)) shift = 0;
        if (rel & (1u << BTN_HOME)) help = 0;
        if ((buttons | rel) & (1u << BTN_FX)) {
            controls.fx = (buttons >> BTN_FX) & 1;
            publish();
        }
        for (unsigned k = 0; k <= BTN_REC; k++) if ((buttons >> k) & 1) button(k);
        uint32_t keys = fm1_in.notes, edges = (keys ^ previous) & ~sensed;
        previous = keys;
        for (unsigned k = 0; k < 27; k++)
            if (edges >> k & 1u) key_event(k, keys >> k & 1u ? 100 : 0);
        while (sense_take(&ev)) {
            if (ev.key >= 27 || !(sensed >> ev.key & 1u)) continue;
            if (ev.type == EV_ON) key_event(ev.key, ev.vel ? ev.vel : 1);
            if (ev.type == EV_OFF) key_event(ev.key, 0);
        }
        for (unsigned k = ENC_SELECT; k <= ENC_PRESETS; k++) {
            int clicks = fm1_enc_take(k);
            if (clicks) turn(k, clicks);
        }
        if (fm1_ms - draw_at >= 65u) {
            draw_at = fm1_ms;
            panel();
        }
        if (dirty && !keys && fm1_ms - changed > 500u) flush_store();
    }
}
#endif
