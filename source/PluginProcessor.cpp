// SPDX-License-Identifier: GPL-3.0-or-later
#include "PluginProcessor.h"

#include <chrono>

#include "PluginEditor.h"


// TOMMYFX_LOG=1 in the host's environment: what the amp does, line by line, to %TEMP%\TommyFX.log. For finding out what a host
// gives the plug-in (JJazzLab's, 2026-12-21); a line costs a file write, so the audio thread writes one only when something changes.
static void ampLog (const juce::String& line)
{
    static const bool wanted = juce::SystemStats::getEnvironmentVariable ("TOMMYFX_LOG", {}).isNotEmpty();
    if (!wanted)
        return;
    static juce::CriticalSection lock;
    const juce::ScopedLock l (lock);
    juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("TommyFX.log")
        .appendText (juce::Time::getCurrentTime().toString (false, true, true, true) + " [" + juce::String::toHexString ((juce::pointer_sized_int) juce::Thread::getCurrentThreadId()) + "] " + line + "\n");
}

namespace
{
constexpr double kFadeSeconds = 0.02; // a section switched on or off fades in or out, so it never clicks
constexpr float kMeterFall = 20, kMeterTop = 24, kMeterStep = 0.05f; // dB a second; the meter's range; the least change the host hears of

juce::AudioProcessorValueTreeState::ParameterLayout layout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto number = [&] (const char* id, const char* name, float lo, float hi, float value, const char* unit, int decimals, float centre = 0) {
        NormalisableRange<float> range (lo, hi);
        if (centre > 0)
            range.setSkewForCentre (centre);
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, range, value,
            AudioParameterFloatAttributes().withLabel (unit).withStringFromValueFunction (
                [decimals, unit = String (unit)] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); })));
    };
    auto toggle = [&] (const char* id, const char* name, bool value) { l.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, value)); };
    auto choice = [&] (const char* id, const char* name, StringArray items, int value) {
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, value));
    };
    toggle (ids::eqOn, "EQ", false);
    number (ids::eqLowCut, "EQ Low Cut", 20, 500, 20, "Hz", 0, 80);
    number (ids::eqLowHz, "EQ Low Frequency", 40, 400, 100, "Hz", 0, 120);
    number (ids::eqLowDb, "EQ Low Gain", -15, 15, 0, "dB", 1);
    number (ids::eqMidHz, "EQ Mid Frequency", 200, 8000, 1000, "Hz", 0, 1200);
    number (ids::eqMidDb, "EQ Mid Gain", -15, 15, 0, "dB", 1);
    number (ids::eqMidQ, "EQ Mid Width", 0.3f, 4, 0.7f, "Q", 2, 1);
    number (ids::eqHighHz, "EQ High Frequency", 2000, 16000, 8000, "Hz", 0, 6000);
    number (ids::eqHighDb, "EQ High Gain", -15, 15, 0, "dB", 1);
    toggle (ids::compOn, "Compressor", false);
    number (ids::compAmount, "Compressor Amount", 0, 100, 30, "%", 0);
    number (ids::compMix, "Compressor Mix", 0, 100, 100, "%", 0);
    toggle (ids::modOn, "Modulation", false);
    choice (ids::modType, "Modulation Type", { "Chorus", "Flanger", "Phaser", "Tremolo", "Auto-pan", "Wah", "Juno I", "Juno II", "Juno I+II", "Dimension", "Ensemble" }, 0);
    number (ids::modRate, "Modulation Rate", 0.05f, 10, 0.7f, "Hz", 2, 1);
    number (ids::modDepth, "Modulation Depth", 0, 100, 45, "%", 0);
    number (ids::modFeedback, "Modulation Feedback", 0, 95, 0, "%", 0);
    number (ids::modMix, "Modulation Mix", 0, 100, 100, "%", 0);
    toggle (ids::delayOn, "Delay", false);
    choice (ids::delayNote, "Delay Time", StringArray (kNotes, int (std::size (kNotes))), 4);
    number (ids::delayMs, "Delay Milliseconds", 10, 2000, 375, "ms", 0, 300);
    number (ids::delayFeedback, "Delay Feedback", 0, 95, 35, "%", 0);
    number (ids::delayTone, "Delay Tone", 1000, 16000, 5000, "Hz", 0, 4000);
    toggle (ids::delayPingPong, "Delay Ping-Pong", true);
    number (ids::delayMix, "Delay Level", 0, 100, 30, "%", 0);
    toggle (ids::verbOn, "Reverb", false);
    choice (ids::verbType, "Reverb Type", StringArray (kReverbTypes, int (std::size (kReverbTypes))), 0);
    number (ids::verbLength, "Reverb Length", 0, 100, 40, "%", 0);
    number (ids::verbPreDelay, "Reverb Pre-Delay", 0, 250, 0, "ms", 0, 60);
    number (ids::verbTone, "Reverb Tone", 2000, 20000, 12000, "Hz", 0, 8000);
    number (ids::verbLowCut, "Reverb Low Cut", 20, 600, 200, "Hz", 0, 150);
    number (ids::verbMix, "Reverb Level", 0, 100, 25, "%", 0);
    number (ids::output, "Output", -24, 12, 0, "dB", 1);
    choice (ids::verbPlate, "Reverb Plate", StringArray (kPlates, int (std::size (kPlates))), 2);
    toggle (ids::limitOn, "Limiter", false);
    number (ids::limitCeiling, "Limiter Ceiling", -12, 0, -1, "dB", 1);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::limitReduction, 1 }, "Limiter Reduction", NormalisableRange<float> (0, kMeterTop), 0.0f,
        AudioParameterFloatAttributes()
            .withLabel ("dB")
            .withAutomatable (false)
            .withCategory (AudioProcessorParameter::compressorLimiterGainReductionMeter) // VST3: read-only
            .withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })));
    toggle (ids::ampOn, "Amp", false);
    l.add (std::make_unique<AudioParameterInt> (ParameterID { ids::ampModel, 1 }, "Amp Model", 0, 999, 0));
    number (ids::ampInput, "Amp Input", -24, 24, 0, "dB", 1);
    number (ids::ampOutput, "Amp Output", -24, 24, 0, "dB", 1);
    toggle (ids::dry, "Dry", true); // off on an effect bus: only the echoes and the hall come out (KompEaze, 2026-12-21)
    // the parametric EQ, after the first one: four bands over the whole range, the outer two a shelf or a bell (KompEaze, 2026-12-21)
    toggle (ids::peqOn, "PEQ", false);
    choice (ids::peq1Type, "PEQ 1 Type", { "Shelf", "Bell" }, 0);
    number (ids::peq1Hz, "PEQ 1 Frequency", 20, 20000, 100, "Hz", 0, 1000);
    number (ids::peq1Db, "PEQ 1 Gain", -18, 18, 0, "dB", 1);
    number (ids::peq1Q, "PEQ 1 Q", 0.1f, 10, 0.71f, "", 2, 1);
    number (ids::peq2Hz, "PEQ 2 Frequency", 20, 20000, 400, "Hz", 0, 1000);
    number (ids::peq2Db, "PEQ 2 Gain", -18, 18, 0, "dB", 1);
    number (ids::peq2Q, "PEQ 2 Q", 0.1f, 10, 0.7f, "", 2, 1);
    number (ids::peq3Hz, "PEQ 3 Frequency", 20, 20000, 2500, "Hz", 0, 1000);
    number (ids::peq3Db, "PEQ 3 Gain", -18, 18, 0, "dB", 1);
    number (ids::peq3Q, "PEQ 3 Q", 0.1f, 10, 0.7f, "", 2, 1);
    choice (ids::peq4Type, "PEQ 4 Type", { "Shelf", "Bell" }, 0);
    number (ids::peq4Hz, "PEQ 4 Frequency", 20, 20000, 8000, "Hz", 0, 1000);
    number (ids::peq4Db, "PEQ 4 Gain", -18, 18, 0, "dB", 1);
    number (ids::peq4Q, "PEQ 4 Q", 0.1f, 10, 0.71f, "", 2, 1);
    // the auto-pan in time with the song, unless "Free" (the user, 2026-12-27)
    choice (ids::modSync, "Auto-pan Time", StringArray (kPanNotes, int (std::size (kPanNotes))), kPanDefault);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::page, 1 }, "Page", StringArray (kPages, int (std::size (kPages))), 0,
        AudioParameterChoiceAttributes().withAutomatable (false)));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { ids::verbImpulse, 1 }, "Reverb Impulse", 0, 999, 0));
    return l;
}
} // namespace

PluginProcessor::PluginProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo()).withOutput ("Output", juce::AudioChannelSet::stereo())),
      state (*this, nullptr, "TommyFX", layout()), comp_ (aw::make_ButterComp2())
{
    for (size_t i = 0; i < raw_.size(); ++i)
        raw_[i] = state.getRawParameterValue (ids::all[i]);
    reduction_ = state.getParameter (ids::limitReduction);
    reductionIndex_ = reduction_->getParameterIndex();
    page_ = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (ids::page));
    pageIndex_ = page_->getParameterIndex();
    for (auto* parameter : getParameters())
        parameter->addListener (this);
    ampThread_ = std::thread ([this] {
        while (!ampStop_.load())
        {
            amp_.collect();
            loadAmp();
            {
                const std::scoped_lock lock (ampLock_);
                verb_.update (false);
            }
            std::this_thread::sleep_for (std::chrono::milliseconds (50));
        }
    });
}

PluginProcessor::~PluginProcessor()
{
    ampStop_ = true;
    ampThread_.join();
    cancelPendingUpdate();
    for (auto* parameter : getParameters())
        parameter->removeListener (this);
}

void PluginProcessor::parameterGestureChanged (int index, bool starting)
{
    if (!starting)
        return;
    const auto* parameter = dynamic_cast<const juce::AudioProcessorParameterWithID*> (getParameters()[index]);
    if (parameter == nullptr)
        return;
    const auto id = parameter->paramID; // eq_..., comp_..., mod_..., delay_..., verb_..., limit_...: its section is eq_on, comp_on, ...
    const auto onId = id.upToFirstOccurrenceOf ("_", false, false) + "_on";
    if (id != onId)
        if (auto* on = state.getParameter (onId); on != nullptr && on->getValue() < 0.5f)
            on->setValueNotifyingHost (1.0f);
}

bool PluginProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet();
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() && (in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono());
}

double PluginProcessor::delaySeconds (double bpm) const
{
    const int note = juce::jlimit (0, int (std::size (kBeats)) - 1, int (std::lround (get (ids::delayNote))));
    if (note == 0 || bpm <= 0)
        return 0.001 * get (ids::delayMs);
    return juce::jmin (fx::Delay::kLongest, kBeats[note] * 60.0 / bpm);
}

double PluginProcessor::panBeats() const
{
    if (int (std::lround (get (ids::modType))) != fx::Modulation::AutoPan)
        return 0;
    return kPanBeats[juce::jlimit (0, int (std::size (kPanBeats)) - 1, int (std::lround (get (ids::modSync))))];
}

void PluginProcessor::prepareToPlay (double rate, int block)
{
    ampLog ("prepareToPlay " + juce::String (rate) + " Hz, block " + juce::String (block) + ", non-realtime " + juce::String ((int) isNonRealtime())
            + ", amp_on " + juce::String (get (ids::ampOn)) + ", amp_model " + juce::String (get (ids::ampModel)) + ", folder " + ampFolder().getFullPathName());
    rate_ = rate;
    eq_.prepare (rate);
    peq_.prepare (rate);
    comp_ = aw::make_ButterComp2();
    comp_->setSampleRate (float (rate));
    mod_.prepare (rate);
    delay_.prepare (rate);
    {
        const std::scoped_lock lock (ampLock_); // the thread that reads impulses must not meet halls being made
        verb_.prepare (rate, kChunk);
    }
    out_.reset (rate, 0.02);
    apply (kDefaultBpm);
    out_.setCurrentAndTargetValue (out_.getTargetValue());
    {
        const std::scoped_lock lock (ampLock_);
        verb_.update (true);
    }
    limit_.prepare (rate);
    limit_.setCeiling (get (ids::limitCeiling));
    limitFade_ = on (ids::limitOn) ? 1.0f : 0.0f;
    dryFade_ = on (ids::dry) ? 1.0f : 0.0f;
    latencyOn_ = on (ids::limitOn);
    setLatencySamples (latencyOn_ ? limit_.latency() : 0);
    for (size_t s = 0; s < fade_.size(); ++s)
        fade_[s] = on (std::array { ids::eqOn, ids::compOn, ids::modOn, ids::delayOn, ids::verbOn, ids::ampOn, ids::peqOn }[s]) ? 1.0f : 0.0f;
    loadAmp();
}

juce::File PluginProcessor::ampFolder()
{
    if (ampFolderForTests != juce::File())
        return ampFolderForTests;
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("TommyFX").getChildFile ("Amps");
}

std::vector<AmpModel> PluginProcessor::ampModels()
{
    std::vector<AmpModel> models;
    juce::StringArray lines;
    ampFolder().getChildFile ("amps.tsv").readLines (lines);
    for (const auto& line : lines)
    {
        if (line.trimStart().startsWith ("#") || line.trim().isEmpty())
            continue;
        const auto cols = juce::StringArray::fromTokens (line, "\t", {});
        if (cols.size() >= 3 && cols[0].trim().containsOnly ("0123456789"))
            models.push_back ({ cols[0].trim().getIntValue(), cols[1].trim(), ampFolder().getChildFile (cols[2].trim()) });
    }
    std::sort (models.begin(), models.end(), [] (const auto& a, const auto& b) { return a.number < b.number; });
    return models;
}

void PluginProcessor::loadAmp()
{
    const std::scoped_lock lock (ampLock_);
    const int wanted = int (std::lround (get (ids::ampModel)));
    const double rate = rate_;
    if (wanted == ampWanted_.load() && rate == ampRate_.load())
        return;
    juce::File file;
    for (const auto& m : ampModels())
        if (m.number == wanted && m.file.existsAsFile())
            file = m.file;
    ampWanted_ = wanted;
    ampRate_ = rate;
    amp_.collect(); // the one before last, so the audio thread can take this one at once
    const bool loaded = amp_.load (file, rate);
    ampLog ("loadAmp: model " + juce::String (wanted) + " at " + juce::String (rate) + " Hz -> " + (file == juce::File() ? juce::String ("no file for it in amps.tsv")
            : file.getFullPathName()) + (loaded ? " loaded" : " FAILED: " + amp_.error()));
}

double PluginProcessor::getTailLengthSeconds() const
{
    double tail = 0;
    if (on (ids::delayOn))
    {
        const double d = delaySeconds (bpm_), feedback = 0.01 * get (ids::delayFeedback);
        tail = feedback < 0.01 ? d : d * (1 + std::log (1e-4) / std::log (feedback)); // until the echoes are 80 dB down
    }
    if (on (ids::verbOn))
        tail += fx::Reverb::tailOf (hallOf (int (std::lround (get (ids::verbType))), int (std::lround (get (ids::verbPlate)))));
    return std::min (tail, 120.0);
}

void PluginProcessor::apply (double bpm)
{
    eq_.set ({ get (ids::eqLowCut), get (ids::eqLowHz), get (ids::eqLowDb), get (ids::eqMidHz), get (ids::eqMidDb), get (ids::eqMidQ), get (ids::eqHighHz),
        get (ids::eqHighDb) });
    peq_.set ({ fx::ParamEq::Band { get (ids::peq1Type) > 0.5f, get (ids::peq1Hz), get (ids::peq1Db), get (ids::peq1Q) },
                fx::ParamEq::Band { true, get (ids::peq2Hz), get (ids::peq2Db), get (ids::peq2Q) },
                fx::ParamEq::Band { true, get (ids::peq3Hz), get (ids::peq3Db), get (ids::peq3Q) },
                fx::ParamEq::Band { get (ids::peq4Type) > 0.5f, get (ids::peq4Hz), get (ids::peq4Db), get (ids::peq4Q) } });
    comp_->setParameter (0, 0.01f * get (ids::compAmount));
    comp_->setParameter (1, 0.5f); // its output: as it is
    comp_->setParameter (2, 0.01f * get (ids::compMix));
    const double beats = panBeats();
    mod_.set ({ int (std::lround (get (ids::modType))), beats > 0 ? bpm / 60 / beats : double (get (ids::modRate)), 0.01 * get (ids::modDepth),
        0.01 * get (ids::modFeedback), 0.01 * get (ids::modMix), beats > 0 });
    delay_.set ({ delaySeconds (bpm), 0.01 * get (ids::delayFeedback), get (ids::delayTone), 0.01 * get (ids::delayMix), on (ids::delayPingPong) });
    verb_.setImpulse (int (std::lround (get (ids::verbImpulse))));
    verb_.set ({ hallOf (int (std::lround (get (ids::verbType))), int (std::lround (get (ids::verbPlate)))), 0.01 * get (ids::verbLength), 0.001 * get (ids::verbPreDelay), get (ids::verbTone), get (ids::verbLowCut),
        0.01 * get (ids::verbMix) });
    out_.setTargetValue (juce::Decibels::decibelsToGain (get (ids::output)));
    limit_.setCeiling (get (ids::limitCeiling));
}

void PluginProcessor::handleAsyncUpdate() { setLatencySamples (latencyOn_ ? limit_.latency() : 0); }

void PluginProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (isNonRealtime() && on (ids::ampOn) && int (std::lround (get (ids::ampModel))) != ampWanted_.load())
        loadAmp(); // offline nothing is heard live: the block waits for its model rather than play without it
    {
        static thread_local int seen = -1;
        const int state = (on (ids::ampOn) ? 1 : 0) + (amp_.ready() ? 2 : 0) + 4 * int (std::lround (get (ids::ampModel)));
        if (state != seen)
        {
            seen = state;
            ampLog ("processBlock " + juce::String (n) + ": amp_on " + juce::String ((int) on (ids::ampOn)) + ", model " + juce::String (get (ids::ampModel))
                    + ", a model playing " + juce::String ((int) amp_.ready()) + ", non-realtime " + juce::String ((int) isNonRealtime()));
        }
    }
    if (getTotalNumInputChannels() < 2)
        buffer.copyFrom (1, 0, buffer, 0, 0, n);
    double bpm = kDefaultBpm;
    juce::Optional<double> quarters; // where in the song the block starts, while the host plays
    if (auto* head = getPlayHead())
        if (const auto position = head->getPosition())
        {
            if (const auto b = position->getBpm(); b.hasValue() && *b > 20 && *b < 400)
                bpm = *b;
            if (position->getIsPlaying())
                quarters = position->getPpqPosition();
        }
    bpm_ = bpm;
    apply (bpm);
    // in time: the same place in the song is the same place in the round, after a jump and in an export too
    if (const double beats = panBeats(); beats > 0 && quarters.hasValue())
        mod_.lock (*quarters / beats);

    if (bypassed_) // back from the host's bypass: every section starts empty and fades in; the reverb takes up an empty hall
    {
        bypassed_ = false;
        fade_.fill (0);
        verb_.idle (0);
        limitFade_ = 0;
        limit_.takeLowest();
    }
    if (const bool limiting = on (ids::limitOn); limiting != latencyOn_) // the host hears of it on the message thread
    {
        latencyOn_ = limiting;
        triggerAsyncUpdate();
    }
    const std::array<bool, 7> now { on (ids::eqOn), on (ids::compOn), on (ids::modOn), on (ids::delayOn), on (ids::verbOn), on (ids::ampOn), on (ids::peqOn) };
    const float step = float (1 / (kFadeSeconds * rate_));
    for (int at = 0; at < n; at += kChunk)
    {
        const int m = juce::jmin (kChunk, n - at);
        float* l = buffer.getWritePointer (0, at);
        float* r = buffer.getWritePointer (1, at);
        const bool dryNow = on (ids::dry);
        for (const size_t s : { size_t (5), size_t (0), size_t (6), size_t (1), size_t (2), size_t (3), size_t (4) }) // the amp first, as a guitar's would be; the PEQ after the EQ
        {
            if (s == 3 && (dryFade_ < 1 || !dryNow)) // the sound as it goes into the delay and the reverb: what Dry off takes away again
            {
                std::copy (l, l + m, dryL_.data());
                std::copy (r, r + m, dryR_.data());
            }
            float& f = fade_[s];
            if (f == 0 && !now[s])
                continue;
            if (f == 0) // switched on: it starts empty
                switch (s)
                {
                    case 0: eq_.clear(); break;
                    case 6: peq_.clear(); break;
                    case 2: mod_.clear(); break;
                    case 3: delay_.clear(); break;
                    case 5: amp_.clear(); break;
                    default: break;
                }
            if (f == 1 && now[s])
                run (int (s), l, r, m);
            else // switched on or off: from one to the other over kFadeSeconds
            {
                std::copy (l, l + m, wetL_.data());
                std::copy (r, r + m, wetR_.data());
                run (int (s), wetL_.data(), wetR_.data(), m);
                for (int i = 0; i < m; ++i)
                {
                    f = juce::jlimit (0.0f, 1.0f, f + (now[s] ? step : -step));
                    l[i] += f * (wetL_[size_t (i)] - l[i]);
                    r[i] += f * (wetR_[size_t (i)] - r[i]);
                }
            }
        }
        if (dryFade_ < 1 || !dryNow) // Dry off: the sound itself out again, so only the delay's echoes and the reverb's hall remain
        {
            for (int i = 0; i < m; ++i)
            {
                dryFade_ = juce::jlimit (0.0f, 1.0f, dryFade_ + (dryNow ? step : -step));
                l[i] -= (1 - dryFade_) * dryL_[size_t (i)];
                r[i] -= (1 - dryFade_) * dryR_[size_t (i)];
            }
        }
        if (fade_[4] == 0 && verb_.busy())
            verb_.idle (m);
        if (fade_[5] == 0)
            amp_.idle (m); // what it held dies away, so it starts empty
        for (int i = 0; i < m; ++i)
        {
            const float g = out_.getNextValue();
            l[i] *= g;
            r[i] *= g;
        }
        limit (l, r, m);
    }
    meter (n);
}

void PluginProcessor::meter (int samples)
{
    const float lowest = limit_.takeLowest(); // 1 when it is off or gave no reduction
    const float db = lowest < 1 ? -20 * std::log10 (std::max (lowest, 1e-6f)) * limitFade_ : 0.0f;
    reductionDb_ = juce::jlimit (0.0f, kMeterTop, std::max (db, reductionDb_ - kMeterFall * float (samples / rate_)));
    if (reductionDb_ < kMeterStep) // the gain comes back to 1 only by halves: under the meter's step it is none
        reductionDb_ = 0;
    shownReduction_ = reductionDb_;
    const float before = reduction_->convertFrom0to1 (reduction_->getValue());
    if (std::abs (reductionDb_ - before) >= kMeterStep || (reductionDb_ == 0 && before != 0)) // read-only: a host shows it, records nothing
        reduction_->setValueNotifyingHost (reduction_->convertTo0to1 (reductionDb_));
}

void PluginProcessor::limit (float* l, float* r, int n)
{
    const bool now = on (ids::limitOn);
    if (limitFade_ == 0 && !now)
        return; // off is off: not even late
    if (limitFade_ == 0) // switched on: it starts empty
        limit_.clear();
    if (limitFade_ == 1 && now)
    {
        limit_.process (l, r, n);
        return;
    }
    // switched on or off: from the sound as it is to the limited one, which comes late, over kFadeSeconds
    std::copy (l, l + n, wetL_.data());
    std::copy (r, r + n, wetR_.data());
    limit_.process (wetL_.data(), wetR_.data(), n);
    const float step = float (1 / (kFadeSeconds * rate_));
    for (int i = 0; i < n; ++i)
    {
        limitFade_ = juce::jlimit (0.0f, 1.0f, limitFade_ + (now ? step : -step));
        l[i] += limitFade_ * (wetL_[size_t (i)] - l[i]);
        r[i] += limitFade_ * (wetR_[size_t (i)] - r[i]);
    }
}

void PluginProcessor::run (int section, float* l, float* r, int n)
{
    switch (section)
    {
        case 0: eq_.process (l, r, n); break;
        case 6: peq_.process (l, r, n); break;
        case 1:
        {
            float* io[2] { l, r };
            comp_->processReplacing (io, io, n);
            break;
        }
        case 2: mod_.process (l, r, n); break;
        case 3: delay_.process (l, r, n); break;
        case 5: amp_.process (l, r, n, juce::Decibels::decibelsToGain (get (ids::ampInput)), juce::Decibels::decibelsToGain (get (ids::ampOutput))); break;
        default: verb_.process (l, r, n);
    }
}

void PluginProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto tree = state.copyState();
    tree.removeChild (tree.getChildWithProperty ("id", ids::limitReduction), nullptr); // a meter, not a setting
    tree.removeChild (tree.getChildWithProperty ("id", ids::page), nullptr);       // the window's, not the sound's
    tree.setProperty ("program", program_, nullptr);
    tree.setProperty ("preset", presetName_, nullptr);
    tree.setProperty ("preset_changed", changed_.load(), nullptr);
    if (const auto xml = tree.createXml())
        copyXmlToBinary (*xml, dest);
}

void PluginProcessor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size); xml != nullptr && xml->hasTagName (state.state.getType()))
    {
        const auto tree = juce::ValueTree::fromXml (*xml);
        // the program first: a host that then sets its program parameter to the same number changes nothing
        program_ = juce::jlimit (0, getNumPrograms() - 1, int (tree.getProperty ("program", 0)));
        presetName_ = tree.getProperty ("preset", "").toString();
        const juce::ScopedValueSetter<bool> quiet (applying_, true);
        const bool beforeSync = !tree.getChildWithProperty ("id", ids::modSync).isValid(); // asked first: replaceState adds what is missing
        const int asked = page_->getIndex();
        state.replaceState (tree);
        *page_ = asked; // a project says nothing about the window
        if (beforeSync) // saved before it: the rate in Hz, as it sounded
        {
            auto* sync = state.getParameter (ids::modSync);
            sync->setValueNotifyingHost (sync->convertTo0to1 (0));
        }
        changed_ = bool (tree.getProperty ("preset_changed", presetName_.isNotEmpty()));
    }
}

void PluginProcessor::showPage (int tab)
{
    page = tab;
    showing_ = true; // so that this is not taken for the host's asking
    *page_ = tab;
    showing_ = false;
}

void PluginProcessor::applyValues (const std::vector<std::pair<juce::String, float>>& values)
{
    const juce::ScopedValueSetter<bool> quiet (applying_, true);
    for (const auto* id : ids::all)
    {
        auto* q = state.getParameter (id);
        float value = q->convertFrom0to1 (q->getDefaultValue());
        for (const auto& [name, v] : values)
            if (name == id)
                value = v;
        q->setValueNotifyingHost (q->convertTo0to1 (value)); // no gesture: a section it leaves off stays off
    }
    changed_ = false;
}

void PluginProcessor::setCurrentProgram (int index)
{
    if (index != program_)
        chooseFactory (index);
}

void PluginProcessor::chooseFactory (int index)
{
    if (!juce::isPositiveAndBelow (index, getNumPrograms()))
        return;
    const auto& preset = presets::factory()[size_t (index)];
    std::vector<std::pair<juce::String, float>> values;
    for (const auto& [id, v] : preset.values)
        values.emplace_back (id, v);
    program_ = index;
    presetName_ = preset.name;
    applyValues (values);
}

const juce::String PluginProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, getNumPrograms()) ? juce::String (presets::factory()[size_t (index)].name) : juce::String();
}

juce::File PluginProcessor::userFolder()
{
    if (folderForTests != juce::File())
        return folderForTests;
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("TommyFX").getChildFile ("Presets");
}

juce::StringArray PluginProcessor::userPresets()
{
    juce::StringArray names;
    for (const auto& f : userFolder().findChildFiles (juce::File::findFiles, false, "*.xml"))
        names.add (f.getFileNameWithoutExtension());
    names.sortNatural();
    return names;
}

bool PluginProcessor::saveUser (const juce::String& name)
{
    const auto file = userFolder().getChildFile (juce::File::createLegalFileName (name.trim()) + ".xml");
    if (name.trim().isEmpty() || !file.getParentDirectory().createDirectory())
        return false;
    juce::XmlElement xml ("TommyFXPreset");
    xml.setAttribute ("name", name.trim());
    for (const auto* id : ids::all) // in the controls' own units, so a preset outlives a change of range
    {
        auto* e = xml.createNewChildElement ("PARAM");
        e->setAttribute ("id", id);
        e->setAttribute ("value", double (get (id)));
    }
    if (!xml.writeTo (file))
        return false;
    presetName_ = name.trim();
    changed_ = false;
    return true;
}

bool PluginProcessor::loadUser (const juce::String& name)
{
    const auto xml = juce::XmlDocument::parse (userFolder().getChildFile (juce::File::createLegalFileName (name) + ".xml"));
    if (xml == nullptr || !xml->hasTagName ("TommyFXPreset"))
        return false;
    std::vector<std::pair<juce::String, float>> values;
    for (const auto* e : xml->getChildWithTagNameIterator ("PARAM"))
        values.emplace_back (e->getStringAttribute ("id"), float (e->getDoubleAttribute ("value")));
    if (std::none_of (values.begin(), values.end(), [] (const auto& v) { return v.first == ids::modSync; }))
        values.emplace_back (ids::modSync, 0.0f); // saved before it: the rate in Hz, as it sounded
    presetName_ = name;
    applyValues (values);
    return true;
}

bool PluginProcessor::deleteUser (const juce::String& name)
{
    return userFolder().getChildFile (juce::File::createLegalFileName (name) + ".xml").deleteFile();
}

juce::AudioProcessorEditor* PluginProcessor::createEditor() { return new PluginEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PluginProcessor(); }
