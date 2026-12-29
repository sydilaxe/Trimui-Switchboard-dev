# Templates for the nanoKONTROL Studio and nanoKEY Studio

A folder for each app. Each unit holds one bank at a time (5 scenes in the nanoKONTROL, 8 in the nanoKEY), so load the bank of the app you are going to play.

- **nanoKONTROL**: five scenes, for playing it alone or with the nanoKEY.
- **nanoKEY alone**: eight scenes that cover the app by themselves.
- **nanoKEY with nanoKONTROL**: eight others, for when the nanoKONTROL chooses voices and mixes.

On the nanoKEY the keys play the sound in every scene; the knobs, the touchpad and the pads change. Files ending `_set` are for Korg's editor. `store all.syx` replaces every scene in the unit. `brick/` goes into the Switchboard package. Made by `tools/nano_presets.py` from the apps' own MIDI charts.

Buttons that switch on and off keep their state in the unit, so after a scene change or a loaded preset the first press may do nothing. Play and stop are not here (the apps start on MIDI Start, which these units don't send), and the jog wheel is off.
