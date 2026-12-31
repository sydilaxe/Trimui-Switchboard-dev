# Switchboard 0.3.1
Manages MIDI devices from a TrimUI Brick, Hammer or Brick Pro on MustardOS: routes, patches, songs, device settings and service files. **Not yet run on a Brick or with a real synth.**

| Page (L1 / R1) | |
|---|---|
| **ROUTES** | A grid, every connected port down the side and along the top: A joins two, X opens the details (a hollow square has some), Y opens its effects, B shows the same as a list. Any port to any other: message types, channel, transpose, split, and shaping (breath as aftertouch to CC 11, say). A route that goes in a circle turns itself off |
| **PATCHES** | Send, catch from a synth, add to a song. `import/` is read at start |
| **SONGS** | Set routes, send a program change, press X: that program change now brings this back, on the bar or at once, with its patches |
| **PORTS** | What is on each port (its profile). X: the device's own settings (SELECT there saves them as a setup). Y: let a computer on the same Wi-Fi in |
| **SETUPS** | All routes, ports and songs kept under a name (`setups/`). Loading one keeps the present state as *Before loading* first |
| **MONITOR** | What goes in and out. START anywhere is panic |

**Computer.** Either open `Switchboard Editor.html` in Chrome or Edge and choose the Switchboard folder on the SD card, or press Y on PORTS and open the address shown. Over Wi-Fi, MIDI goes out of the Brick. It asks for the code on the Brick's screen. The connection is not encrypted: use it on your own network.

**On a Mac without the Brick.** Open the same page in Chrome or Edge, press *SysEx files* and *Connect MIDI*: play, record and save any .syx file for any device. Files are read, never changed, and the folder can be opened again next time. Safari has no Web MIDI.

**Effects on a route.** Up to three, one after the other, in any order:

| | |
|---|---|
| **chord** | One key plays a chord: a fixed one, one built in a key and scale, or one you hold and it learns. Voicing, strum |
| **scale** | Keeps notes in a scale (moves the others, or leaves them out), with a harmony so many scale steps away |
| **arpeggio** | Order, rate, octaves, length, swing, latch |
| **delay** | Echoes in time: repeats, fade, each one higher or lower |
| **LFO** | Moves a CC, pressure or bend in time, also on synths that take it as SysEx |
| **chance** | Drops notes, varies velocity and timing, jumps octaves |
| **remix** | Cuts the bar up and puts it together anew, as Yamaha's RS7000 did (below) |

They follow the first MIDI clock that comes in, with the bar from Start, or else *Tempo for effects*. Settings turn as it plays. They work on one-channel notes: leave them off for MPE. Ideas from [MIDIpal](https://github.com/pichenettes/midipal) by Emilie Gillet.

**Remix.** X in a route's details opens it. LEFT/RIGHT is TYPE (where the bar is cut), UP/DOWN is VARIATION (normal, reverse, roll, break, pitch, 16 of each), A plays the remix, B goes back to the loop at once and in time, Y deals another one, R1 remixes only while held. What comes in is written down all the time, also while a remix plays in its place, so it works on a sequencer's loop and on live playing alike: a remix is made from what came one *Loop* ago (1 to 8 bars of 4/4), or from *the last bars, held*. After Start it listens for one loop first. X turns on what the RS7000 didn't have: backwards, stutter, shuffle, speed, jungle (TYPE: how wild), rush, and L1 for a new one every so many bars. On the RS7000, reverse and pitch worked on samples: here reverse makes notes twice as long, as it did with MIDI, and pitch transposes them (on a drum kit: other drums).

The remix is a module by itself, `src/loopremix` (three files of plain C, nothing of Switchboard in them), for other apps too: see `loopremix.h`.

**RK-006.** Its settings page sets every output (MIDI, clock, run-stop, gate, trigger or CV; pulses per beat; shift in ms), soft thru, routing, note sharing and control numbers. SELECT saves the whole setup as a patch, so a song can send it; the last lines load its own presets or keep the present state in one of its two user presets. CV isn't offered on outputs 5, 7 and 10, which can't do it. Written from Retrokits' manual for firmware 2.2.

**nanoKONTROL Studio, nanoKEY Studio.** *Edit a scene* in the computer editor reads, changes and stores their scenes, and *Import patches* takes files from Korg's editor. Templates for SP-1 Quartet, Jaffedrone, RadioScan, HI5 and TrimFX come with it, a bank of scenes for each app: see [presets/README.md](presets/README.md). A scene sent from PATCHES is only tried out; *Store* on the settings page keeps it. The service files ending *all 5* or *all 8* replace every scene in the unit. Layout from github.com/miklosaubert/nanook and github.com/soyersoyer/sysex-controls.

**Service files** (`service/<device>/`: settings, calibration, tests, firmware). Sent only after a question, message by message, with everything else kept off that port. A Brick under 30 % battery refuses. Files go exactly as they came, but Switchboard can't tell whether one is right for your unit: follow the maker's order and steps.

**Profiles** (`profiles/*.txt`) are Hapax instrument definitions; lines starting `#SB` are Switchboard's and are comments to the Hapax. Installing a new version replaces the profiles that come with it: keep changed ones under another name.

**Updates.** A few seconds after it starts, with Wi-Fi on, Switchboard asks GitHub whether there is a newer release (five times at most, a minute apart). If there is, a box offers it: A gets it while you go on playing, B leaves it for the next start. When it is in, A starts it, or it starts the next time you open the app. A download that breaks off or is damaged changes nothing. Your settings, setups, imports and patches stay, and patches you deleted stay deleted; the profiles that come with it are replaced. `launch.sh` is replaced too, with anything you changed in it. To stop the looking, add `export SW_UPDATE=0` to `launch.sh`. It needs the right date on the Brick.

To release: set the version in `src/update_app.h` and in the first line here, merge, then run the *build* workflow with `v` and that number. The package's and the folder's names must stay as they are.

Two of the same device are told apart by the order they appear, not by socket. Install: copy `Switchboard-mustardos.muxapp` to `ARCHIVE` on SD1, then Applications > Archive Manager. Build: `pip install ziglang`, `make package`; tests in `tests/`.
GPL-3.0-or-later. HTTPS by Mbed TLS (Apache-2.0). Profiles made from github.com/pencilresearch/midi are CC BY-SA 4.0. brickio's midi.c is changed: 48 ports, 64 KB of waiting output.
