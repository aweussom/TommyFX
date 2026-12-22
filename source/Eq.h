// SPDX-License-Identifier: GPL-3.0-or-later
// Eq.h - a low cut and three bands (low shelf, a bell, high shelf), stereo. Robert Bristow-Johnson's filters ("Audio EQ Cookbook").
// TommyMaster is to use the same code (common/TODO.md).
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>

namespace fx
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
    /** What it does to a sine at hz, in dB: for drawing. */
    double gainDb (double rate, double hz) const
    {
        const std::complex<double> z1 = std::polar (1.0, -2 * M_PI * std::min (hz, 0.49 * rate) / rate), z2 = z1 * z1;
        return 20 * std::log10 (std::abs ((b0 + b1 * z1 + b2 * z2) / (1.0 + a1 * z1 + a2 * z2)));
    }
    void set (double n0, double n1, double n2, double d0, double d1, double d2)
    {
        b0 = n0 / d0, b1 = n1 / d0, b2 = n2 / d0, a1 = d1 / d0, a2 = d2 / d0;
    }
    void lowCut (double rate, double hz, double q = 0.70710678)
    {
        const double w = 2 * M_PI * hz / rate, c = std::cos (w), a = std::sin (w) / (2 * q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + a, -2 * c, 1 - a);
    }
    void highCut (double rate, double hz, double q = 0.70710678)
    {
        const double w = 2 * M_PI * hz / rate, c = std::cos (w), a = std::sin (w) / (2 * q);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + a, -2 * c, 1 - a);
    }
    void bell (double rate, double hz, double db, double q)
    {
        const double A = std::pow (10.0, db / 40), w = 2 * M_PI * hz / rate, c = std::cos (w), a = std::sin (w) / (2 * q);
        set (1 + a * A, -2 * c, 1 - a * A, 1 + a / A, -2 * c, 1 - a / A);
    }
    void shelf (double rate, double hz, double db, bool high)
    {
        const double A = std::pow (10.0, db / 40), w = 2 * M_PI * hz / rate, c = std::cos (w), s = std::sin (w);
        const double a = s / 2 * std::sqrt (2.0), r = 2 * std::sqrt (A) * a, k = high ? -1 : 1; // shelf slope 1
        set (A * ((A + 1) - k * (A - 1) * c + r), A * 2 * k * ((A - 1) - k * (A + 1) * c), A * ((A + 1) - k * (A - 1) * c - r),
            (A + 1) + k * (A - 1) * c + r, -2 * k * ((A - 1) + k * (A + 1) * c), (A + 1) + k * (A - 1) * c - r);
    }
};

/** Low cut, low shelf, bell, high shelf. A band at 0 dB, or a low cut at 20 Hz or less, is left out. */
class Eq
{
public:
    struct Settings
    {
        double lowCut = 20, lowHz = 100, lowDb = 0, midHz = 1000, midDb = 0, midQ = 0.7, highHz = 8000, highDb = 0;
        bool operator== (const Settings&) const = default;
    };

    void prepare (double rate)
    {
        rate_ = rate;
        for (auto& f : filters_)
            f.clear();
        set (settings_, true);
    }
    void clear()
    {
        for (auto& f : filters_)
            f.clear();
    }
    /** Cheap when nothing changed; the coefficients are made anew when something did. */
    void set (const Settings& s, bool always = false)
    {
        if (s == settings_ && !always)
            return;
        settings_ = s;
        const double top = 0.45 * rate_;
        on_ = { s.lowCut > 20.5, std::abs (s.lowDb) > 0.01, std::abs (s.midDb) > 0.01, std::abs (s.highDb) > 0.01 };
        filters_[0].lowCut (rate_, std::min (s.lowCut, top));
        filters_[1].shelf (rate_, std::min (s.lowHz, top), s.lowDb, false);
        filters_[2].bell (rate_, std::min (s.midHz, top), s.midDb, s.midQ);
        filters_[3].shelf (rate_, std::min (s.highHz, top), s.highDb, true);
    }
    void process (float* l, float* r, int n)
    {
        for (size_t f = 0; f < filters_.size(); ++f)
            if (on_[f])
                for (int i = 0; i < n; ++i)
                {
                    l[i] = float (filters_[f].run (0, l[i]));
                    r[i] = float (filters_[f].run (1, r[i]));
                }
    }
    /** What the bands do together at hz, in dB: for drawing. Read it from a copy, not from the one the audio thread runs. */
    double responseDb (double hz) const
    {
        double db = 0;
        for (size_t f = 0; f < filters_.size(); ++f)
            if (on_[f])
                db += filters_[f].gainDb (rate_, hz);
        return db;
    }

private:
    double rate_ = 48000;
    Settings settings_;
    std::array<Biquad, 4> filters_;
    std::array<bool, 4> on_ {};
};
} // namespace fx
