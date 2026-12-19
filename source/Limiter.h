// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace fx
{
/** A brickwall limiter with look-ahead, for the end of a master chain: no sample out is above the ceiling.

    Both sides share one gain, so the image stays where it is. For each sample in, the gain it needs is ceiling / peak (1 when it is under).
    The gain used is the lowest needed in the next kLookAhead, rising again over kRelease, then averaged over the same look-ahead: the
    average of gains that are each at most what the sample needs is at most that, so the ceiling holds, and the gain falls over the look-ahead
    instead of at once, which is what keeps it from being heard. The sound comes out kLookAhead late: the latency the host is told.

    Sample peaks, not true peaks: a ceiling of -1 dB leaves room for the peaks between the samples. */
class Limiter
{
public:
    static constexpr double kLookAhead = 0.0015, kRelease = 0.1; // seconds

    /** Not on the audio thread: it allocates. */
    void prepare (double rate)
    {
        lookAhead_ = std::max (1, int (std::lround (kLookAhead * rate)));
        const auto w = size_t (lookAhead_ + 1);
        inL_.assign (w, 0);
        inR_.assign (w, 0);
        need_.assign (w, 1);
        used_.assign (w, 1);
        release_ = float (std::exp (-1 / (kRelease * rate)));
        clear();
    }
    /** Empty: what it held is gone, the gain back at 1. */
    void clear()
    {
        std::fill (inL_.begin(), inL_.end(), 0.0f);
        std::fill (inR_.begin(), inR_.end(), 0.0f);
        std::fill (need_.begin(), need_.end(), 1.0f);
        std::fill (used_.begin(), used_.end(), 1.0f);
        sum_ = double (used_.size());
        gain_ = 1;
        lowest_ = 1;
        at_ = 0;
    }
    void setCeiling (double db) { ceiling_ = float (std::pow (10.0, db / 20) * 0.9999); } // a hair under, for the rounding of the average
    /** Samples late. */
    int latency() const { return lookAhead_; }
    /** The lowest gain it gave since the last call (1: it gave none), for a meter. */
    float takeLowest()
    {
        const float g = lowest_;
        lowest_ = 1;
        return g;
    }

    void process (float* l, float* r, int n)
    {
        const auto w = need_.size();
        for (int i = 0; i < n; ++i)
        {
            const float peak = std::max (std::abs (l[i]), std::abs (r[i]));
            inL_[at_] = l[i];
            inR_[at_] = r[i];
            need_[at_] = peak > ceiling_ ? ceiling_ / peak : 1.0f;
            const float lowest = *std::min_element (need_.begin(), need_.end());
            gain_ = lowest < gain_ ? lowest : lowest + (gain_ - lowest) * release_; // down at once, up slowly: never above the lowest
            sum_ += double (gain_) - used_[at_];
            used_[at_] = gain_;
            const auto oldest = (at_ + 1) % w; // the sample that came in kLookAhead ago, which every gain in the window covers
            const float g = std::min (1.0f, float (sum_ / double (w)));
            lowest_ = std::min (lowest_, g);
            l[i] = inL_[oldest] * g;
            r[i] = inR_[oldest] * g;
            at_ = oldest;
            if (at_ == 0) // the running sum drifts; count it again once a window
            {
                sum_ = 0;
                for (const float u : used_)
                    sum_ += u;
            }
        }
    }

private:
    std::vector<float> inL_, inR_, need_, used_;
    double sum_ = 0;
    float gain_ = 1, lowest_ = 1, release_ = 0.99f, ceiling_ = 0.89f;
    int lookAhead_ = 1;
    size_t at_ = 0;
};
} // namespace fx
