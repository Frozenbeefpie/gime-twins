/* GIME Twins, picture half - (C) 2026 Luc Dion, MIT License. See gime.h and SPEC.md section 7.
   The position in the line drives everything, as on the chips. One slot = 1/8 fast CPU cycle = one dot of 640 = 1/912 of a line.
   Each slot has two moments: the clocks of the line (slot_line) and then, if the mode has a dot there, the dot clock (dot).
   Equations read from the dies by https://github.com/brazilofmux/gime-die, MIT License, (c) 2026 Stephen Dennis (THIRD_PARTY.md);
   the 1986 row length rule on a late $FF99 write is measured (SPEC 5). */
#include "gime.h"
#include <string.h>

#define R(g, a) ((g)->reg[(a) & 15])
#define IS87(g) ((g)->rev == GIME_1987)

/* ------------------------------------------------------------------ mode, from $FF90 $FF98 $FF99 $FF22 and the SAM bits */
static uint8_t border_colour(const gime_t *g) {
    int ag = g->ff22 >> 7, gm = g->ff22 >> 4 & 7, css = g->ff22 >> 3 & 1, t = (gm & 6) == 4;
    if (!(R(g, 0) & 0x80)) return R(g, 10) & 0x3F;
    return (uint8_t)((ag ? css : css && t) * 0x24 | (ag ? 1 : !css && t) * 0x10 | (ag ? 1 : t) * 0x02 | (ag & css) * 0x09);
}
static uint32_t start_address(const gime_t *g) {
    uint32_t hi = (uint32_t)R(g, 13) << 11, lo = (uint32_t)R(g, 14) << 3;
    return R(g, 0) & 0x80 ? (hi & 0x70000) | (uint32_t)(g->sam >> 3 & 0x7F) << 9 | (lo & 0x1F8) : hi | lo;
}
static void decode(gime_t *g, uint8_t v99) {
    int coco = R(g, 0) >> 7, ag = g->ff22 >> 7, gm = g->ff22 >> 4 & 7, v = g->sam & 7, v0 = v & 1;
    g->gfx = coco ? ag : R(g, 8) >> 7;
    g->attr = coco ? ag && (v0 ? gm == 0 : gm != 7) : v99 & 1;
    g->h2 = v99 >> 4 & 1;                                       /* also acts in the CoCo 1/2 modes */
    g->h1 = coco ? !ag || !v0 : v99 >> 3 & 1;
    g->c1 = !coco && (v99 & 2);
    g->x5 = !coco && (v99 & 4);
    int p = !g->h2 && (g->gfx || !g->attr), q = g->gfx ? !g->h1 : g->h2 != g->attr;
    g->bytes = p ? (q ? 16 : 32) : (q ? 64 : 128);
    int depth = g->c1 ? 2 : g->attr, w = g->gfx ? 2 - 2 * g->h2 - g->h1 + depth : 1 - g->h2;     /* a dot = 2^w slots */
    if (g->gfx && (w < 0 || (g->c1 && g->attr && !g->h2))) w = 3;                               /* more than 640 dots: no such clock */
    g->dots = w == 0 ? 0xFF : w == 1 ? 0xAA : w == 2 ? 0x88 : 0x08;                              /* slots that have a dot clock */
    g->code = !coco ? R(g, 8) & 7 : !ag ? 6 : v == 3 || v == 4 ? 1 : v < 3 ? 2 : 0;              /* lines per row */
    g->edge = border_colour(g);
    /* one bit per count modulo 8: is the byte kept, and in which latch; is it loaded in the shift register in slot 3, in slot 7 */
#define EVERY 0xFF
#define EVEN  0x55
#define ODD   0xAA
    if (g->gfx) {
        g->first_x = g->h2 ? (g->h1 ? 0 : EVEN) : g->h1 ? 0x11 : 0x10; g->first_w = g->h2 && g->h1 ? EVERY : 0;
        g->second_x = g->h2 ? (g->h1 ? EVERY : EVEN) : g->h1 ? 0x88 : 0x02; g->second_w = 0;     /* counts of the NEXT cycle */
        g->load3 = g->h2 ? EVERY : g->h1 ? ODD : 0x22; g->load7 = g->h2 && g->h1 ? EVERY : 0;
    } else {
        g->first_x = 0; g->first_w = g->h2 ? (g->attr ? EVERY : EVEN) : g->attr ? EVEN : 0x11;
        g->second_x = !g->attr ? 0 : g->h2 ? EVERY : ODD; g->second_w = g->attr ? 0 : g->h2 ? EVEN : 0x88;
        g->load3 = g->h2 ? EVERY : ODD; g->load7 = 0;
    }
}

/* ------------------------------------------------------------------ rows */
static int row_end(const gime_t *g) {
    static const uint8_t need[7] = { 0, 1, 2, 8, 9, 10, 11 };
    return g->code < 7 && (g->row & need[g->code]) == need[g->code];
}
static uint32_t pending(const gime_t *g) {
    uint32_t t = gime_row_pending(g->rev, g->addr, g->bytes, g->x5);
    return R(g, 15) & 0x80 ? 256 : t;
}
/* 1986: each address bit has its own clock. It toggles when its request goes away: at the row step, or because the mode changed */
static void settle86(gime_t *g) {
    if (g->border) { g->addr = start_address(g); g->want = g->step ? 0 : pending(g); return; }
    for (int i = 0; i < 9; i++) {
        uint32_t n = g->step ? 0 : pending(g), fall = g->want & ~n;
        g->want = n;
        if (!fall) return;
        g->addr = gime_row_toggle(g->addr, fall);
    }
}
static int load_row(const gime_t *g) { return (IS87(g) ? g->border_d : g->border) || ((R(g, 0) & 0x80) && g->step); }
static void hold_row(gime_t *g) { if (load_row(g)) g->row = R(g, 12) & 15; else if (g->step) g->row = 0; }
static void set_step(gime_t *g, int on) {
    int was = g->step; g->step = on;
    if (!IS87(g)) settle86(g);
    else if (on && !was) {
        if (g->border_d) g->addr = g->start = start_address(g);
        else g->addr = gime_row_toggle(g->addr, pending(g));
    }
}
static void half_block(gime_t *g) { if (g->code != 6 || g->row == 15) g->lower = 0; else if ((g->row & 5) == 5) g->lower = 1; }

/* ------------------------------------------------------------------ frame */
static const int16_t first_line[2][4] = { { 41, 39, -1, 24 }, { 68, 64, -1, 51 } };     /* the chip's line number; [50 Hz][$FF99 bits 6-5] */
static const int16_t end_line  [2][4] = { { 233, 238, -1, 249 }, { 260, 265, -1, 276 } };
static int last_line(const gime_t *g) { int n = R(g, 8) & 8 ? 312 : 261; return (g->vline & n) == n; }

static void frame_latches(gime_t *g) {
    int hz50 = R(g, 8) >> 3 & 1, lpf = R(g, 9) >> 5 & 3, l = g->vline;
    int first = l == first_line[hz50][lpf], end = l == end_line[hz50][lpf];
    if (last_line(g)) { if (!g->vs) { g->fs = 1; g->line = 0; } g->vs = 1; }
    else if (!(l & 256) && (l & 2)) g->vs = 0;
    if (hz50 ? (l & 311) == 311 : (l & 260) == 260) g->vblank = 1; else if (!(l & 256) && (l & 5) == 5) g->vblank = 0;
    int was = g->border; g->border = end || (was && !first);
    if (g->border == was) return;
    gime_level(g, GIME_VBORD, g->border);
    g->picture = !g->border;
    if (!IS87(g)) {
        if (was) { g->start = g->addr; g->vscroll = R(g, 12) & 15; } else settle86(g);
        hold_row(g);
    }
}
static void next_line(gime_t *g) {
    int end = last_line(g);
    g->vline = (uint16_t)(g->after_last || end ? 0 : g->vline + 1); g->after_last = (uint8_t)end;
}
static void line_strobe(gime_t *g) {        /* once per line: count 19 or 27 on the 1986, 17 on the 1987 */
    g->line++;
    if (!g->hsync) set_step(g, IS87(g) && g->border_d ? g->vs : row_end(g));
    hold_row(g);
    frame_latches(g);
    g->pos = 0; g->marked = 1;
}

/* ------------------------------------------------------------------ addresses along the line, and the two bytes of a cycle */
static int column_clock(const gime_t *g) {
    int c = g->col, p = g->bytes <= 32 && g->vis, q = (g->bytes == 16 || g->bytes == 64) && g->vis;
    return !(p ? (q ? !(c >> 2 & 1) : c >> 1 & 1) : q ? c & 1 : g->slot >> 2);
}
static void columns(gime_t *g, int loading) {
    int k = column_clock(g);
    if (k && !g->colck) g->x = IS87(g) && g->ps[0] ? R(g, 15) & 0x7F : (g->x + 1) & 0x7F;
    if (loading) g->x = R(g, 15) & 0x7F;
    g->colck = (uint8_t)k;
}
static void address(gime_t *g) {
    uint32_t a = g->vis ? g->addr : g->addr & ~(uint32_t)0x18, l = g->vline;
    a = (a + (uint32_t)(g->x << 1)) & 0x7FFFF;
    if (!g->vis) a = (a & ~(uint32_t)0x1E0) | (l >> 1 & 7) << 5 | (l & 1) << 8;        /* refresh */
    g->fetch = a;
}

/* ------------------------------------------------------------------ the clocks of the line */
static void blanking(gime_t *g) {
    if ((g->col & 0x70) == 0x10) { g->hblank = 0; if (!IS87(g)) g->vis = 1; }
    if ((g->col & 0x6D) == 0x6D) { g->hblank = 1; if (!IS87(g)) g->vis = 0; }
}
static int picture_start(const gime_t *g) { return g->idle && (g->col & 0x5F) == (g->x5 ? 0x13 : 0x1B); }
static int picture_end(const gime_t *g) { return g->x5 ? g->col == 101 : g->col == 93; }

static void slot_line(gime_t *g) {
    int s = g->slot, n87 = IS87(g), loading = 0;
    if (s == 0) {
        if (n87) {
            int was = g->vis; g->border_d = g->border; g->vis = !g->hblank;
            if (was && !g->vis) next_line(g);
            if (!was && g->vis) line_strobe(g);
            if (g->border_d) hold_row(g); else g->vscroll = g->vtaken ? g->vscroll : R(g, 12) & 15;
            g->vtaken = !g->border_d;
        } else { g->ps[1] = g->ps[0]; g->ps[0] = g->pstart; }
        if (g->second_x >> (g->col & 7) & 1) g->bx = g->odd;
        if (g->second_w >> (g->col & 7) & 1) g->bw = g->odd;
    }
    if (!n87) {
        int p = picture_start(g); loading = p || g->pstart;     /* the 1986 loads during the whole count, up to and including its end */
        if (p && !g->pstart) { g->pstart = 1; line_strobe(g); } else if (p) frame_latches(g);
        if (!p && g->pstart) { g->pstart = 0; next_line(g); }
    }
    if (s == 4) {
        if (n87) { g->ps[1] = g->ps[0]; g->ps[0] = (uint8_t)picture_start(g); }
        if (g->col == (n87 ? 113 : 112)) g->sync = 1; else if (g->col == 8) g->sync = 0;
        if (g->ps[n87 ? 2 : 1]) g->idle = 0;
        if (picture_end(g)) g->idle = 1;
        blanking(g);
    }
    if (s == 6 && n87) g->ps[2] = g->ps[1];
    columns(g, loading);
    if (s == 4) address(g);
    if (s == 6) {
        uint8_t b = g->ram ? g->ram[g->fetch & g->ram_mask] : 0; int m = g->col & 7;
        g->odd = g->ram ? g->ram[(g->fetch & g->ram_mask) | 1] : 0;
        if (g->first_x >> m & 1) g->bx = b;
        if (g->first_w >> m & 1) g->bw = b;
    }
    half_block(g);
}

/* ------------------------------------------------------------------ dots */
static int inverse(const gime_t *g) {           /* CoCo 1/2 text */
    int m = g->ff22 >> 4 & 3, c = g->rb >> 5 & 3;
    if (!(R(g, 0) & 0x80) || g->ff22 & 0x80) return 0;
    return m & 2 ? !(c & 2) && (!(m & 1) || c == 1) : (c & 2) || (m == 1 && c == 0);
}
static int glyph(const gime_t *g) {
    int c = g->bw & 0x7F;
    if (R(g, 0) & 0x80 && !(g->ff22 & 0x80)) c = (c & 0x1F) | (c & 0x20 ? 0x20 : g->ff22 & 0x10 && !(c & 0x40) ? 0x60 : 0x40);
    return g->font ? g->font[c << 3 | (g->row & 7)] & 31 : 0;
}
static int colour_number(const gime_t *g) {
    int coco = R(g, 0) >> 7, css = g->ff22 >> 3 & 1;
    if (g->gfx) {
        if (!coco) return g->q & (g->c1 ? 15 : g->attr ? 3 : 1);
        return g->ff22 & 0x10 ? 8 | css << 1 | (g->q & 1) : css << 2 | (g->q & 3);
    }
    if (coco && (g->rb & 0x80)) {               /* semigraphics */
        int left = g->h2 || !g->side, bit = (g->lower ? 0 : 2) + (left ? 1 : 0);
        return g->rb >> bit & 1 ? g->rb >> 4 & 7 : 8;
    }
    int pix = g->sr >> 6 & 1;
    if (g->attr) {
        static const uint8_t under[8] = { 16, 16, 16, 7, 8, 8, 9, 9 };
        pix = (pix || ((g->at & 0x40) && g->row == under[g->code])) && (!(g->at & 0x80) || g->blink);
        return pix ? 8 | (g->at >> 3 & 7) : g->at & 7;
    }
    if (!coco) return pix;
    return 12 | css << 1 | (pix ^ inverse(g));
}
static uint8_t arrange(const gime_t *g, uint8_t d) {        /* the byte in the shift register: the next dot is always in the low bits */
    if (g->c1) return g->attr ? 0 : (uint8_t)(d >> 4 | d << 4);
    if (g->attr) return (uint8_t)(d >> 6 | (d >> 2 & 0x0C) | (d << 2 & 0x30) | d << 6);
    d = (uint8_t)((d & 0xF0) >> 4 | (d & 0x0F) << 4); d = (uint8_t)((d & 0xCC) >> 2 | (d & 0x33) << 2);
    return (uint8_t)((d & 0xAA) >> 1 | (d & 0x55) << 1);
}
static void hsync_edge(gime_t *g, int on) {
    g->hsync = (uint8_t)on;
    if (on) {
        g->hs = 1; g->since_hs = 0; set_step(g, 0); hold_row(g);
        if (g->scanline) g->scanline(g->user, g->out, g->out_n);
        g->out_n = 0;
        if (!(R(g, 1) & 0x20)) gime_timer_clock(g);
    } else if (load_row(g)) g->row = R(g, 12) & 15;
    else g->row = (g->row + 1) & 15;
}
static void dot(gime_t *g) {
    int s = g->slot, load = ((s == 3 ? g->load3 : s == 7 ? g->load7 : 0) >> (g->col & 7)) & 1;
    int n = colour_number(g), hs = g->hs1, hb = g->hb & 1;
    g->rgb = g->pal[g->pal_cpu >= 0 ? g->pal_cpu : g->number]; g->number = (uint8_t)n;
    if (load) {
        g->at = g->bx; g->rb = g->bw; g->sr = (uint8_t)(glyph(g) << 1);
        g->q = arrange(g, g->gfx && g->h2 && g->h1 && s < 4 ? g->bw : g->bx);
    } else {
        g->sr = (uint8_t)(g->sr << 1 & 0x7F);
        g->q = g->c1 ? (g->attr ? 0 : g->q >> 4) : g->attr ? g->q >> 2 : g->q >> 1;
    }
    if (!g->gfx && !IS87(g)) g->q = 0;
    if (g->row & 8) g->sr = 0;
    g->hb = g->idle; g->hs1 = g->sync;
    if (hb != g->hborder) { g->hborder = (uint8_t)hb; gime_level(g, GIME_HBORD, hb); }
    if (hs != g->hsync) hsync_edge(g, hs);
}
static uint8_t colour_out(const gime_t *g) {
    int blank = g->hblank || g->vblank;
    if (g->hborder || g->border) return blank ? 0 : g->edge;
    return blank && IS87(g) ? 0 : g->rgb;       /* the 1986 doesn't blank the picture itself */
}

/* ------------------------------------------------------------------ one slot */
void gime_slot_begin(gime_t *g) {               /* moves to the next slot; E and Q for the CPU */
    if (++g->slot == 8) { g->slot = 0; if (++g->col == 114) g->col = 0; }
    int s = g->slot, q = g->q_pin;
    if (s == 0 && (g->col & 1)) g->fast_now = (uint8_t)g->fast;
    if (g->fast_now ? (s & 3) == 3 : s & 1) g->q_pin = (uint8_t)(g->fast_now ? s >> 2 : g->col & 1);
    if (g->fast_now ? s & 1 : (s & 3) == 1) g->e_pin = (uint8_t)q;
    if (!g->e_pin) g->loading = 0;
}
void gime_slot_end(gime_t *g) {
    slot_line(g);
    if ((g->slot & 3) == 2 && (R(g, 1) & 0x20)) gime_timer_clock(g);
    if (g->dots >> g->slot & 1) dot(g);
    if ((g->slot & 3) == 3) g->side = !(g->col & 1);        /* half of a semigraphics block, for the next dot */
    g->since_hs++; g->clearing[0] = g->clearing[1] = 0;
    if (g->out_n < GIME_OUT) g->out[g->out_n++] = colour_out(g);
}
void gime_tick(gime_t *g) {
    g->hs = g->fs = g->marked = 0;
    for (int i = 0; i < 4; i++) { gime_slot_begin(g); gime_slot_end(g); }
    if (!g->marked) g->pos++;
}

/* ------------------------------------------------------------------ writes that the picture sees */
void gime_video_init(gime_t *g) {
    g->col = 0; g->slot = 4; g->idle = g->hblank = g->vblank = g->border = g->border_d = g->hborder = 1; g->hb = 1;
    g->vline = 250; g->pal_cpu = -1; g->ff22 = 0; decode(g, R(g, 9));
}
void gime_video_write(gime_t *g, uint16_t addr, uint8_t old) {
    if (addr == 0xFF99 && !IS87(g) && !g->step && !g->border && g->order_1986) {   /* 1986: the bits don't change together (SPEC 5, R7) */
        uint8_t v = R(g, 9), e = (uint8_t)((old & ~4) | (v & 4));
        if (e != old) { decode(g, e); settle86(g); }
        if ((old & 0x18) == 0x10 && (v & 0x18) == 0x08) {
            decode(g, (uint8_t)((e & 0x67) | (v & 3))); settle86(g);
            g->addr = gime_row_toggle(g->addr, g->want); g->want = 0;
        }
    }
    decode(g, R(g, 9));
    if (!IS87(g)) settle86(g);
    if (IS87(g) && g->vis) frame_latches(g);
    hold_row(g);
}
