# GIME Twins: behaviour of the 1986 and 1987 chips

(C) 2026 Luc Dion, CC BY 4.0 - version 0.4.1, January 1, 2027

**Confidence**

- **A**: tested cycle by cycle or line by line on one real 1986 and one real 1987, and replayed by the tests of this repository.
- **B**: measured on both chips, but coarser, on fewer cases, or not replayed here.

Unless a rule says otherwise, "both chips" means these two machines. A second machine of each year was used only for I10 and for a few timer cases, whose results are not all described here yet.
- **C**: deduced or taken from common documentation. Please check it.

**Units.** A fast CPU cycle (1.79 MHz) is 559 ns, a slow one is 1118 ns. A line is 114 fast cycles. "Clock" in section 1 means one count of the timer. At the same instant, chip events come before CPU accesses.

## 1. Timer

State: a 12-bit register (`$FF94` bits 3-0, `$FF95`), a 12-bit counter, a *stopped* state, and a *pending* bit. Pending means that the next clock loads the counter instead of counting.

| # | Rule | Conf. |
|---|---|---|
| T1 | The clock is the falling edge of HS if `$FF91` bit 5 = 0, a 279 ns pulse if it is 1. Changing the bit doesn't restart the timer. | A |
| T2 | Writing `$FF95` changes the register only. | A |
| T3 | Writing `$FF94` changes the register and, if the 12 bits are not zero, copies them into the counter at once. On the 1987 this also clears *pending*. On the 1986 it doesn't. | A |
| T4 | At each clock: if *pending*, load the counter and clear *pending*. Otherwise, if the counter is not zero, subtract 1. Otherwise the timer expires. | A |
| T5 | On expiry the flag is set. The 1987 reloads at once: period N+1. The 1986 sets *pending*: period N+2. | A |
| T6 | If the register is zero when the timer expires, it stops. Its output stays active and *pending* is set. | A |
| T7 | A stopped timer whose register becomes non-zero through `$FF95` alone starts at the next clock (T4 with *pending*): first expiry after N+2 clocks on both chips. | A |
| T8 | Writing zero to a running timer clears the counter, so it stops at the next clock (T6). On the 1987 with the HS clock it stops at once if the CPU is slow, or if it is fast and the write comes 0 to 8 cycles after HS. | A |
| T9 | Bits 7-4 of `$FF94` are ignored. | B |
| T10 | The text blink phase (attribute bit 7) changes at every second expiry. | B |

A 16-bit store to `$FF94` writes the high byte one CPU cycle before the low byte. Together with T3 and T7, this explains why `STD $FF94` gives N+2 on both chips.

**Writes and the CPU cycle (0.4).** `$FF91` bit 5 acts when E rises, half a cycle before the end of the write if the CPU is fast and one fast cycle before if it is slow. A write to `$FF94` keeps the counter loaded until E falls. On the 1986 the two together leave the one-sample hole seen when a running timer goes from the 279 ns clock to HS; the 1987 has none. The same rule fits both chips and all 754 cases (A).

*Not measured:* writing zero on a 1986 exactly while a reload is pending.

## 2. Interrupts

Sources and bits: timer `$20`, HBORD `$10`, VBORD `$08`, serial `$04`, keyboard `$02`, cartridge `$01`.

| # | Rule | Conf. |
|---|---|---|
| I1 | `$FF92` (IRQ) and `$FF93` (FIRQ) have separate enables and separate flags. | B |
| I2 | A flag is set by the rising edge of (source level AND enable bit). | A |
| I3 | Reading the register returns the flags and clears them. Writing it keeps flags already set. | B |
| I10 | 1987: an event that arrives in the 70 ns slot where E falls at the end of a read of `$FF92` or `$FF93` is lost: it is neither returned nor kept. Only HBORD in modes with a dot in every slot can fall there. Seen 64 times out of 64 in `$FF98`/`$FF99` = `$80/$1D` and `$03/$15`, on both registers, on two machines; never in `$1A`, `$1C`, `$1E`. 1986: the same loss exists on `$FF92`, but it depends on the machine and the moment: 64 times out of 64 on one machine, 0 to 35 on another. Never seen on `$FF93`. The gates explain it: after the read, a short pulse clears the flag, and on the 1986 it lasts less than 70 ns. Only the 1987 case is modelled. | B |
| I4 | IRQ and FIRQ stay requested as long as a flag is set and `$FF90` bit 5 or 4 is 1. Turning that bit off keeps the flags. | B |
| I5 | VBORD is active outside the picture: with 192 lines at 60 Hz, from line 235 after FS to line 42 of the next frame. | A |
| I6 | HBORD starts 95 (1986) or 94 (1987) cycles after HS falls and is active for 50 cycles, in 256/512-dot modes, 32/64 columns and CoCo 1/2 modes. In 320/640-dot modes and 40/80 columns it starts 8 cycles later and is active for 34. | A |
| I7 | Serial: the level is `$FF22` bit 0. | A |
| I8 | Keyboard: the level is "a key line is low". A key held down gives one flag. | A |
| I9 | Cartridge: the level follows the CART line. | C |

*For the CPU side:* the 6809 takes an interrupt at the end of the first instruction that finishes at least 2 cycles after the edge. `SYNC` wakes 4 cycles after it (B).

## 3. Line and frame

FS and VBORD change at the same place in the line. The model calls it position 0. It is fixed against the picture, and **HS** moves with the mode.

| # | Rule | Conf. |
|---|---|---|
| F1 | A line is 114 fast cycles. A frame is 263 lines at 60 Hz, 314 at 50 Hz (`$FF98` bit 3). | A |
| F2 | FS is low for lines 0 to 3. | B |
| F3 | HS falls this many cycles before position 0: 1987, 17 in every mode; 1986, 20 in 320/640-dot modes and 40/80 columns, 28 in 256/512-dot modes, 32/64 columns and CoCo 1/2 text. | A |
| F4 | In graphics, HS comes later when the dots are wide, at any colour depth, on both chips. Subtract 0.5 cycle if a dot is 4 times as wide as in a 640-dot mode, 1.5 if it is 8 times as wide or more, or if the setting asks for more than 640 dots. | A |
| F5 | The picture starts when the line count reaches the start line of the *current* setting. It ends at the end line of the current setting. If a line is missed, the state doesn't change. | A |
| F6 | If 50 Hz is turned off after line 262, the frame ends at the next line *n* where *n* - 2 has all the bits of 261 set: turned off during line 280, it ends after 281 lines; during line 313, after 319. | B |

| `$FF99` bits 6-5 | 60 Hz: start, end | 50 Hz: start, end |
|---|---|---|
| 00 (192 lines) | 43, 235 | 70, 262 |
| 01 ("200", 199 or 201 lines) | 41, 240 | 66, 267 |
| 10 | never | never |
| 11 (225 lines) | 26, 251 | 53, 278 |

*About F4:* colour depth 11 counts as 16 colours. The test program reads whole cycles, so 0.5 and 1.5 show up as 1 and 2. The half cycles come from the 1986 and 1987 logic read by the [gime-die](https://github.com/brazilofmux/gime-die) project.

*Where F3, F4 and I6 come from (0.3):* the model no longer uses these numbers. A counter of 114 cycles runs along the line. HS, the start and the end of the picture are fixed counts of it, and HS and HBORD leave through two steps of the dot clock. F1 to F6, I5 and I6 follow, and so do the open borders (P9).

*About F1 at 50 Hz:* 314 lines were counted on both chips in December 2026. The 313 that I sometimes reported for the 1987 was a counting error of my test program. *About F6:* it was first read from the 1986 die by the gime-die project, then seen on a real 1986 and a real 1987. If the bit changes on a line that already fits the rule, the exact moment is not known.

## 4. Screen start

| # | Rule | Conf. |
|---|---|---|
| S1 | The start address is `$FF9D` x 2048 + `$FF9E` x 8. | B |
| S2 | The 1986 takes it at the first picture line. The 1987 takes it when FS rises, on line 4. | A |
| S3 | `$FF9C` is taken at the first picture line on both chips. | A |

The time of the last write taken fits to the cycle in the 4 cases. On the 1987, `$FF9C` is taken one cycle after the border ends, which version 0.2 didn't know.

## 5. Row addresses

| # | Rule | Conf. |
|---|---|---|
| R1 | `$FF99` bits 4-2 give 16, 20, 32, 40, 64, 80, 128 or 160 bytes per row. | B |
| R2 | The 20-byte setting steps by 16. | B |
| R3 | 1986: in 40-byte rows, a row whose address bits 7-3 are 11011 is followed by a step of 40 - 256. | B |
| R4 | 1987: in 32-byte rows, the same pattern is followed by a step of 32 + 256. | A |
| R5 | Address bits A3-A8 each toggle on their own clock, from the equations of gime-die. A9 and up ripple when A8 falls. | B |
| R6 | 1986: if a write to `$FF99` in the last part of the line cancels a bit's pending change, that bit toggles once too often. | B |
| R7 | 1986: `$FF99` bit 2 acts just before bits 3 and 4. From 80 to 40 bytes, the row length passes through 16, then through none. | C |
| R8 | 1987: one latch point in the line decides the whole step. | B |

R7 is deduced from photos and leaves misses: it gives 207 of 253 rows. In the C model, R6 and R7 are in `gime_row_disturb86()`. The caller decides if the write falls in the zone.

## 6. Memory mapping and reads

| # | Rule | Conf. |
|---|---|---|
| M1 | With `$FF90` bit 6 = 1, `$FFA0`-`$FFA7` (task 0) or `$FFA8`-`$FFAF` (task 1, `$FF91` bit 0) select the 8K block. With 0, blocks `$38`-`$3F` are used. | C |
| M2 | With `$FF90` bit 3 = 1, `$FE00`-`$FEFF` is always in block `$3F`. | C |
| M3 | A new mapping applies from the next instruction fetch. | B |
| M4 | Unused and write-only registers return what is left on the data bus, on both chips. On a real 1986 the leftover can fade before the read and give `$00`, depending on the instruction and on what is plugged in. | B |

ROM selection and the I/O page are left to the machine around the GIME.

## 7. Picture

Confidence D: read from the gates by gime-die, and the picture of the model is the same as that of their simulated chips, dot by dot. What was also seen on both real chips is marked M ([gime-measurements](https://github.com/Frozenbeefpie/gime-measurements)).

| # | Rule | Conf. |
|---|---|---|
| P1 | The line has 912 slots of 70 ns, 8 per cycle. A dot lasts 1, 2, 4 or 8 slots. | D, M |
| P2 | Each cycle reads two bytes. 16, 32, 64 or 128 bytes per row (20 to 160 in the wide modes) use one cycle out of 8, 4, 2 or 1, or both bytes of it. | D |
| P3 | Graphics: 1, 2 or 4 bits per dot, the first dot in the high bits. Colour depth 11 always gives palette 0. | D, M |
| P4 | CoCo 3 text: attribute bits 5-3 are the ink (palettes 8-15), 2-0 the paper, 6 underline, 7 blink. Without attributes, palette 1 on 0. Lines 8 and up of a row are empty. | D, M |
| P5 | The border is `$FF9A`, or in CoCo 1/2 modes the colour given by `$FF22`. | D, M |
| P6 | CoCo 1/2 modes: the SAM bits give the row length and height, `$FF22` the colours. | D, M |
| P7 | `$FF9F` bits 6-0 are loaded in the column counter at each picture start. With bit 7 the rows step by 256. | D, M |
| P8 | Outside the picture, blanking makes the border black. The 1987 also blanks the picture; the 1986 doesn't. | D |
| P9 | The picture ends on one count only, which depends on the width. If the width changes so that this count is missed, the picture goes on and there is no new start on the next line. The 1986 counts its lines on that start, so its frame gets one line longer and the row repeats; the 1987 doesn't, and its frame keeps 263 lines. | D, M |

## 8. For an FPGA

These rules describe what a program or the screen can see. A chip that plugs into the GIME's socket also needs what they don't cover: the phases of E and Q (above all when the speed changes), RAS and CAS, the multiplexed addresses, refresh, data bus delays, and the RGB output levels. None of that is measured here.
