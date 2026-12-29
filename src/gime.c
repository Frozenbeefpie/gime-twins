/* GIME Twins - (C) 2026 Luc Dion, MIT License. See gime.h and SPEC.md. "?" marks what is not measured. */
#include "gime.h"
#include <string.h>

#define R(g, a) ((g)->reg[(a) & 15])

/* ------------------------------------------------------------------ interrupts */
static void update_flags(gime_t *g) {           /* a flag is set by the rising edge of (level AND enable) */
    for (int i = 0; i < 2; i++) {
        uint8_t now = g->level & R(g, 2 + i) & 0x3F;
        if (!g->clearing[i]) g->flag[i] |= now & ~g->gated[i];
        g->gated[i] = now;
    }
}
void gime_level(gime_t *g, uint8_t src, int on) {
    g->level = on ? g->level | src : g->level & ~src;
    update_flags(g);
}
void gime_input(gime_t *g, int source, int level) { gime_level(g, (uint8_t)source, level); }
int gime_irq (const gime_t *g) { return (g->reg[0] & 0x20) && g->flag[0]; }
int gime_firq(const gime_t *g) { return (g->reg[0] & 0x10) && g->flag[1]; }

/* ------------------------------------------------------------------ timer */
static uint16_t timer_reg(const gime_t *g) { return (uint16_t)((g->reg[4] & 15) << 8 | g->reg[5]); }

static void timer_pulse(gime_t *g) {            /* one interrupt request; the level stays high if stopped */
    gime_level(g, GIME_TIMER, 0);
    gime_level(g, GIME_TIMER, 1);
    if (!g->stopped) gime_level(g, GIME_TIMER, 0);
    if (++g->expiries & 1) return;
    g->blink ^= 1;
}
static void timer_stop(gime_t *g) { g->stopped = 1; g->pending = 1; timer_pulse(g); }

void gime_timer_clock(gime_t *g) {            /* HS, or 279 ns */
    uint16_t n = timer_reg(g);
    if (g->stopped && !n) return;
    if (g->pending) {                           /* a reload uses up one clock */
        if (!n) { timer_stop(g); return; }      /* ? 1986 only: zero written while a reload is pending */
        g->count = n; g->pending = 0;
        if (g->stopped) { g->stopped = 0; gime_level(g, GIME_TIMER, 0); }
        return;
    }
    if (g->loading && n) { g->count = n; return; }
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
            && (!g->fast || g->hsync))
            timer_stop(g);                      /* ...except here: at once */
        return;
    }
    g->count = n; g->loading = g->e_pin;
    if (g->rev == GIME_1987) {
        g->pending = 0;                         /* the 1987 cancels a pending reload, the 1986 keeps it */
        if (g->stopped) { g->stopped = 0; gime_level(g, GIME_TIMER, 0); }
    }
}

/* ------------------------------------------------------------------ registers */
void gime_init(gime_t *g, int rev) {
    memset(g, 0, sizeof *g);
    g->rev = rev; g->stopped = g->pending = 1; g->order_1986 = 1; g->reg[0] = 0x80;
    g->level = GIME_TIMER | GIME_VBORD | GIME_HBORD;
    gime_video_init(g);
}
void gime_write(gime_t *g, uint16_t addr, uint8_t v) {
    if (addr >= 0xFF90 && addr <= 0xFF9F) {
        uint8_t old = R(g, addr);
        R(g, addr) = v;
        gime_video_write(g, addr, old);
        if (addr == 0xFF92 || addr == 0xFF93) update_flags(g);  /* flags already set are kept */
        if (addr == 0xFF94) timer_start(g);                     /* $FF95 alone never restarts */
    } else if (addr >= 0xFFA0 && addr <= 0xFFAF) g->mmu[addr & 15] = v & 0x3F;
    else if (addr >= 0xFFB0 && addr <= 0xFFBF) g->pal[addr & 15] = v & 0x3F;
    else if (addr >= 0xFFC0 && addr <= 0xFFDF) {                /* SAM bits: the address alone sets or clears */
        int bit = addr >> 1 & 15, to = bit < 10 ? bit : bit == 12 ? 10 : bit == 15 ? 11 : -1;
        if (to >= 0) g->sam = (uint16_t)(addr & 1 ? g->sam | 1 << to : g->sam & ~(1 << to));
        g->fast = g->sam >> 10 & 1;
        gime_video_write(g, addr, 0);
    } else if (addr == 0xFF23) g->ff23 = v;
    else if (addr == 0xFF22 && (g->ff23 & 4)) { g->ff22 = v & 0xFC; gime_video_write(g, addr, 0); }
}
uint8_t gime_read(gime_t *g, uint16_t addr, uint8_t open_bus) {
    if (addr == 0xFF92 || addr == 0xFF93) {
        int i = addr & 1; uint8_t v = g->flag[i];
        g->flag[i] = 0; g->clearing[i] = g->rev == GIME_1987 && g->slot == 5 && !g->e_pin;    /* the slot where E falls; the 1986 loses nothing */
        return (uint8_t)(v | (open_bus & 0xC0));                 /* ? bits 7-6 */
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

uint32_t gime_row_pending(int rev, uint32_t a, int m, int x5) {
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
uint32_t gime_row_toggle(uint32_t a, uint32_t mask) {     /* A9 and up ripple when A8 falls */
    uint32_t n = a ^ mask;
    return ((a & 256) && !(n & 256) ? n + 512 : n) & 0x7FFFF;
}
static uint32_t pend99(int rev, uint32_t a, int v) { return v < 0 ? 0 : gime_row_pending(rev, a, 16 << (v >> 3 & 3), v >> 2 & 1); }

uint32_t gime_row_next(int rev, uint32_t a, uint8_t ff99) { return gime_row_toggle(a, pend99(rev, a, ff99)); }

static uint32_t cancel(uint32_t a, int from, int to) {  /* a bit whose pending change is cancelled toggles once */
    uint32_t t = pend99(GIME_1986, a, from);
    for (int i = 0; i < 8; i++) {
        uint32_t n = pend99(GIME_1986, a, to), fall = t & ~n;
        if (!fall) break;
        a = gime_row_toggle(a, fall); t = n;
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
