# SPDX-License-Identifier: MIT
"""A fingerprint of an effect: one test file played through it, numbers out.

  python tools/fx_fingerprint.py make battery.wav           writes the test file (48 kHz, 24-bit mono, about 45 s)
  python tools/fx_fingerprint.py measure out.wav [--json f]  numbers for a recording of it through an effect
  python tools/fx_fingerprint.py make-rev battery-rev.wav   the sweep alone, -6 dBFS, then 10 s of silence (17 s), for reverbs
  python tools/fx_fingerprint.py ir rec.wav ir.wav [--seconds 8] [--align]   the impulse response of a recording of battery-rev.wav,
                                                            which is taken to start with the file (--align: find it by the sweep)
                                                            (24-bit, channels as recorded, 1.0 = the level that went in)

The recording may be mono or stereo and may start late: it is aligned to the file by the sweep. The same file through a keyboard's
effect and through a TommyFX preset gives two fingerprints to compare: gain and frequency response, reverb length, delay taps,
chorus/vibrato rate and depth, tremolo, and the drive curve (gain and distortion per input level).

Parts of the file (seconds, at 48 kHz):
  0.0   1.0  silence (noise floor)
  1.0   7.0  exponential sine sweep 20 Hz - 20 kHz, -12 dBFS     -> impulse response: response, reverb, delay taps
  7.0  12.0  silence (the tail)
 12.0  26.0  1 kHz sine, -12 dBFS                               -> chorus/vibrato rate and depth, tremolo
 26.0  28.0  silence
 28.0  37.0  1 kHz in 9 steps of 1 s, -48 to 0 dBFS            -> drive curve: gain and harmonics per level
 37.0  38.0  silence
 38.0  38.0  a one-sample click at -6 dBFS                       -> delay taps with sharp edges
 38.0  45.0  silence
 45.0  59.0  white noise, -18 dBFS                              -> a chorus's moving delay: base, depth (ms), rate, wet level
 59.0  62.0  silence

The 1 kHz part gives pitch and level modulation only for an effect without its dry sound (vibrato, tremolo): mixed with the dry,
a chorus beats against it. For that the noise is cross-correlated, window by window, with what went in.
"""
import argparse, json, sys, wave
import numpy as np

for s in (sys.stdout, sys.stderr): s.reconfigure(encoding="utf-8", errors="replace")
RATE = 48000
SWEEP = (1.0, 6.0, 20.0, 20000.0, -12.0)
SINE = (12.0, 14.0, 1000.0, -12.0)
STEPS = (28.0, 1.0, list(range(-48, 1, 6)))
CLICK = 38.0
NOISE = (45.0, 14.0, -18.0)
LENGTH = 62.0
REV_LEVEL, REV_LENGTH = -6.0, 17.0  # battery-rev.wav: the sweep of SWEEP at this level, a tail long enough for a hall


def db(x):
    return 20 * np.log10(np.maximum(x, 1e-12))


def sweep(n, f0, f1):
    t = np.arange(n) / RATE
    k = np.log(f1 / f0)
    T = n / RATE
    return np.sin(2 * np.pi * f0 * T / k * (np.exp(t / T * k) - 1)), k, T


def battery():
    x = np.zeros(int(LENGTH * RATE))
    s0, sl, f0, f1, lev = SWEEP
    sw, _, _ = sweep(int(sl * RATE), f0, f1)
    fade = int(0.01 * RATE)
    sw[:fade] *= np.linspace(0, 1, fade); sw[-fade:] *= np.linspace(1, 0, fade)
    x[int(s0 * RATE):int(s0 * RATE) + len(sw)] = sw * 10 ** (lev / 20)
    a, l, f, lev = SINE
    n = int(l * RATE); t = np.arange(n) / RATE; w = np.sin(2 * np.pi * f * t) * 10 ** (lev / 20)
    w[:fade] *= np.linspace(0, 1, fade); w[-fade:] *= np.linspace(1, 0, fade)
    x[int(a * RATE):int(a * RATE) + n] = w
    a, l, levels = STEPS
    for i, lv in enumerate(levels):
        n = int(l * RATE); t = np.arange(n) / RATE; w = np.sin(2 * np.pi * 1000 * t) * 10 ** (lv / 20)
        w[:fade] *= np.linspace(0, 1, fade); w[-fade:] *= np.linspace(1, 0, fade)
        b = int((a + i * l) * RATE); x[b:b + n] = w
    x[int(CLICK * RATE)] = 10 ** (-6 / 20)
    a, l, lev = NOISE
    n = int(l * RATE)
    w = np.random.default_rng(20261220).standard_normal(n) * 10 ** (lev / 20)
    w[:fade] *= np.linspace(0, 1, fade); w[-fade:] *= np.linspace(1, 0, fade)
    x[int(a * RATE):int(a * RATE) + n] = w
    return x


def write(path, x):
    x = np.atleast_2d(x)
    q = np.clip(np.round(x.T * 8388607), -8388608, 8388607).astype("<i4")
    raw = q.reshape(-1, 1).view(np.uint8).reshape(-1, 4)[:, :3].tobytes()
    with wave.open(path, "wb") as w:
        w.setnchannels(x.shape[0]); w.setsampwidth(3); w.setframerate(RATE); w.writeframes(raw)


def read(path):
    with wave.open(path, "rb") as w:
        ch, wid, rate, n = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()
        raw = w.readframes(n)
    if rate != RATE:
        sys.exit(f"{path}: {rate} Hz, the battery is {RATE} Hz")
    if wid == 3:
        a = np.frombuffer(raw, np.uint8).reshape(-1, 3)
        v = (a[:, 0].astype(np.int32) | a[:, 1].astype(np.int32) << 8 | a[:, 2].astype(np.int32) << 16)
        v = np.where(v >= 1 << 23, v - (1 << 24), v) / 8388608.0
    elif wid == 2:
        v = np.frombuffer(raw, "<i2") / 32768.0
    elif wid == 4:
        v = np.frombuffer(raw, "<i4") / 2147483648.0
    else:
        sys.exit(f"{path}: {wid * 8}-bit not read")
    return v.reshape(-1, ch).T


def align(y, x):
    """Lag of the recording against the battery, from the sweep (FFT cross-correlation)."""
    s0, sl = SWEEP[0], SWEEP[1]
    ref = x[int(s0 * RATE):int((s0 + sl) * RATE)]
    m = y.mean(axis=0)[: int((s0 + sl + 2.0) * RATE) + RATE]
    n = 1 << int(np.ceil(np.log2(len(m) + len(ref))))
    c = np.fft.irfft(np.fft.rfft(m, n) * np.conj(np.fft.rfft(ref, n)), n)
    return int(np.argmax(np.abs(c[: len(m)]))) - int(s0 * RATE)


def battery_rev():
    x = np.zeros(int(REV_LENGTH * RATE))
    s0, sl, f0, f1, _ = SWEEP
    sw, _, _ = sweep(int(sl * RATE), f0, f1)
    fade = int(0.01 * RATE)
    sw[:fade] *= np.linspace(0, 1, fade); sw[-fade:] *= np.linspace(1, 0, fade)
    x[int(s0 * RATE):int(s0 * RATE) + len(sw)] = sw * 10 ** (REV_LEVEL / 20)
    return x


def impulse(y, lev=None, tail=6.0):
    """Impulse response by deconvolving the sweep (Farina's inverse filter)."""
    s0, sl, f0, f1, lev0 = SWEEP
    lev = lev0 if lev is None else lev
    n = int(sl * RATE)
    sw, k, T = sweep(n, f0, f1)
    t = np.arange(n) / RATE
    inv = sw[::-1] * np.exp(-t[::-1] * 0 - (T - t[::-1]) / T * k)  # -6 dB/oct to flatten the sweep's pink spectrum
    seg = y[:, int(s0 * RATE): int((s0 + sl + tail) * RATE)]
    N = 1 << int(np.ceil(np.log2(seg.shape[1] + n)))
    ir = np.fft.irfft(np.fft.rfft(seg, N) * np.fft.rfft(inv, N), N)
    ref = np.fft.irfft(np.fft.rfft(sw * 10 ** (lev / 20), N) * np.fft.rfft(inv, N), N)
    peak = np.argmax(np.abs(ref))
    scale = 1.0 / np.abs(ref[peak])
    return ir[:, peak: peak + int(tail * RATE)] * scale


def divide(y, x, n):
    """Impulse response by spectral division of the whole recording by the whole file (exact for a linear effect), kept to the
    sweep's band, 20 Hz - 20 kHz, with a soft edge: outside it the file has no energy to divide by."""
    N = 1 << int(np.ceil(np.log2(len(x) + n)))
    X = np.fft.rfft(x, N)
    f = np.fft.rfftfreq(N, 1 / RATE)
    s0, sl, f0, f1, _ = SWEEP
    w = np.clip(np.minimum(np.log2(f / f0 + 1e-12), np.log2(f1 / np.maximum(f, 1e-12))) / 0.25 + 0.5, 0, 1)  # quarter-octave edges
    H = np.fft.rfft(y, N) * np.conj(X) / (np.abs(X) ** 2 + 1e-6 * np.max(np.abs(X)) ** 2) * w
    return np.fft.irfft(H, N)[:, :n]


def response(ir):
    """Gain in dB per octave band, 63 Hz - 16 kHz, mean over channels. Not meaningful for a modulated effect (chorus, flanger):
    its sweep is smeared."""
    H = np.abs(np.fft.rfft(ir[:, : int(0.05 * RATE)], 1 << 15)).mean(axis=0)  # 50 ms: amp and cabinet, not the room
    f = np.fft.rfftfreq(1 << 15, 1 / RATE)
    out = {}
    for c in (63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000):
        b = (f >= c / 2 ** 0.5) & (f < c * 2 ** 0.5)
        out[str(c)] = round(float(db(np.sqrt(np.mean(H[b] ** 2)))), 1)
    return out


def rt60(ir):
    """Reverb time from the Schroeder decay (T20 fitted, x3); None if no tail."""
    e = (ir ** 2).mean(axis=0)
    sch = np.cumsum(e[::-1])[::-1]
    sch = 10 * np.log10(np.maximum(sch / sch[0], 1e-30))
    if sch[-1] > -25:
        return None
    a = int(np.argmax(sch <= -5)); b = int(np.argmax(sch <= -25))
    t = (b - a) / RATE * 3  # T20: the time from -5 to -25 dB, times three
    return round(float(t), 2) if t > 0.05 else None  # a dry signal has no reverb


def taps(ir, floor=-30.0):
    """Echoes: peaks of the envelope (1 ms steps) after 15 ms that stand 6 dB above the envelope around them (a reverb's tail is
    not an echo) and above floor dB relative to the direct sound."""
    ms = RATE // 1000
    env = np.abs(ir).max(axis=0)
    env = env[: len(env) // ms * ms].reshape(-1, ms).max(axis=1)
    d = env[:5].max()
    w = 40
    pad = np.pad(env, w, mode="edge")
    around = np.median(np.lib.stride_tricks.sliding_window_view(pad, 2 * w + 1), axis=1)
    out = []
    for i in range(15, len(env) - 1):
        if env[i] >= env[i - 1] and env[i] >= env[i + 1] and env[i] > 2 * around[i] and env[i] > d * 10 ** (floor / 20):
            if not out or i - out[-1]["ms"] >= 20:
                out.append({"ms": float(i), "db": round(float(db(env[i] / d)), 1)})
        if len(out) >= 12:
            break
    return out


def modulation(y):
    """From the steady 1 kHz: pitch modulation (rate Hz, depth cents peak) and amplitude modulation (rate, depth dB pp), per channel."""
    a, l, f, lev = SINE
    seg = y[:, int((a + 1.0) * RATE): int((a + l - 0.5) * RATE)]
    out = []
    for ch in seg:
        n = len(ch)
        S = np.fft.fft(ch); h = np.zeros(n); h[0] = 1; h[1: n // 2] = 2; h[n // 2] = 1
        z = np.fft.ifft(S * h)
        # a narrow band around 1 kHz, so harmonics from a drive do not wobble the phase
        F = np.fft.fft(z); fr = np.fft.fftfreq(n, 1 / RATE); F[np.abs(fr - f) > 200] = 0; z = np.fft.ifft(F)
        ph = np.unwrap(np.angle(z)); inst = np.diff(ph) * RATE / (2 * np.pi)
        cents = 1200 * np.log2(np.maximum(inst, 1) / f)
        dec = 480; cents = cents[: len(cents) // dec * dec].reshape(-1, dec).mean(axis=1)  # 100 Hz
        amp = db(np.abs(z)); amp = amp[: len(amp) // dec * dec].reshape(-1, dec).mean(axis=1)

        def lfo(v):
            v = v - v.mean()
            if len(v) < 64:
                return 0.0, 0.0
            sp = np.abs(np.fft.rfft(v * np.hanning(len(v)), 1 << 14)); fq = np.fft.rfftfreq(1 << 14, 1 / 100.0)
            b = (fq > 0.05) & (fq < 20)
            return round(float(fq[b][np.argmax(sp[b])]), 2), float(np.percentile(v, 98) - np.percentile(v, 2))
        pr, pd = lfo(cents); ar, ad = lfo(amp)
        out.append({"pitch_rate_hz": pr, "pitch_depth_cents": round(pd / 2, 1), "amp_rate_hz": ar, "amp_depth_db_pp": round(ad, 1),
                    "level_db": round(float(np.median(amp)) - lev, 1)})
    return out


def moving_delay(y, x):
    """From the noise: the strongest echo of the input between 0.4 and 40 ms, window by window (20 ms, every 10 ms), per channel.
    Its delay over time gives a chorus or flanger's base delay, depth and rate; its height the wet level. The wet level reads low for a
    deep or fast sweep (the moving delay smears its peak; a known chorus 0.8 Hz, 1 ms at -6 dB reads -11 dB): compare two effects
    measured this way, do not take it as absolute. The dry level is exact."""
    a, l, lev = NOISE
    lo, hi = int(0.0004 * RATE), int(0.040 * RATE)
    win, hop = int(0.020 * RATE), int(0.010 * RATE)  # short, so a moving delay is not smeared
    src = x[int(a * RATE): int((a + l) * RATE)]
    out = []
    for ch in y:
        seg = ch[int(a * RATE): int((a + l) * RATE)]
        ds, ws, dry, hits = [], [], [], 0
        for s in range(int(0.5 * RATE) + hi, len(seg) - win - int(0.5 * RATE), hop):
            o = seg[s: s + win]
            i = src[s - hi: s + win]
            N = 1 << int(np.ceil(np.log2(len(i) + win)))
            c = np.fft.irfft(np.fft.rfft(i, N) * np.conj(np.fft.rfft(o, N)), N)
            # c[k] pairs out[t] with in[t - (hi - k)]: lag = hi - k
            lags = hi - np.arange(hi + 1)
            v = np.abs(c[: hi + 1])
            e = np.sum(src[s: s + win] ** 2)
            z = hi  # index of lag 0
            dry.append(np.sqrt(np.sum(v[z - 8: z + 1] ** 2)) / e)  # the energy near the peak: a fractional or smeared one counts whole
            m = (lags >= lo)
            k = int(np.argmax(np.where(m, v, 0)))
            hits += v[k] > 6 * np.median(v[m])  # an echo stands out of the correlation's noise; none for a phaser or tremolo
            if 0 < k < hi:
                y0, y1, y2 = v[k - 1], v[k], v[k + 1]
                frac = 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2) if (y0 - 2 * y1 + y2) != 0 else 0
            else:
                frac = 0
            ds.append((lags[k] - frac) / RATE * 1000); ws.append(np.sqrt(np.sum(v[max(0, k - 8): k + 9] ** 2)) / e)
        ds, ws, dry = np.array(ds), np.array(ws), np.array(dry)
        if hits < len(ds) // 2:
            out.append({"delay_ms": None, "dry_db": round(float(db(np.median(dry))), 1)})
            continue
        v = ds - ds.mean()
        sp = np.abs(np.fft.rfft(v * np.hanning(len(v)), 1 << 14)); fq = np.fft.rfftfreq(1 << 14, hop / RATE)
        b = (fq > 0.05) & (fq < 15)
        out.append({"delay_ms": round(float(np.median(ds)), 2),
                    "depth_ms": round(float((np.percentile(ds, 98) - np.percentile(ds, 2)) / 2), 2),
                    "rate_hz": round(float(fq[b][np.argmax(sp[b])]), 2),
                    "wet_db": round(float(db(np.median(ws))), 1), "dry_db": round(float(db(np.median(dry))), 1)})
    return out


def drive(y):
    """Per input level: output level (dB re input) and THD (harmonics 2-5 over the fundamental, %)."""
    a, l, levels = STEPS
    out = []
    m = y.mean(axis=0)
    for i, lv in enumerate(levels):
        seg = m[int((a + i * l + 0.3) * RATE): int((a + i * l + 0.9) * RATE)]
        sp = np.abs(np.fft.rfft(seg * np.hanning(len(seg))))
        fq = np.fft.rfftfreq(len(seg), 1 / RATE)
        def band(c):
            b = (fq > c - 30) & (fq < c + 30)
            return np.sqrt(np.sum(sp[b] ** 2))
        f1 = band(1000.0)
        h = np.sqrt(sum(band(1000.0 * k) ** 2 for k in range(2, 6)))
        rms = np.sqrt(np.mean(seg ** 2))
        out.append({"in_dbfs": lv, "gain_db": round(float(db(rms) - (lv - 3.01)), 1), "thd_pct": round(float(100 * h / max(f1, 1e-12)), 2)})
    return out


def measure(path):
    y = read(path)
    x = battery()
    lag = align(y, x)
    if lag > 0:
        y = y[:, lag:]
    elif lag < 0:
        y = np.pad(y, ((0, 0), (-lag, 0)))
    y = np.pad(y, ((0, 0), (0, max(0, len(x) - y.shape[1]))))
    ir = impulse(y)
    floor = y[:, int(0.1 * RATE): int(0.9 * RATE)]
    return {
        "file": path, "channels": int(y.shape[0]), "lag_ms": round(lag / RATE * 1000, 2),
        "noise_floor_dbfs": round(float(db(np.sqrt(np.mean(floor ** 2)) + 1e-12)), 1),
        "response_db": response(ir), "rt60_s": rt60(ir), "taps": taps(ir),
        "stereo_corr": round(float(np.corrcoef(ir[0], ir[1])[0, 1]), 2) if y.shape[0] > 1 else None,
        "modulation": modulation(y), "moving_delay": moving_delay(y, x), "drive": drive(y),
    }


def main():
    p = argparse.ArgumentParser()
    sub = p.add_subparsers(dest="cmd", required=True)
    m = sub.add_parser("make"); m.add_argument("out")
    q = sub.add_parser("measure"); q.add_argument("wav"); q.add_argument("--json")
    m = sub.add_parser("make-rev"); m.add_argument("out")
    i = sub.add_parser("ir"); i.add_argument("wav"); i.add_argument("out"); i.add_argument("--seconds", type=float, default=8.0)
    i.add_argument("--align", action="store_true", help="find the start by the sweep (a reverb's onset, so its predelay is lost)")
    a = p.parse_args()
    if a.cmd == "make":
        write(a.out, battery()); print(a.out, f"{LENGTH} s, {RATE} Hz, 24-bit mono")
    elif a.cmd == "make-rev":
        write(a.out, battery_rev()); print(a.out, f"{REV_LENGTH} s, {RATE} Hz, 24-bit mono")
    elif a.cmd == "ir":
        y = read(a.wav)
        x = battery_rev()
        lag = align(y, x) if a.align else 0
        y = y[:, lag:] if lag > 0 else np.pad(y, ((0, 0), (-lag, 0)))
        tail = min(a.seconds, REV_LENGTH - SWEEP[0] - SWEEP[1])
        y = np.pad(y, ((0, 0), (0, max(0, len(x) - y.shape[1]))))[:, :len(x)]
        ir = divide(y, x, int(tail * RATE))
        write(a.out, ir)
        print(a.out, f"lag {lag / RATE * 1000:.2f} ms, {ir.shape[0]} channels, {tail} s, peak {db(np.abs(ir).max()):.1f} dB, rt60 {rt60(ir)}")
    else:
        r = measure(a.wav)
        s = json.dumps(r, indent=1, ensure_ascii=False)
        if a.json:
            open(a.json, "w", encoding="utf-8").write(s)
        print(s)


if __name__ == "__main__":
    main()
