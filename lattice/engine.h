/* SPDX-License-Identifier: GPL-3.0-only */
/* Stereo instrument. Identical sample clock and synthesis on host and FM-1.
 * The audio interrupt owns Engine. No allocation, I/O or libm in the renderer. */
#pragma once
#include "score.h"

#define RATE 44100u
#define TICK (RATE * 15u) /* add BPM per sample; a tick is one sixteenth */
#define TONES 8
#define HISTORY 4096u
typedef struct {
    float phase, inc, env, amp, decay, pan, colour;
    uint32_t gate, key;
} Tone;
typedef struct {
    float buffer[4][4096], damp[4];
    unsigned head[4];
    float echo[2][12288], history[2][HISTORY];
    unsigned index, written, echo_pos;
} Space;
typedef struct {
    uint32_t clock, step, bar, done, rev, transport, restart;
    Bar score;
    uint32_t noise, burst, spacing, wait, packet_age, sample_hold;
    float packet, packet_pan, packet_env, last_noise, held_noise;
    float tick_amp, tick_pan, tick_phase, tick_freq, tick_decay;
    float bass_phase, bass_inc, bass_amp, bass_target, bend, bass_decay;
    float chord_phase[3], chord_inc[3], chord_goal[3], chord_env, chord_target;
    unsigned chord_gate;
    Tone tone[TONES];
    unsigned next_tone;
    float wet, sub_level, air, width;
    uint32_t slice_pos, slice_len, slice_origin, slice_time;
    uint32_t fault, bit_clock;
    float cut, cut_target;
    uint32_t fx_down, trace_pos;
    int16_t trace[128];
} Engine;

typedef struct {
    Patch patch;
    uint32_t play, freeze, fx, restart, revision;
} Controls;

static float wave[1025], pitch[128];

static void tuning(void)
{
    /* One quadrant mirrored into a 1K table. Phase increments are cycles/sample. */
    float s = 0, c = 1;
    for (unsigned i = 0; i <= 256; i++) {
        wave[i] = wave[512-i] = s;
        wave[512+i] = wave[1024-i] = -s;
        float u = s * 0.9999811753f + c * 0.0061358846f;
        c = c * 0.9999811753f - s * 0.0061358846f;
        s = u;
    }
    pitch[69] = 440.0f / RATE;
    for (unsigned i = 70; i < 128; i++) pitch[i] = pitch[i-1] * 1.0594630944f;
    for (unsigned i = 69; i; i--) pitch[i-1] = pitch[i] / 1.0594630944f;
}

static inline float sine(float phase)
{
    float x = phase * 1024;
    unsigned i = (unsigned)x;
    float f = x - (float)i;
    i &= 1023u;
    return wave[i] + (wave[i+1] - wave[i]) * f;
}

static inline float advance(float phase, float inc)
{
    phase += inc;
    return phase >= 1 ? phase - 1 : phase;
}

static inline float soft(float x)
{
    /* Continuous at the knee, monotonically approaches +/-1. */
    float a = x < 0 ? -x : x;
    if (a <= 0.60f) return x;
    float y = 1.0f - 0.16f / (a - 0.20f);
    return x < 0 ? -y : y;
}

static void chime(Engine *e, unsigned note, float amp, float pan, uint32_t key, float colour)
{
    /* Separate sequenced and keyboard pools so playing can't cut the motif. */
    unsigned slot = key ? 3 : e->next_tone++ % 3;
    if (key) {
        for (unsigned i = 3; i < TONES; i++) {
            if (e->tone[i].key == key) { slot = i; break; }
            if (e->tone[i].amp < e->tone[slot].amp) slot = i;
        }
    }
    Tone *t = &e->tone[slot];
    *t = (Tone){.inc=pitch[note], .amp=amp, .pan=pan, .key=key,
                .colour=colour, .gate=key ? 1u : 0u,
                .decay=key ? 0.99981f : 0.999923f - 0.000044f * colour};
}

static void impulse(Engine *e, float amp, float pan, uint32_t word, float bright)
{
    e->tick_pan = pan;
    e->tick_amp = amp;
    e->tick_phase = 0.06f;
    e->tick_freq = (0.012f + (float)(word & 127u) * 0.00062f) * (0.6f + bright * 2.8f);
    e->tick_decay = (word & 128u) ? 0.929f : 0.985f;
}

static void packets(Engine *e, float amp, float pan, uint32_t word)
{
    e->burst = 2 + ((word >> 3) & 7);
    e->spacing = 70 + ((word >> 11) & 511);
    e->sample_hold = 1 + ((word >> 24) & 3);
    e->packet = amp;
    e->packet_pan = pan;
    e->wait = 0;
    e->noise = word | 1;
}

static void fracture(Engine *e, Space *room, uint32_t word, float depth, unsigned frames)
{
    e->fault = word;
    e->bit_clock = 0;
    e->slice_len = 48u + ((word >> 5) & 1023u);
    e->slice_origin = room->index - e->slice_len;
    e->slice_pos = 0;
    e->slice_time = frames;
    e->cut_target = depth;
}

static void live_note(Engine *e, const Patch *p, unsigned key, unsigned velocity, unsigned voice)
{
    unsigned note = key & 127u;
    if (!velocity) {
        for (unsigned i = 3; i < TONES; i++) if (e->tone[i].key == key + 1) e->tone[i].gate = 0;
        return;
    }
    float amp = velocity / 127.0f;
    uint32_t word = scatter(key + p->seed + velocity * 256u);
    float pan = ((float)(word & 255) - 128) / 160;
    if (voice == IMPULSE) impulse(e, 0.47f * amp, pan, word, p->bright * 0.01f);
    else if (voice == PACKET) packets(e, 0.37f * amp, pan, word);
    else {
        if (voice == SUB) note = 24u + note % 24u;
        chime(e, note, (voice == SUB ? 0.37f : 0.23f) * amp, pan * 0.35f,
              key + 1, voice == SUB ? 0.12f : p->bright * 0.01f);
    }
}

static void strike(Engine *e, Space *room, const Controls *ctl)
{
    const Patch *p = &ctl->patch;
    Bar *b = &e->score;
    unsigned i = e->step;
    uint32_t word = b->word[i];
    float pan = ((float)(word & 255) - 127.5f) / 128;
    float accent = (i & 3) ? 0.74f : 1;
    float bright = p->bright * 0.01f;
    float hit[LANES];
    for (unsigned j = 0; j < LANES; j++)
        hit[j] = (b->row[j] >> i) & 1u ? b->level[j] : 0;
    if (hit[SUB]) {
        e->bass_inc = pitch[b->bass_note];
        e->bass_target = hit[SUB] * accent * 0.84f;
        e->bend = 1.33f;
        e->bass_decay = 1.0f - (float)p->bpm * (1.0f / (RATE * 25.0f));
    }
    if (hit[IMPULSE]) impulse(e, 0.36f * hit[IMPULSE] * accent, pan, word, bright);
    if (hit[PACKET]) packets(e, 0.285f * hit[PACKET], -pan, word);
    if (hit[CARRIER]) {
        float velocity = 0.16f + ((word >> 16) & 15u) * 0.006f;
        chime(e, b->note[i], velocity * hit[CARRIER], pan * 0.74f, 0, bright);
    }
    if (hit[SPECTRUM]) {
        e->chord_target = hit[SPECTRUM];
        e->chord_gate = (RATE * 210u) / p->bpm;
        for (unsigned j = 0; j < 3; j++) {
            e->chord_goal[j] = pitch[b->chord[j]] * (1 + ((float)j - 1) * 0.0008f);
            if (!e->chord_inc[j]) e->chord_inc[j] = e->chord_goal[j];
        }
    }
    if (hit[ERROR_BUS] && !ctl->fx)
        fracture(e, room, word, hit[ERROR_BUS] * p->errors * 0.009f, 720 + (word & 4095u));
}

/* Four unequal delay lines with a normalized Hadamard feedback matrix,
 * plus a quieter crossed pair of long reflections. All gains below unity.
 * 'written' makes clearing O(1), including after a panic or suite restart. */
static inline void diffuse(Space *s, float *l, float *r, float wet)
{
    static const unsigned length[] = {1933, 2441, 3137, 3989};
    unsigned t = s->echo_pos;
    float a[4];
    for (unsigned j = 0; j < 4; j++) {
        float x = s->written >= length[j] ? s->buffer[j][s->head[j]] : 0;
        s->damp[j] += 0.52f * (x - s->damp[j]);
        a[j] = s->damp[j];
    }
    float l0 = a[0]+a[2], l1 = a[0]-a[2], r0 = a[1]+a[3], r1 = a[1]-a[3];
    float g = 0.28f + wet * 0.182f;
    float el = s->written >= 11025 ? s->echo[0][(t + 12288u - 11025u) % 12288u] : 0;
    float er = s->written >= 8269 ? s->echo[1][(t + 12288u - 8269u) % 12288u] : 0;
    s->echo[0][t] = *l + er * 0.42f;
    s->echo[1][t] = *r + el * 0.42f;
    float left = *l + 0.3f * er, right = *r + 0.3f * el;
    s->buffer[0][s->head[0]] = left + g * (l0+r0);
    s->buffer[1][s->head[1]] = right + g * (l1+r1);
    s->buffer[2][s->head[2]] = g * (l0-r0);
    s->buffer[3][s->head[3]] = g * (l1-r1);
    for (unsigned j = 0; j < 4; j++) if (++s->head[j] == length[j]) s->head[j] = 0;
    *l += wet * (0.32f * er + 0.24f * (a[0]-a[3]));
    *r += wet * (0.32f * el + 0.24f * (a[1]+a[2]));
    if (s->written < 12288) s->written++;
    s->index++;
    if (++s->echo_pos == 12288) s->echo_pos = 0;
}

static void reset_engine(Engine *e, Space *s, const Controls *ctl)
{
    memset(e, 0, sizeof *e);
    memset(s->damp, 0, sizeof s->damp);
    s->written = s->index = s->echo_pos = 0;
    memset(s->head, 0, sizeof s->head);
    e->clock = TICK;
    e->step = 15;
    e->restart = ctl->restart;
    e->rev = ctl->revision;
    e->wet = ctl->patch.space * 0.01f;
    e->width = ctl->patch.width * 0.01f;
    e->air = ctl->patch.glass * 0.01f;
    e->sub_level = ctl->patch.bass * 0.01f;
    compose(&e->score, &ctl->patch, 0);
}

static void render(Engine *e, Space *s, const Controls *ctl, int32_t *out, unsigned frames)
{
    const Patch *p = &ctl->patch;
    if (e->restart != ctl->restart) reset_engine(e, s, ctl);
    if (ctl->revision != e->rev) {
        e->rev = ctl->revision;
        compose(&e->score, p, e->bar);
    }
    if (ctl->fx && !e->fx_down) fracture(e, s, scatter(e->clock), 0.93f, 0);
    if (!ctl->fx && e->fx_down) e->cut_target = 0;
    e->fx_down = ctl->fx;
    for (unsigned k = 0; k < frames; k++) {
        if (ctl->play && !e->done) {
            if (e->clock >= TICK) {
                e->clock -= TICK;
                e->step = (e->step + 1) & 15;
                if (!e->step && e->transport && !ctl->freeze) {
                    if (p->mode == SUITE && e->bar + 1 == SUITE_BARS) e->done = 1;
                    else compose(&e->score, p, ++e->bar);
                }
                e->transport = 1;
                if (!e->done) strike(e, s, ctl);
            }
            e->clock += p->bpm;
        }
        e->wet += (p->space * 0.01f - e->wet) * 0.001f;
        e->air += (p->glass * 0.01f - e->air) * 0.001f;
        e->width += (p->width * 0.01f - e->width) * 0.001f;
        e->sub_level += (p->bass * 0.01f - e->sub_level) * 0.001f;
        e->bass_amp += (e->bass_target - e->bass_amp) * 0.012f;
        e->bass_target *= e->bass_decay;
        e->bend *= 0.9971f;
        e->bass_phase = advance(e->bass_phase, e->bass_inc * (1 + e->bend));
        float bass = sine(e->bass_phase);
        bass = (bass * (1.13f - 0.17f * bass * bass) + 0.13f * sine(2 * e->bass_phase))
               * e->sub_level * 0.62f * e->bass_amp;
        float l = 0, r = 0;
        if (e->tick_amp > 0.00001f) {
            float v = e->tick_amp * sine(e->tick_phase);
            e->tick_phase = advance(e->tick_phase, e->tick_freq);
            e->tick_amp *= e->tick_decay;
            l += v * (1 - e->tick_pan);
            r += v * (1 + e->tick_pan);
        }
        if (e->burst && !e->wait) {
            e->burst--;
            e->wait = e->spacing;
            e->packet_age = 0;
            e->packet_env = e->packet;
            e->packet_pan *= -0.91f;
            e->packet *= 0.91f;
        }
        if (e->wait) e->wait--;
        if (e->packet_env > 0.00001f) {
            if (e->packet_age++ % e->sample_hold == 0) {
                uint32_t x = e->noise;
                x ^= x << 13; x ^= x >> 17; x ^= x << 5;
                e->noise = x;
                e->held_noise = (int32_t)x * (1.0f / 2147483648.0f);
            }
            float v = (e->held_noise - e->last_noise * 0.72f) * e->packet_env;
            e->last_noise = e->held_noise;
            e->packet_env *= 0.974f;
            l += v * (1 - e->packet_pan);
            r += v * (1 + e->packet_pan);
        }
        if (e->chord_gate && !--e->chord_gate) e->chord_target = 0;
        e->chord_env += (e->chord_target - e->chord_env) * 0.000074f;
        for (unsigned j = 0; j < 3; j++) {
            e->chord_inc[j] += (e->chord_goal[j] - e->chord_inc[j]) * 0.00031f;
            e->chord_phase[j] = advance(e->chord_phase[j], e->chord_inc[j]);
            float v = sine(e->chord_phase[j]) * e->chord_env * 0.086f * e->air;
            l += j == 2 ? 0.24f * v : v;
            r += j == 0 ? 0.24f * v : v;
        }
        for (unsigned j = 0; j < TONES; j++) {
            Tone *t = &e->tone[j];
            if (t->amp < 0.00001f) continue;
            t->env += (t->amp - t->env) * 0.008f;
            if (!t->gate) t->amp *= t->decay;
            t->phase = advance(t->phase, t->inc);
            float v = sine(t->phase);
            if (t->inc < 0.15f) v += 0.18f * t->colour * sine(3 * t->phase);
            v *= t->env * (t->key ? 1 : e->air);
            l += v * (1 - t->pan);
            r += v * (1 + t->pan);
        }
        /* Read a short patch of the upper register again, quantized. Never
         * disturb the bass clock. Hold the slice in place while FX is down. */
        if (e->slice_time && !--e->slice_time && !ctl->fx) e->cut_target = 0;
        e->cut += (e->cut_target - e->cut) * 0.025f;
        if (e->cut > 0.0001f && s->written >= HISTORY) {
            unsigned pos = (e->slice_origin + e->slice_pos) & (HISTORY-1);
            if (++e->slice_pos == e->slice_len) e->slice_pos = 0;
            /* Clock the score word out as bipolar, DC-balanced bit pairs. */
            unsigned q = e->bit_clock++ / (3u + (e->fault & 15u));
            float data = ((e->fault >> ((q >> 1) & 31)) ^ q) & 1 ? 0.065f : -0.065f;
            l += (s->history[1][pos] + data - l) * e->cut;
            r += (s->history[0][pos] + 0.52f * data - r) * e->cut;
        } else {
            unsigned pos = s->index & (HISTORY-1);
            s->history[0][pos] = (int)(l * 96) / 96.0f;
            s->history[1][pos] = (int)(r * 96) / 96.0f;
        }
        diffuse(s, &l, &r, e->wet);
        float mid = (l + r) * 0.5f + bass, side = (l - r) * e->width * 0.5f;
        /* Pausing stops new steps; the room and keyboard continue to sound. */
        out[k*2] = (int32_t)(soft(mid+side) * 32767);
        out[k*2+1] = (int32_t)(soft(mid-side) * 32767);
        if (!(s->index & 15u)) e->trace[e->trace_pos++ & 127u] = out[k*2];
    }
}
