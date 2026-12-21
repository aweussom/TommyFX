// SPDX-License-Identifier: GPL-3.0-or-later
#include "PluginProcessor.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <functional>

namespace
{
constexpr double kPi = 3.14159265358979, kRate = 48000;
constexpr int kBlock = 256;

void set (PluginProcessor& p, const char* id, float v)
{
    auto* q = p.state.getParameter (id);
    q->setValueNotifyingHost (q->convertTo0to1 (v));
}
/** A processor with the drums' input on (stereo) or off, prepared. */
std::unique_ptr<PluginProcessor> make (bool drums)
{
    auto p = std::make_unique<PluginProcessor>();
    auto layout = p->getBusesLayout();
    layout.inputBuses.getReference (1) = drums ? juce::AudioChannelSet::stereo() : juce::AudioChannelSet::disabled();
    REQUIRE (p->setBusesLayout (layout));
    p->prepareToPlay (kRate, kBlock);
    return p;
}
/** Runs seconds of sound: bass (t) on the main input, drums (t) on the side input; the left output comes back. */
std::vector<float> run (PluginProcessor& p, double seconds, std::function<double (double)> bass, std::function<double (double)> drums = {})
{
    std::vector<float> out;
    juce::AudioBuffer<float> b (p.getTotalNumInputChannels(), kBlock);
    juce::MidiBuffer midi;
    const int n = int (seconds * kRate) / kBlock * kBlock;
    for (int at = 0; at < n; at += kBlock)
    {
        b.clear();
        for (int i = 0; i < kBlock; ++i)
        {
            const double t = (at + i) / kRate;
            b.setSample (0, i, float (bass (t)));
            b.setSample (1, i, float (bass (t)));
            if (b.getNumChannels() > 2 && drums)
                b.setSample (2, i, float (drums (t))), b.setSample (3, i, float (drums (t)));
        }
        p.processBlock (b, midi);
        for (int i = 0; i < kBlock; ++i)
            out.push_back (b.getSample (0, i));
    }
    return out;
}
double rmsDb (const std::vector<float>& x, double from, double to)
{
    double sum = 0;
    const int a = int (from * kRate), z = int (to * kRate);
    for (int i = a; i < z; ++i)
        sum += double (x[size_t (i)]) * x[size_t (i)];
    return 10 * std::log10 (sum / (z - a) + 1e-30);
}
auto sine (double hz, double amplitude) { return [=] (double t) { return amplitude * std::sin (2 * kPi * hz * t); }; }
/** A kick: a 55 Hz burst of 80 ms every half second. */
double kick (double t)
{
    const double at = std::fmod (t, 0.5);
    return at < 0.08 ? 0.5 * std::sin (2 * kPi * 55 * at) * (1 - at / 0.08) : 0.0;
}
/** One section on, the others off from the start (prepare sets where the switches begin). */
void only (PluginProcessor& p, const char* section)
{
    for (const auto* s : { ids::shapeOn, ids::squishOn, ids::duckOn })
        set (p, s, juce::String (s) == section ? 1.0f : 0.0f);
    p.prepareToPlay (kRate, kBlock);
}
} // namespace

TEST_CASE ("Shape: the low shelf takes the boom, the bell raises the note, the rest stays")
{
    auto level = [] (double hz) {
        auto p = make (false);
        only (*p, ids::shapeOn);
        const auto out = run (*p, 1.0, sine (hz, 0.1));
        return rmsDb (out, 0.5, 1.0) - 20 * std::log10 (0.1 / std::sqrt (2.0));
    };
    CHECK (std::abs (level (130) - 2.0) < 0.3);
    CHECK (level (30) < -2.0);
    CHECK (std::abs (level (2000)) < 0.1);
}

TEST_CASE ("Duck: the bass's low end comes down while the kick sounds and back after; above the split it never moves; no drums, nothing")
{
    auto p = make (true);
    only (*p, ids::duckOn);
    const auto low = run (*p, 2.53, sine (80, 0.1), kick);
    // in the middle of a hit against just before the next: near the depth, 6 dB. At 80 Hz an octave under the split, a twelfth of the
    // bass is above it (Linkwitz-Riley, 24 dB an octave) and stays: 5.4 dB at most, less as the hit dies away
    const double during = rmsDb (low, 2.01, 2.04), between = rmsDb (low, 2.40, 2.49);
    CHECK (between - during > 4.0);
    CHECK (between - during < 7.0);
    CHECK (std::abs (between - 20 * std::log10 (0.1 / std::sqrt (2.0))) < 0.5); // back to the bass's own level
    CHECK (p->reduction() > 3); // the last hit, at 2.5 s, shows

    auto q = make (true);
    only (*q, ids::duckOn);
    const auto high = run (*q, 3.0, sine (1000, 0.1), kick);
    CHECK (std::abs (rmsDb (high, 2.01, 2.04) - rmsDb (high, 2.40, 2.49)) < 0.1);

    auto none = make (false);
    only (*none, ids::duckOn);
    const auto alone = run (*none, 1.0, sine (80, 0.1));
    std::vector<float> in;
    for (int i = 0; i < int (alone.size()); ++i)
        in.push_back (float (0.1 * std::sin (2 * kPi * 80 * (i / kRate))));
    CHECK (alone == in); // without drums the bass goes through untouched, sample for sample
    CHECK_FALSE (none->hearsDrums());
}

TEST_CASE ("Squish: loud and quiet plucked notes come closer together")
{
    auto p = make (false);
    only (*p, ids::squishOn);
    // notes plucked four times a second, half a second at -12 dBFS, half a second at -24, as a bass's loud and quiet notes. PurestSquish
    // takes the plucks, not a steady tone: on one held at the same levels it changed nothing (11.9 dB)
    auto bass = [] (double t) {
        return (std::fmod (t, 1.0) < 0.5 ? 0.25 : 0.0625) * std::sin (2 * kPi * 70 * t) * std::exp (-8 * std::fmod (t, 0.25));
    };
    const auto out = run (*p, 4.0, bass);
    const double loud = rmsDb (out, 3.2, 3.45), quiet = rmsDb (out, 3.7, 3.95);
    CHECK (loud - quiet < 12.0 - 2.0); // in: 12 dB apart
    std::vector<float> in;
    for (int i = 0; i < int (out.size()); ++i)
        in.push_back (float (bass (i / kRate)));
    CHECK (std::abs (rmsDb (out, 2.0, 4.0) - rmsDb (in, 2.0, 4.0)) < 1.0); // evener, not quieter
}

TEST_CASE ("Silence in, silence out; a mono bass with drums is refused")
{
    auto p = make (true);
    const auto out = run (*p, 1.0, [] (double) { return 0.0; }, [] (double) { return 0.0; });
    for (const float v : out)
        REQUIRE (std::abs (v) < 1e-6f);
    PluginProcessor q;
    auto layout = q.getBusesLayout();
    layout.inputBuses.getReference (0) = juce::AudioChannelSet::mono();
    layout.inputBuses.getReference (1) = juce::AudioChannelSet::stereo();
    CHECK_FALSE (q.checkBusesLayoutSupported (layout));
    layout.inputBuses.getReference (1) = juce::AudioChannelSet::disabled();
    CHECK (q.checkBusesLayoutSupported (layout));
}

namespace
{
juce::String parameterTable()
{
    PluginProcessor p;
    juce::String out = "id\tname\tmin\tmax\tdefault\tunit or values\tlongest tail s\tread-only\n";
    for (auto* parameter : p.getParameters())
    {
        auto* q = dynamic_cast<juce::RangedAudioParameter*> (parameter);
        REQUIRE (q != nullptr);
        const auto range = q->getNormalisableRange();
        juce::String values = q->getLabel();
        if (dynamic_cast<juce::AudioParameterBool*> (q) != nullptr)
            values = "off | on";
        out << q->getParameterID() << "\t" << q->getName (100) << "\t" << range.start << "\t" << range.end << "\t" << q->convertFrom0to1 (q->getDefaultValue())
            << "\t" << values << "\t\t" << (q->getParameterID() == ids::duckReduction ? "meter" : "") << "\n";
    }
    return out;
}
juce::File docsTable() { return juce::File (__FILE__).getParentDirectory().getSiblingFile ("docs").getChildFile ("TommyLowEnd-parameters.tsv"); }
} // namespace

TEST_CASE ("The parameter table shipped in the bundle is the plug-in's own", "[params]")
{
    // ids and display names are stored by songs and used by the host: they never change, new ones come last
    REQUIRE (docsTable().existsAsFile());
    CHECK (docsTable().loadFileAsString().replace ("\r\n", "\n") == parameterTable());
}

TEST_CASE ("The parameter list", "[.params]")
{
    CHECK (docsTable().replaceWithText (parameterTable()));
}

TEST_CASE ("A picture of the panel", "[.snapshot]")
{
    auto p = make (true);
    run (*p, 1.0, sine (80, 0.1), kick);
    std::unique_ptr<juce::AudioProcessorEditor> e (p->createEditor());
    const auto image = e->createComponentSnapshot (e->getLocalBounds(), true, 1.5f);
    juce::FileOutputStream f (juce::File (juce::SystemStats::getEnvironmentVariable ("TOMMY_OUT", ".")).getChildFile ("TommyLowEnd.png"));
    f.setPosition (0);
    f.truncate();
    CHECK (juce::PNGImageFormat().writeImageToStream (image, f));
}

// a bass through the plug-in, for listening: LOWEND_IN (the bass), LOWEND_DRUMS (the drums, optional), LOWEND_OUT (24-bit WAV), LOWEND_SET
// "id=value id=value" in the parameters' own units. Tests "[.file]"
TEST_CASE ("A file through the plug-in", "[.file]")
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> in (formats.createReaderFor (juce::File (juce::SystemStats::getEnvironmentVariable ("LOWEND_IN", {}))));
    REQUIRE (in != nullptr);
    const auto drumsPath = juce::SystemStats::getEnvironmentVariable ("LOWEND_DRUMS", {});
    std::unique_ptr<juce::AudioFormatReader> drums (drumsPath.isEmpty() ? nullptr : formats.createReaderFor (juce::File (drumsPath)));
    const int n = int (in->lengthInSamples);
    juce::AudioBuffer<float> bass (2, n), key (2, n);
    in->read (&bass, 0, n, 0, true, true);
    key.clear();
    if (drums != nullptr)
        drums->read (&key, 0, juce::jmin (n, int (drums->lengthInSamples)), 0, true, true);
    auto p = std::make_unique<PluginProcessor>();
    auto layout = p->getBusesLayout();
    layout.inputBuses.getReference (1) = drums != nullptr ? juce::AudioChannelSet::stereo() : juce::AudioChannelSet::disabled();
    REQUIRE (p->setBusesLayout (layout));
    for (const auto& pair : juce::StringArray::fromTokens (juce::SystemStats::getEnvironmentVariable ("LOWEND_SET", {}), " ", {}))
    {
        const auto id = pair.upToFirstOccurrenceOf ("=", false, false);
        REQUIRE (p->state.getParameter (id) != nullptr);
        set (*p, id.toRawUTF8(), pair.fromFirstOccurrenceOf ("=", false, false).getFloatValue());
    }
    p->prepareToPlay (in->sampleRate, kBlock);
    juce::AudioBuffer<float> b (p->getTotalNumInputChannels(), kBlock);
    juce::MidiBuffer none;
    for (int at = 0; at < n; at += kBlock)
    {
        const int m = juce::jmin (kBlock, n - at);
        b.clear();
        for (int c = 0; c < 2; ++c)
        {
            b.copyFrom (c, 0, bass, c, at, m);
            if (b.getNumChannels() > 2)
                b.copyFrom (2 + c, 0, key, c, at, m);
        }
        juce::AudioBuffer<float> part (b.getArrayOfWritePointers(), b.getNumChannels(), 0, m);
        p->processBlock (part, none);
        for (int c = 0; c < 2; ++c)
            bass.copyFrom (c, at, b, c, 0, m);
    }
    juce::File file (juce::SystemStats::getEnvironmentVariable ("LOWEND_OUT", {}));
    file.deleteFile();
    std::unique_ptr<juce::AudioFormatWriter> out (juce::WavAudioFormat().createWriterFor (new juce::FileOutputStream (file), in->sampleRate, 2, 24, {}, 0));
    REQUIRE (out != nullptr);
    CHECK (out->writeFromAudioSampleBuffer (bass, 0, n));
}
