// SPDX-License-Identifier: GPL-3.0-or-later
// Modulation.h - one slow oscillator and six effects on it: chorus, flanger, phaser, tremolo, auto-pan and a wah that follows the level;
// then five choruses after the famous ones, each with its own fixed movement as on the hardware: Juno I, II and I+II, Dimension, Ensemble.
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
    enum Type { Chorus, Flanger, Phaser, Tremolo, AutoPan, Wah, JunoI, JunoII, JunoBoth, Dimension, Ensemble }; // saved in projects: new ones at the end
    struct Settings
    {
        int type = Chorus;
        double hz = 0.7, depth = 0.45, feedback = 0, mix = 1; // depth, feedback and mix 0..1
        bool synced = false; // auto-pan in time: its gains glide, so a jump in the song does not click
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
        phase_ = 0, at_ = 0, slow_ = 0, fast_ = 0;
        pan_ = { -1, -1 };
        lp1_ = lp2_ = hp_ = {};
        last_ = env_ = b1_ = b2_ = low1_ = low2_ = {};
        for (auto& a : allpass_)
            a.fill (0);
        delay_ = { -1, -1 };
    }
    void set (const Settings& s) { s_ = s; }
    /** The next sample is at this many rounds of the oscillator (the fraction counts). For an auto-pan in time with a song. */
    void lock (double rounds) { locked_ = rounds - std::floor (rounds); }

    void process (float* l, float* r, int n)
    {
        // the phaser, tremolo, auto-pan and wah leave the delay lines alone: what they hold is from the last chorus or flanger,
        // and would be heard again when one of those is chosen; it starts empty instead
        if (s_.type != lastType_)
        {
            const auto lines = [] (int t) { return t == Chorus || t == Flanger || t >= JunoI; };
            if (lines (s_.type) && !lines (lastType_))
            {
                for (auto& line : line_)
                    std::fill (line.begin(), line.end(), 0.0f);
                delay_ = { -1, -1 };
                lp1_ = lp2_ = hp_ = {};
            }
            lastType_ = s_.type;
        }
        if (s_.type >= JunoI)
            return famous (l, r, n);
        const double step = s_.hz / rate_, depth = std::clamp (s_.depth, 0.0, 1.0), fb = std::clamp (s_.feedback, 0.0, 0.95), mix = std::clamp (s_.mix, 0.0, 1.0);
        const double glide = 1 - std::exp (-1 / (0.005 * rate_)); // a delay never jumps: 5 ms
        float* io[2] { l, r };
        if (locked_ >= 0)
        {
            phase_ = locked_ - step;
            locked_ = -1;
        }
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
                    {
                        const double g = 1 - depth * (0.5 + 0.5 * std::sin (2 * M_PI * (phase_ + 0.5 * c * mix)));
                        double& held = pan_[size_t (c)];
                        held = held < 0 || !s_.synced ? g : held + glide * (g - held);
                        y = x * held;
                        break;
                    }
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
    /** The Roland choruses and a string ensemble: what they do, from measurements of the hardware (CREDITS.md), in our own code.
        Rate, depth and feedback are the hardware's own; Mix still blends, and for Dimension the depth picks its button (1-4). */
    void famous (float* l, float* r, int n)
    {
        const double mix = std::clamp (s_.mix, 0.0, 1.0);
        const int button = std::clamp (int (s_.depth * 4), 0, 3);
        // Juno-60 (pendragon-andyh's measurements): one triangle sweeping two 256-stage BBDs, the right one inverted; 1.66-5.35 ms at
        // 0.513 Hz (I) or 0.863 Hz (II); I+II a fast shallow wobble, 3.3-3.7 ms at 9.75 Hz, the same on both sides; wet ~1.6 dB under dry.
        // Dimension D (Florian Anwander's table): two BBDs, one LFO, inverted; button 1: 10 +-2 ms at 0.25 Hz, 2: 7.5 +-2.5 ms at 0.25 Hz,
        // 3: 7.5 +-1.5 ms at 0.5 Hz, 4: as 3 with each side's own dry signal 10 dB down; each side is its wet signal, its own dry signal and
        // the other side's (here its own again, see below), after an 80 Hz high pass.
        double hz = 0, lo = 0, hi = 0, wetGain = 1;
        switch (s_.type)
        {
            case JunoI: hz = 0.513, lo = 1.66, hi = 5.35, wetGain = 0.83; break;
            case JunoII: hz = 0.863, lo = 1.66, hi = 5.35, wetGain = 0.83; break;
            case JunoBoth: hz = 9.75, lo = 3.46, hi = 3.54, wetGain = 0.83; break; // measured 3.3-3.7 ms (+-20 cents) and 3.42-3.58: the user heard vibrato in both (2026-12-18)
            case Dimension:
            {
                const double centre[] { 10, 7.5, 7.5, 7.5 }, swing[] { 2, 2.5, 1.5, 1.5 };
                hz = button < 2 ? 0.25 : 0.5, lo = centre[button] - swing[button], hi = centre[button] + swing[button];
                break;
            }
            default: hz = 0.6; break; // Ensemble: its own slow and fast movement, below
        }
        const double own = s_.type == Dimension && button == 3 ? 0.316 : 1.0;
        // Each came out 2.5 to 6 dB under the dry sound (mean of a guitar, synth strings and a Rhodes, 2026-12-18): what moves partly
        // cancels, and the BBD's filter takes the top. Made up to ~1.3 dB under, as the wah is.
        double makeup = 1;
        switch (s_.type)
        {
            case JunoI:
            case JunoII: makeup = 1.36; break;     // +2.7 dB
            case JunoBoth: makeup = 1.43; break;   // +3.1 dB
            case Dimension: makeup = button == 3 ? 1.27 : 1.19; break; // +2.1 / +1.5 dB
            default: makeup = 1.58; break;         // Ensemble, +4.0 dB
        }
        const double toMs = 0.001 * rate_, cut = std::tan (M_PI * std::min (s_.type == Dimension ? 9000.0 : 8000.0, 0.45 * rate_) / rate_),
                     hpA = std::exp (-2 * M_PI * 80 / rate_);
        float* io[2] { l, r };
        for (int i = 0; i < n; ++i)
        {
            slow_ += hz / rate_;
            slow_ -= std::floor (slow_);
            fast_ += 6.0 / rate_;
            fast_ -= std::floor (fast_);
            const double tri = 1 - 2 * std::abs (2 * slow_ - 1); // -1..1
            std::array<double, 2> wet {}, in { io[0][i], io[1][i] };
            for (int c = 0; c < 2; ++c)
            {
                double x = in[size_t (c)];
                if (s_.type == Dimension) // a first-order high pass into the delay line only
                {
                    double& h = hp_[size_t (c)];
                    h = hpA * h + (1 - hpA) * x;
                    x -= h;
                }
                line_[size_t (c)][size_t (at_)] = float (x);
                double w = 0;
                if (s_.type == Ensemble) // three taps, each moved by a slow and a fast sine a third apart; the right side a sixth on
                {
                    for (int k = 0; k < 3; ++k)
                    {
                        const double p = k / 3.0 + c / 6.0;
                        const double ms = 6 + 1.6 * std::sin (2 * M_PI * (slow_ + p)) + 0.25 * std::sin (2 * M_PI * (fast_ + p));
                        w += read (c, ms * toMs) / 3;
                    }
                }
                else
                {
                    // I+II: the right side inverted too, as I and II are (the hardware moved both alike): heard as space more than as pitch
                    const double sweep = s_.type == JunoBoth ? (c == 0 ? 1 : -1) * std::sin (2 * M_PI * slow_) : (c == 0 ? tri : -tri);
                    w = read (c, (lo + (hi - lo) * (0.5 + 0.5 * sweep)) * toMs);
                }
                // the BBD's filters: a two-pole low pass on what comes out
                double &s1 = lp1_[size_t (c)], &s2 = lp2_[size_t (c)];
                const double hh = (w - (1.4142 + cut) * s1 - s2) / (1 + cut * (cut + 1.4142)), b = cut * hh + s1, lp = cut * b + s2;
                s1 = cut * hh + b;
                s2 = cut * b + lp;
                wet[size_t (c)] = lp;
            }
            for (int c = 0; c < 2; ++c)
            {
                const double x = in[size_t (c)];
                double y;
                // The Dimension D mixes in its own side's dry signal and the other side's; from a mono source that is twice the dry
                // signal, so here each side takes its own twice: a stereo source keeps its picture (the user, 2026-12-18: stereo in and
                // out is very important for acoustic guitars), a mono one sounds as on the hardware.
                if (s_.type == Dimension)
                    y = (wet[size_t (c)] + (own + 1) * x) / (2 + own);
                else
                    y = (x + wetGain * wet[size_t (c)]) / (1 + wetGain);
                io[c][i] = float (x * (1 - mix) + y * makeup * mix);
            }
            at_ = (at_ + 1) & (size_ - 1);
        }
    }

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
    double rate_ = 48000, phase_ = 0, slow_ = 0, fast_ = 0, locked_ = -1;
    int size_ = 1, at_ = 0, lastType_ = Chorus;
    std::array<std::vector<float>, 2> line_;
    std::array<double, 2> last_ {}, env_ {}, b1_ {}, b2_ {}, low1_ {}, low2_ {}, delay_ { -1, -1 }, pan_ { -1, -1 };
    std::array<std::array<double, 6>, 2> allpass_ {};
    std::array<double, 2> lp1_ {}, lp2_ {}, hp_ {};
};
} // namespace fx
