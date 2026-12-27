# APM-5

APM-5 turns an M-VAVE FM-1 and an Android phone into one groovebox, built on the documented structure of the Yamaha
AN200: five analog-modelled voices, three rhythm tracks, a 16-step sequencer, two Scenes, a four-track Free EG and Songs.

![The app: every control of the synth on the phone](img/panel.webp "The app")

## Install

Back up your own sounds from the firmware you have now: APM-5 can overwrite them when it saves. Then open the
[installer](https://fresh10160-png.github.io/apm5/install/) in Chrome or Edge, on the phone or on a computer, and follow its three steps.

If an earlier APM-5 is on the FM-1, install the new one the same way: your saved patterns stay. The app says so when the two
do not match.

**Coming from APM-5 0.3**, which had 128 patterns: install the new app first and connect the FM-1 once, until it says that your
patterns are kept. Then install the new firmware on the FM-1 and open the app again. It puts back 36 patterns, those your Songs and keys
play first, and the Songs and keys with them; the others are on the phone. Without this step they are lost.

**Coming from 0.4 or earlier:** there are 36 factory patterns now, not 64. Your own patterns and Songs stay as they are. A Song of
yours that plays a factory pattern plays the one that has that number now; from 37 on, P.001.

## First minutes

As on the AN200, everything lives in a **pattern**: one bar that holds the synth's sound (its voice), the synth's steps, three
rhythm tracks and the effect. Where the synth plays a melody or chords, the bass is on rhythm track 3, as in many of the AN200's
own patterns; mute it, or put another sound on its steps. The 36 factory patterns are the presets, and you make your own out of them:

1. Connect the FM-1 to the phone with a USB-C cable and open the app. FM-1 CONNECTED lights up and the panel shows the pattern that is loaded.
2. Press PLAY. Pick another pattern; it comes in at the end of the bar.
3. Like the drums but not the synth? Change only its sound: the SOUND window over the VCOs on the phone, or HOME held and PRESETS turned on the FM-1. PATTERNS also takes only the steps or the rhythm out of another pattern. You hear it at once; the rest stays.
4. Turn knobs, change steps, store two Scenes to slide between.
5. Save it as one of the 36 user patterns, or on the phone.
6. Line patterns up live with Pattern Select, or write them into a Song.

## The controls

Whatever you turn on one moves on the other. Touch a control on the phone and the FM-1's four knobs go to that section. Red numbers
1 to 4 on the phone mark what they turn, and the FM-1's LEDs show the value.

### On the phone

| Page | What it is for |
| --- | --- |
| PANEL | Everything you play with. Drag a knob up or down, several at once. Double tap: back to the saved value. Buttons step through their choices; hold for the list |
| STEPS | All four tracks: which steps play, and their notes, velocity, gate and pitch |
| FREE EG | Four curves that move the knobs |
| EDIT | Every parameter, the matrix and EQ too. PLAY has half time and double time, UTILITY the lead-in, Roll, Memory Protect, clock and MIDI setup |
| PATTERNS | Load and save |
| SONG | Write a Song |
| SOUND | Hear the FM-1 through the phone, or record it |
| Bottom row | 16 pads. The STEPS button makes them KEYS (notes), SELECT (Pattern Select) or TRANSP (the pattern in another key as it plays). Hold a track button to mute it. Slide from S1 to S2 to morph; hold S1 or S2 to store |

Drag the BPM to change the tempo, or tap on it in time. Tap the name to change it.

![PATTERNS: a tap takes all of a pattern, or a part of it](img/patterns.webp "PATTERNS")

![STEPS: the four tracks, and the notes of the synth below](img/steps.webp "STEPS")

![FREE EG: curves drawn with a finger](img/freeeg.webp "FREE EG")

### On the FM-1

![The FM-1's screen: LEDs, scope, four knobs and the steps](img/fm1.png "The FM-1's screen")

APM-5 also plays without the phone. Press PLAY. Turn PRESETS for another pattern. Turn ALGORITHM to morph from Scene 1 to
Scene 2. KNOB 1 to 4 turn the four values on the screen; the black mark shows where the pattern had them.

| Control | What it does |
| --- | --- |
| HOME | Cutoff, resonance, FEG depth, VCO 1/2. Next pages: FM depth, sync pitch, noise, portamento; track levels |
| FX | Effect, amounts, distortion, EQ |
| ENV | Amp EG, filter EG, pitch EG, depths |
| LFO | LFO 1, its depths, LFO 2 |
| EDIT | VCO 1, VCO 2, sync, FM, mixer, filter, key mode, bend, control matrix |
| GLO | Tempo, swing, beat (16, 12, 8), gate, direction, clock out, speaker, rhythm filters and pan |
| ARP | Free EG |
| SEQ | Keys play notes, or edit steps |
| SELECT | The section's next page, or press its button again. In the matrix, the slot. In steps, the track |
| HOME held, PRESETS turned | Only the synth's sound, out of the next pattern. Its number stands beside the name until another pattern loads |
| SEL, held | Shift: fine knobs, PRESETS by 16, OCT- and OCT+ jump to Scene 1 and 2 |
| SEL + PLAY, held | Retrigger & Roll while the pattern plays: the last steps repeat. PRESETS turned meanwhile sets the type: LO 1 step, MID 2 (3 when the beat is 12), HI 4 |
| SEL + REC | Top while the pattern plays: back to the first step. Stopped, it arms the Free EG |
| SEL + SEQ | Pattern Select on the keys. SEQ goes back |
| SEL + HOME | Transpose on the keys: C3 is the pattern as written. SEQ goes back |
| SEL + ARP | Songs |
| SEL + EDIT | Copy: KNOB 1 the pattern to take from, KNOB 2 what (voice, steps, rhythm, or clear the track), EDIT does it. KNOB 3 moves the track's steps, KNOB 4 its pitch, SELECT the track |
| SEL + GLO | Tap the tempo |
| SEL + FX, ENV | The next bar at half or at double speed |
| SEL + LFO | Forward or reverse |

## Sounds

The SOUND window over the VCOs belongs to the track in hand: only the synth's sound, or with RHY 1 to 3 chosen the whole rhythm
track's; arrows for the next one, a tap for the list. You hear it at once, and the FM-1's screen names it.

**Scenes.** A pattern holds its sound twice, as Scene 1 and Scene 2, and the slider goes from one to the other. On the phone hold S1 or S2
to store the sound there; on the FM-1 hold SAVE and press OCT- or OCT+.

## Patterns and steps

**On the phone, STEPS.** Swipe to switch steps on or off. Below, draw notes, velocity, gate and pitch. Tap a note or sound for the list:
it changes only that step, the SOUND window above changes the track's. COPY FROM takes a track out of another pattern. ALL STEPS sets
sixteen at once; MOVE, PITCH and CLEAR work on the track in hand.

**On the FM-1.** With SEQ lit the 16 white keys are the steps. Tap one to switch it on or off. Hold one and turn KNOB 1 to 4: note or drum
sound, velocity, gate, pitch. With SEL held as well they set all 16 (the synth's notes move together), and SELECT moves the
track a step earlier or later. The black keys, left to right: 1 to 4 choose the track, 5 to 8 mute it, 9 to 11 roll
while held: LO, MID, HI.

**Recording.** REC, then PLAY: the clicks count one bar in, then notes land on the nearest step of the chosen track (GLO, page UTILITY: one
bar, two or none).

**Free EG.** Four curves over up to eight bars, each moves a knob. On the phone draw them with a finger on the page FREE EG, or press REC
KNOBS and turn any knob on either. On the FM-1 press SEL and REC, then PLAY: each knob you turn takes a free track; SEL and REC again
stops it. In ARP, REC alone does the same.

**Pattern Select.** Each key stands for a pattern. While one plays, tap the next ones in the order you want, repeats too: each starts when the
one before it ends. On the phone, set the pads to SELECT; hold a pad to give it another pattern. On the FM-1, SEL and SEQ;
hold a key and turn PRESETS to give it another pattern. The keys are kept without saving.

## One bar, from an empty pattern

The [film](https://fresh10160-png.github.io/apm5/#watch) makes one bar of Back Room from nothing, and the recipe stands at its end.
Start from an empty place of your own: PATTERNS, USER, U.001. The whole tune is patterns P.001 to P.006, BACKROOM 1 to 6, and Song 1
plays them in order.

## Songs

Ten Songs of up to 256 measures. A measure names a pattern, or `----` to go on with the one before. It can also set pitch,
tempo, beat, swing, gate time, direction and mutes; what it sets holds until a later measure sets it again, and the pattern
itself is not changed.

- **On the phone, SONG.** Tap a measure, then tap PATTERN to choose. Drag the other values, or tap one to go back to `----`. A dot marks a measure that sets something. PLAY starts from the measure in hand, TOP from the first. LOOP MEASURE repeats one while you work on it. SAVE SONG keeps it.
- **On the FM-1, SEL and ARP.** SELECT moves through the measures, PRESETS sets the pattern, to the left of P.001 `----` and End. KNOB 1 to 4: pitch, tempo, swing, gate; press ARP for beat, direction, mutes and the Song's number. SEL and a knob to the left: `----`. SEL and OCT+ or OCT-: insert or delete a measure. REC repeats the measure. SAVE keeps the Song.

![SONG: patterns in a row, and what each measure sets](img/song.webp "SONG")

## Effects and the finish

- **One effect** of thirteen: delays, reverb, flangers, chorus, phasers and amps. Then distortion and a three-band EQ. Every track has a
  send of its own.
- **FINISH**: a small room round all that is not bass, the synth spread a little to both sides, and a soft curve over the lows and the
  middle, as on tape. An AN200 has none of it. GLO, FINISH on OFF gives you the plain sound. What is added on the left is taken away on
  the right, so one loudspeaker has the plain middle back in any case.
- **VOICED**: with nothing in the headphone jack, the FM-1's own small loudspeaker is spared what it cannot play. What lies under 165 Hz
  is taken out and heard by its overtones instead, so the cone does not rattle. GLO, VOICED: AUTO does that by itself, SPKR always, FLAT
  never. Headphones and the cable get everything.

## Saving and files

**On the FM-1.** Tap SAVE, choose U.001 to U.036 with PRESETS, name it with KNOB 1 and 2, tap SAVE again. A star means unsaved
changes: choosing another pattern drops them. PROTECT on the UTILITY page guards patterns and Songs from being saved over.

**On the phone.** The FM-1 keeps 36 user patterns: the rest of its memory belongs to the sounds. The phone keeps as many as you like.
SAVE TO, ON THE PHONE puts the pattern in hand there; they stand in yellow behind U.036. Hold one to delete it.

**PATTERNS** loads them. USER and PRESET jump in the list. A TAP TAKES the whole pattern, or only its VOICE, SYNTH STEPS or RHYTHM; V, S
and R mark where the parts in hand came from.

**A backup.** EXPORT, BACKUP writes the pattern in hand as an AN200 dump, or everything you have saved, patterns, Songs and Pattern Select
keys, into one .syx. Open that file later to put it all back, each in its place.

**Your own files.** OPEN A FILE reads what you have on the phone:

- **AN200 SysEx dumps** (.syx, or inside a .mid): whole patterns, sound and all. If you own an AN200, its Bulk Send gives you its user patterns this way.
- **AN1x voices**, as SysEx or in a .mid.
- **MIDI files of patterns** with the synth on channel 1 and the rhythm tracks on 2 to 4, as an AN200 plays them out: notes, velocity, gate, drum pitch, tempo and swing go into the steps, one entry for each different bar. The sound in hand stays, as MIDI notes hold none.
- **A zip** of any of these.

Tap one entry to put it into the pattern in hand, or ALL INTO FREE PLACES to save them one after another; what finds no place on the
FM-1 goes on the phone. Such files belong to those who made them; keep them for yourself unless they let you pass them on.

## With other gear

- **The sound to the phone:** the page SOUND plays the FM-1 through the phone, or records a WAV into Music/APM-5. Android calls this the microphone.
- One USB cable carries the sound and MIDI. The sound goes out with room to spare: peaks a few dB under full, whatever MASTER is at. GLO, page MIDI IN AND OUT, USB OUT (in the app EDIT, UTILITY, USB LEVEL) sets 6 dB less. With SPEAKER on AUTO the FM-1's own speaker rests while a phone or computer records.
- MIDI channel 1 is the synth, 2 to 4 the rhythm tracks; GLO, page MIDI CHANNELS, gives each another or none.
- With no phone on it, the FM-1 also sends what the pattern plays, on the same channels, and its knobs as controllers. Page MIDI IN AND OUT: START whether start and stop go out, come in, both or neither; KNOBS which controllers, NORM or ALL of the AN200's table; NOTES on or off.
- An outside MIDI clock leads by itself; CLOCK on INT ignores it.
- SysEx uses the AN200's published addresses: parameter changes, bulk dumps and dump requests for the pattern being edited.

## Close to the original, and not

- **From Yamaha's documents:** the voice structure, all parameters and their ranges, wave shapes, 21 LFO waves, six filter types, the control matrix, effect tables, sequencer and Free EG rules.
- **Fitted to 192 of Yamaha's own AN1x voices:** envelope times, LFO speeds, FM strength, the resonance that sings by itself.
- **Measured on single hits:** the pitch, level, decay, noise and partials of the rhythm sounds. The DX200 has the same ones as the AN200: the lists in both manuals are the same, and the waves match in recordings of both. [Legowelt's recordings of them](https://archive.org/details/SAMPLES-Legowelt-YamahaDX200Samples), one by one, are on the Internet Archive.
- **Measured on recordings of an AN200:** how velocity sets the loudness of the rhythm sounds, how fast they end after the gate, the Sine Bass, and the balance of the whole. The recordings are P. J. Drongowski's ([sandsoftwaresound.net](https://sandsoftwaresound.net/yamaha-an-200-crate-digging/)).
- **Estimated:** the cutoff's frequencies, the filter's exact curve (three candidates fit a recorded bass equally well), the three Inner waves, distortion, the sound of the effects, three of the basses. No AN200 was at hand; a recording of its synth with known settings would settle these.
- **The way of working:** patterns, Scenes, Pattern Select, Songs, Copy, Transpose, Roll, Top, half and double time, Utility and MIDI setup do what the manual says, under the FM-1's own keys. The choice of the synth's sound by itself is an addition.
- **Not Yamaha's:** none of its samples or patterns are here. The rhythm sounds keep the original list's order and kinds. The bass drums, most of the snares, one tom, the Pick Bass and the two drone basses are made from public domain recordings: [who made them](https://github.com/fresh10160-png/apm5/blob/main/app/samples/README.md), with thanks. All the others are worked out here, and the 36 factory patterns and three factory Songs are APM-5's own.

## Back to another firmware

The [installer](https://fresh10160-png.github.io/apm5/install/) puts M-VAVE's own firmware back; any other FM-1 firmware goes on from its own page.

APM-5 is not affiliated with Yamaha or M-VAVE. You install it at your own risk.
