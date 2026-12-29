// SPDX-License-Identifier: GPL-3.0-or-later
#include <PluginProcessor.h>
#include <PluginEditor.h>

#include <juce_audio_formats/juce_audio_formats.h>
#include <catch2/catch_test_macros.hpp>

#include <random>
#include <set>

namespace
{
constexpr double kPi = 3.14159265358979;

void set (PluginProcessor& p, const char* id, float v)
{
    auto* q = p.state.getParameter (id);
    q->setValueNotifyingHost (q->convertTo0to1 (v));
}
struct Out
{
    std::vector<float> l, r;
    double load = 0;
};
/** Runs a source through, in blocks; the source gives (left, right) for a time. */
template <class Source>
Out run (PluginProcessor& p, double rate, double seconds, Source source, int block = 256)
{
    Out o;
    juce::AudioBuffer<float> b (2, block);
    const int n = int (seconds * rate) / block * block;
    const auto t0 = juce::Time::getHighResolutionTicks();
    for (int at = 0; at < n; at += block)
    {
        for (int i = 0; i < block; ++i)
        {
            const auto [x, y] = source (at + i, rate);
            b.setSample (0, i, x);
            b.setSample (1, i, y);
        }
        juce::MidiBuffer none;
        p.processBlock (b, none);
        o.l.insert (o.l.end(), b.getReadPointer (0), b.getReadPointer (0) + block);
        o.r.insert (o.r.end(), b.getReadPointer (1), b.getReadPointer (1) + block);
    }
    o.load = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0) / (n / rate);
    return o;
}
/** Chooses one of fx::Reverb's eight, by type and plate. */
void hall (PluginProcessor& p, int t)
{
    for (int type = 0; type < int (std::size (kReverbTypes)); ++type)
        for (int plate = 0; plate < int (std::size (kPlates)); ++plate)
            if (hallOf (type, plate) == t)
            {
                set (p, ids::verbType, float (type));
                set (p, ids::verbPlate, float (plate));
                return;
            }
}

auto sine (double hz, float level = 0.25f)
{
    return [=] (int i, double rate) {
        const float x = level * float (std::sin (2 * kPi * hz * i / rate));
        return std::pair { x, x };
    };
}
auto impulse()
{
    return [] (int i, double) { return std::pair { i == 0 ? 0.5f : 0.0f, i == 0 ? 0.5f : 0.0f }; };
}
auto music() // a chord and some noise, like a track
{
    auto noise = std::make_shared<std::minstd_rand> (7);
    return [noise] (int i, double rate) {
        double x = 0;
        for (const double f : { 110.0, 220.0, 277.18, 329.63, 440.0, 1760.0 })
            x += std::sin (2 * kPi * f * i / rate) * 0.04;
        x += 0.02 * (double ((*noise)()) / double (std::minstd_rand::max()) - 0.5);
        const float y = float (x * (0.6 + 0.4 * std::sin (2 * kPi * 2 * i / rate)));
        return std::pair { y, y * 0.9f };
    };
}
double db (const std::vector<float>& x, double from, double to, double rate)
{
    double s = 0;
    const auto a = size_t (from * rate), b = std::min (x.size(), size_t (to * rate));
    for (auto i = a; i < b; ++i)
        s += double (x[i]) * x[i];
    return 10 * std::log10 (s / double (std::max<size_t> (1, b - a)) + 1e-30);
}
bool finite (const Out& o)
{
    for (const auto* v : { &o.l, &o.r })
        for (const float x : *v)
            if (!std::isfinite (x) || std::abs (x) > 20)
                return false;
    return true;
}
/** The time the energy of what is left falls from -5 to -25 dB, times three: T60 from T20. */
double t60 (const std::vector<float>& x, double rate, size_t from)
{
    std::vector<double> e (x.size() - from);
    double sum = 0;
    for (size_t i = x.size(); i-- > from;)
        e[i - from] = sum += double (x[i]) * x[i];
    size_t a = 0, b = 0;
    for (size_t i = 0; i < e.size(); ++i)
    {
        const double d = 10 * std::log10 (e[i] / e[0] + 1e-30);
        if (a == 0 && d < -5)
            a = i;
        if (d < -25)
        {
            b = i;
            break;
        }
    }
    return b > a ? 3.0 * double (b - a) / rate : 99;
}
} // namespace

TEST_CASE ("With everything off the sound goes through untouched")
{
    PluginProcessor p;
    p.prepareToPlay (48000, 256);
    const auto o = run (p, 48000, 1, music());
    auto src = music();
    for (size_t i = 0; i < o.l.size(); ++i)
    {
        const auto [x, y] = src (int (i), 48000);
        REQUIRE (o.l[i] == x);
        REQUIRE (o.r[i] == y);
    }
}

TEST_CASE ("Every effect, every type, at every sample rate: finite, and not much louder")
{
    struct Case
    {
        const char* on;
        const char* choice;
        int count;
    };
    for (const auto& c : { Case { ids::eqOn, nullptr, 1 }, Case { ids::compOn, nullptr, 1 }, Case { ids::modOn, ids::modType, 11 }, Case { ids::delayOn, ids::delayNote, 11 },
             Case { ids::verbOn, ids::verbType, int (std::size (kReverbTypes)) } })
        for (int k = 0; k < c.count; ++k)
            for (const double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
            {
                PluginProcessor p;
                set (p, c.on, 1);
                if (c.choice == ids::verbType)
                    hall (p, k);
                else if (c.choice != nullptr)
                    set (p, c.choice, float (k));
                set (p, ids::eqLowDb, 6);
                set (p, ids::eqMidDb, -6);
                set (p, ids::eqHighDb, 6);
                set (p, ids::eqLowCut, 60);
                set (p, ids::modFeedback, 60);
                p.prepareToPlay (rate, 512);
                const auto o = run (p, rate, 2.5, music(), 480); // a block that is not a power of two
                INFO (c.on << " " << k << " at " << rate);
                CHECK (finite (o));
                CHECK (db (o.l, 0.5, 2.5, rate) < -12);
            }
}

TEST_CASE ("The equalizer raises and lowers where it says")
{
    const double rate = 48000;
    auto gain = [&] (const char* id, float v, double hz, const char* other = nullptr, float otherValue = 0) {
        PluginProcessor p;
        set (p, ids::eqOn, 1);
        set (p, id, v);
        if (other != nullptr)
            set (p, other, otherValue);
        p.prepareToPlay (rate, 256);
        const auto o = run (p, rate, 1, sine (hz));
        return db (o.l, 0.5, 1, rate) - 10 * std::log10 (0.25 * 0.25 / 2);
    };
    CHECK (std::abs (gain (ids::eqLowDb, 6, 30) - 6) < 0.5);
    CHECK (std::abs (gain (ids::eqLowDb, 6, 3000)) < 0.3);
    CHECK (std::abs (gain (ids::eqMidDb, -9, 1000) + 9) < 0.2);
    CHECK (std::abs (gain (ids::eqMidDb, -9, 3000, ids::eqMidHz, 3000) + 9) < 0.2);
    CHECK (std::abs (gain (ids::eqHighDb, 6, 18000) - 6) < 0.6);
    CHECK (std::abs (gain (ids::eqHighDb, 6, 200)) < 0.3);
    CHECK (gain (ids::eqLowCut, 200, 40) < -20);
    CHECK (std::abs (gain (ids::eqLowCut, 200, 2000)) < 0.2);
}

TEST_CASE ("The delay is in time with the song")
{
    const double rate = 48000;
    for (const auto& [note, seconds] : std::vector<std::pair<int, double>> { { 6, 0.5 }, { 4, 0.375 }, { 3, 0.25 }, { 0, 0.375 } })
    {
        PluginProcessor p;
        set (p, ids::delayOn, 1);
        set (p, ids::delayNote, float (note)); // no host: 120 bpm; Free: 375 ms
        set (p, ids::delayPingPong, 0);
        set (p, ids::delayTone, 16000);
        p.prepareToPlay (rate, 256);
        const auto o = run (p, rate, 2, impulse());
        size_t loudest = 1000;
        for (size_t i = 1000; i < o.l.size(); ++i)
            if (std::abs (o.l[i]) > std::abs (o.l[loudest]))
                loudest = i;
        INFO ("note " << note);
        CHECK (std::abs (double (loudest) / rate - seconds) < 0.002);
        CHECK (std::abs (p.delaySeconds (PluginProcessor::kDefaultBpm) - seconds) < 1e-9);
    }
    PluginProcessor p;
    set (p, ids::delayNote, 6);
    CHECK (std::abs (p.delaySeconds (90) - 60.0 / 90) < 1e-9);
}

TEST_CASE ("Ping-pong: the first echo on the left, the next on the right")
{
    const double rate = 48000;
    PluginProcessor p;
    set (p, ids::delayOn, 1);
    set (p, ids::delayNote, 6);
    set (p, ids::delayFeedback, 60);
    p.prepareToPlay (rate, 256);
    const auto o = run (p, rate, 1.4, [] (int i, double) { return std::pair { i == 0 ? 0.5f : 0.0f, i == 0 ? 0.5f : 0.0f }; });
    CHECK (db (o.l, 0.45, 0.6, rate) > db (o.r, 0.45, 0.6, rate) + 20);
    CHECK (db (o.r, 0.95, 1.1, rate) > db (o.l, 0.95, 1.1, rate) + 20);
}

TEST_CASE ("Each hall rings, longer with more length, and its level is that of the others")
{
    const double rate = 48000;
    std::vector<double> levels;
    for (int type = 0; type < fx::Reverb::kTypes; ++type)
    {
        double before = 0;
        for (const float length : { 20.0f, 40.0f, 60.0f })
        {
            PluginProcessor p;
            set (p, ids::verbOn, 1);
            hall (p, type);
            set (p, ids::verbLength, length);
            set (p, ids::verbLowCut, 20);
            set (p, ids::verbMix, 100);
            p.prepareToPlay (rate, 256);
            const auto o = run (p, rate, 10, [] (int i, double r) { // a burst of noise, 20 ms
                static std::minstd_rand noise (3);
                const float x = i < int (0.02 * r) ? 0.3f * (float (noise()) / float (std::minstd_rand::max()) - 0.5f) : 0.0f;
                return std::pair { x, x };
            });
            const double t = t60 (o.l, rate, size_t (0.05 * rate));
            WARN (fx::Reverb::kNames[type] << ", length " << length << " %: T60 " << t << " s, level " << db (o.l, 0.05, 1.05, rate) << " dB");
            CHECK (finite (o));
            CHECK (t > 0.3);
            CHECK (t > before * 0.95);
            before = t;
            if (length == 40.0f)
                levels.push_back (db (o.l, 0.05, 1.05, rate));
        }
    }
    const auto [lo, hi] = std::minmax_element (levels.begin(), levels.end());
    CHECK (*hi - *lo < 2);
}

TEST_CASE ("The hall's low cut keeps a bass drum out of it")
{
    const double rate = 48000;
    auto wet = [&] (double hz) {
        PluginProcessor p;
        set (p, ids::verbOn, 1);
        set (p, ids::verbMix, 100);
        p.prepareToPlay (rate, 256);
        const auto o = run (p, rate, 3, sine (hz));
        std::vector<float> w (o.l.size());
        auto src = sine (hz);
        for (size_t i = 0; i < w.size(); ++i)
            w[i] = o.l[i] - src (int (i), rate).first;
        return db (w, 1, 3, rate);
    };
    const double kick = wet (50), voice = wet (1000);
    WARN ("50 Hz into the hall: " << kick - voice << " dB against 1 kHz");
    CHECK (kick < voice - 15);
}

TEST_CASE ("A hall switched off dies away unheard, and starts empty when switched on")
{
    const double rate = 48000;
    PluginProcessor p;
    set (p, ids::verbOn, 1);
    set (p, ids::verbType, 0);
    set (p, ids::verbLength, 60);
    p.prepareToPlay (rate, 256);
    run (p, rate, 1, music());
    set (p, ids::verbOn, 0);
    const auto off = run (p, rate, 30, [] (int, double) { return std::pair { 0.0f, 0.0f }; });
    CHECK (db (off.l, 0.05, 30, rate) < -200); // after the fade
    set (p, ids::verbOn, 1);
    const auto on = run (p, rate, 1, [] (int, double) { return std::pair { 0.0f, 0.0f }; });
    CHECK (db (on.l, 0, 1, rate) < -100);
}

TEST_CASE ("Modulation: a tremolo moves the level at its rate, a chorus keeps it")
{
    const double rate = 48000;
    PluginProcessor p;
    set (p, ids::modOn, 1);
    set (p, ids::modType, 3);
    set (p, ids::modRate, 4);
    set (p, ids::modDepth, 100);
    p.prepareToPlay (rate, 256);
    const auto o = run (p, rate, 2, sine (1000));
    double lo = 1e9, hi = -1e9;
    for (double t = 0.5; t < 1.5; t += 0.01)
    {
        const double d = db (o.l, t, t + 0.01, rate);
        lo = std::min (lo, d), hi = std::max (hi, d);
    }
    CHECK (hi - lo > 20);

    PluginProcessor q;
    set (q, ids::modOn, 1);
    set (q, ids::modType, 0);
    q.prepareToPlay (rate, 256);
    const auto c = run (q, rate, 2, sine (440));
    CHECK (std::abs (db (c.l, 0.5, 2, rate) - 10 * std::log10 (0.25 * 0.25 / 2)) < 3);
}

TEST_CASE ("Every chorus keeps a stereo source stereo: a sound on the left only stays on the left")
{
    const double rate = 48000;
    for (int type : { 0, 6, 7, 8, 9, 10 })
        for (int depth : { 10, 40, 60, 90 }) // Dimension's four buttons
        {
            PluginProcessor p;
            set (p, ids::modOn, 1);
            set (p, ids::modType, float (type));
            set (p, ids::modDepth, float (depth));
            set (p, ids::modMix, 100);
            p.prepareToPlay (rate, 256);
            juce::AudioBuffer<float> b (2, 256);
            juce::MidiBuffer midi;
            double left = 0, right = 0;
            for (int block = 0; block < int (rate / 256); ++block)
            {
                for (int i = 0; i < 256; ++i)
                {
                    b.setSample (0, i, float (0.3 * std::sin (2 * M_PI * 440 * (block * 256 + i) / rate)));
                    b.setSample (1, i, 0.0f);
                }
                p.processBlock (b, midi);
                for (int i = 0; i < 256; ++i)
                    left += double (b.getSample (0, i)) * b.getSample (0, i), right += double (b.getSample (1, i)) * b.getSample (1, i);
            }
            INFO ("type " << type << ", depth " << depth);
            CHECK (right < left * 1e-6);
        }
}

TEST_CASE ("Nothing old comes back: a reverb or a chorus taken up again starts empty")
{
    // the user heard "a slightly dull piano note" while changing effects as a song played (2026-12-18): a hall switched off, or away
    // from, rang on unheard, and came back when taken up again
    const double rate = 48000;
    const auto silence = [] (int, double) { return std::pair { 0.0f, 0.0f }; };
    const auto peak = [] (const Out& o) {
        float m = 0;
        for (const auto* c : { &o.l, &o.r })
            for (const float x : *c)
                m = std::max (m, std::abs (x));
        return m;
    };
    SECTION ("the reverb switched off and on again")
    {
        PluginProcessor p;
        set (p, ids::verbOn, 1);
        set (p, ids::verbType, 0); // the cathedral: the longest tail
        set (p, ids::verbLength, 100);
        p.prepareToPlay (rate, 256);
        run (p, rate, 1, music());
        set (p, ids::verbOn, 0);
        run (p, rate, 1, silence);
        set (p, ids::verbOn, 1);
        CHECK (peak (run (p, rate, 1, silence)) < 1e-5f);
    }
    SECTION ("the reverb's type changed away and back")
    {
        PluginProcessor p;
        set (p, ids::verbOn, 1);
        set (p, ids::verbType, 0);
        set (p, ids::verbLength, 100);
        p.prepareToPlay (rate, 256);
        run (p, rate, 1, music());
        run (p, rate, 0.5, silence); // the plate taken up in silence: it hears nothing of the music
        set (p, ids::verbType, 5);
        run (p, rate, 1, silence);
        set (p, ids::verbType, 0);
        CHECK (peak (run (p, rate, 1, silence)) < 1e-5f);
    }
    SECTION ("off, on and away again within the tail, then back: both of the type's halls rang (JJazzLab's case)")
    {
        PluginProcessor p;
        set (p, ids::verbOn, 1);
        set (p, ids::verbType, 0);
        set (p, ids::verbLength, 100);
        p.prepareToPlay (rate, 256);
        run (p, rate, 1, music());
        set (p, ids::verbOn, 0);
        run (p, rate, 1, silence);
        set (p, ids::verbOn, 1);
        run (p, rate, 1, music());
        run (p, rate, 0.5, silence);
        set (p, ids::verbType, 5);
        run (p, rate, 1, silence);
        set (p, ids::verbType, 0);
        CHECK (peak (run (p, rate, 1, silence)) < 1e-5f);
    }
    SECTION ("emptying a hall is fast enough for the audio thread")
    {
        PluginProcessor p;
        set (p, ids::verbOn, 1);
        p.prepareToPlay (rate, 256);
        for (int i = 0; i < 6; ++i) // each change back takes up a ringing hall
        {
            set (p, ids::verbType, float (i % 2 == 0 ? 0 : 1));
            run (p, rate, 0.2, music());
        }
        const auto t0 = juce::Time::getHighResolutionTicks();
        set (p, ids::verbType, 0);
        run (p, rate, 256 / rate, music());
        const double ms = 1000 * juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
        WARN ("a block with a hall emptied: " << ms << " ms of " << 1000 * 256 / rate);
        CHECK (ms < 1000 * 256 / rate / 2);
    }
    SECTION ("the host's bypass, and back")
    {
        PluginProcessor p;
        for (const auto* id : { ids::verbOn, ids::delayOn, ids::modOn })
            set (p, id, 1);
        set (p, ids::verbType, 0);
        set (p, ids::verbLength, 100);
        set (p, ids::delayFeedback, 80);
        p.prepareToPlay (rate, 256);
        run (p, rate, 1, music());
        juce::AudioBuffer<float> b (2, 256);
        juce::MidiBuffer none;
        for (int i = 0; i < int (rate / 256); ++i) // a second bypassed
        {
            b.clear();
            p.processBlockBypassed (b, none);
        }
        CHECK (peak (run (p, rate, 1, silence)) < 1e-5f);
    }
    SECTION ("a chorus after a tremolo")
    {
        PluginProcessor p;
        set (p, ids::modOn, 1);
        set (p, ids::modType, 0);
        set (p, ids::modMix, 100);
        p.prepareToPlay (rate, 256);
        run (p, rate, 1, music());
        set (p, ids::modType, 3);
        run (p, rate, 0.5, silence);
        for (const float chorus : { 0.0f, 6.0f, 9.0f, 10.0f })
        {
            set (p, ids::modType, chorus);
            CHECK (peak (run (p, rate, 0.2, silence)) < 1e-6f);
            set (p, ids::modType, 3);
            run (p, rate, 0.1, silence);
        }
    }
    SECTION ("the limiter switched off as the music plays, and on again in silence")
    {
        PluginProcessor p;
        set (p, ids::limitOn, 1);
        p.prepareToPlay (rate, 256);
        run (p, rate, 1, [m = music()] (int i, double r) mutable {
            auto [x, y] = m (i, r);
            return std::pair { 8 * x, 8 * y }; // well over the ceiling
        });
        set (p, ids::limitOn, 0);
        run (p, rate, 0.1, music()); // it fades out while the music goes on: what it holds is music
        run (p, rate, 0.5, silence);
        set (p, ids::limitOn, 1);
        CHECK (peak (run (p, rate, 0.2, silence)) < 1e-6f);
    }
}

TEST_CASE ("The limiter: nothing above the ceiling, the latency told, and under the ceiling the sound only comes late")
{
    const double rate = 48000;
    const auto loud = [] {
        auto m = music();
        return [m] (int i, double r) mutable { // music 18 dB too loud, with a click now and then on one side only
            auto [x, y] = m (i, r);
            const float click = i % 4801 == 0 ? 3.0f : 0.0f;
            return std::pair { 8 * x + click, 8 * y };
        };
    };
    for (const double ceiling : { -1.0, -6.0, 0.0 })
    {
        PluginProcessor p;
        set (p, ids::limitOn, 1);
        set (p, ids::limitCeiling, float (ceiling));
        p.prepareToPlay (rate, 256);
        CHECK (p.getLatencySamples() == 72);
        const auto o = run (p, rate, 3, loud());
        float top = 0;
        for (const auto* c : { &o.l, &o.r })
            for (const float x : *c)
                top = std::max (top, std::abs (x));
        INFO ("ceiling " << ceiling << " dB, peak " << juce::Decibels::gainToDecibels (top) << " dB");
        CHECK (top <= float (std::pow (10.0, ceiling / 20)));
        CHECK (top > float (std::pow (10.0, (ceiling - 0.5) / 20))); // and it does not take more than it must
    }
    SECTION ("under the ceiling: the same samples, 72 late")
    {
        PluginProcessor p;
        set (p, ids::limitOn, 1);
        p.prepareToPlay (rate, 256);
        std::vector<std::pair<float, float>> in;
        auto m = music();
        const auto o = run (p, rate, 2, [&] (int i, double r) {
            in.push_back (m (i, r));
            return in.back();
        });
        size_t differ = 0;
        for (size_t i = 72; i < o.l.size(); ++i)
            differ += (o.l[i] != in[i - 72].first) + (o.r[i] != in[i - 72].second);
        CHECK (differ == 0);
    }
    SECTION ("off: no latency")
    {
        PluginProcessor p;
        p.prepareToPlay (rate, 256);
        CHECK (p.getLatencySamples() == 0);
    }
}

TEST_CASE ("The limiter's meter: its reduction for the host to show, falling after; never a setting, never saved")
{
    const double rate = 48000;
    const auto sine = [] (int i, double r) { // 0 dBFS
        const auto x = float (std::sin (2 * juce::MathConstants<double>::pi * 220 * i / r));
        return std::pair { x, x };
    };
    const auto silence = [] (int, double) { return std::pair { 0.0f, 0.0f }; };
    const auto shown = [] (PluginProcessor& p) {
        auto* q = p.state.getParameter (ids::limitReduction);
        return q->convertFrom0to1 (q->getValue());
    };
    PluginProcessor p;
    auto* q = p.state.getParameter (ids::limitReduction);
    REQUIRE (q != nullptr);
    CHECK (q->getCategory() == juce::AudioProcessorParameter::compressorLimiterGainReductionMeter); // VST3: read-only
    CHECK_FALSE (q->isAutomatable());
    p.prepareToPlay (rate, 256);
    p.chooseFactory (0);
    set (p, ids::limitOn, 1);
    set (p, ids::limitCeiling, -6);
    const bool changedBefore = p.presetChanged();
    run (p, rate, 1, sine);
    INFO ("shown " << shown (p) << " dB");
    CHECK (std::abs (shown (p) - 6.0f) < 0.3f);
    CHECK (std::abs (p.reduction() - shown (p)) < 0.06f);
    CHECK (p.presetChanged() == changedBefore); // the meter moving is not a change of the preset
    juce::MemoryBlock saved;
    p.getStateInformation (saved);
    const auto xml = juce::AudioProcessor::getXmlFromBinary (saved.getData(), int (saved.getSize())); // a header with zeros, then the text
    REQUIRE (xml != nullptr);
    CHECK_FALSE (xml->toString().contains (ids::limitReduction));
    CHECK (xml->toString().contains (ids::limitCeiling));
    run (p, rate, 0.2, silence);
    CHECK (shown (p) > 1); // 20 dB a second: still on its way down
    CHECK (shown (p) < 3);
    run (p, rate, 0.5, silence);
    CHECK (shown (p) == 0);
    SECTION ("off: nothing shown, however loud")
    {
        set (p, ids::limitOn, 0);
        run (p, rate, 1, [] (int i, double) { return std::pair { float (4 * std::sin (i * 0.05)), 0.0f }; });
        CHECK (shown (p) == 0);
    }
    SECTION ("the host's bypass: it falls")
    {
        run (p, rate, 0.5, sine);
        CHECK (shown (p) > 5);
        juce::AudioBuffer<float> b (2, 256);
        juce::MidiBuffer midi;
        for (int i = 0; i < 200; ++i)
        {
            b.clear();
            p.processBlockBypassed (b, midi);
        }
        CHECK (shown (p) == 0);
    }
}

TEST_CASE ("Nothing old comes back, whatever is switched in whatever order: random sequences")
{
    // The cases above are the ones someone thought of; JJazzLab found one nobody had (off, on, away and back within one tail). This tries
    // many orders: music, then silence while sections are switched off and on, types changed and the host bypasses. A section that has
    // been switched off, changed to another kind or bypassed since the music stopped must be silent; while one still holds the music
    // legitimately (on all along, or on while one before it in the chain, modulation then delay then reverb, still sounded), nothing is
    // checked. A failure prints its seed and steps.
    const double rate = 48000;
    const auto silence = [] (int, double) { return std::pair { 0.0f, 0.0f }; };
    const auto lines = [] (int t) { return t == 0 || t == 1 || t >= 6; }; // the modulation types that keep a delay line
    int checked = 0;
    for (unsigned seed = 1; seed <= 60; ++seed)
    {
        std::mt19937 rnd (seed);
        const auto pick = [&] (int n) { return int (rnd() % unsigned (n)); };
        PluginProcessor p;
        bool verbOn = pick (3) != 0, delayOn = pick (2) != 0, modOn = pick (2) != 0;
        int verbType = pick (int (std::size (kReverbTypes))), modType = pick (11);
        set (p, ids::verbOn, verbOn ? 1.0f : 0.0f);
        set (p, ids::verbType, float (verbType));
        set (p, ids::verbLength, 100);
        set (p, ids::delayOn, delayOn ? 1.0f : 0.0f);
        set (p, ids::delayFeedback, 85);
        set (p, ids::modOn, modOn ? 1.0f : 0.0f);
        set (p, ids::modType, float (modType));
        set (p, ids::modMix, 100);
        set (p, ids::modFeedback, 70);
        bool limitOn = pick (2) != 0;
        set (p, ids::limitOn, limitOn ? 1.0f : 0.0f);
        p.prepareToPlay (rate, 256);
        run (p, rate, 1, music());
        // whether each may still hold the music: it was on when the music played and has stayed so
        bool verbHolds = verbOn, delayHolds = delayOn, modHolds = modOn;
        std::string steps = "seed " + std::to_string (seed) + ": verb " + std::to_string (verbOn) + "/" + std::to_string (verbType)
                            + " delay " + std::to_string (delayOn) + " mod " + std::to_string (modOn) + "/" + std::to_string (modType);
        for (int step = 0; step < 14; ++step)
        {
            switch (pick (7))
            {
                case 5: // the limiter holds only its look-ahead, gone well within the silence below; it must never bring that back
                    limitOn = !limitOn;
                    set (p, ids::limitOn, limitOn ? 1.0f : 0.0f);
                    steps += limitOn ? ", limit on" : ", limit off";
                    break;
                case 0:
                    verbOn = !verbOn, verbHolds = false;
                    set (p, ids::verbOn, verbOn ? 1.0f : 0.0f);
                    steps += verbOn ? ", verb on" : ", verb off";
                    break;
                case 1:
                {
                    const int to = pick (7);
                    if (to != verbType)
                        verbHolds = false;
                    verbType = to;
                    set (p, ids::verbType, float (to));
                    steps += ", verb type " + std::to_string (to);
                    break;
                }
                case 2:
                    delayOn = !delayOn, delayHolds = false;
                    set (p, ids::delayOn, delayOn ? 1.0f : 0.0f);
                    steps += delayOn ? ", delay on" : ", delay off";
                    break;
                case 3:
                    modOn = !modOn, modHolds = false;
                    set (p, ids::modOn, modOn ? 1.0f : 0.0f);
                    steps += modOn ? ", mod on" : ", mod off";
                    break;
                case 4:
                {
                    const int to = pick (11);
                    if (!(lines (to) && lines (modType))) // chorus to flanger keeps its line: that is not old, it is the same sound
                        modHolds = false;
                    modType = to;
                    set (p, ids::modType, float (to));
                    steps += ", mod type " + std::to_string (to);
                    break;
                }
                default:
                {
                    juce::AudioBuffer<float> buffer (2, 256);
                    juce::MidiBuffer none;
                    const int blocks = 1 + pick (100);
                    for (int i = 0; i < blocks; ++i)
                    {
                        buffer.clear();
                        p.processBlockBypassed (buffer, none);
                    }
                    verbHolds = delayHolds = modHolds = false;
                    steps += ", bypass " + std::to_string (blocks);
                }
            }
            // in series: what one before still sounds goes on into the next, which then holds it rightly
            delayHolds = delayHolds || (delayOn && modHolds);
            verbHolds = verbHolds || (verbOn && (modHolds || delayHolds));
            run (p, rate, 0.1, silence); // fades and the 50 ms cross-fade of a reverb type
            const auto o = run (p, rate, 0.1 + 0.1 * pick (12), silence);
            if (verbHolds || delayHolds || modHolds)
                continue;
            float peak = 0;
            for (const auto* c : { &o.l, &o.r })
                for (const float x : *c)
                    peak = std::max (peak, std::abs (x));
            ++checked;
            INFO (steps);
            REQUIRE (peak < 1e-5f);
        }
    }
    WARN ("random sequences: " << checked << " checks");
}

TEST_CASE ("Everything off: the sound goes through bit for bit, with no latency, at almost no cost")
{
    // JJazzLab puts a TommyFX with every section off on the master of every song (2026-12-18)
    const double rate = 48000;
    PluginProcessor p;
    for (const auto* id : { ids::eqOn, ids::compOn, ids::modOn, ids::delayOn, ids::verbOn, ids::limitOn })
        set (p, id, 0);
    p.prepareToPlay (rate, 256);
    CHECK (p.getLatencySamples() == 0);
    auto music_ = music();
    std::vector<std::pair<float, float>> in;
    const auto o = run (p, rate, 10, [&] (int i, double r) { // what went in, kept: music() draws new noise on every call
        in.push_back (music_ (i, r));
        return in.back();
    });
    size_t differ = 0;
    for (size_t i = 0; i < o.l.size(); ++i)
        differ += (o.l[i] != in[i].first) + (o.r[i] != in[i].second);
    CHECK (differ == 0);
    WARN ("everything off: " << 100 * o.load << " % of one core, with making the test's sound");
    CHECK (o.load < 0.01);
}

TEST_CASE ("Switching a section on or off fades, so it never clicks")
{
    const double rate = 48000;
    for (const auto* id : { ids::eqOn, ids::compOn, ids::modOn, ids::delayOn, ids::verbOn, ids::limitOn })
    {
        PluginProcessor p;
        set (p, ids::eqMidDb, 12);
        set (p, ids::modType, 0);
        p.prepareToPlay (rate, 256);
        Out o;
        for (const float v : { 1.0f, 0.0f, 1.0f })
        {
            set (p, id, v);
            const auto part = run (p, rate, 0.5, sine (1000));
            o.l.insert (o.l.end(), part.l.begin(), part.l.end());
        }
        double worst = 0; // the largest change of slope: a step shows as a spike
        for (size_t i = 2; i < o.l.size(); ++i)
            worst = std::max (worst, std::abs (double (o.l[i]) - 2 * o.l[i - 1] + o.l[i - 2]));
        INFO (id);
        CHECK (worst < 0.05); // a 1 kHz sine at 0.25 bends by at most 0.0043 a sample, raised by the bell's 12 dB to 0.017
    }
}

TEST_CASE ("A change of reverb type glides, and the last one dies away unheard")
{
    const double rate = 48000;
    PluginProcessor p;
    set (p, ids::verbOn, 1);
    set (p, ids::verbMix, 100);
    set (p, ids::verbLength, 60);
    p.prepareToPlay (rate, 256);
    Out o;
    for (const float type : { 0.0f, 2.0f, 5.0f, 2.0f })
    {
        hall (p, int (type));
        const auto part = run (p, rate, 0.5, sine (1000));
        o.l.insert (o.l.end(), part.l.begin(), part.l.end());
    }
    double worst = 0;
    for (size_t i = 2; i < o.l.size(); ++i)
        worst = std::max (worst, std::abs (double (o.l[i]) - 2 * o.l[i - 1] + o.l[i - 2]));
    CHECK (worst < 0.05);
    // the halls left behind drain while Verbity plays on; then each is empty when chosen again
    run (p, rate, 30, [] (int, double) { return std::pair { 0.0f, 0.0f }; });
    for (const float type : { 0.0f, 5.0f })
    {
        hall (p, int (type));
        const auto quiet = run (p, rate, 0.2, [] (int, double) { return std::pair { 0.0f, 0.0f }; });
        CHECK (db (quiet.l, 0.06, 0.2, rate) < -100);
    }
}

TEST_CASE ("The wah keeps the body of the sound")
{
    const double rate = 48000;
    for (const double hz : { 100.0, 250.0 })
    {
        PluginProcessor p;
        set (p, ids::modOn, 1);
        set (p, ids::modType, 5);
        set (p, ids::modDepth, 100);
        set (p, ids::modMix, 100);
        p.prepareToPlay (rate, 256);
        const auto o = run (p, rate, 2, sine (hz));
        const double change = db (o.l, 1, 2, rate) - 20 * std::log10 (0.25 / std::sqrt (2.0));
        WARN (hz << " Hz through the wah: " << change << " dB");
        CHECK (change > -4);
    }
}

TEST_CASE ("Taking hold of a section's control switches it on; automation does not")
{
    PluginProcessor p;
    for (const auto& [control, on] : { std::pair { ids::limitCeiling, ids::limitOn }, std::pair { ids::verbLength, ids::verbOn }, std::pair { ids::eqMidDb, ids::eqOn }, std::pair { ids::modType, ids::modOn },
             std::pair { ids::delayPingPong, ids::delayOn }, std::pair { ids::compMix, ids::compOn } })
    {
        auto* parameter = p.state.getParameter (control);
        parameter->setValueNotifyingHost (0.3f); // automation, or a style's setting: no gesture
        CHECK (p.state.getRawParameterValue (on)->load() == 0);
        parameter->beginChangeGesture(); // the user takes hold of it
        parameter->setValueNotifyingHost (0.4f);
        parameter->endChangeGesture();
        INFO (control);
        CHECK (p.state.getRawParameterValue (on)->load() == 1);
    }
    auto* output = p.state.getParameter (ids::output); // no section
    output->beginChangeGesture();
    output->endChangeGesture();
    auto* verbOn = p.state.getParameter (ids::verbOn); // switching off stays off
    verbOn->beginChangeGesture();
    verbOn->setValueNotifyingHost (0.0f);
    verbOn->endChangeGesture();
    CHECK (p.state.getRawParameterValue (ids::verbOn)->load() == 0);
}

TEST_CASE ("The tail follows what is on")
{
    PluginProcessor p;
    CHECK (p.getTailLengthSeconds() == 0);
    set (p, ids::delayOn, 1);
    set (p, ids::delayNote, 0);
    set (p, ids::delayMs, 500);
    set (p, ids::delayFeedback, 50);
    CHECK (std::abs (p.getTailLengthSeconds() - 0.5 * (1 + std::log (1e-4) / std::log (0.5))) < 0.01); // 13.3 repeats: 7.1 s
    set (p, ids::delayOn, 0);
    set (p, ids::verbOn, 1);
    hall (p, fx::Reverb::PlateA);
    CHECK (std::abs (p.getTailLengthSeconds() - 5.25) < 0.01);
}

namespace
{
/** A host that plays at 120 from a place of its choosing. */
struct Song : juce::AudioPlayHead
{
    double quarters = 0;
    bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (120.0);
        p.setPpqPosition (quarters);
        p.setIsPlaying (playing);
        return p;
    }
};
} // namespace

TEST_CASE ("Auto-pan follows the song: a round a quarter by default, the same at the same place")
{
    const double rate = 48000;
    const auto make = [] (PluginProcessor& p, Song& song) {
        set (p, ids::modOn, 1);
        set (p, ids::modType, 4);
        set (p, ids::modDepth, 100);
        p.setPlayHead (&song);
        p.prepareToPlay (48000, 256);
    };
    const auto block = [] (PluginProcessor& p) { return run (p, 48000, 256.0 / 48000, sine (1000), 256); };
    PluginProcessor p, q;
    Song a, b;
    make (p, a);
    make (q, b);
    CHECK (p.state.getRawParameterValue (ids::modSync)->load() == kPanDefault);
    // p plays up to the fifth quarter, q jumps straight to it: the same sound
    for (int i = 0; i < 375; ++i, a.quarters += 256 * 2.0 / rate)
        block (p);
    b.quarters = a.quarters;
    block (q); // the switching-on fade
    block (p);
    for (int i = 0; i < 8; ++i)
    {
        a.quarters += 256 * 2.0 / rate, b.quarters = a.quarters;
        const auto x = block (p), y = block (q);
        for (size_t s = 0; s < x.l.size(); ++s)
            if (i > 4)
                REQUIRE (std::abs (x.l[s] - y.l[s]) < 0.002f);
    }
    // a quarter at 120 is half a second: left loud, right quiet an eighth of a second in, and the other way round after three
    a.quarters = 0;
    Out o;
    for (int i = 0; i < 188; ++i, a.quarters += 256 * 2.0 / rate)
    {
        const auto x = block (p);
        o.l.insert (o.l.end(), x.l.begin(), x.l.end());
        o.r.insert (o.r.end(), x.r.begin(), x.r.end());
    }
    CHECK (db (o.r, 0.62, 0.63, rate) > db (o.l, 0.62, 0.63, rate) + 20);
    CHECK (db (o.l, 0.87, 0.88, rate) > db (o.r, 0.87, 0.88, rate) + 20);
}

TEST_CASE ("A state or a preset from before Auto-pan Time keeps its rate in Hz")
{
    PluginProcessor p, q;
    juce::MemoryBlock m;
    p.getStateInformation (m);
    auto xml = juce::AudioProcessor::getXmlFromBinary (m.getData(), int (m.getSize()));
    REQUIRE (xml != nullptr);
    for (auto* e = xml->getFirstChildElement(); e != nullptr; e = e->getNextElement())
        if (e->getStringAttribute ("id") == ids::modSync)
        {
            xml->removeChildElement (e, true);
            break;
        }
    juce::AudioProcessor::copyXmlToBinary (*xml, m);
    q.setStateInformation (m.getData(), int (m.getSize()));
    CHECK (q.state.getRawParameterValue (ids::modSync)->load() == 0);
}

TEST_CASE ("The Web Audio reverb: a generated impulse rings for its length, a WAV of the user's plays as it is")
{
    juce::TemporaryFile dir;
    dir.getFile().createDirectory();
    fx::WebConvolver::folderForTests = dir.getFile();
    { // an impulse that is one echo, 100 ms late
        juce::AudioBuffer<float> one (1, 9600);
        one.clear();
        one.setSample (0, 4800, 0.5f);
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> out = dir.getFile().getChildFile ("echo.wav").createOutputStream();
        auto writer = wav.createWriterFor (out, juce::AudioFormatWriterOptions {}.withSampleRate (48000).withNumChannels (1).withBitsPerSample (24));
        REQUIRE (writer != nullptr);
        writer->writeFromAudioSampleBuffer (one, 0, one.getNumSamples());
    }
    for (const int impulse : { 0, 1 })
    {
        PluginProcessor p;
        set (p, ids::verbOn, 1);
        set (p, ids::verbType, 6);
        set (p, ids::verbImpulse, float (impulse));
        set (p, ids::verbLength, 40);
        set (p, ids::verbMix, 100);
        set (p, ids::dry, 0);
        p.prepareToPlay (48000, 512);
        juce::AudioBuffer<float> all (2, 48000 * 3);
        all.clear();
        all.setSample (0, 0, 0.8f), all.setSample (1, 0, 0.8f);
        juce::MidiBuffer midi;
        for (int at = 0; at + 512 <= all.getNumSamples(); at += 512)
        {
            juce::AudioBuffer<float> block (all.getArrayOfWritePointers(), 2, at, 512);
            p.processBlock (block, midi);
        }
        INFO ("impulse " << impulse);
        if (impulse == 0)
        {
            CHECK (all.getMagnitude (0, 4800, 24000) > 1e-4f);      // ringing
            CHECK (all.getMagnitude (0, 96000, 48000 - 512) < 1e-6f); // 1.7 s long: over after 2 s
        }
        else
        {
            CHECK (all.getMagnitude (0, 4700, 300) > 1e-5f);
            CHECK (all.getMagnitude (0, 9000, 48000) < 1e-6f);
        }
    }
    fx::WebConvolver::folderForTests = juce::File();
    dir.getFile().deleteRecursively();
}

TEST_CASE ("The state comes back")
{
    PluginProcessor p, q;
    set (p, ids::verbType, 4);
    set (p, ids::verbPlate, 1);
    set (p, ids::delayNote, 2);
    set (p, ids::eqMidDb, -4.5f);
    juce::MemoryBlock m;
    p.getStateInformation (m);
    q.setStateInformation (m.getData(), int (m.getSize()));
    CHECK (q.state.getRawParameterValue (ids::verbType)->load() == 4);
    CHECK (q.state.getRawParameterValue (ids::verbPlate)->load() == 1);
    CHECK (q.state.getRawParameterValue (ids::delayNote)->load() == 2);
    CHECK (std::abs (q.state.getRawParameterValue (ids::eqMidDb)->load() + 4.5f) < 0.01f);
}

TEST_CASE ("Load, the limiter alone", "[.cpu]")
{
    PluginProcessor p;
    set (p, ids::limitOn, 1);
    p.prepareToPlay (48000, 256);
    const auto o = run (p, 48000, 10, music());
    WARN ("the limiter alone: " << 100 * o.load << " % of one core, with making the test's sound");
}
TEST_CASE ("Load, everything on", "[.cpu]")
{
    for (int type = 0; type < fx::Reverb::kTypes; ++type)
    {
        PluginProcessor p;
        for (const auto* id : { ids::eqOn, ids::compOn, ids::modOn, ids::delayOn, ids::verbOn, ids::limitOn })
            set (p, id, 1);
        set (p, ids::eqMidDb, 3);
        hall (p, type);
        p.prepareToPlay (48000, 256);
        const auto o = run (p, 48000, 10, music());
        WARN (fx::Reverb::kNames[type] << ": " << 100 * o.load << " % of one core");
    }
}

TEST_CASE ("A picture of the panel", "[.snapshot]")
{
    PluginProcessor p;
    set (p, ids::verbOn, 1);
    set (p, ids::delayOn, 1);
    set (p, ids::limitOn, 1);
    p.page = juce::SystemStats::getEnvironmentVariable ("TOMMY_PAGE", "0").getIntValue(); // which tab is open
    std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
    const auto image = e->createComponentSnapshot (e->getLocalBounds(), true, 1.5f);
    juce::FileOutputStream f (juce::File (juce::SystemStats::getEnvironmentVariable ("TOMMY_OUT", ".")).getChildFile ("TommyFX.png"));
    f.setPosition (0);
    f.truncate();
    CHECK (juce::PNGImageFormat().writeImageToStream (image, f));
}

// a WAV through the plug-in: FX_IN, FX_OUT (24-bit WAV), FX_SET "id=value id=value" in the parameters' own units, FX_TAIL seconds added. Tests "[.file]"
TEST_CASE ("A file through the effects", "[.file]")
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> in (formats.createReaderFor (juce::File (juce::SystemStats::getEnvironmentVariable ("FX_IN", {}))));
    REQUIRE (in != nullptr);
    const int tail = int (juce::SystemStats::getEnvironmentVariable ("FX_TAIL", "0").getDoubleValue() * in->sampleRate);
    juce::AudioBuffer<float> b (2, int (in->lengthInSamples) + tail);
    b.clear();
    in->read (&b, 0, int (in->lengthInSamples), 0, true, true);
    PluginProcessor p;
    for (const auto& pair : juce::StringArray::fromTokens (juce::SystemStats::getEnvironmentVariable ("FX_SET", {}), " ", {}))
    {
        const auto id = pair.upToFirstOccurrenceOf ("=", false, false);
        REQUIRE (p.state.getParameter (id) != nullptr);
        set (p, id.toRawUTF8(), pair.fromFirstOccurrenceOf ("=", false, false).getFloatValue());
    }
    p.prepareToPlay (in->sampleRate, 256);
    for (int at = 0; at < b.getNumSamples(); at += 256)
    {
        juce::AudioBuffer<float> part (b.getArrayOfWritePointers(), 2, at, juce::jmin (256, b.getNumSamples() - at));
        juce::MidiBuffer none;
        p.processBlock (part, none);
    }
    juce::File file (juce::SystemStats::getEnvironmentVariable ("FX_OUT", {}));
    file.deleteFile();
    std::unique_ptr<juce::AudioFormatWriter> out (juce::WavAudioFormat().createWriterFor (new juce::FileOutputStream (file), in->sampleRate, 2, 24, {}, 0));
    REQUIRE (out != nullptr);
    CHECK (out->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()));
}


TEST_CASE ("The tail the host is told covers every hall at its longest, and nothing on is no tail", "[.slow]")
{
    const double rate = 48000;
    for (int type = 0; type < fx::Reverb::kTypes; ++type)
        for (const float length : { 100.0f })
        {
            PluginProcessor p;
            set (p, ids::verbOn, 1);
            hall (p, type);
            set (p, ids::verbLength, length);
            set (p, ids::verbLowCut, 20);
            set (p, ids::verbMix, 100);
            p.prepareToPlay (rate, 256);
            const double seconds = 90;
            const auto o = run (p, rate, seconds, [] (int i, double r) { return std::pair { i < int (0.5 * r) ? 0.5f * float (std::sin (i * 0.05)) : 0.0f, 0.0f }; });
            double last = 0; // the last 50 ms window above -80 dBFS
            for (double at = 0.5; at + 0.05 < seconds; at += 0.05)
                if (db (o.l, at, at + 0.05, rate) > -80)
                    last = at + 0.05;
            WARN (fx::Reverb::kNames[type] << " " << length << " %: above -80 dBFS until " << last << " s after the end; reported " << p.getTailLengthSeconds());
            CHECK (last < p.getTailLengthSeconds());
        }
}

// the parameters for a host: id, name, range, default and the values of a list, as a tab-separated file in TOMMY_OUT
namespace
{
/** The longest tail a section can give, for its on-switch: every other section off, the section at its longest. */
double longestTail (const juce::String& onId)
{
    PluginProcessor p;
    p.prepareToPlay (48000, 256);
    double longest = 0;
    if (onId == ids::delayOn)
    {
        set (p, ids::delayOn, 1);
        set (p, ids::delayNote, 0);
        set (p, ids::delayMs, 2000);
        set (p, ids::delayFeedback, 95);
        longest = p.getTailLengthSeconds();
    }
    if (onId == ids::verbOn)
        for (int type = 0; type < 5; ++type)
            for (int plate = 0; plate < 3; ++plate)
            {
                set (p, ids::verbOn, 1);
                set (p, ids::verbType, float (type));
                set (p, ids::verbPlate, float (plate));
                set (p, ids::verbLength, 100);
                longest = std::max (longest, p.getTailLengthSeconds());
            }
    return longest;
}

/** The table the host reads from the bundle (Contents/Resources) and the docs hold. */
juce::String parameterTable()
{
    PluginProcessor p;
    juce::String out = "id\tname\tmin\tmax\tdefault\tunit or values\tlongest tail s\tread-only\n";
    for (auto* parameter : p.getParameters())
    {
        auto* q = dynamic_cast<juce::RangedAudioParameter*> (parameter);
        REQUIRE (q != nullptr);
        if (q->getParameterID() == ids::page) // the window's: a host's rack makes no control of it
            continue;
        const auto range = q->getNormalisableRange();
        juce::String values = q->getLabel();
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (q))
            values = c->choices.joinIntoString (" | ");
        if (dynamic_cast<juce::AudioParameterBool*> (q) != nullptr)
            values = "off | on";
        const double tail = q->getParameterID().endsWith ("_on") ? longestTail (q->getParameterID()) : 0;
        out << q->getParameterID() << "\t" << q->getName (100) << "\t" << range.start << "\t" << range.end << "\t"
            << q->convertFrom0to1 (q->getDefaultValue()) << "\t" << values << "\t" << (tail > 0 ? juce::String (tail, 2) : juce::String()) << "\t"
            << (q->getParameterID() == ids::limitReduction ? "meter" : "") << "\n"; // a meter: the plug-in sets it, the host only shows it
    }
    return out;
}
juce::File docsTable() { return juce::File (__FILE__).getParentDirectory().getSiblingFile ("docs").getChildFile ("TommyFX-parameters.tsv"); }
}

juce::String presetTable()
{
    juce::String out = "program\tname\tvalues (id=value; every other control at its default)\n";
    for (size_t i = 0; i < presets::factory().size(); ++i)
    {
        const auto& f = presets::factory()[i];
        juce::StringArray values;
        for (const auto& [id, v] : f.values)
            values.add (juce::String (id) + "=" + juce::String (v));
        out << int (i) << "\t" << f.name << "\t" << values.joinIntoString ("; ") << "\n";
    }
    return out;
}

juce::File docsPresets() { return docsTable().getSiblingFile ("TommyFX-presets.tsv"); }

TEST_CASE ("The preset table shipped in the bundle is the plug-in's own", "[params]")
{
    // program numbers and names are stored by songs: never renumbered, new ones come last
    REQUIRE (docsPresets().existsAsFile());
    CHECK (docsPresets().loadFileAsString().replace ("\r\n", "\n") == presetTable());
}

TEST_CASE ("Every factory preset names real controls, in range; each sets every control; Dry is untouched")
{
    PluginProcessor p;
    p.prepareToPlay (48000, 256);
    std::set<juce::String> names;
    for (int i = 0; i < p.getNumPrograms(); ++i)
    {
        const auto& f = presets::factory()[size_t (i)];
        INFO (f.name);
        CHECK (names.insert (f.name).second);
        for (const auto& [id, v] : f.values)
        {
            auto* q = dynamic_cast<juce::RangedAudioParameter*> (p.state.getParameter (id));
            REQUIRE (q != nullptr);
            CHECK (v >= q->getNormalisableRange().start);
            CHECK (v <= q->getNormalisableRange().end);
        }
        // from the one before to this: what it does not name is back at its default
        p.chooseFactory (i);
        CHECK (p.getCurrentProgram() == i);
        CHECK (p.presetName() == juce::String (f.name));
        CHECK_FALSE (p.presetChanged());
        for (const auto* id : ids::all)
        {
            auto* q = p.state.getParameter (id);
            float want = q->convertFrom0to1 (q->getDefaultValue());
            for (const auto& [named, v] : f.values)
                if (juce::String (named) == id)
                    want = v;
            CHECK (std::abs (q->convertFrom0to1 (q->getValue()) - want) < 0.01f * (1 + std::abs (want)));
        }
        const auto o = run (p, 48000, 1, sine (440));
        bool finite = true;
        for (const float x : o.l)
            finite = finite && std::isfinite (x);
        CHECK (finite);
    }
    p.chooseFactory (0); // Dry: every section off
    for (const auto* on : { ids::eqOn, ids::compOn, ids::modOn, ids::delayOn, ids::verbOn, ids::limitOn })
        CHECK (p.state.getParameter (on)->getValue() < 0.5f);
}

TEST_CASE ("The preset is kept with the project; a control moved afterwards is marked; the user's own are saved and read back")
{
    juce::TemporaryFile folder;
    PluginProcessor::folderForTests = folder.getFile();
    {
        PluginProcessor p;
        p.setCurrentProgram (3);
        set (p, ids::verbMix, 33);
        CHECK (p.presetChanged());
        juce::MemoryBlock saved;
        p.getStateInformation (saved);
        PluginProcessor q;
        q.setStateInformation (saved.getData(), int (saved.getSize()));
        CHECK (q.getCurrentProgram() == 3);
        CHECK (q.presetName() == "Plate Short");
        CHECK (q.presetChanged());
        CHECK (std::abs (q.state.getParameter (ids::verbMix)->convertFrom0to1 (q.state.getParameter (ids::verbMix)->getValue()) - 33) < 0.5f);
        q.setCurrentProgram (3); // a host setting its program parameter to the same number: nothing changes
        CHECK (std::abs (q.state.getParameter (ids::verbMix)->convertFrom0to1 (q.state.getParameter (ids::verbMix)->getValue()) - 33) < 0.5f);

        CHECK (p.saveUser ("My Plate"));
        CHECK (PluginProcessor::userPresets() == juce::StringArray { "My Plate" });
        p.chooseFactory (0);
        CHECK (p.loadUser ("My Plate"));
        CHECK (p.presetName() == "My Plate");
        CHECK_FALSE (p.presetChanged());
        CHECK (p.state.getParameter (ids::verbOn)->getValue() > 0.5f);
        CHECK (std::abs (p.state.getParameter (ids::verbMix)->convertFrom0to1 (p.state.getParameter (ids::verbMix)->getValue()) - 33) < 0.5f);
        CHECK (PluginProcessor::deleteUser ("My Plate"));
        CHECK (PluginProcessor::userPresets().isEmpty());
    }
    folder.getFile().deleteRecursively();
    PluginProcessor::folderForTests = juce::File();
}

// The window stayed on the screen after both buttons, dead: we own it, and ending its modal state does not hide it.
TEST_CASE ("The window opens on a section that is on, else on the tab left open")
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor p;
    auto opened = [&] { std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor()); return p.page; };
    CHECK (opened() == 0); // nothing on
    p.state.getParameter (ids::modOn)->setValueNotifyingHost (1.0f);
    CHECK (opened() == 2); // MOD, not the EQ that is off
    p.state.getParameter (ids::eqOn)->setValueNotifyingHost (1.0f);
    CHECK (opened() == 2); // the tab left open is on: it stays
    p.page = 4;
    CHECK (opened() == 0); // REVERB is off: the first that is on
}

TEST_CASE ("A host asks for a tab with Page; it is no setting and is not saved")
{
    juce::ScopedJuceInitialiser_GUI gui;
    PluginProcessor p;
    p.state.getParameter (ids::modOn)->setValueNotifyingHost (1.0f);
    p.chooseFactory (0);
    auto* page = p.state.getParameter (ids::page);
    CHECK_FALSE (page->isAutomatable());
    auto ask = [&] (int tab) { page->setValueNotifyingHost (page->convertTo0to1 (float (tab))); };
    ask (3); // DELAY, though it may be off
    CHECK_FALSE (p.presetChanged());
    juce::MemoryBlock saved;
    p.getStateInformation (saved);
    CHECK_FALSE (PluginProcessor::getXmlFromBinary (saved.getData(), int (saved.getSize()))->toString().contains ("\"page\""));
    p.setStateInformation (saved.getData(), int (saved.getSize()));
    std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
    CHECK (p.page == 3);
    CHECK (p.takeAskedPage() == -1); // taken
    ask (4);
    CHECK (p.takeAskedPage() == 4); // what an open window reads on its timer
}

TEST_CASE ("The Save preset window goes away at Save and at Cancel; Save keeps the settings under the name, Cancel nothing")
{
    juce::TemporaryFile folder;
    PluginProcessor::folderForTests = folder.getFile();
    {
        PluginProcessor p;
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
        auto* editor = dynamic_cast<PluginEditor*> (e.get());
        REQUIRE (editor != nullptr);
        const auto shown = []() -> juce::AlertWindow* {
            auto& desktop = juce::Desktop::getInstance();
            for (int i = desktop.getNumComponents(); --i >= 0;)
                if (auto* w = dynamic_cast<juce::AlertWindow*> (desktop.getComponent (i)); w != nullptr && w->isVisible())
                    return w;
            return nullptr;
        };
        const auto press = [&] (const juce::String& name, const juce::String& button) {
            editor->saveAs();
            auto* w = shown();
            REQUIRE (w != nullptr);
            w->getTextEditor ("name")->setText (name);
            w->triggerButtonClick (button);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
            CHECK (shown() == nullptr);
            CHECK (juce::ModalComponentManager::getInstance()->getNumModalComponents() == 0);
        };
        press ("Not kept", "Cancel");
        CHECK (PluginProcessor::userPresets().isEmpty());
        press ("My Amp", "Save");
        CHECK (PluginProcessor::userPresets() == juce::StringArray ("My Amp"));
        press ("  ", "Save"); // no name: nothing saved, and the window still goes
        CHECK (PluginProcessor::userPresets().size() == 1);
        editor->saveAs(); // the editor closed with the window open
        REQUIRE (shown() != nullptr);
        e.reset();
        juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
        CHECK (shown() == nullptr);
    }
    folder.getFile().deleteRecursively();
    PluginProcessor::folderForTests = juce::File();
}

TEST_CASE ("The parameter table shipped in the bundle is the plug-in's own", "[params]")
{
    // ids and display names are stored by songs and used by the host: they never change, new ones come last
    REQUIRE (docsTable().existsAsFile());
    CHECK (docsTable().loadFileAsString().replace ("\r\n", "\n") == parameterTable());
}

TEST_CASE ("The parameter list", "[.params]")
{
    CHECK (docsTable().replaceWithText (parameterTable()));
    CHECK (docsPresets().replaceWithText (presetTable()));
}


namespace
{
/** A folder like the user's Amps, with one model from NAM's own examples as number 3. */
struct AmpShelf
{
    juce::TemporaryFile dir;
    AmpShelf()
    {
        dir.getFile().createDirectory();
        juce::File (NAM_EXAMPLES).getChildFile ("wavenet_a1_standard.nam").copyFileTo (dir.getFile().getChildFile ("amp.nam"));
        dir.getFile().getChildFile ("amps.tsv").replaceWithText ("# number, name, file\n3\tTest amp\tamp.nam\n9\tMissing\tnot-there.nam\n");
        PluginProcessor::ampFolderForTests = dir.getFile();
    }
    ~AmpShelf()
    {
        PluginProcessor::ampFolderForTests = juce::File();
        dir.getFile().deleteRecursively();
    }
};
} // namespace

TEST_CASE ("The amp: a model of the user's plays first; without one the sound goes through")
{
    AmpShelf shelf;
    const double rate = 48000;
    const auto models = PluginProcessor::ampModels();
    REQUIRE (models.size() == 2);
    CHECK (models[0].number == 3);
    CHECK (models[0].name == "Test amp");

    SECTION ("a number the user has no model for: the sound as it came")
    {
        for (const int number : { 0, 9 }) // none, and one whose file is missing
        {
            PluginProcessor p;
            set (p, ids::ampOn, 1);
            set (p, ids::ampModel, float (number));
            p.prepareToPlay (rate, 256);
            CHECK (p.ampFile() == juce::File());
            const auto o = run (p, rate, 0.5, music());
            auto source = music();
            for (size_t i = 0; i < o.l.size(); ++i)
            {
                const auto [x, y] = source (int (i), rate);
                REQUIRE (o.l[i] == x);
                REQUIRE (o.r[i] == y);
            }
        }
    }
    SECTION ("a model: it plays, the same on both sides, and the input drives it")
    {
        PluginProcessor p;
        set (p, ids::ampOn, 1);
        set (p, ids::ampModel, 3);
        p.prepareToPlay (rate, 256);
        INFO (p.ampError().toStdString() << " / " << juce::File (NAM_EXAMPLES).getFullPathName().toStdString());
        REQUIRE (p.ampFile().getFileName() == "amp.nam");
        const auto o = run (p, rate, 1, sine (220, 0.1f));
        REQUIRE (finite (o));
        double diff = 0;
        auto source = sine (220, 0.1f);
        for (size_t i = 0; i < o.l.size(); ++i)
        {
            diff = std::max (diff, double (std::abs (o.l[i] - source (int (i), rate).first)));
            REQUIRE (o.l[i] == o.r[i]); // a mono model: both sides
        }
        CHECK (diff > 1e-3); // it is not the sound as it came
        WARN ("amp model: " << db (o.l, 0.5, 1, rate) << " dB out for a sine at -23 dB; load " << o.load * 100 << " %");
    }
}

TEST_CASE ("The amp's model, chosen after prepare, plays from the first block offline: no message loop is needed")
{
    // JJazzLab's host renders with no sound card and does not run JUCE's message loop; the model was changed by a timer there, so
    // it never changed, and the recording was byte for byte the one without the amp (2026-12-21).
    AmpShelf shelf;
    const double rate = 48000;
    PluginProcessor p;
    p.setNonRealtime (true);
    p.prepareToPlay (rate, 256); // no model yet
    set (p, ids::ampOn, 1);
    set (p, ids::ampModel, 3); // after prepare, as a host sets a song's values
    juce::AudioBuffer<float> b (2, 256);
    juce::MidiBuffer midi;
    auto source = sine (220, 0.1f);
    for (int i = 0; i < 256; ++i)
    {
        const auto [x, y] = source (i, rate);
        b.setSample (0, i, x), b.setSample (1, i, y);
    }
    p.processBlock (b, midi);
    CHECK (p.ampFile().getFileName() == "amp.nam");
    double diff = 0;
    for (int i = 0; i < 256; ++i)
        diff = std::max (diff, double (std::abs (b.getSample (0, i) - source (i, rate).first)));
    CHECK (diff > 1e-3); // the first block already through the model
}

TEST_CASE ("Nothing old comes back from the amp: switched off it plays out its memory on silence, so switched on it starts as a new one")
{
    // A model does not give silence for silence (NAM: "neural networks don't know that there's anything special about zero"), so the
    // random sequences, which look for silence, leave the amp out; here its output after off and on is that of a model that never played.
    AmpShelf shelf;
    const double rate = 48000;
    const auto silence = [] (int, double) { return std::pair { 0.0f, 0.0f }; };
    PluginProcessor used, fresh;
    for (auto* p : { &used, &fresh })
    {
        set (*p, ids::ampOn, 1);
        set (*p, ids::ampModel, 3);
        p->prepareToPlay (rate, 256);
    }
    run (used, rate, 1, music());
    set (used, ids::ampOn, 0);
    run (used, rate, 1, silence); // longer than its memory
    set (used, ids::ampOn, 1);
    const auto a = run (used, rate, 0.3, silence);
    const auto b = run (fresh, rate, 0.3, silence);
    float worst = 0;
    for (size_t i = size_t (0.03 * rate); i < a.l.size(); ++i) // after the fade in
        worst = std::max (worst, std::abs (a.l[i] - b.l[i]));
    CHECK (worst < 1e-4f);
}

TEST_CASE ("A model file named by NAM_FILE loads (by hand: Tests \"[.nam-file]\")", "[.nam-file]")
{
    const auto path = juce::SystemStats::getEnvironmentVariable ("NAM_FILE", {});
    REQUIRE (path.isNotEmpty());
    fx::Amp amp;
    const bool ok = amp.load (juce::File (path), 48000);
    INFO (amp.error().toStdString());
    CHECK (ok);
}

TEST_CASE ("Dry off leaves only the delay's echoes and the reverb's hall; with both off, nothing", "[dry]")
{
    auto run = [] (bool dry, bool delay, bool verb)
    {
        PluginProcessor p;
        set (p, ids::dry, dry ? 1.0f : 0.0f);
        set (p, ids::delayOn, delay ? 1.0f : 0.0f);
        set (p, ids::verbOn, verb ? 1.0f : 0.0f);
        set (p, ids::delayNote, 0); // free: the milliseconds
        set (p, ids::delayMs, 100);
        p.prepareToPlay (48000, 512);
        juce::AudioBuffer<float> b (2, 512);
        juce::MidiBuffer midi;
        std::vector<float> out;
        for (int block = 0; block < 40; ++block)
        {
            b.clear();
            if (block == 0)
                b.setSample (0, 0, 1.0f), b.setSample (1, 0, 1.0f);
            p.processBlock (b, midi);
            for (int i = 0; i < 512; ++i)
                out.push_back (b.getSample (0, i));
        }
        return out;
    };
    const auto wet = run (false, true, true), both = run (true, true, true), none = run (false, false, false);
    CHECK (std::abs (wet[0]) < 1e-6f); // the click itself is gone
    CHECK (std::abs (both[0] - 1.0f) < 1e-6f);
    float echo = 0, silence = 0, diff = 0;
    for (size_t i = 1; i < wet.size(); ++i)
    {
        echo = std::max (echo, std::abs (wet[i]));
        silence = std::max (silence, std::abs (none[i]));
        diff = std::max (diff, std::abs (both[i] - wet[i]));
    }
    CHECK (echo > 0.05f); // the echoes and the hall are there
    CHECK (silence < 1e-6f); // nothing on: a bus returns nothing
    CHECK (diff < 1e-5f); // after the click, Dry off is the same as on: only the sound itself was taken away
}

TEST_CASE ("The parametric EQ: a bell at 130 Hz raises 130 Hz by its gain and leaves 1 kHz; a low shelf raises 40 Hz; off it does nothing", "[peq]")
{
    auto level = [] (std::function<void (PluginProcessor&)> setUp, double hz)
    {
        PluginProcessor p;
        setUp (p);
        p.prepareToPlay (48000, 512);
        juce::AudioBuffer<float> b (2, 512);
        juce::MidiBuffer midi;
        double phase = 0, peak = 0;
        for (int block = 0; block < 60; ++block)
        {
            for (int i = 0; i < 512; ++i, phase += 2 * M_PI * hz / 48000)
                b.setSample (0, i, float (0.1 * std::sin (phase))), b.setSample (1, i, float (0.1 * std::sin (phase)));
            p.processBlock (b, midi);
            if (block >= 40)
                for (int i = 0; i < 512; ++i)
                    peak = std::max (peak, double (std::abs (b.getSample (0, i))));
        }
        return 20 * std::log10 (peak / 0.1);
    };
    auto bell = [] (PluginProcessor& p) {
        set (p, ids::peqOn, 1);
        set (p, ids::peq2Hz, 130);
        set (p, ids::peq2Db, 6);
        set (p, ids::peq2Q, 1);
    };
    CHECK (std::abs (level (bell, 130) - 6) < 0.1);
    CHECK (std::abs (level (bell, 1000)) < 0.3);
    auto shelf = [] (PluginProcessor& p) {
        set (p, ids::peqOn, 1);
        set (p, ids::peq1Hz, 120);
        set (p, ids::peq1Db, 8);
    };
    CHECK (std::abs (level (shelf, 30) - 8) < 0.3);
    CHECK (std::abs (level (shelf, 3000)) < 0.1);
    auto off = [] (PluginProcessor& p) { set (p, ids::peq2Db, 12); }; // a band set, the section off: nothing
    CHECK (std::abs (level (off, 1000)) < 0.01);
    CHECK (std::abs (level (off, 400)) < 0.01);
}
