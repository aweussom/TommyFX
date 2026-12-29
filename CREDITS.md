# TommyFX: credits and licences

TommyFX as a whole is under the GNU General Public License, version 3 or later (`LICENSE`). The files keep their own notices.

- **Reverbs and compressor** (`engine/airwindows/`): [Airwindows](https://github.com/airwindows/airwindows) by Chris Johnson, MIT
  (`engine/airwindows/LICENSE`), commit `6d87013`: kCathedral5, kGuitarHall2, Verbity2, kPlate140, kPlate240, kPlateA, kWoodRoom, ButterComp2 and Galactic3,
  their WinVST sources. Unchanged, except in `ButterComp2Proc.cpp`: its two noise counters are `thread_local`, so two copies of the plug-in on
  two threads do not share them. **TommyLowEnd** (`TommyLowEnd/`) uses PurestSquish from the same commit, unchanged.
- **Amp**: [NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore) by Steven Atkinson, MIT, commit `98e6836`, fetched
  while building; with [Eigen](https://eigen.tuxfamily.org) (MPL-2.0) and [nlohmann/json](https://github.com/nlohmann/json) (MIT). No model
  comes with TommyFX; the tests use NAM's own example model.
- **Equalizer, modulation, delay, the shim and the plug-in**: ours. The filters are Robert Bristow-Johnson's (Audio EQ Cookbook).
- **The famous choruses** are our code from published measurements: the Juno-60's rates and delays from Andy Harman's
  [Juno60 analysis](https://github.com/pendragon-andyh/Juno60/tree/master/Chorus) (MIT); the Dimension D's buttons and its mix from
  [Florian Anwander's survey of Roland's choruses](https://florian-anwander.de/roland_string_choruses/). Roland, Juno and Dimension D are
  Roland's names, used only to say what is imitated.
- Look: [ToneWerk](https://github.com/Michi71/ToneWerk) by Michi71 (GPL-3.0-or-later). Framework: [JUCE](https://juce.com) (AGPLv3). Font:
  [Inter](https://github.com/rsms/inter) by Rasmus Andersson (SIL Open Font License 1.1).

## Web Audio (branch webaudio, for comparison)

From Chromium (BSD 3-clause, Copyright (C) 2010-2011 Google Inc.), third_party/blink/renderer/platform/audio: the level normalisation of reverb.cc (source/WebConvolver.h); the convolution itself is JUCE's.
