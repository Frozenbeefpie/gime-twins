/* GIME Twins - reference model of the Tandy CoCo 3 GIME (TCC1014), 1986 and 1987 revisions
   (C) 2026 Luc Dion, MIT License. Built from measurements on real machines; see SPEC.md for the evidence.
   C99, no allocation, no dependency. One tick = 1/2 fast CPU cycle = 279 ns = 1/228 of a line. */
#ifndef GIME_H
#define GIME_H
#include <stdint.h>

enum { GIME_1986 = 0, GIME_1987 = 1 };
enum { GIME_TICKS_PER_CYCLE = 2, GIME_TICKS_PER_LINE = 228 };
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
    int expiries, blink;        /* blink changes at every second expiry */

    /* interrupts (SPEC 2) */
    uint8_t level;              /* current level of each source */
    uint8_t flag[2], gated[2];  /* [0] = $FF92, [1] = $FF93; gated = level AND enable, last value */

    /* line and frame (SPEC 3): position 0 is where FS and VBORD change */
    int pos, line;              /* ticks in the line; lines since FS fell */
    int since_hs;               /* ticks since HS fell */
    int hs, fs;                 /* 1 = one tick long mark of the falling edge */
    int fs_low, picture;        /* FS level is low; inside the picture (VBORD level = !picture) */

    /* screen start (SPEC 4) */
    uint32_t start;             /* start address in use, from $FF9D / $FF9E */
    uint8_t vscroll;            /* vertical scroll in use, from $FF9C */
} gime_t;

void    gime_init (gime_t *g, int rev);
void    gime_tick (gime_t *g);                                  /* advance 279 ns */
void    gime_write(gime_t *g, uint16_t addr, uint8_t v);        /* $FF90-$FFBF, $FFD8, $FFD9 */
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
#endif
