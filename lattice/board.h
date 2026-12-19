/* SPDX-License-Identifier: GPL-3.0-only */
/* LATTICE on Dinghy's FM-1 platform. Panel sensing, DIN input and
 * the persistent record layout adapted from Joakim Eriksson's FM-1 code. */
#include <stdint.h>
#define APP_EARLY_INIT din_init
#define APP_T5_POLL din_poll
#define FM1_INPUT_ANALOG(c,r,v,d) analog_read(c,r,v,d)
#define FM1_INPUT_DRIVE(c,r) analog_drive(c,r)
#define SETTINGS_AT 0x95000u
#define OTA_KEEP_ADDONS 1
static void analog_read(uint32_t c, uint32_t r, uint32_t v, uint32_t d);
static int analog_drive(uint32_t c, uint32_t r);
static void din_poll(void);
#include "platform.c"
#include "fm1_uart.h"
#include "sense.c"
#include "../firmware/controls.h"
static void announce(const char *text);
static void midi_event(uint8_t st, uint8_t a, uint8_t b);
/* Use the updater's conservative whole-app overlap check. This player
 * never inspects or manages add-on space itself. */
static int ota_chip_key(uint32_t *key) { (void)key; return -1; }
static uint32_t crc32(const uint8_t *p, uint32_t n) { return ota_crc32(0, p, n); }

/* Use a distinct record in the shared settings sector. */
typedef struct { uint32_t key, len; uint8_t bytes[240]; } record_t;
static struct {
    uint32_t magic, len, crc, selection;
    int32_t octave;
    uint32_t spare[3];
    record_t first[8];
    uint32_t ext_magic, ext_crc;
    record_t extra[8];
} store;
_Static_assert(sizeof store <= 4096u, "settings must fit one sector");
#define FIRST_BYTES __builtin_offsetof(__typeof__(store), ext_magic)
static record_t *record;
static uint32_t changed, dirty;

static void load_store(void)
{
    uint32_t id = crc32((const uint8_t *)"LATTICE", 7);
    if (!flash_ok || st_read(SETTINGS_AT, &store, sizeof store)) return;
    if (store.magic != 0x53425248u || store.len != FIRST_BYTES ||
        store.crc != crc32((const uint8_t *)&store + 12, FIRST_BYTES - 12u)) {
        memset(&store, 0, sizeof store);
        store.magic = 0x53425248u;
        store.len = FIRST_BYTES;
    }
    if (store.ext_magic != 0x58425248u || store.ext_crc != crc32((const uint8_t *)store.extra, sizeof store.extra))
        memset(store.extra, 0, sizeof store.extra);
    if (store.octave < -2 || store.octave > 2) store.octave = 0;
    for (uint32_t i = 0; i < 16; i++) {
        record_t *r = i < 8 ? &store.first[i] : &store.extra[i - 8];
        if (r->key == id) { record = r; break; }
        if (!record && !r->key) record = r;
    }
    if (record) record->key = id;
}

static int load_record(void *p, uint32_t n)
{
    if (!record || record->len != n || n > sizeof record->bytes) return -1;
    memcpy(p, record->bytes, n);
    return 0;
}

static void save_record(const void *p, uint32_t n)
{
    if (!record || n > sizeof record->bytes) return;
    if (record->len == n && !memcmp(p, record->bytes, n)) return;
    memcpy(record->bytes, p, n);
    record->len = n;
    dirty = 1;
    changed = fm1_ms;
}

static void flush_store(void)
{
    uint32_t took;
    const uint8_t *p = (const uint8_t *)&store;
    dirty = 0;
    store.crc = crc32(p + 12, FIRST_BYTES - 12u);
    store.ext_magic = 0x58425248u;
    store.ext_crc = crc32((const uint8_t *)store.extra, sizeof store.extra);
    if (!record || fl_erase4k(SETTINGS_AT, &took) ||
        fl_write(SETTINGS_AT + 12u, p + 12, sizeof store - 12u) || fl_write(SETTINGS_AT, p, 12u))
        announce("SAVE FAILED");
    else announce("PATCH SAVED");
}

/* MIDI jack. Latch DMA in TIMER5; parse messages on the main loop. */
static volatile uint8_t din_bytes[512] __attribute__((aligned(16)));
static void din_init(void)
{
    for (uint32_t i = 0; i < sizeof din_bytes; i++) din_bytes[i] = 0xff;
    fm1_uart1_midi_init(din_bytes, sizeof din_bytes);
}
static void din_poll(void) { fm1_uart1_rx_take(); }

static void read_din(void)
{
    static uint32_t pos, size;
    static uint8_t status, msg[2];
    for (uint32_t i = 0; i < sizeof din_bytes; i++) {
        uint8_t b = din_bytes[pos];
        uint32_t next = (pos + 1u) % sizeof din_bytes;
        if (b == 0xff && din_bytes[next] == 0xff) break;
        din_bytes[pos] = 0xff;
        pos = next;
        if (b >= 0xf8) continue;
        if (b & 0x80) {
            status = b < 0xf0 ? b : 0;
            size = 0;
        } else if (status) {
            msg[size++] = b;
            if (size == ((status & 0xe0) == 0xc0 ? 1u : 2u)) {
                midi_event(status, msg[0], msg[1]);
                size = 0;
            }
        }
    }
}

static void analog_read(uint32_t c, uint32_t r, uint32_t v, uint32_t d)
{
    int id = FM1_KEYMAP[r][c];
    if (id >= 14) sense_sample((uint32_t)id - 14u, v, fm1_ticks(), (int)d);
}
static int analog_drive(uint32_t c, uint32_t r)
{
    int id = FM1_KEYMAP[r][c];
    return id >= 14 && sense_want_drive((uint32_t)id - 14u);
}
static void led(uint32_t id, uint32_t on)
{
    fm1_led_key(id, on == 1);
    if (id >= 14) return;
    for (uint32_t col = 0; col < FM1_NCOL; col++)
        for (uint32_t row = 1; row < 5; row++)
            if (FM1_KEYMAP[row][col] == (int8_t)id) {
                if (on == 2) fm1_led_dim[col] |= (uint8_t)(1u << row);
                else fm1_led_dim[col] &= (uint8_t)~(1u << row);
            }
}
