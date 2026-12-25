# The phone and the FM-1 as one instrument

Both hold the same 3248 bytes and each sends the other only what changes: the pattern, `pat_t` in `dsp/engine.h` (0..1419), the
Song in hand (1420..3211) and Pattern Select's 36 keys, C2 to B4 (3212..3247). Messages are
SysEx over USB-MIDI: `F0 7D 41 50 cmd data F7`. Offsets are two bytes, the high seven bits first; a pattern byte is two, its
top bit first. Yamaha's own SysEx (`F0 43 ..`, models 5C and 6D, the addresses in the AN200's manual) works beside it.

| From the phone | |
|---|---|
| 10 | hello: the FM-1 answers with status and the whole pattern |
| 11 n | 0 stop, 1 play, 2 either, 3 back to the first step |
| 12 hi lo | pattern n (the factory's, then 36 of the user's), at the bar's end when playing |
| 13 hi lo | save to user slot 0..35 |
| 14 n | roll while held: 1 Lo, 2 Mid, 4 Hi; 0 off |
| 15 n / 16 mask | record notes / record knobs into these Free EG tracks |
| 17 hi lo (b b)* | pattern bytes from this offset |
| 18 hi lo n | names of up to 8 patterns |
| 19 hi lo | the FM-1's four knobs go to the page with this parameter |
| 1A t / 1B x / 1C n | track in hand / Scene position 0..127 / store Scene 1 or 2 |
| 1D / 1E | the pattern as saved / all the bytes again |
| 1F hi lo what | take out of pattern n: 1 the voice, 2 the synth's steps, 4 8 16 the rhythm tracks |
| 20 n | the Song: 0 stop, 1 play from the measure in hand, 2 from the first |
| 21 n / 22 hi lo / 23 | Song 0..9 in hand / measure in hand / save the Song |
| 24 n | repeat the measure in hand |
| 25 hi lo / 26 | Pattern Select: pattern n next, or after those already waiting / drop them |
| 27 hi lo n | 1 insert a measure, 0 delete it |
| 2B hi lo | a saved slot as it is: 0..35 the user's patterns, 128..137 the Songs |
| 2C hi lo (b b)* / 2D hi lo | bytes for a slot, from this offset / write them into slot n |
| 2E i n | the FM-1's own settings: 4 Roll (Lo, Mid, Hi), 5 Protect, 6 clock (auto, internal), 7 start and stop (on, out, in, off), 8 controllers (norm, all), 9 notes out (on, off), 10..13 the tracks' MIDI channels, 17 off, 14 the USB sound's level (-6 dB, -12 dB, full) |
| 28 n / 29 n / 2A n | lead-in: 0 one bar, 1 two, 2 none / the next bar at half (0) or double (1) speed / transpose, 64 + semitones |

| From the FM-1 | |
|---|---|
| 01 .. | status, on a change and every 0.4 s: flags (1 playing, 2 rec, 4 unsaved, 8 outside clock, 16 the phone has everything, 32 speaker resting), step, pattern, pattern asked for, tempo x 10, track, page, Free EG recording, voices, roll, bar, version (4; before it, 128 user patterns), saves, octave, the four knobs' offsets (3FFF none), a sum of all the bytes, CPU %; flags (1 Song playing, 2 measure repeated, 4 Song unsaved, 8 Pattern Select, 16 Transpose), Song, measure playing, measure in hand, patterns waiting, the first of them, transposition + 64, beats still to count in, lead-in, how many factory patterns; the pattern the synth's voice came from (3FFF its own), settings 4..14 |
| 02 hi lo n (used name)* | names, ten letters each |
| 03 n | frames taken so far, modulo 128: the phone keeps no more than twelve on the way |
| 04 hi lo (b b)* | pattern bytes from this offset |
| 05 hi lo hi lo (b b)* | slot n, bytes from this offset; no bytes: nothing is saved there |
| 06 hi lo n | slot n written: 1, or not: 0 |

The sum settles what crosses on the cable: when it does not match with nothing on the way, the phone asks for the pattern again.

A measure of a Song is seven bytes; 0 sets nothing, and what an earlier measure set goes on.

| Byte | |
|---|---|
| 0 | pattern: 1.. the factory's, 127.. the user's, 0 `----`, 255 the End |
| 1 | pitch: 25 + semitones, -24 to 24 |
| 2, 3 | tempo x 10, twelve bits, low byte first; in byte 3 also beat (bits 4, 5: 1 sixteen, 2 twelve, 3 eight) and direction (bits 6, 7: 1 forward, 2 reverse) |
| 4 / 5 | swing 50..83 / gate time 1..200 |
| 6 | mutes: 128 + a bit a track |
