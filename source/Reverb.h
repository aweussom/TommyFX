// SPDX-License-Identifier: GPL-3.0-or-later
// Reverb.h - seven Airwindows halls, plates and rooms, all made at the start so a change of type allocates nothing.
// Around them, ours: a pre-delay, a low cut in front (a bass drum keeps out of the hall), a high cut behind, and the level of the hall.
#pragma once

#include "Airwindows.h"
#include "Eq.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <vector>

namespace fx
{
class Reverb
{
public:
    // saved in projects: new ones at the end
    enum Type { Cathedral, GuitarHall, Verbity, Plate140, Plate240, PlateA, WoodRoom };
    static constexpr const char* kNames[] { "Cathedral (kCathedral5)", "Guitar Hall (kGuitarHall2)", "Verbity (Verbity2)", "Plate 140 (kPlate140)",
        "Plate 240 (kPlate240)", "Plate A (kPlateA)", "Wood Room (kWoodRoom)" };
    static constexpr double kLongestPreDelay = 0.25;

    struct Settings
    {
        int type = Cathedral;
        double length = 0.4, preDelay = 0.0, toneHz = 12000, lowCutHz = 200, mix = 0.25; // length and mix 0..1, pre-delay in seconds
    };

    Reverb()
    {
        verbs_ = { aw::make_kCathedral5(), aw::make_kGuitarHall2(), aw::make_Verbity2(), aw::make_kPlate140(), aw::make_kPlate240(), aw::make_kPlateA(),
            aw::make_kWoodRoom() };
    }

    /** Allocates. */
    void prepare (double rate, int block)
    {
        rate_ = rate;
        for (size_t t = 0; t < verbs_.size(); ++t)
        {
            verbs_[t] = remake (int (t)); // empty: no tail from before
            verbs_[t]->setSampleRate (float (rate));
        }
        size_ = int (kLongestPreDelay * rate) + 4;
        for (auto& l : line_)
            l.assign (size_t (size_), 0.0f);
        for (auto& w : wet_)
            w.assign (size_t (std::max (1, block)), 0.0f);
        at_ = 0;
        lowCut_.clear();
        tone_.clear();
        made_ = {};
        set (s_, true);
    }
    void set (const Settings& s, bool always = false)
    {
        if (always || s.lowCutHz != made_.lowCutHz)
            lowCut_.lowCut (rate_, std::clamp (s.lowCutHz, 10.0, 0.45 * rate_));
        if (always || s.toneHz != made_.toneHz)
            tone_.highCut (rate_, std::clamp (s.toneHz, 100.0, 0.45 * rate_));
        if (always || s.type != made_.type || s.length != made_.length)
        {
            const auto& t = kTable[size_t (std::clamp (s.type, 0, int (kTable.size()) - 1))];
            auto& v = *verbs_[size_t (std::clamp (s.type, 0, int (verbs_.size()) - 1))];
            for (int i = 0; i < t.count; ++i)
                v.setParameter (i, i == t.length ? float (std::clamp (s.length, 0.0, 1.0)) : t.fixed[size_t (i)]);
        }
        made_ = s;
        s_ = s;
    }

    /** Adds the hall to what comes in. n is at most the block given to prepare. */
    void process (float* l, float* r, int n)
    {
        auto& v = *verbs_[size_t (std::clamp (s_.type, 0, int (verbs_.size()) - 1))];
        const int pre = int (std::clamp (s_.preDelay, 0.0, kLongestPreDelay) * rate_);
        float* wl = wet_[0].data();
        float* wr = wet_[1].data();
        for (int i = 0; i < n; ++i)
        {
            line_[0][size_t (at_)] = float (lowCut_.run (0, l[i]));
            line_[1][size_t (at_)] = float (lowCut_.run (1, r[i]));
            const int from = at_ - pre < 0 ? at_ - pre + size_ : at_ - pre;
            wl[i] = line_[0][size_t (from)];
            wr[i] = line_[1][size_t (from)];
            at_ = at_ + 1 == size_ ? 0 : at_ + 1;
        }
        float* io[2] { wl, wr };
        v.processReplacing (io, io, n);
        const double mix = std::clamp (s_.mix, 0.0, 1.0) * kTable[size_t (std::clamp (s_.type, 0, int (kTable.size()) - 1))].gain;
        for (int i = 0; i < n; ++i)
        {
            l[i] = float (l[i] + mix * tone_.run (0, wl[i]));
            r[i] = float (r[i] + mix * tone_.run (1, wr[i]));
        }
    }

    /** Feeds the hall silence and throws away what comes out, so a hall switched off dies away unheard. Out: the loudest of what came out. */
    float drain (int n)
    {
        std::fill (wet_[0].begin(), wet_[0].begin() + n, 0.0f);
        std::fill (wet_[1].begin(), wet_[1].begin() + n, 0.0f);
        std::fill (line_[0].begin(), line_[0].end(), 0.0f);
        std::fill (line_[1].begin(), line_[1].end(), 0.0f);
        lowCut_.clear(); // or what they hold of the sound before would click into the hall when it is switched on
        tone_.clear();
        float* io[2] { wet_[0].data(), wet_[1].data() };
        verbs_[size_t (std::clamp (s_.type, 0, int (verbs_.size()) - 1))]->processReplacing (io, io, n);
        float peak = 0;
        for (int i = 0; i < n; ++i)
            peak = std::max ({ peak, std::abs (wet_[0][size_t (i)]), std::abs (wet_[1][size_t (i)]) });
        return peak;
    }

private:
    struct Table
    {
        int count, length;            // the number of parameters, and which is the length
        std::array<float, 6> fixed;   // the others: fully wet, as on the listening page
        double gain;                  // evens out the loudness of the seven at 40 % length, measured (tests: "Each hall rings ...")
    };
    // the settings chosen for the listening page (common/build/fx-proto/verbs.json), all wet
    static constexpr std::array<Table, 7> kTable { {
        { 6, 0, { 0.2f, 0.5f, 0.24f, 0.5f, 0.5f, 1.0f }, 2.92 },  // kCathedral5: Regen, Derez, Filter, EarlyRF, Position, Dry/Wet
        { 6, 0, { 0.4f, 0.5f, 0.5f, 0.5f, 0.5f, 1.0f }, 1.66 },   // kGuitarHall2: the same
        { 4, 1, { 0.5f, 0.4f, 0.5f, 1.0f, 0, 0 }, 0.266 },         // Verbity2: RmSize, Sustain, Mulch, Wetness
        { 5, 1, { 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0 }, 1.24 },     // kPlate140: Input, Regen, DeRez, Predelay (ours instead), Wetness
        { 5, 1, { 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0 }, 1.29 },     // kPlate240: the same
        { 5, 1, { 1.0f, 0.6f, 1.0f, 0.0f, 1.0f, 0 }, 0.45 },      // kPlateA: InputPad, Damping, Low Cut, Predelay (ours instead), Wetness
        { 6, 0, { 0.4f, 0.5f, 0.25f, 0.5f, 0.75f, 1.0f }, 1.12 }, // kWoodRoom: as kCathedral5
    } };

    static std::unique_ptr<AudioEffect> remake (int t)
    {
        switch (t)
        {
            case Cathedral: return aw::make_kCathedral5();
            case GuitarHall: return aw::make_kGuitarHall2();
            case Verbity: return aw::make_Verbity2();
            case Plate140: return aw::make_kPlate140();
            case Plate240: return aw::make_kPlate240();
            case PlateA: return aw::make_kPlateA();
            default: return aw::make_kWoodRoom();
        }
    }

    Settings s_, made_;
    double rate_ = 48000;
    int size_ = 1, at_ = 0;
    std::array<std::unique_ptr<AudioEffect>, 7> verbs_;
    std::array<std::vector<float>, 2> line_, wet_;
    Biquad lowCut_, tone_;
};
} // namespace fx
