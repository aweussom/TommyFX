# TommyLowEnd

A VST3 effect for Windows 11, for a bass track: its low end shaped, evened out, and making room for the kick drum.

- **Shape**: a low shelf (60 Hz, -3 dB) and a bell (130 Hz, +2 dB): less boom, more note.
- **Squish**: [Airwindows](https://github.com/airwindows/airwindows) PurestSquish, a clean compressor that evens out the notes. Drive
  brings a quiet bass up to where it works and down again after; its level is set back over a couple of seconds, so it is evener, not
  quieter.
- **Duck**: the bass's low end (under 150 Hz) goes down 6 dB while the kick drum sounds, and comes back after. Route the drum track to
  the plug-in's side input, **Drums**. The kick is measured against the strongest of the last seconds, so the drums' level does not
  matter. Without drums on that input it does nothing. Above the split the bass is never touched.

The defaults are what a listening test chose for a band's bass (2026-12-21): from nine versions of a song, this one.

## Parameters

`docs/TommyLowEnd-parameters.tsv`, also in the bundle (`Contents/Resources`): id, name, range, default. Ids and names never change; new
ones come last. `duck_reduction` is a meter: what the ducker takes now, read-only.

## Building

    pwsh -File ..\..\..\common\build.ps1 effects\TommyFX\TommyLowEnd -Test

## Licence

Part of TommyFX's repository: GPL-3.0-or-later (`../LICENSE`). PurestSquish: MIT (`../engine/airwindows/LICENSE`). See `../CREDITS.md`.
