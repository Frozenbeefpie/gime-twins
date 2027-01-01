# GIME Twins

### Two chips, one model, checked against real CoCo 3s

**Luc Dion** - version 0.4.1, January 1, 2027 - (C) 2026 Luc Dion

Tandy made two versions of the CoCo 3's GIME chip (TCC1014), in 1986 and 1987. They look alike, but they don't behave alike. This is a first reference model of both, for any emulator and for FPGA work. It has two parts:

- [`SPEC.md`](SPEC.md): the rules, each with its evidence and a confidence level.
- [`src/gime.c`](src/gime.c): the same rules in C99, with no dependency. [`src/gime_video.c`](src/gime_video.c) makes the picture. One switch selects the 1986 or the 1987 chip.

**The tests compare the model with reports recorded on real machines.** They are not checked against another emulator. If you change a rule, you see at once which real measurement no longer fits.

It is not complete or perfect. It is a base to correct and extend, and **contributions are welcome**: see [`CONTRIBUTING.md`](CONTRIBUTING.md).

## Results of version 0.4

| Compared with one real 1986 and one real 1987 | Match |
|---|---|
| Timer: flag seen or not, cycle by cycle, 754 cases | **135,720 of 135,720** samples |
| VBORD by line, HBORD by cycle | 1072 of 1072 |
| Start and end of HBORD, position of HS, 41 modes | **410 of 410** |
| Frame length, first and last lines, position of HS, 60 and 50 Hz | 118 of 118 |
| Lines per field changed inside the frame | 16 of 16 |
| Row addresses, all widths, with the fault of each chip | 62 of 62 |
| Serial and keyboard interrupts | 10 of 10 |
| Text blink, from films | 6 of 6, within 2 % |
| Last write taken for `$FF9D` and `$FF9C` | 4 of 4 |
| Row width pulses on the 1986, one width bit changes | 140 of 159 |
| Same, two or three bits change | 207 of 253 |

**Picture.** I compared the picture of the model with the two chips simulated gate by gate by gime-die, dot by dot: 104 random screens on each chip, 72 of them with registers changed at random inside the frame. With the same bytes in RAM, 207 of the 208 pictures are identical. The last one has 6 wrong dots, on the 1987, when text replaces graphics in the middle of a character. This compares two models, not a model with a real chip. It was done before the timer and interrupt changes of 0.4 and not repeated. For the 1986, `order_1986` was set to 0 here, because the simulated chip changes the row length at once and my real ones don't (`SPEC.md`, R7).

Read these numbers with care. All these reports come from two machines, one of each year. The rules were found on these same machines, and often on these same reports, so this shows that the model is consistent with them. It doesn't prove that the model is right elsewhere.

**First independent check.** Daniel Spears measured another 1987 GIME, with a logic analyser and a test program ([results](https://github.com/coco-workshop/coco3-gime87-tang/blob/main/fpga/test/gtiming/README.md)). His data was not used to build the model. The three values compared agree: HBORD starts 11.17 us before HS, and 60 frames give `$3DA4` HBORD and `$08CE` or `$08CF` timer interrupts. More runs on other machines are the most useful thing you can add.

## Run it

You need a C compiler and `make`.

```
make -j2 test
```

To check a complete emulator or FPGA core instead of this model, run [GIMESCAN](https://github.com/Frozenbeefpie/gime-measurements/tree/main/programs/gimescan) on it. It is a CoCo 3 disk that lists every value that differs from a real 1986 or 1987.

## Use it

```c
gime_t g;
gime_init(&g, GIME_1987);
gime_write(&g, 0xFF90, 0x6C);            /* a CPU write */
for (int i = 0; i < cycles * GIME_TICKS_PER_CYCLE; i++) {
    gime_tick(&g);                       /* 279 ns: half a fast CPU cycle */
    if (g.hs) { /* HS fell */ }
}
if (gime_irq(&g)) { /* IRQ is requested */ }
```

When an event and an access fall at the same time, run the tick first. 

For the picture, give the chip its RAM and a font, and take one line at a time:

```c
g.ram = ram; g.ram_mask = 0x7FFFF; g.font = font;   /* font: 128 x 8 bytes, 5 dots each. Not supplied here */
g.scanline = my_line;                               /* called when HS falls: 912 dots of 6-bit colour */
```

For an exact CPU, use `gime_slot_begin()` and `gime_slot_end()` instead of `gime_tick()`: between the two, `g.q_pin` and `g.e_pin` say where the CPU cycle is. A register write acts when E rises, a read ends when E falls.


## What is in version 0.4

| Block | Rules in `SPEC.md` | In the C model |
|---|---|---|
| Timer, blink | yes | yes |
| Interrupts, serial, keyboard, cartridge | yes | yes |
| Line, frame, HS, FS, VBORD, HBORD | yes | yes |
| Screen start `$FF9C`-`$FF9E` | yes | yes |
| Row addresses and faults | yes | yes, with late `$FF99` writes |
| Memory mapping | yes | yes |
| Pixels, colours, text, border, `$FF9F` | yes | yes |
| CoCo 1/2 modes | yes | yes |
| Open borders | yes | yes |
| CPU speed switch, E and Q | from gime-die | yes |
| Composite video | in [gime-measurements](https://github.com/Frozenbeefpie/gime-measurements) | no |
| Pins: RAS, CAS, bus delays | not measured | no |

## Changes

- **0.4.1**: text only, the model did not change.
  - The loss of an HBORD event during a read of `$FF92` also exists on the 1986. I had written that it never happens there (`SPEC.md`, I10).
  - The number of machines behind the results is now stated.
- **0.4**: two corrections after new tests on a real 1986 and a real 1987 (December 2026).
  - Timer: the one-sample hole of the 1986 when the clock changes while it runs. It comes from the moment of each write in the CPU cycle (`SPEC.md`, section 1).
  - 1987: an HBORD event that falls at the very end of a read of `$FF92` or `$FF93` is lost (I10).
- **0.3**: the picture. The position in the line now drives everything, as on the chips, so several rules of 0.2 are no longer needed as numbers. The one-cycle miss on `$FF9C` is gone. The picture equations come from gime-die.
- **0.2**: two rules corrected after a new test in 41 modes on both real chips.
  - HBORD is active for 50 cycles, not 55. My first test program added 5. In 40/80 columns and 320/640-dot modes it is 34, and starts 8 cycles later (`SPEC.md`, I6).
  - The position of HS depends on the width of the dots, not on the number of colours (F4). The old rule was wrong in 16 of the 32 graphics settings.
  - I found both by comparing this model with the simulation of the two chips published by the gime-die project. Their simulation was right each time.
- **0.1.2**: reading an unused register gives what is left on the data bus on the 1986 too, not always `$00` (`SPEC.md`, M4). My earlier rule was wrong. The results above are the same as in 0.1.
- **0.1.1**: when 50 Hz was turned off late in a frame, the model never ended that frame. The rule now comes from the 1986 die (`SPEC.md`, F6). It is not measured yet. Found and explained by the gime-die project, with thanks. The results above are the same as in 0.1.
- **0.1**: first version.

## Sources

- The measurements are from [gime-measurements](https://github.com/Frozenbeefpie/gime-measurements), [doi.org/10.5281/zenodo.25545154](https://doi.org/10.5281/zenodo.25545154).
- The row address equations come from the [gime-die](https://github.com/brazilofmux/gime-die) project (Stephen Dennis), which reads the logic from die photos by Sean Riddle, Erik Gavriluk and Roger Taylor. See [`THIRD_PARTY.md`](THIRD_PARTY.md).
- Earlier work by John Kowalski, Tim Lindner, Craig Allsop and Daniel Spears is credited rule by rule in gime-measurements.

## Related projects

- [ESP32-CoCo3-PRO](https://github.com/Frozenbeefpie/ESP32-CoCo3-PRO) (Luc Dion): my CoCo 3 emulator for the ESP32-S3, public since October 2026, with a choice of 1986 or 1987 GIME. It started this work: I measured real machines to correct it. The published version 1.0 is older than those measurements, so it doesn't follow all the rules given here. No code from it is used in this model.
- [coco3-gime87-tang](https://github.com/coco-workshop/coco3-gime87-tang) (Daniel Spears): an FPGA replacement for the chip with 1987 behaviour, adapter boards, and test programs compared with a real 1987 GIME.
- [Open Development GIME Replacement](https://github.com/DEBazinet/Open-Development-GIME-Replacement) (DEBazinet): designs and information for an open replacement.
- GIME-X (Ed Snider, Gary Becker) and GIME-Z (AC's 8-Bit Zone): hardware replacements.

GIME Twins is not a replacement chip. It is a small model to compare with, tied to no hardware, and it covers both versions.

## License

- **Code** (`src/`, `tests/*.c`, `Makefile`): [MIT](LICENSE), (C) 2026 Luc Dion.
- **Text and measurements** (the `.md` files, `tests/cases/`, `tests/data/`): [CC BY 4.0](LICENSE-DOCS), (C) 2026 Luc Dion.
- The equations translated from gime-die are MIT, (C) 2026 Stephen Dennis: see [`THIRD_PARTY.md`](THIRD_PARTY.md).
