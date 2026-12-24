# APM-5 manual

APM-5 turns an M-VAVE FM-1 and an Android phone into one groovebox, built on the documented structure of the Yamaha
AN200: five analog-modelled voices, three rhythm tracks, a 16-step sequencer, two Scenes and a four-track Free EG.

![The app: every control of the synth on the phone](img/panel.webp "The app")

## Install

Back up your own sounds from the firmware you have now: APM-5 can overwrite them when it saves. Then open the
[installer](../install/) in Chrome or Edge, on the phone or on a computer, and follow its three steps.

## FM-1 and phone together

- Connect the FM-1 to the phone with a USB-C cable and open the app. FM-1 CONNECTED lights up and the panel shows the pattern that is loaded.
- Whatever you turn on one moves on the other. The FM-1's LEDs show the value you turn on the phone.
- Touch a control on the phone and the FM-1's four knobs go to that section. Red numbers 1 to 4 on the phone mark what they turn.

| Page | What it is for |
| --- | --- |
| PANEL | Everything you play with. Drag a knob up or down, several at once. Double tap: back to the saved value. Buttons step through their choices; hold for the list |
| STEPS | All four tracks. Swipe to switch steps on or off. Below, draw notes, velocity, gate and pitch. Tap a note or sound for the list |
| FREE EG | Draw the four curves with a finger, or press REC KNOBS and turn any knob on either |
| EDIT | Every parameter, the matrix and EQ too |
| PATTERNS | Load and save. OPEN .SYX / .MID reads AN200 pattern dumps and AN1x voices from files you have. EXPORT writes an AN200 dump |
| SOUND | Hear the FM-1 through the phone, or record a WAV into Music/APM-5. Android calls this the microphone |
| Bottom row | 16 keys: steps, or notes with KEYS lit. Hold a track button to mute it. Slide from S1 to S2 to morph; hold S1 or S2 to store |

Drag the BPM to change the tempo. Tap the name to change it.

![STEPS: the four tracks, and the notes of the synth below](img/steps.webp "STEPS")

![FREE EG: curves drawn with a finger](img/freeeg.webp "FREE EG")

## The FM-1 by itself

![The FM-1's screen: LEDs, scope, four knobs and the steps](img/fm1.png "The FM-1's screen")

Press PLAY. Turn PRESETS for another pattern; it comes in at the end of the bar. Turn ALGORITHM to morph from Scene 1 to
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
| SEL, held | Shift: fine knobs, PRESETS by 16, PLAY restarts the pattern, OCT- and OCT+ jump to Scene 1 and 2, REC arms the Free EG |

### Steps

With SEQ lit the 16 white keys are the steps. Tap one to switch it on or off. Hold one and turn KNOB 1 to 4: note or drum
sound, velocity, gate, pitch. The black keys, left to right: 1 to 4 choose the track, 5 to 8 mute it, 9 to 11 roll the
synth over 1, 2 or 4 steps while held.

### Recording

REC, then PLAY: notes land on the nearest step of the chosen track. SEL and REC, then PLAY: each knob you turn takes a
free track of the Free EG; SEL and REC again stops it.

### Scenes and saving

Hold SAVE and press OCT- or OCT+ to store the sound as Scene 1 or 2. Tap SAVE, choose U.001 to U.128 with PRESETS, name
it with KNOB 1 and 2, tap SAVE again. A star means unsaved changes: choosing another pattern drops them.

## With other gear

- One USB cable carries the sound at full level and MIDI. With SPEAKER on AUTO the FM-1's own speaker rests while a phone or computer records.
- MIDI channel 1 is the synth, 2 to 4 the rhythm tracks. An outside MIDI clock leads by itself.
- SysEx uses the AN200's published addresses: parameter changes, bulk dumps and dump requests for the pattern being edited.

## Close to the original, and not

- **From Yamaha's documents:** the voice structure, all parameters and their ranges, wave shapes, 21 LFO waves, six filter types, the control matrix, effect tables, sequencer and Free EG rules.
- **Fitted to 192 of Yamaha's own AN1x voices:** envelope times, LFO speeds, FM strength, the resonance that sings by itself.
- **Estimated:** the cutoff's frequencies, the three Inner waves, distortion. No AN200 was at hand to compare with.
- **APM-5's own:** the 121 rhythm sounds, in the original list's order and kinds, and the 24 factory patterns. None of Yamaha's samples or patterns are here.
- **Not in this version:** Song mode, Pattern Select from the keys, the metronome lead-in.
