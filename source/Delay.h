// SPDX-License-Identifier: GPL-3.0-or-later
// Delay.h - an echo in time with the song, or in milliseconds. Each repeat is darker than the last; ping-pong sends them from side to side.
// The prototype on the listening page (2026-12-17) did this offline; this is the same for the audio thread.
#pragma once

#include "Eq.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace fx
{
class Delay
{
public:
    static constexpr double kLongest = 2.5; // seconds
    struct Settings
    {
        double seconds = 0.5, feedback = 0.35, toneHz = 5000, mix = 0.3; // feedback and mix 0..1
        bool pingPong = false;
    };

    /** Allocates. */
    void prepare (double rate)
    {
        rate_ = rate;
        size_ = int (kLongest * rate) + 4;
        for (auto& l : line_)
            l.assign (size_t (size_), 0.0f);
        clear();
    }
    void clear()
    {
        for (auto& l : line_)
            std::fill (l.begin(), l.end(), 0.0f);
        at_ = 0;
        delay_ = -1;
        tone_.clear();
        lowCut_.clear();
        toneHz_ = -1;
    }
    void set (const Settings& s)
    {
        s_ = s;
        if (s.toneHz != toneHz_)
        {
            toneHz_ = s.toneHz;
            tone_.highCut (rate_, std::min (s.toneHz, 0.45 * rate_));
            lowCut_.lowCut (rate_, 150); // the repeats keep out of the bass
        }
    }

    /** Adds the repeats to what comes in. */
    void process (float* l, float* r, int n)
    {
        const double want = std::clamp (s_.seconds, 0.001, kLongest) * rate_, fb = std::clamp (s_.feedback, 0.0, 0.95), mix = std::clamp (s_.mix, 0.0, 1.0);
        const double glide = 1 - std::exp (-1 / (0.05 * rate_)); // a new time slides like tape, 50 ms
        for (int i = 0; i < n; ++i)
        {
            delay_ = delay_ < 0 ? want : delay_ + glide * (want - delay_);
            const double wl = read (0), wr = read (1);
            const double tl = lowCut_.run (0, tone_.run (0, wl)), tr = lowCut_.run (1, tone_.run (1, wr));
            if (s_.pingPong) // what comes in starts on the left, each repeat changes side
            {
                line_[0][size_t (at_)] = float (0.5 * (l[i] + r[i]) + fb * tr);
                line_[1][size_t (at_)] = float (fb * tl);
            }
            else
            {
                line_[0][size_t (at_)] = float (l[i] + fb * tl);
                line_[1][size_t (at_)] = float (r[i] + fb * tr);
            }
            l[i] = float (l[i] + mix * wl);
            r[i] = float (r[i] + mix * wr);
            at_ = at_ + 1 == size_ ? 0 : at_ + 1;
        }
    }

private:
    double read (int c) const
    {
        double q = at_ - delay_;
        if (q < 0)
            q += size_;
        const int i = int (q);
        const double f = q - i;
        const auto& line = line_[size_t (c)];
        return line[size_t (i)] * (1 - f) + line[size_t (i + 1 == size_ ? 0 : i + 1)] * f;
    }

    Settings s_;
    double rate_ = 48000, delay_ = -1, toneHz_ = -1;
    int size_ = 1, at_ = 0;
    std::array<std::vector<float>, 2> line_;
    Biquad tone_, lowCut_;
};
} // namespace fx
