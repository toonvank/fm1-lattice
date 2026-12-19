/* SPDX-License-Identifier: GPL-3.0-only */
/* Four strips, reusing the display DMA buffer. No drawing on the audio thread. */
#define RED RGB(255,66,50)
#define ASH RGB(155,164,170)
#define INK RGB(39,44,48)

static void label(int x, int y, const char *s, unsigned c)
{
    cv_text(x, y, &FONT_S, s, c);
}
static void number(int x, int y, unsigned n, unsigned c)
{
    char s[13];
    fmt_int(s, (int32_t)n);
    label(x, y, s, c);
}

static void panel(void)
{
    static const char *const rules[] = {"COUNTER","PRIME","FIBONACCI","RULE 30","EUCLID","CHAOS"};
    static const char *const movement[] = {"INITIALIZE","CLOCK","TRANSMIT","STRUCTURE",
                                          "DENSITY","OVERFLOW","VOID","RETURN","TERMINATE"};
    const Patch *p = &controls.patch;
    unsigned step = audio.step, bar = audio.bar;
    Bar b = audio.score;
    unsigned running = controls.play && !audio.done;
    led(BTN_PLAY, running);
    led(BTN_ARP, p->mode);
    led(BTN_SEQ, editing);
    led(BTN_REC, editing ? (p->locked >> lane) & 1 : p->locked != 0);
    led(BTN_LFO, controls.freeze);
    led(BTN_FX, controls.fx);
    for (unsigned k = 0; k < 27; k++)
        led(KEY_LED(k), editing && k < 16 ? ((b.row[lane] >> k) & 1) : !!held[k]);

    if (help) {
        static const char *const guide[] = {
            "LATTICE  /  QUICK START", "PLAY PAUSE   ARP FLOW/SUITE", "GLO + PLAY RESTART",
            "SELECT BPM   PRESETS SCENE", "GLO + SELECT SEED", "GLO + PRESETS ROOT",
            "SEQ EDIT   PRESETS ROW", "KEYS 1-16 STEPS   SCL MUTE", "REC PIN   LFO FREEZE",
            "ENV VOICE   FX FRACTURE", "SAVE STORE PATCH", "HOME + ARP STOP ALL"
        };
        for (unsigned j = 0; j < 4; j++) {
            cv_begin(240,60,0);
            for (unsigned i = 0; i < 3; i++)
                label(6, i*19+2, guide[j*3+i], i ? C_WHITE : RED);
            cv_blit(0,j*60);
        }
        return;
    }

    cv_begin(240,60,0);
    cv_rect(6,7,5,21,RED);
    cv_text(17,1,&FONT_L,"LATTICE",C_WHITE);
    number(166,9,p->bpm,C_WHITE);
    label(196,9,"BPM",ASH);
    cv_rect(6,34,228,1,ASH);
    label(6,39,scenes[p->scene].name,C_WHITE);
    label(91,39,rules[b.algorithm],ASH);
    label(181,39,p->mode ? "SUITE" : "FLOW",RED);
    cv_blit(0,0);

    cv_begin(240,60,0);
    /* Each column is one word of the score, least significant bit at top. */
    for (unsigned i = 0; i < 16; i++) {
        int x = 8 + 14*i;
        if (i == step) cv_rect(x-1,1,14,57,RED);
        for (unsigned j = 0; j < 32; j++)
            if ((b.word[i] >> j) & 1u)
                cv_rect(x + (j/16)*7, 3+(j%16)*3, 5, 2, i == step ? C_BLACK : C_WHITE);
        if (!(i & 3)) cv_rect(x,53,5,2,ASH);
    }
    cv_blit(0,60);

    cv_begin(240,60,0);
    if (editing) {
        label(6,1,voices[lane],C_WHITE);
        label(88,1,p->locked & (1u<<lane) ? "PIN" : "GEN",RED);
        label(135,1,p->muted & (1u<<lane) ? "MUTE" : "ON",ASH);
        number(209,1,cursor+1,C_WHITE);
        for (unsigned i = 0; i < 16; i++) {
            cv_rect(8+14*i,24,11,19,(b.row[lane] >> i) & 1 ? C_WHITE : INK);
            if (i == cursor) cv_rect(8+14*i,46,11,3,RED);
        }
    } else {
        unsigned pos = audio.trace_pos;
        int prev = 24;
        for (unsigned i = 0; i < 114; i++) {
            int y = 24 - audio.trace[(pos-114+i)&127] * 22 / 32768;
            cv_line(6+2*i,prev,8+2*i,y,C_WHITE);
            prev = y;
        }
        for (unsigned i = 0; i < 16; i++) {
            for (unsigned j = 0; j < LANES; j++)
                if (b.level[j] && ((b.row[j] >> i) & 1u))
                    cv_rect(8+14*i,54-2*j,10,1,i == step ? RED : ASH);
        }
    }
    cv_blit(0,120);

    cv_begin(240,60,0);
    const unsigned knobs[] = {p->bass,p->density,p->bright,p->space,p->glass,p->errors,p->pulses,p->width};
    static const char *const names[] = {"SUB","DATA","AIR","SPACE","GLASS","ERR","HITS","WIDTH"};
    for (unsigned i = 0; i < 4; i++) {
        unsigned j = i + shift*4;
        label(7+58*i,0,names[j],ASH);
        cv_rect(7+58*i,19,49,3,INK);
        cv_rect(7+58*i,19,49*knobs[j]/(j==6 ? 16 : 100),3,C_WHITE);
    }
    cv_rect(6,29,228,1,INK);
    if (notice && (int32_t)(until - fm1_ms) > 0) label(7,36,notice,RED);
    else {
        notice = 0;
        label(7,36,audio.done ? "END" : !running ? "PAUSE" : controls.freeze ? "HOLD" :
              controls.fx ? "CUT" : movement[b.movement],C_WHITE);
        label(109,36,"BAR",ASH);
        number(141,36,bar%10000+1,RED);
        number(199,36,p->seed,ASH);
    }
    cv_blit(0,180);
}
