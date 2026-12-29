# TommyFX

**[Download TommyFX for Windows (TommyFX-Setup.exe, 4 MB)](https://github.com/aweussom/TommyFX/releases/latest/download/TommyFX-Setup.exe)**,
or [all the Tommy instruments at once](https://github.com/aweussom/TommyCommon/releases/latest/download/TommyInstruments-Setup.exe) (a small installer that lets you tick the ones you want and fetches them).
Windows 10 or 11, 64-bit; it installs the VST3 plug-in where every host looks for it. Windows may say the installer is from an
unknown publisher (it is not code-signed): click *More info*, then *Run anyway*. Uninstall it under *Settings > Apps*.

Effects for one track as a VST3 for Windows 11: equalizer, compressor, modulation, delay and reverb, in that order, then the output
and a brickwall limiter. GPL-3.0-or-later.
The reverbs and the compressor are Airwindows' (MIT), except the Web Audio reverb (JUCE's convolution, after Chromium's), all built in, so there is nothing else to install.

| Section | What |
|---|---|
| Equalizer | low cut, low shelf, a bell (around 3 kHz it is presence) and a high shelf |
| Compressor | Airwindows ButterComp2: amount, and mix for parallel compression |
| Modulation | chorus, flanger, phaser, tremolo, auto-pan (in time with the song, or a free rate), a wah that opens with the level; and the famous choruses: Juno I, II and I+II, Dimension (Depth picks its button 1-4), Ensemble, which move as the hardware did (Rate and Feedback do nothing for them) |
| Delay | a note value at the song's tempo (from the host; 120 bpm without one) or milliseconds; each repeat darker; ping-pong |
| Reverb | Cathedral, Guitar Hall, Verbity, Wood Room, Plate or Space, and for Plate: short (Plate A), soft and dark (240) or big (140); Web Audio, a convolution reverb with a generated impulse or your own WAVs from `%APPDATA%\TommyFX\Reverbs` (the Impulse list); length, pre-delay, tone, low cut, level. Space is a huge ambient reverb (Galactic3), 9 to 50 s, for a pad layer under a pad |
| Limiter | last of all, under the output: no sample goes above the ceiling (-12 to 0 dB, -1 to begin with). For a master or a hot track |
| Amp | first of all: a guitar amp, pedal or cabinet as a [Neural Amp Modeler](https://github.com/sdatkinson/neural-amp-modeler) model of your own (below); input and output level |

**What it is for.** It was made for playing along with the styles of the most famous arranger keyboard (and of its older siblings) in a fork of
[JJazzLab](https://github.com/jjazzboss/JJazzLab): one copy on every track, set from the style's own effect settings, in place of a synthesizer's shared chorus and reverb.
The table of its parameters is in the plug-in (`Contents/Resources/TommyFX-parameters.tsv`), so a host can set it by name. It is an ordinary VST3 effect, though, and plays in any host, for anything.

- Every section is off in a new copy, and then the sound goes through untouched, bit for bit.
- **Presets**, the button at the top: 16 from the factory (Dry, Room, Hall, Plate Short, Plate Long, E-Piano Chorus, E-Piano Tremolo,
  E-Piano Auto-pan, Clav Wah, Guitar Slapback, Guitar Ping-Pong 1/4, Vocal, Bass, Juno Chorus, Dimension, String Ensemble), also as the host's program list, and your own, saved in
  `%APPDATA%\TommyFX\Presets` and shared by every host and project. A star after the name: a control has moved since. The list with
  every value is in the plug-in, `Contents/Resources/TommyFX-presets.tsv`.
- **Take hold of a control and its section switches on.** Automation and settings a host makes on its own (a style, say) do not: they switch
  on what they want themselves.
- **Delay** and **reverb** add to the sound; their **Level** is how loud the echoes or the hall are, and the sound itself stays. Put TommyFX on
  the track itself, not on a send.
- **The reverb's low cut** starts at 200 Hz, so a bass drum stays out of the hall.
- The seven halls are evened out to about the same loudness at the same Level (within 1.5 dB at 40 % length).
- **The parametric EQ** (tabs PEQ 1-2 and PEQ 3-4, one switch, off by default): four bands, each with frequency (20 Hz to 20 kHz), gain
  (±18 dB) and Q; bands 1 and 4 a shelf or a bell. It plays after the first EQ, for what that one cannot reach (a bass's 120-150 Hz).
- **Dry** (beside Output, on by default): off on an effect bus that tracks send to, so only the delay's echoes and the reverb's hall
  come out, not the sound itself a second time. With delay and reverb both off, nothing comes out.
- **The limiter** looks 1.5 ms ahead, so it brings the level down before a peak instead of on it, and lets it back up over 0.1 s.
  While it is on the sound comes 1.5 ms late, and the host is told so; off, nothing is late. It limits the samples, not the peaks
  between them: -1 dB leaves room for those. Alone it takes about 0.1 % of one core.
  The thin bar beside Ceiling shows how much it turns the sound down (full at 12 dB); a host can read the same as
  `limit_reduction`, a read-only meter that is never saved.

- **The amp** plays models you have, not ones that come with TommyFX: put `.nam` files (or `.wav` cabinet impulse responses) in
  `%APPDATA%\TommyFX\Amps` with a list, `amps.tsv`, a line each: a number, a tab, a name, a tab, the file name. The number is what a
  project or preset stores, so keep a number for its model. NAM models can be trained from a recording of any amp
  ([how](https://neural-amp-modeler.readthedocs.io)). It is mono: the two sides are mixed and come out of the model on both. Without a
  model the sound goes through. A standard NAM model takes about 11 % of one core; lighter ones less.

  `docs/amps.tsv` is the list for our own models (not included: they are trained from a keyboard we may not share), and
  `docs/amp-map.tsv` says which model stands for which of an arranger keyboard's insertion effect types (MSB/LSB), with a model for
  some types' drive settings. A host can read it from the Amps folder to put the amp on a part whose style asks for that effect;
  its first nine columns keep their order.

Load, everything on: 1.4 to 1.9 % of one core (Ryzen 9 5950X, 48 kHz, blocks of 256, 2026-12-18).

## TommyLowEnd

A second plug-in in this repository, `TommyLowEnd/`: for a bass track, its low end shaped (a shelf and a bell), evened out (Airwindows
PurestSquish) and ducked under the kick drum, which it hears from the drum track on its side input. See `TommyLowEnd/README.md`.

## Installing

The plug-in is the folder `TommyFX.vst3`, with everything inside. `build.ps1 <folder> -Install` copies it to
`%LOCALAPPDATA%\Programs\Common\VST3`. For another PC, copy the whole folder to the same place there.

## Building

The folder belongs in `instruments/effects/`, beside `instruments/common`, whose build script, look and fonts it uses. From `instruments/`:

```
pwsh -File common\build.ps1 effects\TommyFX -Test
```

`source/` is ours: `Eq.h`, `Modulation.h`, `Delay.h`, `Reverb.h` and the plug-in. `engine/airwindows/` is Airwindows' code, `engine/shim/` the
stand-in for the VST 2 header it is written against. `build\Tests.exe "[.cpu]"` measures the load, `"[.snapshot]"` draws the panel (`TOMMY_OUT`),
`"[.file]"` sends a WAV through it.

Open work: `TODO.md`. Tried and dropped: `TODONT.md`. Credits: `CREDITS.md`.

## Privacy policy

This program will not transfer any information to other networked systems unless specifically requested by the
user or the person installing or operating it.
