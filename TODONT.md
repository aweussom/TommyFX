# Tried and dropped

## Resetting a reverb by making a new one when it is switched on

**Verdict: no** (2026-12-18). Airwindows has no reset, and a new object allocates, which the audio thread must not. A reverb switched off is fed
silence until it has been quiet for a second instead (`PluginProcessor::processBlock`). Its filters are emptied too: the low cut in front of
it held the last of the sound, and switching on let it out as a click into the hall, -76 dB still after 30 s off (found by the tests).

## A wah that sends everything through its band

**Verdict: no** (2026-12-18, the user, by ear on the Clavinet). Our first wah let only a resonant band (350 Hz to 2.4 kHz, peak about +13 dB)
through, with a quarter of what lay under it. It took the body away: at the same loudness 200-500 Hz fell from -4.2 to -12.9 dB of the whole.
Splitting at 200 Hz did not help (the Clavinet's body is 200-500 Hz). Chosen (D): below 400 Hz past the wah, 0.6 of what is under the band, the
band at half (+7 dB): -7.8 dB. A test holds 100 and 250 Hz within 4 dB.
