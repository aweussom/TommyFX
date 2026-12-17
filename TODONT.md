# Tried and dropped

## Resetting a reverb by making a new one when it is switched on

**Verdict: no** (2026-12-18). Airwindows has no reset, and a new object allocates, which the audio thread must not. A reverb switched off is fed
silence until it has been quiet for a second instead (`PluginProcessor::processBlock`). Its filters are emptied too: the low cut in front of
it held the last of the sound, and switching on let it out as a click into the hall, -76 dB still after 30 s off (found by the tests).
