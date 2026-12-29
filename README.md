# Switchboard 0.1
Manages MIDI devices from a TrimUI Brick, Hammer or Brick Pro on MustardOS: routes, patches, songs, device settings and service files. **Not yet run on a Brick or with a real synth.**

| Page (L1 / R1) | |
|---|---|
| **ROUTES** | Any port to any other: message types, channel, transpose, split, and shaping (breath as aftertouch to CC 11, say). A route that goes in a circle turns itself off |
| **PATCHES** | Send, catch from a synth, add to a song. `import/` is read at start |
| **SONGS** | Set routes, send a program change, press X: that program change now brings this back, on the bar or at once, with its patches |
| **PORTS** | What is on each port (its profile). X: the device's own settings. Y: let a computer on the same Wi-Fi in |
| **MONITOR** | What goes in and out. START anywhere is panic |

**Computer.** Either open `Switchboard Editor.html` in Chrome or Edge and choose the Switchboard folder on the SD card, or press Y on PORTS and open the address shown. Over Wi-Fi, MIDI goes out of the Brick. It asks for the code on the Brick's screen. The connection is not encrypted: use it on your own network.

**Service files** (`service/<device>/`: settings, calibration, tests, firmware). Sent only after a question, message by message, with everything else kept off that port. A Brick under 30 % battery refuses. Files go exactly as they came, but Switchboard can't tell whether one is right for your unit: follow the maker's order and steps.

**Profiles** (`profiles/*.txt`) are Hapax instrument definitions; lines starting `#SB` are Switchboard's and are comments to the Hapax. Installing a new version replaces the profiles that come with it: keep changed ones under another name.

Two of the same device are told apart by the order they appear, not by socket. Install: copy `Switchboard-mustardos.muxapp` to `ARCHIVE` on SD1, then Applications > Archive Manager. Build: `pip install ziglang`, `make package`; tests in `tests/`.
GPL-3.0-or-later. Profiles made from github.com/pencilresearch/midi are CC BY-SA 4.0. brickio's midi.c is changed: 48 ports, 64 KB of waiting output.
