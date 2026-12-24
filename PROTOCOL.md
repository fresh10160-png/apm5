# The phone and the FM-1 as one instrument

Both hold the same pattern, `pat_t` in `dsp/engine.h` (1420 bytes), and each sends the other only what changes. Messages are
SysEx over USB-MIDI: `F0 7D 41 50 cmd data F7`. Offsets are two bytes, the high seven bits first; a pattern byte is two, its
top bit first. Yamaha's own SysEx (`F0 43 ..`, models 5C and 6D, the addresses in the AN200's manual) works beside it.

| From the phone | |
|---|---|
| 10 | hello: the FM-1 answers with status and the whole pattern |
| 11 n | 0 stop, 1 play, 2 either, 3 back to the first step |
| 12 hi lo | pattern 0..151 (24 factory, 128 user), at the bar's end when playing |
| 13 hi lo | save to user slot 0..127 |
| 14 n | roll 1, 2 or 4 steps while held, 0 off |
| 15 n / 16 mask | record notes / record knobs into these Free EG tracks |
| 17 hi lo (b b)* | pattern bytes from this offset |
| 18 hi lo n | names of up to 8 patterns |
| 19 hi lo | the FM-1's four knobs go to the page with this parameter |
| 1A t / 1B x / 1C n | track in hand / Scene position 0..127 / store Scene 1 or 2 |
| 1D / 1E | the pattern as saved / the whole pattern again |

| From the FM-1 | |
|---|---|
| 01 .. | status, on a change and every 0.4 s: flags (1 playing, 2 rec, 4 unsaved, 8 outside clock, 16 the phone has everything, 32 speaker resting), step, pattern, pattern asked for, tempo x 10, track, page, Free EG recording, voices, roll, bar, version, saves, octave, the four knobs' offsets (3FFF none), a sum of the pattern, CPU % |
| 02 hi lo n (used name)* | names, ten letters each |
| 03 n | frames taken so far, modulo 128: the phone keeps no more than twelve on the way |
| 04 hi lo (b b)* | pattern bytes from this offset |

The sum settles what crosses on the cable: when it does not match with nothing on the way, the phone asks for the pattern again.
