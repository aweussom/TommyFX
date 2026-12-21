# TommyLowEnd: rules

- Windows 11 and VST3 only. Plain JUCE controls (`../../../common/CLAUDE.md`); TommyFX's rules (`../CLAUDE.md`) hold too.
- Parameter ids, names and their order are saved in projects and read by hosts (`docs/TommyLowEnd-parameters.tsv`): never renamed or
  reordered, new ones at the end. A section is the id up to the first underscore, its switch `<section>_on`.
- The side input **Drums** is optional: without it the ducker does nothing and the bass goes through it sample for sample (a test).
  A mono bass with drums is refused: its second side is made in the channel the drums come in on.
- PurestSquish acts on a note's pluck, not on a held tone: test it with plucked notes (a held tone at two levels came out 11.9 dB
  apart for 12 in). Its level loss is set back by the power in and out over 2 s.
- The ducker splits the bass Linkwitz-Riley (in and out in phase): "the bass less its low-pass" turned the low end down far less than
  the depth, for the low-pass turns the phase.
- Audio thread: nothing allocated, locked or printed.
- `-Test` builds and runs the tests; `Tests "[.file]"` puts a bass (and drums) through it, `Tests "[.snapshot]"` draws the panel.
