/* GIME Twins - (C) 2026 Luc Dion, MIT License. See gime.h and SPEC.md. "?" marks what is not measured. */
#include "gime.h"
#include <string.h>

#define R(g, a) ((g)->reg[(a) & 15])

/* ------------------------------------------------------------------ interrupts */
static void update_flags(gime_t *g) {           /* a flag is set by the rising edge of (level AND enable) */
    for (int i = 0; i < 2; i++) {
        uint8_t now = g->level & R(g, 2 + i) & 0x3F;
        g->flag[i] |= now & ~g->gated[i];
        g->gated[i] = now;
    }
}
static void set_level(gime_t *g, uint8_t src, int on) {
    g->level = on ? g->level | src : g->level & ~src;
    update_flags(g);
}
void gime_input(gime_t *g, int source, int level) { set_level(g, (uint8_t)source, level); }
int gime_irq (const gime_t *g) { return (g->reg[0] & 0x20) && g->flag[0]; }
int gime_firq(const gime_t *g) { return (g->reg[0] & 0x10) && g->flag[1]; }

/* ------------------------------------------------------------------ timer */
static uint16_t timer_reg(const gime_t *g) { return (uint16_t)((g->reg[4] & 15) << 8 | g->reg[5]); }

static void timer_pulse(gime_t *g) {            /* one interrupt request; the level stays high if stopped */
    set_level(g, GIME_TIMER, 0);
    set_level(g, GIME_TIMER, 1);
    if (!g->stopped) set_level(g, GIME_TIMER, 0);
    if (++g->expiries & 1) return;
    g->blink ^= 1;
}
static void timer_stop(gime_t *g) { g->stopped = 1; g->pending = 1; timer_pulse(g); }

static void timer_clock(gime_t *g) {            /* HS, or 279 ns */
    uint16_t n = timer_reg(g);
    if (g->stopped && !n) return;
    if (g->pending) {                           /* a reload uses up one clock */
        if (!n) { timer_stop(g); return; }      /* ? 1986 only: zero written while a reload is pending */
        g->count = n; g->pending = 0;
        if (g->stopped) { g->stopped = 0; set_level(g, GIME_TIMER, 0); }
        return;
    }
    if (g->count) { g->count--; return; }
    if (!n) { timer_stop(g); return; }
    if (g->rev == GIME_1987) g->count = n; else g->pending = 1;     /* period N+1 / N+2 */
    timer_pulse(g);
}
static void timer_start(gime_t *g) {            /* write to $FF94 */
    uint16_t n = timer_reg(g);
    if (!n) {
        if (g->stopped) return;
        g->count = 0;                           /* the next clock stops the timer and sets the flag... */
        if (g->rev == GIME_1987 && !(R(g, 1) & 0x20)
            && (!g->fast || g->since_hs <= 8 * GIME_TICKS_PER_CYCLE))
            timer_stop(g);                      /* ...except here: at once */
        return;
    }
    g->count = n;
    if (g->rev == GIME_1987) {
        g->pending = 0;                         /* the 1987 cancels a pending reload, the 1986 keeps it */
        if (g->stopped) { g->stopped = 0; set_level(g, GIME_TIMER, 0); }
    }
}

/* ------------------------------------------------------------------ line and frame */
static int is_narrow(const gime_t *g) { return (g->reg[0] & 0x80) || !(g->reg[9] & 0x04); }

static int hs_to_picture(const gime_t *g) {     /* ticks from HS to the place where FS and VBORD change */
    int d = g->rev == GIME_1987 ? 34 : is_narrow(g) ? 56 : 40;
    if (!(g->reg[0] & 0x80) && (g->reg[8] & 0x80)) {        /* graphics: HS comes later with wide dots */
        int depth = g->reg[9] & 3, w = 2 - (g->reg[9] >> 3 & 3) + (depth == 3 ? 2 : depth);
        /* the dot is 2^w times as wide as in 640 dots; w = -1: 1024 or 1280 dots, no such dot, acts like the widest */
        d -= w == 2 ? 1 : w > 2 || w < 0 ? 3 : 0;
    }
    return d;
}
static const int16_t first_line[2][4] = { { 43, 41, -1, 26 }, { 70, 66, -1, 53 } };     /* [50 Hz][LPF] */
static const int16_t end_line  [2][4] = { { 235, 240, -1, 251 }, { 262, 267, -1, 278 } };

static void latch_start(gime_t *g) { g->start = (uint32_t)(R(g, 13) << 11 | R(g, 14) << 3); }

/* The chip ends a frame on any count that has ALL the bits of 261 (60 Hz) or 312 (50 Hz), not on that count only. It matters
   when 50 Hz is turned off late in a frame. Its count is 2 behind g->line. Read from the 1986 die by the gime-die project;
   not measured, and assumed for the 1987 (SPEC 3, F6). */
static int last_line(int line, int hz50) { int n = hz50 ? 312 : 261; return line > 2 && ((line - 2) & n) == n; }

static void new_line(gime_t *g) {
    int hz50 = R(g, 8) >> 3 & 1, lpf = R(g, 9) >> 5 & 3;
    if (last_line(++g->line, hz50)) { g->line = 0; g->fs = 1; g->fs_low = 1; }
    if (g->line == 4 && g->fs_low) {
        g->fs_low = 0;
        if (g->rev == GIME_1987) latch_start(g);
    }
    if (g->line == first_line[hz50][lpf] && !g->picture) {
        g->picture = 1;
        g->vscroll = R(g, 12) & 15;
        if (g->rev == GIME_1986) latch_start(g);
        set_level(g, GIME_VBORD, 0);
    }
    if (g->line == end_line[hz50][lpf] && g->picture) { g->picture = 0; set_level(g, GIME_VBORD, 1); }
}
void gime_tick(gime_t *g) {
    int hs_at = GIME_TICKS_PER_LINE - hs_to_picture(g), narrow = is_narrow(g);
    int hb = (g->rev == GIME_1987 ? 94 : 95) + (narrow ? 0 : 8);    /* cycles from HS to the start of HBORD */
    g->hs = g->fs = 0;
    if (++g->pos == GIME_TICKS_PER_LINE) { g->pos = 0; new_line(g); }
    g->since_hs++;
    if (g->pos == hs_at) { g->hs = 1; g->since_hs = 0; }
    int t = (g->since_hs + GIME_TICKS_PER_LINE - hb * GIME_TICKS_PER_CYCLE) % GIME_TICKS_PER_LINE;
    int on = t < (narrow ? 50 : 34) * GIME_TICKS_PER_CYCLE;
    if (on != !!(g->level & GIME_HBORD)) set_level(g, GIME_HBORD, on);
    if (R(g, 1) & 0x20 || g->hs) timer_clock(g);
}

/* ------------------------------------------------------------------ registers */
void gime_init(gime_t *g, int rev) {
    memset(g, 0, sizeof *g);
    g->rev = rev; g->stopped = g->pending = 1; g->line = 262; g->reg[0] = 0x80;
    g->level = GIME_TIMER | GIME_VBORD;
}
void gime_write(gime_t *g, uint16_t addr, uint8_t v) {
    if (addr >= 0xFF90 && addr <= 0xFF9F) {
        R(g, addr) = v;
        if (addr == 0xFF92 || addr == 0xFF93) update_flags(g);  /* flags already set are kept */
        if (addr == 0xFF94) timer_start(g);                     /* $FF95 alone never restarts */
    } else if (addr >= 0xFFA0 && addr <= 0xFFAF) g->mmu[addr & 15] = v & 0x3F;
    else if (addr >= 0xFFB0 && addr <= 0xFFBF) g->pal[addr & 15] = v & 0x3F;
    else if (addr == 0xFFD8) g->fast = 0;
    else if (addr == 0xFFD9) g->fast = 1;
}
uint8_t gime_read(gime_t *g, uint16_t addr, uint8_t open_bus) {
    if (addr == 0xFF92 || addr == 0xFF93) {
        int i = addr & 1; uint8_t v = g->flag[i];
        g->flag[i] = 0;
        return v;
    }
    if (addr >= 0xFFA0 && addr <= 0xFFAF) return (uint8_t)(g->mmu[addr & 15] | (open_bus & 0xC0));  /* ? bits 7-6 */
    if (addr >= 0xFFB0 && addr <= 0xFFBF) return (uint8_t)(g->pal[addr & 15] | (open_bus & 0xC0));  /* ? bits 7-6 */
    return open_bus;
}
uint32_t gime_map(const gime_t *g, uint16_t addr) {
    int block = 0x38 | addr >> 13;
    if ((g->reg[0] & 0x40) && !((g->reg[0] & 0x08) && addr >= 0xFE00))
        block = g->mmu[(g->reg[1] & 1) << 3 | addr >> 13];
    return (uint32_t)block << 13 | (addr & 0x1FFF);
}

/* ------------------------------------------------------------------ row address
   The equations t3..t8 are translated from gime_vrow.v and gime87_vrow.v of
   https://github.com/brazilofmux/gime-die, MIT License, Copyright (c) 2026 Stephen Dennis (THIRD_PARTY.md). */
int gime_row_bytes(uint8_t ff99) { int h = ff99 >> 2 & 7; return (16 << (h >> 1)) * (h & 1 ? 5 : 4) / 4; }

static uint32_t pending_bits(int rev, uint32_t a, int m, int x5) {
#define A(i) ((int)(a >> (i) & 1))
    int a3 = A(3), a4 = A(4), a5 = A(5), a6 = A(6), a7 = A(7), nx = !x5;
    int m16 = m == 16, m32 = m == 32, m64 = m == 64, m128 = m == 128;
    int c5 = rev == GIME_1987 ? a5 | (a3 & a4) : a5;    /* the gate added on the 1987 */
    int t3 = x5 & m32;
    int t4 = (x5 & m64) | (m32 & x5 & a3) | m16;
    int t5 = (m16 & a4) | (nx & m32) | (x5 & m32 & !(a3 & a4)) | (m64 & x5 & a4) | (m128 & x5);
    int t6 = (a5 & x5 & m128) | (m64 & x5 & !(a4 & a5)) | (m64 & nx) | (m32 & a5) | (x5 & a4 & a3 & m32) | (m16 & a4 & a5);
    int t7 = (x5 & a6 & a4 & a3 & m32) | (m64 & a4 & a5 & x5) | (a6 & m64) | (x5 & m128 & !(a5 & a6)) | (a6 & a5 & m32)
           | (m16 & a4 & a5 & a6) | (m128 & nx);
    int t8 = (x5 & a7 & a5 & a4 & m64) | (m128 & x5 & a5 & a6) | (a7 & x5 & m128) | (m128 & a7 & nx) | (m64 & a6 & a7)
           | (m32 & c5 & a6 & a7) | (m16 & a4 & a5 & a6 & a7);
    return (uint32_t)(t3 << 3 | t4 << 4 | t5 << 5 | t6 << 6 | t7 << 7 | t8 << 8);
#undef A
}
static uint32_t toggle(uint32_t a, uint32_t mask) {     /* A9 and up ripple when A8 falls */
    uint32_t n = a ^ mask;
    return ((a & 256) && !(n & 256) ? n + 512 : n) & 0x7FFFF;
}
static uint32_t pend99(int rev, uint32_t a, int v) { return v < 0 ? 0 : pending_bits(rev, a, 16 << (v >> 3 & 3), v >> 2 & 1); }

uint32_t gime_row_next(int rev, uint32_t a, uint8_t ff99) { return toggle(a, pend99(rev, a, ff99)); }

static uint32_t cancel(uint32_t a, int from, int to) {  /* a bit whose pending change is cancelled toggles once */
    uint32_t t = pend99(GIME_1986, a, from);
    for (int i = 0; i < 8; i++) {
        uint32_t n = pend99(GIME_1986, a, to), fall = t & ~n;
        if (!fall) break;
        a = toggle(a, fall); t = n;
    }
    return a;
}
uint32_t gime_row_disturb86(uint32_t a, uint8_t old99, uint8_t new99, int rule) {
    int s[4], n = 0, from = old99, e = (old99 & 0x18) | (new99 & 0x04);
    if (rule) {
        if (e != (old99 & 0x1C)) s[n++] = e;                                    /* bit 2 first */
        if ((old99 & 0x18) == 0x10 && (new99 & 0x18) == 0x08) { s[n++] = e & 4; s[n++] = -1; }  /* 80 -> 40: 16, none */
    }
    s[n++] = new99;
    for (int i = 0; i < n; i++) { a = cancel(a, from, s[i]); from = s[i]; }
    return a;
}
