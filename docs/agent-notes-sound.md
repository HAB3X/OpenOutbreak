# Agent notes: sound (branch sound, worktree ~/Documents/bh-sound)

Items 22, 64, 65 (owner's split 2026-12-08; sound2 has 107, 123, 192). The buses and the output device (107's content) were built
here first because the cues and the speech need them.

## Done so far
- The runtime's buses (ps2/sound.h SoundBus: Music, Effects, Voice, Ui; gains 0..1, 1 leaves the game's mix bit for bit):
  - SPU2 voices: each voice has a bus (Spu2::SetVoiceBus), set by modhsyn when it keys the voice on from its port's bus
    (Hsyn::SetPortBus); the game's bank slots map as src/tsnd.cpp PortBus says (0 menu sounds, 4-7 and 12 voices, rest effects).
  - ADX streams: each stream's channels are taps of PSMMIX; the tap has a bus (SoundSetStreamBus: stream 0 Music, 1 Effects, 2 Voice,
    as the game makes them, options.c). Gain is applied per sample in MixTap.
  - A meter per bus (SoundBusMeter) and PS2_AUDIO_LEVELS=1 logs each bus's peak and level every second ("audio: voice peak .. level ..").
- Output device: runtime SoundDevices / SoundSetDevice (SDL3), a row "Output device" in the runtime's Sound page, saved as audio_device.
- Rows in the Audio tab (src/sound_mix.cpp): Voice volume, Menu sounds (0 to 10, square law like the master; 10 is the game's mix).
- Speech (65): runtime ps2/speech.h (macOS AVSpeechSynthesizer; elsewhere unavailable, rows hidden), src/narrator.cpp: "Read menus
  aloud" (the item under the menu's cursor, via Pointer::Focus, and our settings screen's rows), "Read text aloud" (strings the
  game draws outside the menu's items, as they appear), "Speech speed". With --mute each line is logged "speech: ...".

## Checked
(see below as runs are made)

## Item 22: the mix against PCSX2 (a source comparison, NOT a recording comparison)
No real-console recording and no PCSX2 are on this Mac, so nothing was compared by ear or by recorded samples. What was done: the
runtime's SPU2 (runtime/src/sound/spu2.cpp) was read against PCSX2's SPU2 source (Mixer.cpp, Reverb.cpp, ADSR.cpp; read only, nothing
copied). Same: the per-sample order (core inputs, voices, core mix with its gates, core 0's output into core 1's external input, master
volumes, clamps); the reverb (processed at 24 kHz on alternate samples, the 39-tap halfband filters down and up, same-side and
different-side IIR, four combs, two all-pass filters, ESA..EEA wrap, the IRQ check, writes only while effects are enabled); the ADSR
and volume-sweep formulas. No difference was found. A listening or recording comparison by the owner is still open.

## Checked (File 1, headless and muted, tools/sound_check.py, 88 s of sound from boot to the bar)
Default levels: music 35 s sounding, voice 47, movies 22, ambience 35, menu 2; effects, weapons and enemies silent in that stretch.
With Voice volume 0 and Menu sounds 0 (same input, the game runs the same): voice and menu 0 s sounding; music, movies and ambience
unchanged (mean level 1611, 1437/1441, 1103/1104). So a bus's row changes only its own bus. Movie sound is carried by the game's own
streams; the IPU's picture decoding marks a movie as playing and the streams then play on the Movies bus (title movies show up there).
Speech (both games): "Read menus aloud" logs the highlighted menu item; "Read text aloud" logs the dialogue and notices (typed-out text
is held until it stops growing).
Not separable: footsteps and the player's own movement sounds; NPC voices from enemy voices (both bank slot 12).
Still to check by ear (owner): everything audible.

## Pictures (2026-12-08)
Made with tools/ui_preview.py (a drawing of the native screens from the game's real rows): ~/Documents/OpenOutbreak-review/audio-buses/ (both games, options and pause,
three scroll positions) and speech-and-cues/. They show every volume as a bar with its value and the Speech and Cues rows fitting their boxes. Looked at: File 1's three
options pictures and pause picture, File 2's last scroll position. Not yet: an in-game picture from a running game (tools/sound_pictures.py is untested).
