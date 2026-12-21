// SPDX-License-Identifier: GPL-3.0-or-later
// LowEnd.h - the bass's shape (a low shelf and a bell) and the ducker: the bass's low end gives way while the kick drum sounds, read from
// the drums on the side input. Robert Bristow-Johnson's filters ("Audio EQ Cookbook"), in double, as TommyFX's Eq.h.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace lowend
{
/** One second-order section, transposed direct form II, in double. */
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    std::array<double, 2> z1 {}, z2 {};

    double run (int c, double x)
    {
        const double y = b0 * x + z1[size_t (c)];
        z1[size_t (c)] = b1 * x - a1 * y + z2[size_t (c)];
        z2[size_t (c)] = b2 * x - a2 * y;
        return y;
    }
    void clear() { z1 = z2 = {}; }
    void set (double n0, double n1, double n2, double d0, double d1, double d2) { b0 = n0 / d0, b1 = n1 / d0, b2 = n2 / d0, a1 = d1 / d0, a2 = d2 / d0; }
    void lowPass (double rate, double hz, double q = 0.70710678)
    {
        const double w = 2 * M_PI * hz / rate, c = std::cos (w), a = std::sin (w) / (2 * q);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + a, -2 * c, 1 - a);
    }
    void highPass (double rate, double hz, double q = 0.70710678)
    {
        const double w = 2 * M_PI * hz / rate, c = std::cos (w), a = std::sin (w) / (2 * q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + a, -2 * c, 1 - a);
    }
    void bell (double rate, double hz, double db, double q)
    {
        const double A = std::pow (10.0, db / 40), w = 2 * M_PI * hz / rate, c = std::cos (w), a = std::sin (w) / (2 * q);
        set (1 + a * A, -2 * c, 1 - a * A, 1 + a / A, -2 * c, 1 - a / A);
    }
    void lowShelf (double rate, double hz, double db)
    {
        const double A = std::pow (10.0, db / 40), w = 2 * M_PI * hz / rate, c = std::cos (w), s = std::sin (w);
        const double r = 2 * std::sqrt (A) * (s / 2 * std::sqrt (2.0)); // slope 1
        set (A * ((A + 1) - (A - 1) * c + r), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - r), (A + 1) + (A - 1) * c + r,
            -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - r);
    }
};

/** A Linkwitz-Riley filter, 24 dB an octave: two Butterworth sections. Its low and high pass at one frequency add up to the sound, flat,
    only turned in phase around the split. */
struct LowPass4
{
    std::array<Biquad, 2> f;
    void set (double rate, double hz, bool high = false)
    {
        for (auto& b : f)
            high ? b.highPass (rate, hz) : b.lowPass (rate, hz);
    }
    void clear()
    {
        for (auto& b : f)
            b.clear();
    }
    double run (int c, double x) { return f[1].run (c, f[0].run (c, x)); }
};

/** The low shelf and the bell. */
class Shape
{
public:
    struct Settings
    {
        double lowHz = 60, lowDb = -3, punchHz = 130, punchDb = 2, punchQ = 1;
        bool operator== (const Settings&) const = default;
    };
    void prepare (double rate)
    {
        rate_ = rate;
        clear();
        set (settings_, true);
    }
    void clear()
    {
        low_.clear();
        punch_.clear();
    }
    void set (const Settings& s, bool always = false)
    {
        if (s == settings_ && !always)
            return;
        settings_ = s;
        const double top = 0.45 * rate_;
        low_.lowShelf (rate_, std::min (s.lowHz, top), s.lowDb);
        punch_.bell (rate_, std::min (s.punchHz, top), s.punchDb, s.punchQ);
    }
    void process (float* l, float* r, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            l[i] = float (punch_.run (0, low_.run (0, l[i])));
            r[i] = float (punch_.run (1, low_.run (1, r[i])));
        }
    }

private:
    double rate_ = 48000;
    Settings settings_;
    Biquad low_, punch_;
};

/** The bass's low end, under the split, comes down while the drums' low end (the kick) sounds; what is above the split is untouched. The
    kick is measured against the strongest of the last seconds, so the drums' level does not matter: a strong hit takes the whole depth. */
class Ducker
{
public:
    void prepare (double rate)
    {
        rate_ = rate;
        hz_ = 0;
        clear();
    }
    void clear()
    {
        key_.clear();
        low_.clear();
        high_.clear();
        env_ = ref_ = 0;
        gain_ = 1;
    }
    /** l, r: the bass, in place. keyL, keyR: the drums. The most it took in this block comes back, in dB (0 or more). */
    float process (float* l, float* r, const float* keyL, const float* keyR, int n, double depthDb, double hz, double releaseMs)
    {
        if (hz != hz_)
        {
            hz_ = hz;
            key_.set (rate_, std::min (hz, 0.45 * rate_));
            low_.set (rate_, std::min (hz, 0.45 * rate_));
            high_.set (rate_, std::min (hz, 0.45 * rate_), true);
        }
        const double release = std::exp (-1.0 / (std::max (releaseMs, 1.0) * 0.001 * rate_)), forget = std::exp (-1.0 / (kRememberSeconds * rate_));
        const double attack = std::exp (-1.0 / (kAttackSeconds * rate_)), depth = std::max (depthDb, 0.0);
        double most = 1;
        for (int i = 0; i < n; ++i)
        {
            const double k = std::abs (key_.run (0, 0.5 * (double (keyL[i]) + double (keyR[i]))));
            env_ = std::max (k, env_ * release);
            ref_ = std::max (env_, ref_ * forget);
            const double amount = ref_ > kQuiet ? env_ / ref_ : 0.0;
            const double want = std::pow (10.0, -depth * amount / 20);
            gain_ = want < gain_ ? want + (gain_ - want) * attack : want; // comes down over a millisecond, goes back with the kick's release
            most = std::min (most, gain_);
            l[i] = float (high_.run (0, l[i]) + gain_ * low_.run (0, l[i])); // split in two: the low part turned down, the high part as it is
            r[i] = float (high_.run (1, r[i]) + gain_ * low_.run (1, r[i]));
        }
        return float (-20 * std::log10 (most));
    }

private:
    static constexpr double kRememberSeconds = 4, kAttackSeconds = 0.001, kQuiet = 1e-4; // -80 dB: under that, no kick
    double rate_ = 48000, hz_ = 0, env_ = 0, ref_ = 0, gain_ = 1;
    LowPass4 key_, low_, high_;
};
} // namespace lowend
