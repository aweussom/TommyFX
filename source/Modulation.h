// SPDX-License-Identifier: GPL-3.0-or-later
// Modulation.h - one slow oscillator and six effects on it: chorus, flanger, phaser, tremolo, auto-pan and a wah that follows the level.
// Ours; the prototype the user heard on the listening page (2026-12-17), made safe for the audio thread.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace fx
{
class Modulation
{
public:
    enum Type { Chorus, Flanger, Phaser, Tremolo, AutoPan, Wah }; // saved in projects: new ones at the end
    struct Settings
    {
        int type = Chorus;
        double hz = 0.7, depth = 0.45, feedback = 0, mix = 1; // depth, feedback and mix 0..1
    };

    /** Allocates. */
    void prepare (double rate)
    {
        rate_ = rate;
        size_ = 1;
        while (size_ < int (0.05 * rate)) // 50 ms: the chorus reaches 16
            size_ <<= 1;
        for (auto& l : line_)
            l.assign (size_t (size_), 0.0f);
        clear();
    }
    void clear()
    {
        for (auto& l : line_)
            std::fill (l.begin(), l.end(), 0.0f);
        phase_ = 0, at_ = 0;
        last_ = env_ = b1_ = b2_ = low1_ = low2_ = {};
        for (auto& a : allpass_)
            a.fill (0);
        delay_ = { -1, -1 };
    }
    void set (const Settings& s) { s_ = s; }

    void process (float* l, float* r, int n)
    {
        const double step = s_.hz / rate_, depth = std::clamp (s_.depth, 0.0, 1.0), fb = std::clamp (s_.feedback, 0.0, 0.95), mix = std::clamp (s_.mix, 0.0, 1.0);
        const double glide = 1 - std::exp (-1 / (0.005 * rate_)); // a delay never jumps: 5 ms
        float* io[2] { l, r };
        for (int i = 0; i < n; ++i)
        {
            phase_ += step;
            phase_ -= std::floor (phase_);
            for (int c = 0; c < 2; ++c)
            {
                const double x = io[c][i], lfo = std::sin (2 * M_PI * (phase_ + 0.25 * c));
                double y = x;
                switch (s_.type)
                {
                    case Chorus:
                    case Flanger:
                    {
                        const double ms = s_.type == Chorus ? 12 + 4 * depth * lfo : 0.6 + 3.4 * depth * (0.5 + 0.5 * lfo);
                        double& d = delay_[size_t (c)];
                        d = d < 0 ? ms * 0.001 * rate_ : d + glide * (ms * 0.001 * rate_ - d);
                        const double wet = read (c, d);
                        line_[size_t (c)][size_t (at_)] = float (x + fb * wet);
                        y = x * (1 - mix * 0.5) + wet * mix * 0.5;
                        break;
                    }
                    case Phaser:
                    {
                        const double f = std::min (300 * std::pow (8.0, depth * (0.5 + 0.5 * lfo)), 0.45 * rate_), t = std::tan (M_PI * f / rate_), a = (t - 1) / (t + 1);
                        double s = x + fb * last_[size_t (c)];
                        for (double& z : allpass_[size_t (c)])
                        {
                            const double o = a * s + z;
                            z = s - a * o;
                            s = o;
                        }
                        last_[size_t (c)] = s;
                        y = x * (1 - mix * 0.5) + s * mix * 0.5;
                        break;
                    }
                    case Tremolo: y = x * (1 - depth * (0.5 + 0.5 * std::sin (2 * M_PI * phase_))); break;
                    case AutoPan: // the two sides in turn; mix is how far apart
                        y = x * (1 - depth * (0.5 + 0.5 * std::sin (2 * M_PI * (phase_ + 0.5 * c * mix))));
                        break;
                    default: // wah: the level opens a band pass
                    {
                        const double m = std::abs (x);
                        double& e = env_[size_t (c)];
                        e += (m - e) * (m > e ? 1 / (0.008 * rate_) : 1 / (0.18 * rate_));
                        const double f = std::min (350 * std::pow (7.0, std::min (1.0, e * 8 * depth)), 0.45 * rate_), g = std::tan (M_PI * f / rate_), k = 0.22;
                        // below kWahBody Hz the sound goes past the wah, so it keeps its body
                        const double gl = std::tan (M_PI * kWahBody / rate_), kl = 1.4142;
                        double &l1 = low1_[size_t (c)], &l2 = low2_[size_t (c)];
                        const double hl = (x - (kl + gl) * l1 - l2) / (1 + gl * (gl + kl)), bl = gl * hl + l1, body = gl * bl + l2;
                        l1 = gl * hl + bl;
                        l2 = gl * bl + body;
                        const double rest = x - body;
                        double &s1 = b1_[size_t (c)], &s2 = b2_[size_t (c)];
                        const double h = (rest - (k + g) * s1 - s2) / (1 + g * (g + k)), b = g * h + s1, lo = g * b + s2;
                        s1 = g * h + b;
                        s2 = g * b + lo;
                        y = x * (1 - mix) + (body + b * kWahBand + lo * kWahLow) * mix;
                    }
                }
                io[c][i] = float (y);
            }
            at_ = (at_ + 1) & (size_ - 1);
        }
    }

private:
    // the wah: below kWahBody Hz goes past it, kWahLow of what is under its band and kWahBand of the band come out; the user chose this by
    // ear on the Clavinet (D, 2026-12-18): the first, with all of it through the band, took the body away. The band and what is under it
    // then came out 3.7 dB above the dry sound in rms and 4.8 dB at the peaks (a piano track, depth 45 %); at 0.4 of that, 1.3 dB under it,
    // as the other modulations are (the user, 2026-12-18: "must not raise the level this much")
    static constexpr double kWahBody = 400, kWahLow = 0.6 * 0.4, kWahBand = 0.45 * 0.4;

    double read (int c, double d) const
    {
        const double q = at_ - d + size_;
        const int i = int (q);
        const double f = q - i;
        const auto& l = line_[size_t (c)];
        return l[size_t (i & (size_ - 1))] * (1 - f) + l[size_t ((i + 1) & (size_ - 1))] * f;
    }

    Settings s_;
    double rate_ = 48000, phase_ = 0;
    int size_ = 1, at_ = 0;
    std::array<std::vector<float>, 2> line_;
    std::array<double, 2> last_ {}, env_ {}, b1_ {}, b2_ {}, low1_ {}, low2_ {}, delay_ { -1, -1 };
    std::array<std::array<double, 6>, 2> allpass_ {};
};
} // namespace fx
