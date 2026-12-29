// SPDX-License-Identifier: GPL-3.0-or-later
// Reverb.h - eight Airwindows halls, plates, rooms and a space, two of each, all made at the start so a change of type allocates nothing.
// Two, because a hall switched away or off rings on unheard until it is empty: one taken up again is the other, so the one fading out
// keeps its tail. If that other still rings too (switched off, on and away again within the tail), an empty one is copied over it: one
// untouched hall of each type is kept for that (the user heard the old tail come back as "a slightly dull piano note", 2026-12-18, and
// JJazzLab found the second case at -68 dB).
// Around them, ours: a pre-delay, a low cut in front (a bass drum keeps out of the hall), a high cut behind, and the level of the hall.
#pragma once

#include "Airwindows.h"
#include "Eq.h"
#include "WebConvolver.h"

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
    enum Type { Cathedral, GuitarHall, Verbity, Plate140, Plate240, PlateA, WoodRoom, Space, WebAudio };
    static constexpr int kTypes = 9;
    static constexpr const char* kNames[] { "Cathedral (kCathedral5)", "Guitar Hall (kGuitarHall2)", "Verbity (Verbity2)", "Plate 140 (kPlate140)",
        "Plate 240 (kPlate240)", "Plate A (kPlateA)", "Wood Room (kWoodRoom)", "Space (Galactic3)", "Web Audio (convolver)" };
    static constexpr double kLongestPreDelay = 0.25;
    /** Seconds it may still sound after the input stops, at most: for a host that cuts at the end. */
    static double tailOf (int type) { return kTable[size_t (std::clamp (type, 0, int (kTable.size()) - 1))].tail + kLongestPreDelay; }

    struct Settings
    {
        int type = Cathedral;
        double length = 0.4, preDelay = 0.0, toneHz = 12000, lowCutHz = 200, mix = 0.25; // length and mix 0..1, pre-delay in seconds
    };

    Reverb()
    {
        for (int slot = 0; slot < kSlots; ++slot)
            verbs_[size_t (slot)] = remake (slot / 2);
        for (int type = 0; type < kTypes; ++type)
            empty_[size_t (type)] = remake (type);
    }

    /** The convolver's impulses are read or made here: allocates. now: before playing starts. */
    void update (bool now)
    {
        if (! chosen_)
            return;
        for (int k = 0; k < 2; ++k)
        {
            auto& c = static_cast<WebConvolver&> (*verbs_[size_t (WebAudio * 2 + k)]);
            c.setImpulse (impulse_);
            c.update (now);
        }
    }
    void setImpulse (int number) { impulse_ = number; }

    /** Allocates. */
    void prepare (double rate, int block)
    {
        rate_ = rate;
        for (int slot = 0; slot < kSlots; ++slot)
        {
            verbs_[size_t (slot)] = remake (slot / 2); // empty: no tail from before
            verbs_[size_t (slot)]->setSampleRate (float (rate));
        }
        for (int type = 0; type < kTypes; ++type)
        {
            empty_[size_t (type)] = remake (type);
            empty_[size_t (type)]->setSampleRate (float (rate));
        }
        use_ = {};
        size_ = int (kLongestPreDelay * rate) + 4;
        for (auto& l : line_)
            l.assign (size_t (size_), 0.0f);
        for (auto* buffers : { &in_, &wet_, &old_, &idle_ })
            for (auto& w : *buffers)
                w.assign (size_t (std::max (1, block)), 0.0f);
        at_ = 0;
        active_ = previous_ = -1;
        draining_ = {};
        quiet_ = {};
        cleared_ = true;
        lowCut_.clear();
        tone_.clear();
        made_ = {};
        set (s_, true);
    }
    void set (const Settings& s, bool always = false)
    {
        chosen_ = s.type == WebAudio;
        if (always || s.lowCutHz != made_.lowCutHz)
            lowCut_.lowCut (rate_, std::clamp (s.lowCutHz, 10.0, 0.45 * rate_));
        if (always || s.toneHz != made_.toneHz)
            tone_.highCut (rate_, std::clamp (s.toneHz, 100.0, 0.45 * rate_));
        if (always || s.type != made_.type || s.length != made_.length)
        {
            const int type = std::clamp (s.type, 0, int (kTable.size()) - 1);
            for (int k = 0; k < 2; ++k)
                apply (type * 2 + k, s.length);
        }
        made_ = s;
        s_ = s;
    }

    /** Adds the hall to what comes in. n is at most the block given to prepare. A new type takes over from the last in kFade seconds, and the
        last then dies away unheard. */
    void process (float* l, float* r, int n)
    {
        const int type = std::clamp (s_.type, 0, int (kTable.size()) - 1);
        if (active_ < 0 || active_ / 2 != type)
        {
            if (active_ >= 0 && previous_ < 0)
                previous_ = active_, xf_ = 0;
            else if (active_ >= 0) // a third while the second still fades in: the second goes quiet
                draining_[size_t (active_)] = true, quiet_[size_t (active_)] = 0;
            // this type's hall, unless it still rings (draining, or fading out): then its other, which has had time to empty
            int slot = type * 2 + use_[size_t (type)];
            if (draining_[size_t (slot)] || slot == previous_)
                use_[size_t (type)] ^= 1, slot ^= 1;
            if (draining_[size_t (slot)]) // that one rings too: emptied
            {
                copy (type, *verbs_[size_t (slot)], *empty_[size_t (type)]);
                apply (slot, s_.length);
            }
            inFade_ = active_ >= 0 ? 0.0f : 1.0f; // from another type: its input comes in; switched on (empty filters, idle): at once
            active_ = slot;
            draining_[size_t (slot)] = false;
        }
        cleared_ = false;
        const int pre = int (std::clamp (s_.preDelay, 0.0, kLongestPreDelay) * rate_);
        for (int i = 0; i < n; ++i)
        {
            line_[0][size_t (at_)] = float (lowCut_.run (0, l[i]));
            line_[1][size_t (at_)] = float (lowCut_.run (1, r[i]));
            const int from = at_ - pre < 0 ? at_ - pre + size_ : at_ - pre;
            in_[0][size_t (i)] = line_[0][size_t (from)];
            in_[1][size_t (i)] = line_[1][size_t (from)];
            at_ = at_ + 1 == size_ ? 0 : at_ + 1;
        }
        hall (active_, wet_, n);
        if (previous_ >= 0)
        {
            hall (previous_, old_, n);
            const float step = float (1 / (kFade * rate_));
            for (int i = 0; i < n; ++i)
            {
                xf_ = std::min (1.0f, xf_ + step);
                for (size_t c = 0; c < 2; ++c)
                    wet_[c][size_t (i)] = old_[c][size_t (i)] + xf_ * (wet_[c][size_t (i)] - old_[c][size_t (i)]);
            }
            if (xf_ >= 1)
            {
                draining_[size_t (previous_)] = true, quiet_[size_t (previous_)] = 0;
                previous_ = -1;
            }
        }
        const double mix = std::clamp (s_.mix, 0.0, 1.0);
        for (int i = 0; i < n; ++i)
        {
            l[i] = float (l[i] + mix * tone_.run (0, wet_[0][size_t (i)]));
            r[i] = float (r[i] + mix * tone_.run (1, wet_[1][size_t (i)]));
        }
        drainOthers (n);
    }

    /** The reverb is off: what still rings is fed silence until it is quiet, unheard, so it starts empty when switched on. */
    void idle (int n)
    {
        for (const int t : { active_, previous_ })
            if (t >= 0)
                draining_[size_t (t)] = true, quiet_[size_t (t)] = 0;
        active_ = previous_ = -1;
        if (!cleared_)
        {
            // what the filters and the pre-delay hold of the sound before would come out when it is switched on: a click into the hall
            for (auto& line : line_)
                std::fill (line.begin(), line.end(), 0.0f);
            lowCut_.clear();
            tone_.clear();
            cleared_ = true;
        }
        drainOthers (n);
    }
    /** Something still rings, or is to be drained. */
    bool busy() const { return active_ >= 0 || std::find (draining_.begin(), draining_.end(), true) != draining_.end(); }

private:
    static constexpr double kFade = 0.05; // seconds from one type to the next
    static constexpr int kSlots = 2 * kTypes; // two of each type

    /** One hall (a slot: its type * 2 + which of the two) over in_, into out, at its level. */
    void hall (int slot, std::array<std::vector<float>, 2>& out, int n)
    {
        std::copy (in_[0].begin(), in_[0].begin() + n, out[0].begin());
        std::copy (in_[1].begin(), in_[1].begin() + n, out[1].begin());
        // a hall just taken up hears its input come in over kFade, squared: what the low cut does with a sound that stops just then (a
        // step, ringing a millisecond) went into it at full level and rang on in the new type, -47 dB rms (tests: random sequences, 2026-12-21)
        if (slot == active_ && inFade_ < 1)
        {
            const float step = float (1 / (kFade * rate_));
            for (int i = 0; i < n; ++i)
            {
                const float g = inFade_ * inFade_;
                out[0][size_t (i)] *= g;
                out[1][size_t (i)] *= g;
                inFade_ = std::min (1.0f, inFade_ + step);
            }
        }
        float* io[2] { out[0].data(), out[1].data() };
        verbs_[size_t (slot)]->processReplacing (io, io, n);
        const float gain = float (kTable[size_t (slot / 2)].gain);
        for (auto& c : out)
            for (int i = 0; i < n; ++i)
                c[size_t (i)] *= gain;
    }
    /** Every hall to be drained, but not heard, gets silence; a second of silence out of it and it is empty. */
    void drainOthers (int n)
    {
        for (int t = 0; t < kSlots; ++t)
            if (draining_[size_t (t)] && t != active_ && t != previous_)
            {
                for (auto& c : idle_)
                    std::fill (c.begin(), c.begin() + n, 0.0f);
                float* io[2] { idle_[0].data(), idle_[1].data() };
                verbs_[size_t (t)]->processReplacing (io, io, n);
                float peak = 0;
                for (const auto& c : idle_)
                    for (int i = 0; i < n; ++i)
                        peak = std::max (peak, std::abs (c[size_t (i)]));
                quiet_[size_t (t)] = peak < 1e-7f ? quiet_[size_t (t)] + n : 0;
                if (quiet_[size_t (t)] > int (rate_))
                    draining_[size_t (t)] = false;
            }
    }

    struct Table
    {
        int count, length;            // the number of parameters, and which is the length
        std::array<float, 6> fixed;   // the others: fully wet, as on the listening page
        double gain;                  // evens out the loudness of the seven at 40 % length, measured (tests: "Each hall rings ...")
        double longest;               // the most of its length: Verbity2 above 0.75 rings on for ever (above -80 dBFS after 90 s)
        double tail;                  // seconds above -80 dBFS after a loud sound at its longest, measured (tests: "probe: tails")
        bool inverted = false;        // its length parameter shortens: Galactic3's Replace
    };
    // the settings chosen for the listening page (common/build/fx-proto/verbs.json), all wet
    static constexpr std::array<Table, kTypes> kTable { {
        { 6, 0, { 0.2f, 0.5f, 0.24f, 0.5f, 0.5f, 1.0f }, 2.92, 1, 24 },  // kCathedral5: Regen, Derez, Filter, EarlyRF, Position, Dry/Wet
        { 6, 0, { 0.4f, 0.5f, 0.5f, 0.5f, 0.5f, 1.0f }, 1.66, 1, 13 },   // kGuitarHall2: the same
        { 4, 1, { 0.5f, 0.4f, 0.5f, 1.0f, 0, 0 }, 0.266, 0.72, 21 }, // Verbity2: RmSize, Sustain, Mulch, Wetness
        { 5, 1, { 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0 }, 1.24, 1, 11 },     // kPlate140: Input, Regen, DeRez, Predelay (ours instead), Wetness
        { 5, 1, { 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0 }, 1.29, 1, 5 },      // kPlate240: the same
        { 5, 1, { 1.0f, 0.6f, 1.0f, 0.0f, 1.0f, 0 }, 0.45, 1, 5 },       // kPlateA: InputPad, Damping, Low Cut, Predelay (ours instead), Wetness
        { 6, 0, { 0.4f, 0.5f, 0.25f, 0.5f, 0.75f, 1.0f }, 1.12, 1, 10 }, // kWoodRoom: as kCathedral5
        // Galactic3: Replace (1 - length; at 0 it lets nothing in, silent: length stops at 0.8), Brightness, Detune (0.05: more drifts the pitch, "wobbly" on a pad), Derez, Bigness, Dry/Wet
        { 6, 0, { 0.6f, 0.5f, 0.05f, 1.0f, 1.0f, 1.0f }, 2.2, 0.8, 52, true },
        { 1, 0, { 0, 0, 0, 0, 0, 0 }, 2.2, 1, 10 }, // the convolver: its length; 2.2 over the node's own level, as loud as the others; a WAV up to 10 s
    } };

    /** The type's settings into one slot. */
    void apply (int slot, double length)
    {
        const auto& t = kTable[size_t (slot / 2)];
        auto& v = *verbs_[size_t (slot)];
        for (int i = 0; i < t.count; ++i)
            v.setParameter (i, i == t.length ? float (t.inverted ? 1 - std::clamp (length, 0.0, t.longest) : std::clamp (length, 0.0, t.longest)) : t.fixed[size_t (i)]);
    }
    /** An empty hall of the type over one that rings: allocates nothing. */
    static void copy (int t, AudioEffect& to, const AudioEffect& from)
    {
        switch (t)
        {
            case Cathedral: return aw::copy_kCathedral5 (to, from);
            case GuitarHall: return aw::copy_kGuitarHall2 (to, from);
            case Verbity: return aw::copy_Verbity2 (to, from);
            case Plate140: return aw::copy_kPlate140 (to, from);
            case Plate240: return aw::copy_kPlate240 (to, from);
            case PlateA: return aw::copy_kPlateA (to, from);
            case Space: return aw::copy_Galactic3 (to, from);
            case WebAudio: return static_cast<WebConvolver&> (to).reset();
            default: return aw::copy_kWoodRoom (to, from);
        }
    }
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
            case Space: return aw::make_Galactic3();
            case WebAudio: return std::make_unique<WebConvolver>();
            default: return aw::make_kWoodRoom();
        }
    }

    Settings s_, made_;
    std::atomic<int> impulse_ { 0 };
    std::atomic<bool> chosen_ { false }; // the convolver is the type set
    double rate_ = 48000;
    int size_ = 1, at_ = 0;
    std::array<std::unique_ptr<AudioEffect>, kSlots> verbs_;
    std::array<std::unique_ptr<AudioEffect>, kTypes> empty_; // one of each type, never run: copied over a slot to empty it
    std::array<int, kTypes> use_ {}; // which of a type's two is taken up next
    std::array<std::vector<float>, 2> line_, in_, wet_, old_, idle_;
    int active_ = -1, previous_ = -1; // the slot heard, and the one it takes over from
    float xf_ = 1, inFade_ = 1; // the cross-fade from the last type, and the new hall's input coming in
    std::array<bool, kSlots> draining_ {};
    std::array<int, kSlots> quiet_ {};
    bool cleared_ = true;
    Biquad lowCut_, tone_;
};
} // namespace fx
