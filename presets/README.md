# Scenes for the nanoKONTROL Studio and nanoKEY Studio

Made by `tools/nano_presets.py` from the apps' own MIDI charts. A scene marked **2** is for the nanoKEY beside the nanoKONTROL: its knobs and pads are what the nanoKONTROL doesn't have.

## Once, on the Brick

- **SP-1 Quartet** learns its controls. With Quartet closed, add the lines of `SP-1 Quartet bindings.txt` to `Quartet/data/quartet.txt` in place of any that begin with `bind`. Or learn them: MENU, SETUP, `KNOB: MACRO 1`, A, then knobs 1-8, the touchpad across and up, and pads 1-8 (scene 1 of the nanoKEY). The same bindings serve both units.
- **Jaffedrone**: on its MIDI page set VOICE 1-5 to channels 1-5, and leave KEYS as it is. Without that, every strip moves the chosen string.
- **RadioScan, HI5, TrimFX**: nothing, with their own CC maps as they came.

Play and stop are not here: the apps start on MIDI Start, which these units don't send. The jog wheel is off.

## nanoKONTROL Studio, scene 1: Quartet

| Control | Does | Sends |
|---|---|---|
| Knob 1 | Macro 1, brighten | CC 14, channel 1 |
| Select 1 | SP-1 number 1 on/off | Note 36, channel 10 |
| Knob 2 | Macro 2, roughen | CC 15, channel 1 |
| Select 2 | SP-1 number 2 on/off | Note 37, channel 10 |
| Knob 3 | Macro 3, loosen | CC 16, channel 1 |
| Select 3 | SP-1 number 3 on/off | Note 38, channel 10 |
| Knob 4 | Macro 4, sink | CC 17, channel 1 |
| Select 4 | SP-1 number 4 on/off | Note 39, channel 10 |
| Knob 5 | Fold | CC 18, channel 1 |
| Select 5 | All on/off | Note 40, channel 10 |
| Knob 6 | FM | CC 19, channel 1 |
| Select 6 | Hold | Note 41, channel 10 |
| Knob 7 | Cutoff | CC 20, channel 1 |
| Select 7 | Motion, while held | Note 42, channel 10 |
| Knob 8 | Resonance | CC 21, channel 1 |
| Select 8 | Chord | Note 43, channel 10 |
| Slider 1 | Across (as the touchpad) | CC 22, channel 1 |
| Slider 2 | Up (as the touchpad) | CC 23, channel 1 |
| CYCLE | Sustain (on/off) | CC 64, channel 1 |
| STOP | Let every key go | CC 123, channel 1 |

## nanoKONTROL Studio, scene 2: Jaffedrone

| Control | Does | Sends |
|---|---|---|
| Slider 1 | String 1 level | CC 16, channel 1 |
| Knob 1 | String 1 brightness | CC 19, channel 1 |
| Mute 1 | String 1 mute (on/off) | CC 29, channel 1 |
| Solo 1 | String 1 pluck ring (on/off) | CC 102, channel 1 |
| Rec 1 | String 1 bow ring (on/off) | CC 106, channel 1 |
| Select 1 | Choose string 1 for the keyboard | CC 2 = 13, channel 16 |
| Slider 2 | String 2 level | CC 16, channel 2 |
| Knob 2 | String 2 brightness | CC 19, channel 2 |
| Mute 2 | String 2 mute (on/off) | CC 29, channel 2 |
| Solo 2 | String 2 pluck ring (on/off) | CC 102, channel 2 |
| Rec 2 | String 2 bow ring (on/off) | CC 106, channel 2 |
| Select 2 | Choose string 2 for the keyboard | CC 2 = 38, channel 16 |
| Slider 3 | String 3 level | CC 16, channel 3 |
| Knob 3 | String 3 brightness | CC 19, channel 3 |
| Mute 3 | String 3 mute (on/off) | CC 29, channel 3 |
| Solo 3 | String 3 pluck ring (on/off) | CC 102, channel 3 |
| Rec 3 | String 3 bow ring (on/off) | CC 106, channel 3 |
| Select 3 | Choose string 3 for the keyboard | CC 2 = 64, channel 16 |
| Slider 4 | String 4 level | CC 16, channel 4 |
| Knob 4 | String 4 brightness | CC 19, channel 4 |
| Mute 4 | String 4 mute (on/off) | CC 29, channel 4 |
| Solo 4 | String 4 pluck ring (on/off) | CC 102, channel 4 |
| Rec 4 | String 4 bow ring (on/off) | CC 106, channel 4 |
| Select 4 | Choose string 4 for the keyboard | CC 2 = 89, channel 16 |
| Slider 5 | String 5 level | CC 16, channel 5 |
| Knob 5 | String 5 brightness | CC 19, channel 5 |
| Mute 5 | String 5 mute (on/off) | CC 29, channel 5 |
| Solo 5 | String 5 pluck ring (on/off) | CC 102, channel 5 |
| Rec 5 | String 5 bow ring (on/off) | CC 106, channel 5 |
| Select 5 | Choose string 5 for the keyboard | CC 2 = 115, channel 16 |
| Slider 6 | Cutoff | CC 117, channel 16 |
| Slider 7 | Motion | CC 118, channel 16 |
| Slider 8 | Master | CC 119, channel 16 |
| Knob 6 | Drift | CC 115, channel 16 |
| Knob 7 | Reverb | CC 91, channel 16 |
| Knob 8 | Glide | CC 116, channel 16 |
| Select 6 | Play mode (on/off) | CC 113, channel 16 |
| CYCLE | Sustain (on/off) | CC 64, channel 16 |
| STOP | Let every key go | CC 123, channel 16 |

## nanoKONTROL Studio, scene 3: RadioScan

| Control | Does | Sends |
|---|---|---|
| Slider 1 | Voice A level | CC 20, channel 16 |
| Slider 2 | Voice B level | CC 108, channel 16 |
| Slider 3 | Morph A to B | CC 26, channel 16 |
| Slider 4 | Space | CC 114, channel 16 |
| Slider 5 | Echo | CC 90, channel 16 |
| Slider 6 | Energy (middle: as they are) | CC 92, channel 16 |
| Slider 7 | Scene morph | CC 1, channel 16 |
| Slider 8 | Volume | CC 116, channel 16 |
| Knob 1 | Voice A pitch | CC 15, channel 16 |
| Knob 2 | Voice B pitch | CC 103, channel 16 |
| Knob 3 | Voice A size | CC 16, channel 16 |
| Knob 4 | Voice B size | CC 104, channel 16 |
| Knob 5 | Voice A texture | CC 17, channel 16 |
| Knob 6 | Voice B texture | CC 105, channel 16 |
| Knob 7 | Filter | CC 27, channel 16 |
| Knob 8 | Resonance | CC 28, channel 16 |
| Mute 1 | Voice A mute (on/off) | CC 21, channel 16 |
| Mute 2 | Voice B mute (on/off) | CC 109, channel 16 |
| Mute 3 | Cross mute (on/off) | CC 93, channel 16 |
| Solo 1 | Voice A rhythm (on/off) | CC 3, channel 16 |
| Solo 2 | Voice B rhythm (on/off) | CC 9, channel 16 |
| Mute 4 | Chop, full while held | CC 75, channel 16 |
| Mute 5 | Drift, full while held | CC 76, channel 16 |
| Mute 6 | Dirt, full while held | CC 77, channel 16 |
| Mute 7 | Air, full while held | CC 78, channel 16 |
| Mute 8 | Blend, full while held | CC 79, channel 16 |
| Rec 1 | Voice A: live | CC 14 = 8, channel 16 |
| Rec 2 | Voice A: loop | CC 14 = 32, channel 16 |
| Rec 3 | Voice A: wave | CC 14 = 64, channel 16 |
| Rec 4 | Voice A: grain | CC 14 = 96, channel 16 |
| Rec 5 | Voice A: pads | CC 14 = 120, channel 16 |
| Rec 6 | Voice A: forward | CC 18 = 16, channel 16 |
| Rec 7 | Voice A: reverse | CC 18 = 64, channel 16 |
| Rec 8 | Voice A: both ways | CC 18 = 112, channel 16 |
| Select 1 | Voice B: live | CC 102 = 8, channel 16 |
| Select 2 | Voice B: loop | CC 102 = 32, channel 16 |
| Select 3 | Voice B: wave | CC 102 = 64, channel 16 |
| Select 4 | Voice B: grain | CC 102 = 96, channel 16 |
| Select 5 | Voice B: pads | CC 102 = 120, channel 16 |
| Select 6 | Voice B: forward | CC 106 = 16, channel 16 |
| Select 7 | Voice B: reverse | CC 106 = 64, channel 16 |
| Select 8 | Voice B: both ways | CC 106 = 112, channel 16 |
| STOP | Let every key go | CC 123, channel 16 |

## nanoKONTROL Studio, scene 4: HI5

| Control | Does | Sends |
|---|---|---|
| Knob 1 | Tune (hat: sample) | CC 14, channel 16 |
| Knob 2 | Ratio (hat: start) | CC 15, channel 16 |
| Knob 3 | Index (hat: loop) | CC 16, channel 16 |
| Knob 4 | Decay | CC 17, channel 16 |
| Knob 5 | Sweep (hat: pitch) | CC 18, channel 16 |
| Knob 6 | Feedback (hat: tone) | CC 19, channel 16 |
| Knob 7 | Noise (sub: drive, hat: drift) | CC 20, channel 16 |
| Knob 8 | Glitch | CC 22, channel 16 |
| Slider 1 | Voice level | CC 25, channel 16 |
| Slider 2 | Voice pan | CC 26, channel 16 |
| Slider 3 | Voice drive | CC 27, channel 16 |
| Slider 4 | Voice reverb send | CC 28, channel 16 |
| Slider 5 | Reverb time | CC 89, channel 16 |
| Slider 6 | Kit morph | CC 1, channel 16 |
| Slider 7 | Master drive | CC 87, channel 16 |
| Slider 8 | Master | CC 86, channel 16 |
| Select 1 | Choose the sub | CC 2 = 13, channel 16 |
| Solo 1 | Play the sub | Note 35, channel 10 |
| Select 2 | Choose the kick | CC 2 = 38, channel 16 |
| Solo 2 | Play the kick | Note 36, channel 10 |
| Select 3 | Choose the snare | CC 2 = 64, channel 16 |
| Solo 3 | Play the snare | Note 38, channel 10 |
| Select 4 | Choose the perc | CC 2 = 89, channel 16 |
| Solo 4 | Play the perc | Note 37, channel 10 |
| Select 5 | Choose the hat | CC 2 = 115, channel 16 |
| Solo 5 | Play the hat | Note 42, channel 10 |
| Select 6 | Fill, while held | CC 69, channel 16 |
| Select 7 | Remix, while held | CC 68, channel 16 |
| Select 8 | Spring reverb (on/off) | CC 88, channel 16 |
| Mute 1 | Voice mute (on/off) | CC 29, channel 16 |
| Mute 2 | Voice solo (on/off) | CC 30, channel 16 |
| Mute 3 | Voice hits (on/off) | CC 102, channel 16 |
| Mute 4 | Voice stutter (on/off) | CC 106, channel 16 |
| Mute 5 | Voice glitch (on/off) | CC 110, channel 16 |
| Rec 1 | Load pattern A | CC 114 = 8, channel 16 |
| Rec 2 | Load pattern B | CC 114 = 24, channel 16 |
| Rec 3 | Load pattern C | CC 114 = 40, channel 16 |
| Rec 4 | Load pattern D | CC 114 = 56, channel 16 |
| Rec 5 | Load pattern E | CC 114 = 72, channel 16 |
| Rec 6 | Load pattern F | CC 114 = 88, channel 16 |
| Rec 7 | Load pattern G | CC 114 = 104, channel 16 |
| Rec 8 | Load pattern H | CC 114 = 120, channel 16 |

## nanoKONTROL Studio, scene 5: TrimFX

| Control | Does | Sends |
|---|---|---|
| Knob 1 | P1 of the box on screen | CC 21, channel 1 |
| Knob 2 | P2 of the box on screen | CC 22, channel 1 |
| Knob 3 | P3 of the box on screen | CC 23, channel 1 |
| Knob 4 | P4 of the box on screen | CC 24, channel 1 |
| Knob 5 | P5 of the box on screen | CC 25, channel 1 |
| Knob 6 | P6 of the box on screen | CC 26, channel 1 |
| Knob 7 | P7 of the box on screen | CC 27, channel 1 |
| Knob 8 | P8 of the box on screen | CC 28, channel 1 |
| Slider 1 | Level of tone | CC 31, channel 1 |
| Solo 1 | Footswitch of tone | CC 41, channel 1 |
| Mute 1 | Previous algorithm of tone | CC 51, channel 1 |
| Rec 1 | Next algorithm of tone | CC 61, channel 1 |
| Slider 2 | Level of mod | CC 32, channel 1 |
| Solo 2 | Footswitch of mod | CC 42, channel 1 |
| Mute 2 | Previous algorithm of mod | CC 52, channel 1 |
| Rec 2 | Next algorithm of mod | CC 62, channel 1 |
| Slider 3 | Level of delay | CC 33, channel 1 |
| Solo 3 | Footswitch of delay | CC 43, channel 1 |
| Mute 3 | Previous algorithm of delay | CC 53, channel 1 |
| Rec 3 | Next algorithm of delay | CC 63, channel 1 |
| Slider 4 | Level of reverb | CC 34, channel 1 |
| Solo 4 | Footswitch of reverb | CC 44, channel 1 |
| Mute 4 | Previous algorithm of reverb | CC 54, channel 1 |
| Rec 4 | Next algorithm of reverb | CC 64, channel 1 |
| Slider 5 | In level | CC 35, channel 1 |
| Slider 6 | Dry | CC 36, channel 1 |
| Slider 7 | Out level | CC 37, channel 1 |
| Slider 8 | Tempo | CC 38, channel 1 |
| Solo 5 | Freeze the delay | CC 45, channel 1 |
| Solo 6 | Freeze the reverb | CC 46, channel 1 |
| Solo 7 | Sticks hold | CC 47, channel 1 |
| Solo 8 | Sticks latch | CC 48, channel 1 |
| Mute 5 | Previous order | CC 55, channel 1 |
| Rec 5 | Next order | CC 65, channel 1 |
| Mute 6 | Sticks focus or matrix | CC 56, channel 1 |
| Mute 7 | Delay throw, while held | CC 57, channel 1 |
| Mute 8 | Reverb throw, while held | CC 58, channel 1 |
| Rec 7 | Build, while held | CC 67, channel 1 |
| Rec 8 | Drop, while held | CC 68, channel 1 |
| Select 1 | Show tone | CC 71, channel 1 |
| Select 2 | Show mod | CC 72, channel 1 |
| Select 3 | Show delay | CC 73, channel 1 |
| Select 4 | Show reverb | CC 74, channel 1 |
| Select 5 | Show master | CC 75, channel 1 |
| TRACK < | Previous page | CC 81, channel 1 |
| TRACK > | Next page | CC 82, channel 1 |
| MARKER < | Previous slot | CC 83, channel 1 |
| MARKER > | Next slot | CC 84, channel 1 |
| MARKER SET | Tap tempo | CC 85, channel 1 |
| CYCLE | Sticks focus or matrix | CC 86, channel 1 |
| REWIND | Previous algorithm | CC 87, channel 1 |
| FORWARD | Next algorithm | CC 88, channel 1 |
| PLAY | Freeze both | CC 89, channel 1 |
| STOP | Footswitch | CC 90, channel 1 |
| REC | Save the slot | CC 91, channel 1 |

## nanoKEY Studio, scene 1: Quartet

| Control | Does | Sends |
|---|---|---|
| Keys | Play the SP-1s | Notes, channel 1 |
| Knob 1 | Macro 1, brighten | CC 14, channel 1 |
| Knob 2 | Macro 2, roughen | CC 15, channel 1 |
| Knob 3 | Macro 3, loosen | CC 16, channel 1 |
| Knob 4 | Macro 4, sink | CC 17, channel 1 |
| Knob 5 | Fold | CC 18, channel 1 |
| Knob 6 | FM | CC 19, channel 1 |
| Knob 7 | Cutoff | CC 20, channel 1 |
| Knob 8 | Resonance | CC 21, channel 1 |
| Pad 1 | SP-1 number 1 on/off | Note 36, channel 10 |
| Pad 2 | SP-1 number 2 on/off | Note 37, channel 10 |
| Pad 3 | SP-1 number 3 on/off | Note 38, channel 10 |
| Pad 4 | SP-1 number 4 on/off | Note 39, channel 10 |
| Pad 5 | All on/off | Note 40, channel 10 |
| Pad 6 | Hold | Note 41, channel 10 |
| Pad 7 | Motion, while held | Note 42, channel 10 |
| Pad 8 | Chord | Note 43, channel 10 |
| Touchpad X | Across | CC 22, channel 1 |
| Touchpad Y | Up | CC 23, channel 1 |
| Touchpad as pitch / mod | Macro 1 | CC 1, channel 1 |
| Touch scale | Play the SP-1s | Notes, channel 1 |
| SUSTAIN | Sustain | CC 64, channel 1 |

## nanoKEY Studio, scene 2: Jaffedrone

| Control | Does | Sends |
|---|---|---|
| Keys | Play the chosen string | Notes, channel 6 |
| Knob 1 | Level of the chosen string | CC 16, channel 6 |
| Knob 2 | Bow of the chosen string | CC 17, channel 6 |
| Knob 3 | Decay of the chosen string | CC 18, channel 6 |
| Knob 4 | Brightness of the chosen string | CC 19, channel 6 |
| Knob 5 | Fold of the chosen string | CC 20, channel 6 |
| Knob 6 | Drift | CC 115, channel 6 |
| Knob 7 | Reverb | CC 91, channel 6 |
| Knob 8 | Choose the string | CC 2, channel 6 |
| Pad 1 | Play string 1 | Note 36, channel 1 |
| Pad 2 | Play string 2 | Note 43, channel 2 |
| Pad 3 | Play string 3 | Note 48, channel 3 |
| Pad 4 | Play string 4 | Note 55, channel 4 |
| Pad 5 | Play string 5 | Note 60, channel 5 |
| Pad 6 | Load preset 1 | Program 1, channel 1 |
| Pad 7 | Load preset 2 | Program 2, channel 1 |
| Pad 8 | Load preset 3 | Program 3, channel 1 |
| Touchpad X | Cutoff | CC 117, channel 6 |
| Touchpad Y | Motion | CC 118, channel 6 |
| Touchpad as pitch / mod | Bow, or what MOD picks | CC 1, channel 1 |
| Touch scale | Play the chosen string | Notes, channel 6 |
| Touch scale, up and down | Tone | CC 74, channel 6 |
| SUSTAIN | Sustain | CC 64, channel 6 |

## nanoKEY Studio, scene 3: RadioScan

| Control | Does | Sends |
|---|---|---|
| Keys | Voice A pitch | Notes, channel 1 |
| Knob 1 | Morph A to B | CC 26, channel 1 |
| Knob 2 | Voice A size | CC 16, channel 1 |
| Knob 3 | Voice A texture | CC 17, channel 1 |
| Knob 4 | Voice B size | CC 104, channel 1 |
| Knob 5 | Voice B texture | CC 105, channel 1 |
| Knob 6 | Echo | CC 90, channel 1 |
| Knob 7 | Space | CC 114, channel 1 |
| Knob 8 | Energy (middle: as they are) | CC 92, channel 1 |
| Pad 1 | Recall scene 1 | Program 1, channel 1 |
| Pad 2 | Recall scene 2 | Program 2, channel 1 |
| Pad 3 | Recall scene 3 | Program 3, channel 1 |
| Pad 4 | Recall scene 4 | Program 4, channel 1 |
| Pad 5 | Recall scene 5 | Program 5, channel 1 |
| Pad 6 | Recall scene 6 | Program 6, channel 1 |
| Pad 7 | Recall scene 7 | Program 7, channel 1 |
| Pad 8 | Recall scene 8 | Program 8, channel 1 |
| Touchpad X | Filter | CC 27, channel 1 |
| Touchpad Y | Resonance | CC 28, channel 1 |
| Touchpad as pitch / mod | Scene morph | CC 1, channel 1 |
| Touch scale | Voice B pitch | Notes, channel 2 |
| Touch scale, up and down | Voice B texture | CC 105, channel 2 |
| SUSTAIN | Voice A rhythm (on/off) | CC 3, channel 1 |

## nanoKEY Studio, scene 4: HI5

| Control | Does | Sends |
|---|---|---|
| Keys | Play the drums (PLAY page: every key) | Notes, channel 1 |
| Knob 1 | Choose the voice | CC 2, channel 1 |
| Knob 2 | Tune (hat: sample) | CC 14, channel 1 |
| Knob 3 | Index (hat: loop) | CC 16, channel 1 |
| Knob 4 | Decay | CC 17, channel 1 |
| Knob 5 | Glitch | CC 22, channel 1 |
| Knob 6 | Voice level | CC 25, channel 1 |
| Knob 7 | Voice reverb send | CC 28, channel 1 |
| Knob 8 | Kit morph | CC 1, channel 1 |
| Pad 1 | Play the sub | Note 35, channel 10 |
| Pad 2 | Play the kick | Note 36, channel 10 |
| Pad 3 | Play the snare | Note 38, channel 10 |
| Pad 4 | Play the perc | Note 37, channel 10 |
| Pad 5 | Play the hat | Note 42, channel 10 |
| Pad 6 | Load pattern A | Program 1, channel 1 |
| Pad 7 | Load pattern B | Program 2, channel 1 |
| Pad 8 | Load pattern C | Program 3, channel 1 |
| Touchpad X | Noise (sub: drive, hat: drift) | CC 20, channel 1 |
| Touchpad Y | Feedback (hat: tone) | CC 19, channel 1 |
| Touchpad as pitch / mod | Kit morph | CC 1, channel 1 |
| Touch scale | Play the drums | Notes, channel 1 |
| SUSTAIN | Fill, while held | CC 69, channel 1 |

## nanoKEY Studio, scene 5: Quartet 2

| Control | Does | Sends |
|---|---|---|
| Keys | Play the SP-1s | Notes, channel 1 |
| Knob 1 | Macro 1, brighten | CC 14, channel 1 |
| Knob 2 | Macro 2, roughen | CC 15, channel 1 |
| Knob 3 | Macro 3, loosen | CC 16, channel 1 |
| Knob 4 | Macro 4, sink | CC 17, channel 1 |
| Knob 5 | Fold | CC 18, channel 1 |
| Knob 6 | FM | CC 19, channel 1 |
| Knob 7 | Cutoff | CC 20, channel 1 |
| Knob 8 | Resonance | CC 21, channel 1 |
| Pad 1 | Chord: C | Note 48, channel 1 |
| Pad 2 | Chord: Dm | Note 50, channel 1 |
| Pad 3 | Chord: Em | Note 52, channel 1 |
| Pad 4 | Chord: F | Note 53, channel 1 |
| Pad 5 | Chord: G | Note 55, channel 1 |
| Pad 6 | Chord: Am | Note 57, channel 1 |
| Pad 7 | Chord: B flat | Note 46, channel 1 |
| Pad 8 | Chord: C add 9 | Note 48, channel 1 |
| Touchpad X | Across | CC 22, channel 1 |
| Touchpad Y | Up | CC 23, channel 1 |
| Touchpad as pitch / mod | Macro 1 | CC 1, channel 1 |
| Touch scale | Play the SP-1s | Notes, channel 1 |
| SUSTAIN | Sustain | CC 64, channel 1 |

## nanoKEY Studio, scene 6: Jaffe 2

| Control | Does | Sends |
|---|---|---|
| Keys | Play the chosen string | Notes, channel 6 |
| Knob 1 | Bow of the chosen string | CC 17, channel 6 |
| Knob 2 | Decay of the chosen string | CC 18, channel 6 |
| Knob 3 | Fold of the chosen string | CC 20, channel 6 |
| Knob 4 | Stiffness of the chosen string | CC 21, channel 6 |
| Knob 5 | Position of the chosen string | CC 22, channel 6 |
| Knob 6 | Buzz of the chosen string | CC 23, channel 6 |
| Knob 7 | Attack of the chosen string | CC 27, channel 6 |
| Knob 8 | Release of the chosen string | CC 28, channel 6 |
| Pad 1 | Load preset 1 | Program 1, channel 1 |
| Pad 2 | Load preset 2 | Program 2, channel 1 |
| Pad 3 | Load preset 3 | Program 3, channel 1 |
| Pad 4 | Load preset 4 | Program 4, channel 1 |
| Pad 5 | Load preset 5 | Program 5, channel 1 |
| Pad 6 | Load preset 6 | Program 6, channel 1 |
| Pad 7 | Load preset 7 | Program 7, channel 1 |
| Pad 8 | Load preset 8 | Program 8, channel 1 |
| Touchpad X | Voice of the chosen string | CC 25, channel 6 |
| Touchpad Y | Pan of the chosen string | CC 26, channel 6 |
| Touchpad as pitch / mod | Bow, or what MOD picks | CC 1, channel 1 |
| Touch scale | Play the chosen string | Notes, channel 6 |
| Touch scale, up and down | Tone | CC 74, channel 6 |
| SUSTAIN | Sustain | CC 64, channel 6 |

## nanoKEY Studio, scene 7: Radio 2

| Control | Does | Sends |
|---|---|---|
| Keys | Voice A pitch | Notes, channel 1 |
| Knob 1 | Chop | CC 75, channel 1 |
| Knob 2 | Drift | CC 76, channel 1 |
| Knob 3 | Dirt | CC 77, channel 1 |
| Knob 4 | Air | CC 78, channel 1 |
| Knob 5 | Blend | CC 79, channel 1 |
| Knob 6 | FM | CC 29, channel 1 |
| Knob 7 | Ring mod | CC 30, channel 1 |
| Knob 8 | Converse | CC 31, channel 1 |
| Pad 1 | Recall scene 1 | Program 1, channel 1 |
| Pad 2 | Recall scene 2 | Program 2, channel 1 |
| Pad 3 | Recall scene 3 | Program 3, channel 1 |
| Pad 4 | Recall scene 4 | Program 4, channel 1 |
| Pad 5 | Recall scene 5 | Program 5, channel 1 |
| Pad 6 | Recall scene 6 | Program 6, channel 1 |
| Pad 7 | Recall scene 7 | Program 7, channel 1 |
| Pad 8 | Recall scene 8 | Program 8, channel 1 |
| Touchpad X | Fold | CC 88, channel 1 |
| Touchpad Y | Crush | CC 89, channel 1 |
| Touchpad as pitch / mod | Scene morph | CC 1, channel 1 |
| Touch scale | Voice B pitch | Notes, channel 2 |
| Touch scale, up and down | Voice B texture | CC 105, channel 2 |
| SUSTAIN | Voice A rhythm (on/off) | CC 3, channel 1 |

## nanoKEY Studio, scene 8: HI5 2

| Control | Does | Sends |
|---|---|---|
| Keys | Play the drums (PLAY page: every key) | Notes, channel 1 |
| Knob 1 | Algorithm (hat: resonance) | CC 23, channel 1 |
| Knob 2 | Second ratio (hat: shine) | CC 24, channel 1 |
| Knob 3 | Stutter | CC 21, channel 1 |
| Knob 4 | Hit steps | CC 103, channel 1 |
| Knob 5 | Hits | CC 104, channel 1 |
| Knob 6 | Rotate the hits | CC 105, channel 1 |
| Knob 7 | Reverb tone | CC 90, channel 1 |
| Knob 8 | BPM | CC 85, channel 1 |
| Pad 1 | Load kit 1 | Program 9, channel 1 |
| Pad 2 | Load kit 2 | Program 10, channel 1 |
| Pad 3 | Load kit 3 | Program 11, channel 1 |
| Pad 4 | Load kit 4 | Program 12, channel 1 |
| Pad 5 | Load kit 5 | Program 13, channel 1 |
| Pad 6 | Load kit 6 | Program 14, channel 1 |
| Pad 7 | Load kit 7 | Program 15, channel 1 |
| Pad 8 | Load kit 8 | Program 16, channel 1 |
| Touchpad X | Which voice modulates it | CC 81, channel 1 |
| Touchpad Y | How much | CC 82, channel 1 |
| Touchpad as pitch / mod | Kit morph | CC 1, channel 1 |
| Touch scale | Play the drums | Notes, channel 1 |
| SUSTAIN | Fill, while held | CC 69, channel 1 |
