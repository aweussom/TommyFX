# TommyFX: rules

- Windows 11 and VST3 only. The panel is plain, drawn JUCE controls.
- Saved in projects, so never renamed or reordered: the parameter ids in `source/PluginProcessor.h`, the items of every list (modulation types,
  delay notes, reverb types: new ones at the end), the plug-in code `TmFx`.
- Off is off: with every section off the sound goes through bit for bit (a test). A new copy has every section off.
- A user's gesture on a section's control switches the section on (`parameterGestureChanged`); a value with no gesture (automation, a host
  setting it for a style) does not. The section is the id's prefix: `verb_length` belongs to `verb_on`. Keep that naming for new ids.
- The reverb list shows five types; Plate takes its plate from `verb_plate`. `hallOf` maps both to the seven of `fx::Reverb`.
- `engine/airwindows/` is Airwindows' code, copied as it is; the one change is in `CREDITS.md`. Settings that choose a sound go in the table in
  `source/Reverb.h`, not into their files. They all define the same global names: each is compiled with `createEffectInstance` renamed
  (`CMakeLists.txt`), and the classes are made only through `source/Airwindows.h`.
- Their objects are large: on the heap, and made in `prepareToPlay`, never on the audio thread. A change of reverb type uses the instance made
  for it, which glides in over 50 ms; one left behind, or switched off, is fed silence until it is quiet, so it starts empty.
- A section switched on or off fades over 20 ms; one switched on starts empty. A test looks for clicks.
- Nothing is allocated, locked or printed on the audio thread.
- `source/Eq.h` is for TommyMaster too (`../../common/TODO.md`).
- **The amp** (`source/Amp.*`, NAM's core, MIT) plays first. Its models are the user's, never in the repository or a release: the
  keyboard's amps modelled from soundfreeze's recordings stay private like its samples (the user, 2026-12-20). `amp_model` is a number
  from `amps.tsv` in the Amps folder, not a list. NAM's sources are linked as objects, not a library: each model type registers itself
  in a static initializer, which the linker otherwise drops ("No config parser registered for architecture: WaveNet").
- A model does not give silence for silence, so the random sequences, which look for silence, leave the amp out; its own test checks
  that after off and on it plays as a model that never played. Switched off, it is fed silence for 0.5 s so it holds nothing.
- The tests open no sound card: `common/build.ps1 effects/TommyFX -Test`.
- `docs/TommyFX-parameters.tsv` is shipped in the bundle (`Contents/Resources`): JJazzLab builds its own rack from it, stores the ids and
  addresses the host by display name. A test checks it is the plug-in's own; after a change, write it again with `Tests.exe "[.params]"`.
  Its 7th column is the longest tail a section can give, for its on-switch; its 8th says `meter` for a value the plug-in sets and the host
  only shows. The host's 42nd parameter, Bypass, is JUCE's and not in it.
- `page` ("Page", the tab names) is the window's, not the sound's: a host sets it to ask for a tab, the panel sets it to the tab shown.
  Not automatable, not in `ids::all`, so never in a preset; stripped from the saved state; left out of the parameter table. Without an
  asking, the window opens on the tab left open, or on the first section that is on when that one is off.
- The panel is a tall, narrow strip (the user, 2026-12-18): tabs standing down the left, their names on their side, two columns of
  controls, the output below.
- Parameter ids name their section before the first underscore (`eq_`, `comp_`, `mod_`, `delay_`, `verb_`, `limit_`, `amp_`) and the section's switch is
  `<section>_on`: JJazzLab folds a section that is off by these two rules (2026-12-18). A new parameter keeps them.
- Nothing old may come back: what a section, a hall or a line held before is never heard again when it is taken up (the user heard "a
  slightly dull piano note", 2026-12-18). Two tests: "Nothing old comes back" (the cases found) and its random sequences, which
  try hundreds of orders of switching and bypassing; a new section or kind of switch goes into both.
- Factory presets (`source/Presets.h`) are the host's programs: their numbers and names are stored by songs, so never renumbered or
  renamed, new ones at the end. A preset sets every control; what it does not name goes back to its default. `docs/TommyFX-presets.tsv`
  is shipped beside the parameter table and checked by the same test. `setCurrentProgram` with the program already in force changes
  nothing (a restored project keeps its own values); the panel's `chooseFactory` always sets it.
- The user's presets are XML files in `%APPDATA%/TommyFX/Presets`, values in the controls' own units. Tests use `folderForTests`.
- The "Save preset" window is the panel's own (`asking_`, not deleted for us, so that a closing panel can take it away). Its
  callback must `reset()` it: JUCE ends the modal state of a window it does not delete, and leaves it on the screen, dead
  (found by the user 2026-12-25; a test presses Cancel and Save).
- The limiter (`source/Limiter.h`, the user's own code) is last, after the output, and its ceiling holds for every sample (a test). It is
  the only latency: told to the host only while it is on (JJazzLab's master, 2026-12-19), changed on the message thread. Off, it is not
  even late.
- `limit_reduction` is a meter, not a control (the user wanted to see the limiter work, 2026-12-19): the limiter's reduction in dB, up at
  once and down 20 dB a second, set by the plug-in after each block. VST3 read-only (JUCE's gain-reduction meter category), not
  automatable, not in `ids::all`, so never in a preset; stripped from the saved state; its moving is not a change of the preset (a test).
  The panel draws it as a thin bar beside the ceiling.
- NAM's model types register themselves in static initializers: the NAM objects go straight into every binary that loads a model
  (Tests and TommyFX_VST3), never only through a static library, or the linker drops the unreferenced ones. A test passing proves
  nothing for the plug-in here: check the VST3 itself (`grep -a "SlimmableContainer: 'submodels'"` in the .vst3 finds the
  container). Every model from the trainer (0.7, SlimmableContainer) failed in the plug-in until 2026-12-21. `TOMMYFX_LOG=1`
  writes what the amp loads to %TEMP%\TommyFX.log.
