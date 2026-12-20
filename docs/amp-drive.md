# How hard the styles drive the amps

Made 2026-12-20 from the factory styles (the same 4,797 as `../../../sampler/TommyRompler/docs/guitar-fx.md`): for every insertion effect a
style assigns to an electric guitar part, the parameters that set how hard the amp is driven (gain, volume, preamp, drive, the
amp's type or channel), read from the Effect Parameter List of the keyboard's Data List. Script: the scratch `drive.py` of that day.

- "Gain settings": distinct combinations of those parameters among the parts. "Top n": the share of parts the n commonest cover.
- Parameter column: in how many parts the style sets it, then min / median / max of the raw value (0-127 or 0-100 as the Data List
  says), then how many distinct values.
- The styles send parameters 1-10 as one byte at 02-0B, except V Distortion (98/x), which sends two bytes at 30-42. The Data List's
  list of types that take the two-byte form (MSB 5-8, 95-98, 104) is not what the styles do.
- A model made at the type's own settings plays exactly about 40 % of these parts; three settings per type 59 %, five 68 %. Exact is
  strict: a gain a few steps away sounds nearly the same.

| Type | Name | Parts | Gain settings | Top 1 | Top 3 | Top 5 | Gain parameters: set in n parts, min / median / max, distinct |
|---|---|---|---|---|---|---|---|
| 95/32 | Multi FX Distortion Solo | 209 | 70 | 12 % | 23 % | 29 % | Comp Sustain: 174, 0/0/100, 17; Dist SW: 193, 0/5/7, 7; Dist Drive: 185, 7/40/100, 30 |
| 98/17 | V Distortion Clean 1 | 194 | 27 | 52 % | 60 % | 67 % | Overdrive: 93, 1/15/50, 22; Device: 56, 1/2/3, 3 |
| 99/33 | US Combo Rich Clean | 194 | 19 | 51 % | 78 % | 83 % | Gain Boost: 3, 1/1/1, 1; Volume: 95, 14/24/50, 17 |
| 104/32 | Boutique DC Clean | 189 | 26 | 57 % | 76 % | 80 % | Channel?: 1, 29/29/29, 1; Ch1 Volume: 72, 0/22/127, 15; Ch2 Volume: 21, 10/16/100, 8; Master: 15, 70/75/100, 5 |
| 103/35 | Tweed Guy Clean | 158 | 21 | 63 % | 73 % | 79 % | Type: 21, 0/0/34, 2; Volume: 51, 14/30/110, 16 |
| 97/32 | British Combo Classic | 147 | 24 | 23 % | 58 % | 71 % | Mode: 3, 1/1/1, 1; Normal: 102, 19/30/90, 14; Brilliant: 103, 10/60/70, 16 |
| 75/27 | Stereo Amp Sim Clean | 115 | 6 | 89 % | 97 % | 99 % | Drive: 3, 0/1/3, 3; Amp Type: 10, 2/3/3, 2; Edge: never set |
| 100/33 | Jazz Combo Warm Chorus | 113 | 26 | 55 % | 65 % | 72 % | Volume: 33, 20/55/100, 10; Distortion: 40, 1/21/60, 19 |
| 95/36 | Multi FX Oldies Delay | 88 | 33 | 28 % | 40 % | 51 % | Comp Sustain: 36, 0/52/100, 13; Dist SW: 8, 0/5/5, 3; Dist Drive: 47, 9/40/99, 22 |
| 99/34 | US Combo Thin Clean | 82 | 18 | 39 % | 63 % | 74 % | Gain Boost: 6, 1/1/1, 1; Volume: 50, 13/30/48, 16 |
| 98/16 | V Distortion Twin | 75 | 15 | 63 % | 73 % | 81 % | Overdrive: 26, 0/7/15, 11; Device: 18, 1/1/3, 2 |
| 105/32 | Y-Amp Live Clean | 58 | 20 | 33 % | 48 % | 59 % | Type: 9, 1/9/10, 4; Preamp: 33, 12/44/72, 14; Master: 8, 40/56/69, 4; Power Mode: 6, 1/1/1, 1 |
| 95/37 | Multi FX Vintage Echo | 58 | 31 | 10 % | 24 % | 36 % | Comp Sustain: 45, 0/30/60, 12; Dist SW: 8, 1/5/7, 3; Dist Drive: 54, 20/52/78, 20 |
| 99/35 | US Combo Crunch | 58 | 17 | 43 % | 59 % | 71 % | Gain Boost: 3, 0/17/17, 2; Volume: 31, 17/25/100, 15 |
| 95/35 | Multi FX Crunch Wah | 57 | 23 | 12 % | 30 % | 46 % | Comp Sustain: 30, 10/54/80, 11; Dist SW: 46, 1/4/4, 2; Dist Drive: 48, 3/44/74, 17 |
| 96/34 | Small Stereo Vintage Amp | 56 | 26 | 16 % | 34 % | 46 % | Comp SW: 3, 0/0/0, 1; Comp Sustain: 9, 0/70/80, 5; Dist Type: 15, 1/4/4, 3; Dist Drive: 46, 4/37/100, 19 |
| 104/33 | Boutique DC Dirty | 56 | 20 | 18 % | 41 % | 52 % | Channel?: never set; Ch1 Volume: 16, 18/50/60, 6; Ch2 Volume: 38, 0/32/60, 13; Master: 5, 22/58/64, 4 |
| 102/33 | British Lead Drive | 46 | 16 | 26 % | 50 % | 67 % | Type: never set; Preamp: 34, 10/18/50, 13; Master: 8, 26/45/70, 4 |
| 100/32 | Jazz Combo Basic | 45 | 11 | 73 % | 82 % | 87 % | Volume: 5, 40/60/66, 4; Distortion: 8, 2/5/20, 7 |
| 104/34 | Boutique DC Blues | 33 | 14 | 30 % | 48 % | 64 % | Channel?: never set; Ch1 Volume: 11, 10/38/56, 6; Ch2 Volume: 21, 27/40/88, 11; Master: 7, 40/82/100, 3 |
| 104/35 | Boutique DC Classic | 33 | 8 | 48 % | 67 % | 85 % | Channel?: never set; Ch1 Volume: 10, 36/70/100, 3; Ch2 Volume: 11, 39/90/100, 5; Master: 3, 100/100/100, 1 |
| 103/36 | Tweed Guy Vintage | 32 | 8 | 59 % | 81 % | 91 % | Type: 3, 1/1/1, 1; Volume: 11, 44/53/70, 6 |
| 98/24 | V Distortion Metal | 32 | 13 | 16 % | 41 % | 59 % | Overdrive: 29, 20/34/50, 10; Device: 17, 1/3/3, 2 |
| 105/35 | Y-Amp Modern Lead | 31 | 11 | 13 % | 32 % | 52 % | Type: 9, 4/6/10, 3; Preamp: 22, 30/36/61, 6; Master: 3, 80/80/80, 1; Power Mode: 24, 1/1/2, 2 |
| 95/33 | Multi FX Distortion Basic | 29 | 14 | 17 % | 38 % | 52 % | Comp Sustain: 10, 0/50/80, 4; Dist SW: 20, 1/1/5, 3; Dist Drive: 24, 20/30/80, 12 |
| 101/33 | US High Gain Riff | 29 | 12 | 17 % | 48 % | 69 % | Type: 19, 1/3/5, 5; Gain: 25, 18/32/60, 9; Master: 8, 40/70/70, 3 |
| 98/18 | V Distortion Crunch | 26 | 11 | 15 % | 38 % | 62 % | Overdrive: 23, 10/20/26, 10; Device: never set |
| 101/32 | US High Gain Dirty | 24 | 10 | 21 % | 50 % | 71 % | Type: 13, 1/3/4, 3; Gain: 19, 10/36/80, 7; Master: 6, 44/47/47, 2 |
| 105/33 | Y-Amp British Crunch | 20 | 13 | 20 % | 45 % | 60 % | Type: never set; Preamp: 14, 31/35/52, 9; Master: 6, 51/54/54, 3; Power Mode: 4, 2/2/2, 1 |
| 98/20 | V Distortion Classic Soft | 19 | 8 | 42 % | 74 % | 84 % | Overdrive: 11, 12/24/50, 7; Device: 1, 2/2/2, 1 |
| 98/19 | V Distortion Edgy | 17 | 11 | 29 % | 53 % | 65 % | Overdrive: 12, 4/20/40, 8; Device: 8, 1/2/2, 2 |
| 99/32 | US Combo Twin | 16 | 6 | 38 % | 69 % | 94 % | Gain Boost: 5, 1/1/1, 1; Volume: 10, 18/36/45, 5 |
| 103/32 | Tweed Guy Warm Bass | 16 | 2 | 81 % | 100 % | 100 % | Type: 3, 1/1/1, 1; Volume: never set |
| 75/28 | Stereo Amp Sim Blues | 16 | 7 | 31 % | 69 % | 88 % | Drive: 13, 2/8/50, 6; Amp Type: 2, 1/3/3, 2; Edge: never set |
| 101/34 | US High Gain Burn | 16 | 8 | 31 % | 62 % | 81 % | Type: 6, 4/4/4, 1; Gain: 6, 12/20/26, 4; Master: 4, 32/32/78, 2 |
| 102/34 | British Lead Gainer | 16 | 8 | 25 % | 56 % | 81 % | Type: never set; Preamp: 10, 8/13/19, 4; Master: 12, 60/80/88, 4 |
| 95/34 | Multi FX Overdrive Chorus | 14 | 8 | 29 % | 57 % | 79 % | Comp Sustain: 3, 0/67/68, 3; Dist SW: 3, 4/5/7, 3; Dist Drive: 12, 16/26/40, 6 |
| 106/32 | Distomp Mild Drive | 13 | 5 | 31 % | 77 % | 100 % | Type: 10, 1/3/3, 2; Drive: 8, 27/65/65, 3 |
| 97/34 | British Combo Custom | 12 | 6 | 25 % | 67 % | 92 % | Mode: never set; Normal: 9, 50/74/80, 5; Brilliant: 3, 35/70/70, 2 |
| 75/29 | Stereo Amp Sim Solid | 12 | 6 | 25 % | 58 % | 92 % | Drive: 8, 5/30/39, 4; Amp Type: 2, 1/1/1, 1; Edge: never set |
| 102/35 | British Lead Hard | 12 | 4 | 42 % | 83 % | 100 % | Type: never set; Preamp: 5, 19/19/35, 2; Master: 2, 33/33/33, 1 |

Covered with 1 capture(s) per type (exact gain settings): 40 % of 2466 parts

Covered with 3 capture(s) per type (exact gain settings): 59 % of 2466 parts

Covered with 5 capture(s) per type (exact gain settings): 68 % of 2466 parts
