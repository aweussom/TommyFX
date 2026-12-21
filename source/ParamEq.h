// SPDX-License-Identifier: GPL-3.0-or-later
// ParamEq.h - four parametric bands over 20 Hz to 20 kHz, stereo: the outer two a shelf or a bell, the inner two bells, each with its own
// frequency, gain and Q (for a shelf, its slope: 0.71 is the usual one). Robert Bristow-Johnson's filters, as Eq.h. KompEaze's bass
// wanted 120 to 150 Hz, which the first EQ's bell cannot reach (2026-12-21).
#pragma once

#include "Eq.h"

namespace fx
{
class ParamEq
{
public:
    struct Band
    {
        bool bell = true;
        double hz = 1000, db = 0, q = 0.7;
        bool operator== (const Band&) const = default;
    };
    using Settings = std::array<Band, 4>;

    void prepare (double rate)
    {
        rate_ = rate;
        clear();
        set (settings_, true);
    }
    void clear()
    {
        for (auto& f : filters_)
            f.clear();
    }
    /** Cheap when nothing changed; the coefficients are made anew when something did. A band at 0 dB is left out. */
    void set (const Settings& s, bool always = false)
    {
        if (s == settings_ && !always)
            return;
        settings_ = s;
        const double top = 0.45 * rate_;
        for (size_t b = 0; b < 4; ++b)
        {
            const auto& band = s[b];
            on_[b] = std::abs (band.db) > 0.01;
            const double hz = std::min (band.hz, top), q = std::max (band.q, 0.05);
            if (band.bell)
                filters_[b].bell (rate_, hz, band.db, q);
            else
                shelf (filters_[b], hz, band.db, q, b == 3);
        }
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

private:
    void shelf (Biquad& f, double hz, double db, double q, bool high) const // the cookbook's shelf with a Q: at 0.71 the same as Eq.h's
    {
        const double A = std::pow (10.0, db / 40), w = 2 * M_PI * hz / rate_, c = std::cos (w), s = std::sin (w);
        const double r = 2 * std::sqrt (A) * (s / (2 * q)), k = high ? -1 : 1;
        f.set (A * ((A + 1) - k * (A - 1) * c + r), A * 2 * k * ((A - 1) - k * (A + 1) * c), A * ((A + 1) - k * (A - 1) * c - r),
            (A + 1) + k * (A - 1) * c + r, -2 * k * ((A - 1) + k * (A + 1) * c), (A + 1) + k * (A - 1) * c - r);
    }

    double rate_ = 48000;
    Settings settings_ { Band { false, 100, 0, 0.71 }, Band { true, 400, 0, 0.7 }, Band { true, 2500, 0, 0.7 }, Band { false, 8000, 0, 0.71 } };
    std::array<Biquad, 4> filters_;
    std::array<bool, 4> on_ {};
};
} // namespace fx
