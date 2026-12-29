# Tests

(C) 2026 Luc Dion, CC BY 4.0

`test_timer` replays the timer programs. `test_video` checks everything else. `data/` holds unchanged copies of the reports from [gime-measurements](https://github.com/Frozenbeefpie/gime-measurements), where each format is described.

## Timer cases (`cases/`)

Each line is one case that ran on a real machine:

```
Z001 F N400 TSTD | W15:FF95=90 W20:FF94=01 W27:FF92=20 R32:FF92 R170+k:FF92 | 1986=.51#129 1987=.51#129
```

- `F` = 1.79 MHz CPU, `S` = 0.89 MHz. `N400` = timer value. The next word is the name of the variant.
- `W` = write, `R` = read, then the time in CPU cycles after an HS edge. `+k` means that the access comes `k` cycles later on sample `k`.
- The timer is stopped at zero before the first access.
- The result is the timer flag in the last read, for `k` = 0 to 179: `.` = not set, `#` = set, each followed by a count.

The times were counted from the instructions of the test program. Two cases of report V0.5 are left out because they use an extra sequence that isn't converted yet.

## Not measured

The last line printed by `test_video` checks rule F6 (50 Hz turned off late in a frame) against the logic read from the 1986 die. Real machines of both years agree with it, but their reports are not converted to a test yet. It is not counted in the results.

## What was adjusted

A few constants link the time of the test programs to the time of the chip. The same values serve both chips and every case:

- 36 cycles for the position of HS (49 in the `GIMEHB` reports), 55 cycles for HBORD, and 3 cycles for the screen start.
- HBORD is read half a cycle after the count of the read.
- For the row width pulses, the two ends of the sensitive zone.
