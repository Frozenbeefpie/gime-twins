/* GIME Twins - reference model of the Tandy CoCo 3 GIME (TCC1014), 1986 and 1987 revisions
   (C) 2026 Luc Dion, MIT License. Picture equations from the gime-die project (THIRD_PARTY.md). Built from measurements on real machines; see SPEC.md for the evidence.
   C99, no allocation, no dependency. One tick = 1/2 fast CPU cycle = 279 ns = 1/228 of a line. */
#ifndef GIME_H
#define GIME_H
#include <stdint.h>

enum { GIME_1986 = 0, GIME_1987 = 1 };
enum { GIME_TICKS_PER_CYCLE = 2, GIME_TICKS_PER_LINE = 228, GIME_SLOTS_PER_LINE = 912, GIME_OUT = 1024 };
/* interrupt sources: same bits as $FF92 / $FF93 */
enum { GIME_CART = 0x01, GIME_KEYB = 0x02, GIME_SERIAL = 0x04, GIME_VBORD = 0x08, GIME_HBORD = 0x10, GIME_TIMER = 0x20 };

typedef struct {
    int rev;                    /* GIME_1986 or GIME_1987 */
    uint8_t reg[16];            /* $FF90-$FF9F as written */
    uint8_t mmu[16], pal[16];   /* $FFA0-$FFAF, $FFB0-$FFBF */
    int fast;                   /* CPU speed: 1 after a write to $FFD9 */

    /* timer (SPEC 1) */
    uint16_t count;             /* 12-bit counter */
    int stopped;                /* 1 = stopped at zero, output held high */
    int pending;                /* 1 = the next clock reloads the counter instead of counting */
    uint8_t loading;            /* 1 = the CPU is still writing $FF94: the counter is held at its new value until E falls */
    uint8_t clearing[2];        /* 1987: $FF92 / $FF93 was just read; an event in this slot is cleared before anyone sees it */
    int expiries, blink;        /* blink changes at every second expiry */

    /* interrupts (SPEC 2) */
    uint8_t level;              /* current level of each source */
    uint8_t flag[2], gated[2];  /* [0] = $FF92, [1] = $FF93; gated = level AND enable, last value */

    /* line and frame (SPEC 3): position 0 is where FS and VBORD change */
    int pos, line;              /* ticks in the line; lines since FS fell */
    int since_hs;               /* slots since HS fell */
    int hs, fs;                 /* 1 = one tick long mark of the falling edge */
    int picture;                /* inside the picture (VBORD level = !picture) */

    /* screen start (SPEC 4) */
    uint32_t start;             /* start address in use, from $FF9D / $FF9E */
    uint8_t vscroll;            /* vertical scroll in use, from $FF9C */

    /* picture (SPEC 7). Set by the caller: */
    const uint8_t *ram;         /* the RAM the chip reads; ram_mask = its size - 1 */
    uint32_t ram_mask;
    const uint8_t *font;        /* 128 characters x 8 rows, 5 dots, bit 4 = leftmost. Not supplied here */
    void (*scanline)(void *user, const uint8_t *dots, int n);   /* called when HS falls, with the line before it: 6-bit colours, 912 dots */
    void *user;
    int order_1986;             /* 1 (default) = measured order of the $FF99 bits (SPEC 5, R7), 0 = all bits at once */
    int pal_cpu;                /* palette register the CPU is addressing, or -1: it shows on the screen for a moment */
    /* internal: */
    uint8_t out[GIME_OUT]; int out_n;
    uint8_t ff22, ff23, col, slot, fast_now, q_pin, e_pin;      /* col = cycle in the line, 0-113; E and Q as on the pins */
    uint16_t sam, vline;        /* SAM bits V0-2, F0-6, R1 (bit 10), TY (bit 11); the chip's line number */
    uint8_t gfx, attr, h2, h1, c1, x5, dots, code, edge, first_x, first_w, second_x, second_w, load3, load7; int bytes;
    uint8_t pstart, ps[3], idle, vis, hblank, vblank, border, border_d, vtaken, sync, hs1, hsync, vs, hb, hborder, after_last, marked;
    uint8_t row, step, lower, x, colck, odd, bx, bw, at, rb, sr, q, side, number, rgb; uint32_t addr, want, fetch;
} gime_t;

void    gime_init (gime_t *g, int rev);
void    gime_tick (gime_t *g);                                  /* advance 279 ns = 4 slots */
void    gime_slot_begin(gime_t *g);                             /* advance 70 ns: E and Q move, the CPU may act, ... */
void    gime_slot_end  (gime_t *g);                             /* ... then the chip */
void    gime_write(gime_t *g, uint16_t addr, uint8_t v);        /* $FF22, $FF23, $FF90-$FFBF, $FFC0-$FFDF */
uint8_t gime_read (gime_t *g, uint16_t addr, uint8_t open_bus); /* open_bus = value left on the data bus */
void    gime_input(gime_t *g, int source, int level);           /* GIME_SERIAL, GIME_KEYB, GIME_CART */
int     gime_irq  (const gime_t *g);
int     gime_firq (const gime_t *g);
uint32_t gime_map (const gime_t *g, uint16_t addr);             /* CPU address -> 19-bit RAM address */

/* row address (SPEC 5) */
int      gime_row_bytes(uint8_t ff99);
uint32_t gime_row_next (int rev, uint32_t a, uint8_t ff99);     /* start of the next row */
/* $FF99 written inside the 1986 zone: returns the disturbed row address. rule = 0: all bits at once */
uint32_t gime_row_disturb86(uint32_t a, uint8_t old99, uint8_t new99, int rule);

/* shared by gime.c and gime_video.c */
void     gime_level(gime_t *g, uint8_t source, int on);
void     gime_timer_clock(gime_t *g);
uint32_t gime_row_pending(int rev, uint32_t a, int bytes, int x5);
uint32_t gime_row_toggle(uint32_t a, uint32_t mask);
void     gime_video_init(gime_t *g);
void     gime_video_write(gime_t *g, uint16_t addr, uint8_t old);
#endif
