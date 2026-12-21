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

**Update 2026-12-18:** D was too loud: on a piano track at its defaults 3.7 dB above the dry sound in rms and 4.8 dB at the peaks
(the JJazzLab session measured +5.1 and +7.6 on the whole track). The band and what is under it now come out at 0.4 of D: 1.3 dB under the
dry sound, as the other modulations are. The part below 400 Hz is untouched, so the body stays.

## The compressor (ButterComp2) to even out a bass (2026-12-21)
Tried on KompEaze LE's bass in Wagon Wheel (RMS -29 dBFS, peaks -13), Compressor Amount 0/30/60/90. **Verdict: does not do it.**
**Why not:** the spread of the bass's 100 ms levels (p10-p90) stayed 12.0/12.2/12.5/12.4 dB; Amount only raised the level by 1-2 dB.
ButterComp2 is a gentle character compressor, not a leveller. A plain feed-forward compressor (3:1, threshold 6 dB under the loud
notes, 10/150 ms) took 3.9 dB on average where that one took none. If a bass needs evening out, it needs a compressor with a
threshold and a ratio, not this one at a higher Amount.

## TommyLowEnd: ducking on its own, or EQ on its own, for the kick and the bass (2026-12-21)
A listening test on Wagon Wheel (KompEaze LE stems): A EQ as KompEaze had it; B A plus ducking; C ducking only; D nothing; E half
EQ, ducking and a compressor. **Verdict: E**, with PurestSquish (I). **Why not the others:** the owner heard C as good but wanting a
little EQ and compression; A and B measured within 0.5 dB of each other in every band (ducking acts only during the hits).

## A compressor for TommyLowEnd: ButterComp2, Logical4, Dynamics (2026-12-21)
Measured on the half-EQ bass as the spread of its 100 ms levels (p10-p90; 12.9 dB dry). **Verdict: not these.** ButterComp2 (0.6)
13.4; Dynamics (0.3 / 0.5) 12.8 / 11.6; Logical4 (threshold 0.4 / 0.3, ratio 0.2) 12.5 / 12.3, only at ratio 0.4 11.2. **Why not:**
they hardly evened the bass out where Pop3 (0.6: 10.4), Pressure5 (0.5: 10.1) and PurestSquish (0.3: 10.6) did. Of those three the
owner heard Pop3 and PurestSquish as best, PurestSquish "bittelitt bedre".

## TommyLowEnd: the kick alone as the ducker's key (2026-12-21)
**Verdict: the whole drum track will do.** **Why not split the kick out:** the drums' and the kick's low-end envelopes correlate
0.996 on Wagon Wheel; the ducking differs 0.1 dB on average. A host routes one track, no note splitting.

## TommyLowEnd: dropping the drums' half EQ now that the bass is ducked (2026-12-21)
Asked by the owner and both hosts: does TommyLowEnd make the drums' low shelf (55 Hz -6 dB, bell 90 Hz -3 dB Q 0.8) unneeded?
**Verdict: keep it** (the owner, by ear: "Behold EQ på trommene"). **Why not drop it:** TommyLowEnd acts on the bass only, while
the kick sounds; the shelf takes the kick's own boom all the time. Level-matched, without it 50-70 Hz rose 2.8 dB (Wagon Wheel) and
1.8 dB (Black Velvet, KompEaze LE); 100-160 Hz unchanged.
