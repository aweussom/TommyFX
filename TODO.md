# Open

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
2. A Neural Amp Modeler player as a new section here. Use NeuralAmpModelerCore (MIT, with Eigen MPL-2.0), which a closed program can
   take too. Train one model per type with the NAM trainer (MIT) on the RTX 3060.
3. The models are derived from the keyboard's sound, so they are private, like the samples. They are never in the repo or a release. The
   plug-in reads them from a folder, as TommyRompler reads its libraries. Without them the section passes the signal through.
4. Name the presets for the sound, never with the keyboard's effect names, since TommyFX is public. jjazzlab maps the style's
   insertion type (MSB/LSB) to a preset by name, as it does today.
5. Chorus, delay and wah are not NAM's job, because their time modulation is not learnt. Use the sections TommyFX has, plus a wah to
   write.

## For sampled Yamaha voices (2026-12-18; not urgent)

- A guitar amp and speaker-cabinet emulation, "eventually" (the user). Electric guitars will be sampled both dry and through the keyboard's
  own insert effect, never with reverb: the dry takes need an amp to be useful.
- A few styles change insert-effect parameters during a pattern: a host has to send them as TommyFX parameter changes.
