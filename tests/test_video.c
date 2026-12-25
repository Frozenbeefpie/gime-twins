/* Interrupts, frame, screen start and rows: the model against measurements on real machines.
   (C) 2026 Luc Dion, MIT License.  Usage: test_video [data directory] */
#include "../src/gime.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int good, total, block_good, block_total; static const char *dir;
static void check(int ok, const char *fmt, int rev, long a, long b, const char *what) {
    total++; block_total++; good += ok; block_good += ok;
    if (!ok) { printf("  DIFFERENT "); printf(fmt, 1986 + rev, a, b, what); printf("\n"); }
}
static void block(const char *t) { printf("%-58s %4d of %4d\n", t, block_good, block_total); block_good = block_total = 0; }
static FILE *data(const char *name, int rev) {
    char p[600]; snprintf(p, sizeof p, name[0] == '/' ? "%s%s" : "%s/%s_%d.txt", dir, name, 1986 + rev);
    FILE *f = fopen(p, "r"); if (!f) { perror(p); exit(2); } return f;
}
static void run(gime_t *g, long ticks) { while (ticks-- > 0) gime_tick(g); }
static void to_fs(gime_t *g) { do gime_tick(g); while (!g->fs); }
static void to_hs(gime_t *g, int n) { while (n--) do gime_tick(g); while (!g->hs); }
static int border(const gime_t *g) { return !!(g->level & GIME_VBORD); }

static void setup(gime_t *g, int rev, int r90, int r98, int r99) {
    gime_init(g, rev); gime_write(g, 0xFFD9, 0);
    gime_write(g, 0xFF90, (uint8_t)r90); gime_write(g, 0xFF98, (uint8_t)r98); gime_write(g, 0xFF99, (uint8_t)r99);
    for (int i = 0; i < 3; i++) to_fs(g);
}
/* lines per frame, first picture line, first border line: HS pulses counted after FS */
static void frame_counts(gime_t *g, int *lines, int *pic, int *bor) {
    int n = 0, b = border(g); *pic = *bor = -1;
    do { gime_tick(g); if (g->hs) n++;
         if (border(g) != b) { b = !b; if (b) *bor = n; else *pic = n; } } while (!g->fs);
    *lines = n;
}
static void test_survey(int rev) {
    const char *files[] = { "survey/GIMETX", "survey/GIMETY" }; char l[200]; int r90, r98, r99, n, m, p, b, s1, s2, s3, e1, e2, e3, f1, f2, f3;
    for (int k = 0; k < 2; k++) {
        FILE *f = data(files[k], rev);
        while (fgets(l, sizeof l, f)) if (sscanf(l, "A%2x%2x%2x %d %d %d %d %d %d %d %d %d %d %d %d %d", &r90, &r98, &r99, &n, &m, &p, &b, &s1, &s2, &s3, &e1, &e2, &e3, &f1, &f2, &f3) == 16) {
            gime_t g; int L, P, B; setup(&g, rev, r90, r98, r99); frame_counts(&g, &L, &P, &B);
            check(L == n && P == p && B == b, "%d survey: %ld lines, picture at %ld %s", rev, L, P, l);
            to_hs(&g, 1); int d = 0; while (g.pos) { gime_tick(&g); d++; }      /* HS to FS/VBORD; the probe adds 36 cycles */
            check(d / 2 + 36 == s1, "%d survey: HS to picture %ld, real %ld %s", rev, d / 2 + 36, s1, l);
        }
        fclose(f);
    }
}
static void test_m7(int rev) {
    static const uint8_t cfg[15][3] = { {0x4C,0x80,0x1E},{0x4C,0x80,0x3E},{0x4C,0x80,0x5E},{0x4C,0x80,0x7E},{0x4C,0x03,0x15},{0x4C,0x03,0x35},{0x4C,0x03,0x55},{0x4C,0x03,0x75},
        {0x4C,0x88,0x1E},{0x4C,0x88,0x3E},{0x4C,0x88,0x5E},{0x4C,0x88,0x7E},{0xCC,0,0},{0xCC,0,0x60},{0xCC,8,0} };
    FILE *f = data("frame/M7", rev); char l[200]; int n = 0, L, V; gime_t g;
    while (fgets(l, sizeof l, f)) {
        if (sscanf(l, "N%d", &n) == 1) continue;
        char *q = strstr(l, "FS- L"); if (!q || !n) continue;
        const uint8_t *c = cfg[n - 1]; int P, B, never = q[8] == 'V' && q[9] == '-'; L = atoi(q + 5); V = never ? -1 : atoi(q + 9);
        setup(&g, rev, c[0], c[1], c[2]); int m; frame_counts(&g, &m, &P, &B);
        check(m == L && B == V, "%d M7: %ld lines, border at %ld, real: %s", rev, m, B, l);
    }
    fclose(f);
}
static void test_midframe(int rev) {
    /* {line, $FF98, $FF99} : the writes of each case, one line = one HS after FS */
    static const int w[8][3][3] = { {{0}}, {{0}}, {{100,0x80,0x1E}}, {{100,0x80,0x7E}}, {{100,0x80,0x5E},{245,0x80,0x7E}},
        {{100,0x80,0x5E},{245,0x80,0x1E}}, {{120,0x80,0x1E}}, {{60,0x88,0x1E},{90,0x80,0x1E}} };
    static const int base[8] = { 0x1E, 0x7E, 0x7E, 0x1E, 0x1E, 0x1E, 0x5E, 0x5E };
    FILE *f = data("frame/LPF_midframe", rev); char l[200]; int n, a, b;
    while (fgets(l, sizeof l, f)) {
        if (sscanf(l, "%d", &n) != 1) continue;
        int all = strstr(l, "ALL PICTURE") ? 1 : strstr(l, "ALL BORDER") ? 2 : 0; if (!all) sscanf(l, "%d %d TO %d", &n, &a, &b);
        gime_t g; setup(&g, rev, 0x4C, 0x80, base[n - 1]); int p = -1, q = -1;
        for (int fr = 0; fr < 4; fr++) {                                        /* settled after a few frames */
            int k = 0, h = 0, s = border(&g); p = q = -1; gime_write(&g, 0xFF98, 0x80); gime_write(&g, 0xFF99, (uint8_t)base[n - 1]);
            do { gime_tick(&g);
                if (g.hs) { h++; if (k < 3 && w[n - 1][k][0] == h) { gime_write(&g, 0xFF98, (uint8_t)w[n - 1][k][1]); gime_write(&g, 0xFF99, (uint8_t)w[n - 1][k][2]); k++; } }
                if (border(&g) != s) { s = !s; if (s) q = h; else p = h; } } while (!g.fs);
        }
        check(all == 1 ? p < 0 && q < 0 && !border(&g) : all == 2 ? p < 0 && q < 0 && border(&g) : p == a && q == b, "%d mid-frame: %ld to %ld, real: %s", rev, p, q, l);
    }
    fclose(f);
}
/* The CPU wakes on HS, waits i cycles, enables HBORD and reads the flag "gap" cycles later. The origin of i is 55 cycles before HS.
   The read still sees an edge half a cycle after its count. */
static int hbord_probe(gime_t *g, int i, int gap) {
    gime_write(g, 0xFF92, 0); to_hs(g, 1); if (g->pos & 1) gime_tick(g);        /* the CPU starts on a whole cycle */
    run(g, (i + 114 - 55) * 2); gime_read(g, 0xFF92, 0); gime_write(g, 0xFF92, GIME_HBORD); run(g, gap * 2 + 1);
    int v = !!(gime_read(g, 0xFF92, 0) & GIME_HBORD); gime_tick(g); return v;
}
static void test_levels(int rev) {      /* M18: V2 = one read per line, H2 = one read per cycle */
    FILE *f = data("interrupts/M18", rev); char l[200]; int in = 0; char bits[2][400] = { "", "" };
    while (fgets(l, sizeof l, f)) { if (l[0] == 'V' || l[0] == 'H') in = l[1] == '2' ? 1 + (l[0] == 'H') : 0; else if (in && l[0] >= '0' && l[0] <= '9') strncat(bits[in - 1], l + 4, strcspn(l + 4, "\r\n")); }
    fclose(f); gime_t g; setup(&g, rev, 0x80, 0, 0);
    for (int i = 0; bits[0][i]; i++) {
        gime_write(&g, 0xFF92, 0); gime_read(&g, 0xFF92, 0); gime_write(&g, 0xFF92, GIME_VBORD);
        check(!!gime_read(&g, 0xFF92, 0) == bits[0][i] - '0', "%d VBORD line %ld (%ld) %s", rev, i, 0, ""); run(&g, GIME_TICKS_PER_LINE);
    }
    for (int i = 0; bits[1][i]; i++) check(hbord_probe(&g, i, 5) == bits[1][i] - '0', "%d HBORD cycle %ld (%ld) %s", rev, i, 0, "");
}
static void test_hbord(int rev) {       /* GIMEHB, 41 modes: FS after HS, then where HBORD appears and disappears, read 5 and 15 cycles after the write */
    FILE *f = data("interrupts/GIMEHB", rev); char l[200]; int r90, r98, r99, fs, v[4], n = 0;
    while (n < 41 && fgets(l, sizeof l, f)) if (sscanf(l, "%2x%2x%2x %d A0 %d %d B0 %d %d", &r90, &r98, &r99, &fs, v, v + 1, v + 2, v + 3) == 8) {
        gime_t g; setup(&g, rev, r90, r98, r99); n++; to_hs(&g, 1); int d = 0; while (g.pos) { gime_tick(&g); d++; }
        check(d / 2 + 49 == fs, "%d GIMEHB: HS to FS %ld, real %ld %s", rev, d / 2 + 49, fs, l);         /* the probe adds 49 cycles */
        for (int k = 0; k < 2; k++) for (int e = 0; e < 2; e++) {
            int i = e ? v[2 * k] : 0; while (i < 114 && hbord_probe(&g, i, k ? 15 : 5) != !e) i++;
            check(i == v[2 * k + e], "%d GIMEHB: edge at %ld, real %ld %s", rev, i, v[2 * k + e], l);
        }
    }
    fclose(f);
}
static void test_serial(int rev) {
    FILE *f = data("interrupts/EI2", rev); char l[200], got[12], want[12], w2[4]; int r, one;
    while (fgets(l, sizeof l, f)) if (sscanf(l, "B%d %d %11s %*d %3s", &r, &one, want, w2) == 4) {
        uint16_t a = r == 92 ? 0xFF92 : 0xFF93; gime_t g; gime_init(&g, rev); char *p = got;
#define RD *p++ = gime_read(&g, a, 0) & GIME_SERIAL ? '1' : '0'
        gime_input(&g, GIME_SERIAL, 1); gime_write(&g, a, GIME_SERIAL); RD; RD;
        gime_input(&g, GIME_SERIAL, 0); RD; RD; gime_input(&g, GIME_SERIAL, 1); RD; RD;
        gime_input(&g, GIME_SERIAL, 0); RD; gime_input(&g, GIME_SERIAL, 1); RD; *p = 0;
        check(!strcmp(got, want), "%d EI2 $FF%ld (%ld): %s", rev, r, 0, got);
        gime_write(&g, a, 0); gime_input(&g, GIME_SERIAL, 0); gime_read(&g, a, 0); gime_write(&g, a, GIME_SERIAL); p = got; RD; RD; *p = 0;
        check(!strcmp(got, w2), "%d EI2 enabled at 0, $FF%ld (%ld): %s", rev, r, 0, got);
    }
    fclose(f);
}
static void test_key(int rev) {         /* note, section 10: a key held down gives one flag only */
    gime_t g; setup(&g, rev, 0x4C, 0x80, 0x1E); gime_write(&g, 0xFF92, GIME_KEYB | GIME_HBORD); gime_read(&g, 0xFF92, 0);
    gime_input(&g, GIME_KEYB, 1); int a = gime_read(&g, 0xFF92, 0) & GIME_KEYB; run(&g, 263L * GIME_TICKS_PER_LINE); int b = gime_read(&g, 0xFF92, 0);
    check(a && !(b & GIME_KEYB) && (b & GIME_HBORD), "%d key: first read %ld, one frame later %ld %s", rev, a, b, "");
}
static void test_spears(void) {         /* independent machine: D. Spears, 1987 GIME, logic analyser, CoCo 1/2 text */
    gime_t g; setup(&g, GIME_1987, 0x80, 0, 0); double us = 63.71 / GIME_TICKS_PER_LINE; int t = 0, hb = 0, tm = 0;
    while (g.level & GIME_HBORD) gime_tick(&g);
    while (!(g.level & GIME_HBORD)) gime_tick(&g);
    while (!g.hs) { gime_tick(&g); t++; }
    check((long)(t * us * 100) == 1117, "%d HBORD to HS: %ld, real %ld (1/100 us) %s", 1, (long)(t * us * 100), 1117, "");
    gime_write(&g, 0xFF92, GIME_HBORD | GIME_TIMER); gime_write(&g, 0xFF95, 6); gime_write(&g, 0xFF94, 0); gime_read(&g, 0xFF92, 0);
    to_fs(&g); gime_read(&g, 0xFF92, 0);
    for (int f = 0; f < 60; f += g.fs) { gime_tick(&g); int v = gime_read(&g, 0xFF92, 0); hb += !!(v & GIME_HBORD); tm += !!(v & GIME_TIMER); }
    check(hb == 0x3DA4, "%d HBORD in 60 frames: %ld, real %ld %s", 1, hb, 0x3DA4, "");
    check(tm == 0x8CE || tm == 0x8CF, "%d timer in 60 frames: %ld, real %ld %s", 1, tm, 0x8CE, "");
}
static void test_latch(int rev) {       /* note, section 4: last write still taken, cycles after SYNC wakes on FS */
    static const int last[2][2] = { { 2960, 2960 }, { 452, 2961 } };
    for (int r = 0; r < 2; r++) {
        int t; gime_t ready; setup(&ready, rev, 0x4C, 0x80, 0x7E); for (t = 300; t < 4000; t++) {
            gime_t g = ready; run(&g, (t + 3) * 2);   /* 3 cycles from FS to the origin of the count */
            gime_write(&g, r ? 0xFF9C : 0xFF9D, 7); to_fs(&g);
            if (r ? g.vscroll != 7 : g.start != 7u << 11) break;
        }
        check(t - 1 == last[rev][r], "%d last write taken: %ld, real %ld (%s)", rev, t - 1, last[rev][r], r ? "$FF9C" : "$FF9D");
    }
}
static void test_blink(int rev) {
    static const int n[3] = { 0xFFF, 0x7FF, 0x3FF }; static const double film[2][3] = { { 31.30, 15.65, 7.84 }, { 30.80, 15.55, 7.77 } };
    for (int i = 0; i < 3; i++) {
        gime_t g; setup(&g, rev, 0x4C, 0x03, 0x15); gime_write(&g, 0xFF95, n[i] & 255); gime_write(&g, 0xFF94, (uint8_t)(n[i] >> 8));
        int b = g.blink; while (g.blink == b) gime_tick(&g); long t = 0; b = g.blink; while (g.blink == b) { gime_tick(&g); t++; }
        double fr = t / (263.0 * GIME_TICKS_PER_LINE);
        check(fr / film[rev][i] > .98 && fr / film[rev][i] < 1.02, "%d blink: %ld hundredths of a frame, film %ld %s", rev, (long)(fr * 100), (long)(film[rev][i] * 100), "");
    }
}
static void test_rows(int rev) {        /* note, section 8: 32-byte rows from address 24, one letter every 80 bytes */
    static const char *real[2] = { "AABBBCCDDDEEFFFGGHHHIIJJ", "AABBBCCGGHHHIIJMNNNOOPPT" }; uint32_t a = 24;
    for (int i = 0; i < 24; i++) { check('A' + (int)(a / 80) == real[rev][i], "%d 32-byte row %ld: address %ld %s", rev, i, a, ""); a = gime_row_next(rev, a, 0x08); }
    static const uint8_t ok[] = { 0x00, 0x10, 0x14, 0x18, 0x1C };               /* 16, 64, 80, 128, 160 bytes: no fault */
    for (int k = 0; k < 5; k++) { int bad = 0; for (a = 0; a < 0x8000; a += 8) bad += gime_row_next(rev, a, ok[k]) - a != (uint32_t)gime_row_bytes(ok[k]); check(!bad, "%d %ld-byte rows: %ld faults %s", rev, gime_row_bytes(ok[k]), bad, ""); }
    int bad = 0; for (a = 0; a < 0x8000; a += 8) { int f = rev == GIME_1986 && (a >> 3 & 31) == 0x1B; bad += (int)(gime_row_next(rev, a, 0x0C) - a) != 40 - 256 * f; }
    check(!bad, "%d 40-byte rows: %ld wrong of %ld %s", rev, bad, 4096, "");
    bad = 0; for (a = 0; a < 0x8000; a += 16) bad += gime_row_next(rev, a, 0x04) - a != 16; check(!bad, "%d 20-byte rows step by 16: %ld wrong of %ld %s", rev, bad, 2048, "");
}
static int wrap(long x) { return (int)(((x + 2048) % 4096 + 4096) % 4096) - 2048; }
static void test_pulses(void) {         /* 19 screens of a real 1986: $FF99 takes another width for 4 cycles */
    int sum[2][2] = { { 0 } }, n[2] = { 0 };
    for (int s = 1; s <= 19; s++) {
        char name[60], l[300]; snprintf(name, sizeof name, "/row-step/pul_%d.txt", s); FILE *f = data(name, 0);
        unsigned base = 0, pulse = 0; int first = 0, S[128], sure[128] = { 0 }, r, v; char q;
        while (fgets(l, sizeof l, f)) {
            char *b = strstr(l, "= $"), *p = strstr(l, "pulse $"), *w = strstr(l, " row ");
            if (l[0] == '#') { while (w && !(atoi(w + 5) || w[5] == '0')) w = strstr(w + 1, " row "); if (b && p && w) { sscanf(b + 3, "%x", &base); sscanf(p + 7, "%x", &pulse); first = atoi(w + 5); } continue; }
            q = 0; if (sscanf(l, "%d S=%d %c", &r, &v, &q) >= 2 && r < 128) { S[r] = v; sure[r] = q != '?'; }
        }
        fclose(f);
        int w = gime_row_bytes((uint8_t)base), wide = w == 160 || w == 80 || w == 40, x = (base ^ pulse) & 28, many = (x & (x - 1)) != 0;
        int phase = wide ? (w == 160 ? 56 : w == 80 ? 55 : 54) : (w == 128 ? 64 : w == 64 ? 63 : 62), shift = phase - (wide ? 51 : 55), W0 = -9 + shift, W1 = 21 + shift;
        for (int k = 0; k < 32; k++) { r = first + 3 * k; if (r + 1 >= 96 || !sure[r] || !sure[r + 1]) continue;
            n[many]++;
            for (int rule = 0; rule < 2; rule++) {
                uint32_t a = (uint32_t)S[r] + 4096, a0 = a; uint8_t now = (uint8_t)base; int done = 0;
                for (int e = 0; e < 2; e++) { int t = k + 4 * e; uint8_t to = (uint8_t)(e ? base : pulse);
                    if (!done && t >= W1) { a = gime_row_next(0, a, now); done = 1; }
                    if (!done && t >= W0) a = gime_row_disturb86(a, now, to, rule);
                    now = to; }
                if (!done) a = gime_row_next(0, a, now);
                sum[many][rule] += wrap((long)a - a0 - wrap(S[r + 1] - S[r])) == 0;
            } }
    }
    printf("1986 row width pulses, one bit changes: at once %d, with the rule %d of %d\n", sum[0][0], sum[0][1], n[0]);
    printf("1986 row width pulses, two or three bits: at once %d, with the rule %d of %d\n", sum[1][0], sum[1][1], n[1]);
}
static void test_late_60hz(void) {      /* SPEC 3, F6: 50 Hz turned off during line n. Read from the 1986 die, NOT measured */
    static const int want[][2] = { { 100, 263 }, { 261, 263 }, { 280, 281 }, { 313, 319 } }; int ok = 0, ends = 0;
    for (int n = 1; n < 314; n++) {
        gime_t g; setup(&g, GIME_1986, 0x4C, 0x88, 0x1E); while (g.line != n) gime_tick(&g);
        run(&g, 100); gime_write(&g, 0xFF98, 0x80); int len = n; long t = 0;
        do { gime_tick(&g); if (!g.pos) len++; } while (!g.fs && ++t < 600L * GIME_TICKS_PER_LINE);
        ends += g.fs; for (int i = 0; i < 4; i++) if (want[i][0] == n) ok += len == want[i][1];
    }
    printf("Not measured, from the 1986 die: 50 Hz turned off late, %d of 4 frame lengths, %d of 313 frames end\n", ok, ends);
}
int main(int argc, char **argv) {
    dir = argc > 1 ? argv[1] : "tests/data"; int r;
#define BOTH(t, fn) for (r = 0; r < 2; r++) fn(r); block(t)
    BOTH("Frame: lines, picture, border, position of HS (22 modes)", test_survey);
    BOTH("Frame: 15 modes, 60 and 50 Hz", test_m7);
    BOTH("Lines per field changed inside the frame", test_midframe);
    BOTH("VBORD level by line, HBORD level by cycle", test_levels);
    BOTH("HBORD and position of HS (41 modes)", test_hbord);
    BOTH("Serial interrupt", test_serial);
    BOTH("Keyboard interrupt, key held down", test_key);
    BOTH("Last write taken, $FF9D and $FF9C", test_latch);
    BOTH("Text blink (film, 2 %)", test_blink);
    BOTH("Row address, all widths, faults of each chip", test_rows);
    test_spears(); block("Independent 1987 machine (D. Spears)");
    printf("VIDEO AND INTERRUPTS: %d of %d checks\n", good, total);
    test_pulses(); test_late_60hz(); return 0;
}
