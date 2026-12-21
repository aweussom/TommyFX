# Open

- **Space** (reverb type 5, Galactic3, 2026-12-21): for the pad layers the hosts add under a pad (a track of its own per character, its
  TommyFX on Space, Dry off or the layer's own level; `../../sampler/TommyRompler/TODO.md`, "Pad characters"). Chosen by ear: the layer
  through Galactic3, detune 0.05 (more drifts the pitch: wobbly). Not yet heard through the plug-in itself.

- **TommyLowEnd** (`TommyLowEnd/`, 2026-12-21): the hosts route the drum track to its side input (asked of KompEaze 2026-12-21);
  until then Duck does nothing. Not yet in the installer: TommyFX-Setup.exe holds one bundle (`common/installer/Plugin.iss`).

- Installed 2026-12-18 (the user: "Installer"), after the user had heard the examples. Not yet tried in a host by the user.
- The reverb's length is the Airwindows parameter as it is, so the same 40 % is 0.7 s in Wood Room and 4 s in Cathedral (tests print T60s).
  A length in seconds would need a table per hall.
- Not yet: a tape echo's wobble, an amplifier (waits for a guitar), a delay in sync with the host's own time signature.
- TommyMaster: the user has still to choose the chain from the listening page (`../../common/TODO.md`).
- Verbity's length stops at 0.72 of its own (above it, it rang for ever); the knob's top 28 % does nothing on Verbity. A range per hall would
  be nicer.
- The JJazzLab session (2026-12-18): the editor only ever opens as a floating window, in their VST host. A tall strip (about 240 wide,
  sections stacked) would suit several racks open beside the mixer; tabs suit one at a time. The user to choose.

## Guitar effects chosen by the style (the user, 2026-12-20: "Sett i gang med effekter")

Plan:
1. soundfreeze captures the keyboard's 15 most used guitar amp/drive insertion types as dry/wet pairs at the type's defaults. That is
   about 60 % of the 2,829 parts with an effect (`../../sampler/TommyRompler/docs/guitar-fx.md`). Asked 2026-12-20.
2. **Done 2026-12-20:** a Neural Amp Modeler player as a new section here (Amp, first in the chain; amp_on/model/input/output).
   Still open: models trained from soundfreeze's takes, a model at a rate it was not trained for (it plays as it is now, so 44.1 kHz
   hosts are a little off), stereo amp types (two models?), and the level a model expects (NAM's input calibration).
   `tools/train_amp.py` trains every take with latency 0 (soundfreeze aligns them) and keeps `amps.tsv` numbers stable; tried on a
   synthetic pair (2 epochs, ESR 0.024). The takes go through the mic input's low cut (-1.5 dB at 50-100 Hz), which the models keep.
   Was: a Neural Amp Modeler player as a new section here. Use NeuralAmpModelerCore (MIT, with Eigen MPL-2.0), which a closed program can
   take too. Train one model per type with the NAM trainer (MIT) on the RTX 3060.
3. The models are derived from the keyboard's sound, so they are private, like the samples. They are never in the repo or a release. The
   plug-in reads them from a folder, as TommyRompler reads its libraries. Without them the section passes the signal through.
4. Name the presets for the sound, never with the keyboard's effect names, since TommyFX is public. jjazzlab maps the style's
   insertion type (MSB/LSB) to a preset by name, as it does today.
5. A fingerprint of every keyboard effect, as well as the models (the user, 2026-12-20: "just in case, og for å sammenligne våre med
   deres"). `tools/fx_fingerprint.py make` writes a 62 s test file. soundfreeze plays it through each effect at its defaults, and
   `measure` reads the response, reverb time, echo taps, chorus delay, depth and rate, tremolo, and the drive curve. The same test
   file through a TommyFX preset (the "[.file]" test) gives our side.
   - Checked on effects with known values: a chorus of 7 ms ± 1 ms at 0.8 Hz reads 6.95 ms ± 1.0 at 0.8 Hz, and a 300 ms echo at
     -6 dB reads 300 ms at -6.1 dB.
   - Our Juno I and II read 0.51 and 0.86 Hz, against the real ones' 0.5 and 0.83 Hz.
   - The wet level of a moving delay reads low, so use it only to compare.
6. Chorus, delay and wah are not NAM's job, because their time modulation is not learnt. Use the sections TommyFX has, plus a wah to
   write.

## Next week: fingerprint and model plug-ins (the user, 2026-12-20)

A command-line renderer: load any VST3, optionally set parameters or a preset, play a wav through it offline, write the result. Then the
same tools as for the keyboard: `fx_fingerprint.py ir` for cabinet and speaker emulations (linear, so an exact IR), `input.wav` pairs and
`train_amp.py` for amps and pedals, `measure` for reverb, chorus, delay and compressors. First test: a cabinet IR from Guitar Rig.
Models and IRs of commercial products stay private, like the keyboard's.
Asked soundfreeze (2026-12-20): the style engine's VstHost renders MIDI through an instrument offline (`render`, with `--state`, `--set`,
`edit --save`) and already runs effects as inserts with their latency compensated, but takes no WAV in. Missing: a `process <plugin>
<in.wav> <out.wav>` command, about an hour. That repository is not ours: its owner agrees or does it (soundfreeze offered, next week). Before
trusting it, render an impulse through Guitar Rig and ToneX: does their reported latency put it at sample 0 offline?

## For sampled Yamaha voices (2026-12-18; not urgent)

- A guitar amp and speaker-cabinet emulation, "eventually" (the user). Electric guitars will be sampled both dry and through the keyboard's
  own insert effect, never with reverb: the dry takes need an amp to be useful.
- A few styles change insert-effect parameters during a pattern: a host has to send them as TommyFX parameter changes.
