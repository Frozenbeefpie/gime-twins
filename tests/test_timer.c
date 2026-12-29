/* Replays the timer cases on the model and compares every sample with the reports of real machines.
   (C) 2026 Luc Dion, MIT License.  Usage: test_timer cases.txt...   -v lists the differences */
#include "../src/gime.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct { int t, k, wr, addr, val; } ev_t;

/* one trial: returns the flag seen by the last read */
static int trial(int rev, int slow, const ev_t *e, int n, int K) {
    int unit = slow ? 4 : 2, first = e[0].t + e[0].k * K, res = 0;
    gime_t g; gime_init(&g, rev);
    if (!slow) gime_write(&g, 0xFFD9, 0);
    int line = GIME_TICKS_PER_LINE, start = (first - 1) * unit - 1;
    int lines = -start / line + 6;                      /* a few quiet lines first, timer stopped */
    while (!g.hs) gime_tick(&g);                        /* time 0 is an HS */
    for (int i = 1; i < lines; i++) do gime_tick(&g); while (!g.hs);
    int now = -(lines - 1) * line; now += 0;
    /* here HS has just fallen "lines - 1" lines before time 0 */
    for (int i = 0; i < n; i++) {
        int at = (e[i].t + e[i].k * K) * unit;
        if (e[i].wr && e[i].addr == 0xFF91) at -= slow ? 2 : 1;     /* the times are those of E falling; $FF91 acts from E rising */
        while (now < at) { gime_tick(&g); now++; }
        if (e[i].wr) { gime_write(&g, (uint16_t)e[i].addr, (uint8_t)e[i].val); g.loading = 0; }     /* E falls now */
        else res = gime_read(&g, (uint16_t)e[i].addr, 0x1B);
    }
    return !!(res & GIME_TIMER);
}
int main(int argc, char **argv) {
    int verbose = 0; long tot = 0, good = 0; int cases = 0, exact = 0;
    static char l[4096];
    for (int a = 1; a < argc; a++) {
        if (!strcmp(argv[a], "-v")) { verbose = 1; continue; }
        FILE *f = fopen(argv[a], "r"); if (!f) { perror(argv[a]); return 2; }
        long ft = 0, fg = 0; int fc = 0, fe = 0;
        while (fgets(l, sizeof l, f)) {
            if (l[0] != 'Z') continue;
            char *evs = strchr(l, '|') + 1, *exp = strchr(evs, '|'); *exp++ = 0; evs[-1] = 0;
            ev_t e[32]; int n = 0;
            for (char *p = strtok(evs, " "); p; p = strtok(NULL, " ")) {
                ev_t x = { 0 }; x.wr = p[0] == 'W'; x.t = (int)strtol(p + 1, &p, 10);
                if (*p == '+') { x.k = 1; p += 2; }
                x.addr = (int)strtol(p + 1, &p, 16); if (*p == '=') x.val = (int)strtol(p + 1, &p, 16);
                e[n++] = x;
            }
            for (char *p = strtok(exp, " \n\r"); p; p = strtok(NULL, " \n\r")) {
                int rev = atoi(p) == 1987, i = 0, bad = 0; char got[200], want[200];
                for (p += 5; *p && i < 180;) { char c = *p++; int r = (int)strtol(p, &p, 10); if (!r) r = 1; while (r-- && i < 180) want[i++] = c; }
                for (int k = 0; k < i; k++) { got[k] = trial(rev, l[5] == 'S', e, n, k) ? '#' : '.'; bad += got[k] != want[k]; }
                ft += i; fg += i - bad; fc++; fe += !bad;
                if (bad && verbose) { printf("  %d %s: %d samples differ\n    real  ", 1986 + rev, l, bad);
                    for (int w = 0; w < 2; w++) { char *s = w ? got : want; for (int k = 0; k < i;) { int r = k; while (r < i && s[r] == s[k]) r++; printf("%c%d", s[k], r - k); k = r; } printf(w ? "\n" : "\n    model "); } }
            }
        }
        fclose(f); printf("%-34s %4d of %4d cases exact, %ld of %ld samples\n", strrchr(argv[a], '/') ? strrchr(argv[a], '/') + 1 : argv[a], fe, fc, fg, ft);
        tot += ft; good += fg; cases += fc; exact += fe;
    }
    printf("TIMER: %d of %d cases exact, %ld of %ld samples\n", exact, cases, good, tot);
    return 0;
}
