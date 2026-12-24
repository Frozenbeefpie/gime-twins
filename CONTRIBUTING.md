# Contributing

The goal is one model of the GIME that emulator and FPGA authors can share, with evidence for every rule. Any of these helps:

1. **Run the tests on another real CoCo 3.** So far, almost all results come from two 1986 and two 1987 machines. Say which revision you have, how much memory, and whether the CPU is a 6809 or a 6309.
2. **Compare your emulator or FPGA core with the model** and report where they differ. Either one may be wrong.
3. **Explain a miss.** The open points are listed below.
4. **Add a block** that isn't in the C model yet.
5. **Point to earlier work** that should be credited.

## Rules

- A rule needs evidence: a report or photo from a real chip, or gates read from the die. Another emulator's behaviour is a good hint, but not evidence.
- If you change a rule, run `make test` and give the results before and after.
- Add the raw report with the rule, so that others can check it.
- Say what is measured and what is guessed.
- Your name stays with what you bring. Code is accepted under MIT, text and measurements under CC BY 4.0.

## Open points

| Point | What would help |
|---|---|
| 1986: late `$FF99` writes where two or three width bits change | the gates and their delays |
| 1987: 313 lines at 50 Hz, now and then | runs on other 1987 machines |
| 1986: one timer sample after the 279 ns clock is turned off | the gates of the clock switch |
| HBORD position in 40- and 80-column modes | a measurement |
| Screen start on the 1987: one cycle on `$FF9C` | the gates |
| E, Q, RAS, CAS, bus and RGB timing | logic analyser or oscilloscope traces |
| Behaviour with a 6309 and with more than 512K | runs on such machines |
| Pixels, CoCo 1/2 modes, speed switch | code, from the rules in gime-measurements |
