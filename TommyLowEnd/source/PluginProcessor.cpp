// SPDX-License-Identifier: GPL-3.0-or-later
#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
constexpr double kFadeSeconds = 0.02;                      // a section switched on or off crossfades over this
constexpr double kMakeupSeconds = 2;                       // Squish's level comes back over this
constexpr float kMeterTop = 18, kMeterFall = 30, kMeterStep = 0.1f; // the ducking meter: its range, how fast it falls (dB a second), its least step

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
    // what a listening test chose for KompEaze's bass (2026-12-21): half of the EQ it had, PurestSquish, the low end ducked 6 dB under the kick
    toggle (ids::shapeOn, "Shape", true);
    number (ids::shapeLowHz, "Shape Low Frequency", 30, 200, 60, "Hz", 0, 70);
    number (ids::shapeLowDb, "Shape Low Gain", -12, 6, -3, "dB", 1);
    number (ids::shapePunchHz, "Shape Punch Frequency", 60, 400, 130, "Hz", 0, 150);
    number (ids::shapePunchDb, "Shape Punch Gain", -6, 12, 2, "dB", 1);
    number (ids::shapePunchQ, "Shape Punch Width", 0.3f, 4, 1, "Q", 2, 1);
    toggle (ids::squishOn, "Squish", true);
    number (ids::squishDrive, "Squish Drive", 0, 24, 12, "dB", 1);
    number (ids::squishAmount, "Squish Amount", 0, 100, 30, "%", 0);
    number (ids::squishBloom, "Squish Bloom", 0, 100, 0, "%", 0);
    toggle (ids::duckOn, "Duck", true);
    number (ids::duckDepth, "Duck Depth", 0, 18, 6, "dB", 1);
    number (ids::duckHz, "Duck Frequency", 60, 300, 150, "Hz", 0, 140);
    number (ids::duckRelease, "Duck Release", 20, 500, 100, "ms", 0, 120);
    number (ids::output, "Output", -24, 12, 0, "dB", 1);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::duckReduction, 1 }, "Duck Reduction", NormalisableRange<float> (0, kMeterTop), 0.0f,
        AudioParameterFloatAttributes()
            .withLabel ("dB")
            .withAutomatable (false)
            .withCategory (AudioProcessorParameter::compressorLimiterGainReductionMeter) // VST3: read-only
            .withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })));
    return l;
}
} // namespace

PluginProcessor::PluginProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo())
                          .withOutput ("Output", juce::AudioChannelSet::stereo())
                          .withInput ("Drums", juce::AudioChannelSet::stereo(), false)),
      state (*this, nullptr, "TommyLowEnd", layout()), squish_ (aw_create_PurestSquish (nullptr))
{
    for (size_t i = 0; i < raw_.size(); ++i)
        raw_[i] = state.getRawParameterValue (ids::all[i]);
    reduction_ = state.getParameter (ids::duckReduction);
}

bool PluginProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet();
    if (l.getMainOutputChannelSet() != juce::AudioChannelSet::stereo() || (in != juce::AudioChannelSet::stereo() && in != juce::AudioChannelSet::mono()))
        return false;
    if (l.inputBuses.size() > 1) // the drums: off, mono or stereo; with a mono bass, off (its second side is made where the drums come in)
    {
        const auto drums = l.inputBuses[1];
        return drums.isDisabled() || (in == juce::AudioChannelSet::stereo() && (drums == juce::AudioChannelSet::stereo() || drums == juce::AudioChannelSet::mono()));
    }
    return true;
}

void PluginProcessor::prepareToPlay (double rate, int)
{
    rate_ = rate;
    shape_.prepare (rate);
    squish_->setSampleRate (float (rate));
    duck_.prepare (rate);
    powerIn_ = powerOut_ = 0;
    makeup_ = 1;
    out_.reset (rate, 0.02);
    out_.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (get (ids::output)));
    fade_ = { on (ids::shapeOn) ? 1.0f : 0.0f, on (ids::squishOn) ? 1.0f : 0.0f, on (ids::duckOn) ? 1.0f : 0.0f };
}

void PluginProcessor::run (int section, float* l, float* r, const float* keyL, const float* keyR, int n)
{
    switch (section)
    {
        case 0: shape_.process (l, r, n); break;
        case 1:
        {
            // PurestSquish works on the level as it is: a bass under a mix's level is driven up into it, and down again after
            // and it takes some level away (2 dB at 30 %): the bass's power in and out over the last seconds sets it back, so Squish evens
            // the notes out without making the bass quieter
            const float drive = juce::Decibels::decibelsToGain (get (ids::squishDrive));
            const double slow = std::exp (-1.0 / (kMakeupSeconds * rate_));
            for (int i = 0; i < n; ++i)
            {
                powerIn_ = slow * powerIn_ + (1 - slow) * 0.5 * (double (l[i]) * l[i] + double (r[i]) * r[i]);
                l[i] *= drive, r[i] *= drive;
            }
            float* io[2] { l, r };
            squish_->processReplacing (io, io, n);
            for (int i = 0; i < n; ++i)
            {
                l[i] /= drive, r[i] /= drive;
                powerOut_ = slow * powerOut_ + (1 - slow) * 0.5 * (double (l[i]) * l[i] + double (r[i]) * r[i]);
                const double want = powerOut_ > 1e-10 ? juce::jlimit (0.5, 2.0, std::sqrt (powerIn_ / powerOut_)) : 1.0;
                makeup_ += (want - makeup_) * (1 - slow);
                l[i] = float (l[i] * makeup_), r[i] = float (r[i] * makeup_);
            }
            break;
        }
        default:
            if (keyL != nullptr)
                blockReduction_ = std::max (blockReduction_, duck_.process (l, r, keyL, keyR, n, get (ids::duckDepth), get (ids::duckHz), get (ids::duckRelease)));
    }
}

void PluginProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    auto main = getBusBuffer (buffer, true, 0);
    if (main.getNumChannels() < 2) // a mono bass: on both sides
        buffer.copyFrom (1, 0, buffer, 0, 0, n);
    const float* keyL = nullptr;
    const float* keyR = nullptr;
    if (getBusCount (true) > 1 && getBus (true, 1)->isEnabled())
    {
        auto drums = getBusBuffer (buffer, true, 1);
        if (drums.getNumChannels() > 0)
        {
            keyL = drums.getReadPointer (0);
            keyR = drums.getReadPointer (drums.getNumChannels() > 1 ? 1 : 0);
        }
    }
    hearsDrums_ = keyL != nullptr;

    shape_.set ({ get (ids::shapeLowHz), get (ids::shapeLowDb), get (ids::shapePunchHz), get (ids::shapePunchDb), get (ids::shapePunchQ) });
    squish_->setParameter (0, 0.01f * get (ids::squishAmount));
    squish_->setParameter (1, 0.01f * get (ids::squishBloom));
    squish_->setParameter (2, 1.0f);
    squish_->setParameter (3, 1.0f);
    out_.setTargetValue (juce::Decibels::decibelsToGain (get (ids::output)));

    if (bypassed_) // back from the host's bypass: each section starts empty and fades in
    {
        bypassed_ = false;
        fade_.fill (0);
    }
    const std::array<bool, kSections> now { on (ids::shapeOn), on (ids::squishOn), on (ids::duckOn) };
    const float step = float (1 / (kFadeSeconds * rate_));
    blockReduction_ = 0;
    for (int at = 0; at < n; at += kChunk)
    {
        const int m = juce::jmin (kChunk, n - at);
        float* l = buffer.getWritePointer (0, at);
        float* r = buffer.getWritePointer (1, at);
        const float* kl = keyL != nullptr ? keyL + at : nullptr;
        const float* kr = keyR != nullptr ? keyR + at : nullptr;
        for (int s = 0; s < kSections; ++s)
        {
            float& f = fade_[size_t (s)];
            if (f == 0 && !now[size_t (s)])
                continue;
            if (f == 0) // switched on: it starts empty
                s == 0 ? shape_.clear() : s == 2 ? duck_.clear() : void();
            if (f == 1 && now[size_t (s)])
                run (s, l, r, kl, kr, m);
            else // switched on or off: from one to the other over kFadeSeconds
            {
                std::copy (l, l + m, wetL_.data());
                std::copy (r, r + m, wetR_.data());
                run (s, wetL_.data(), wetR_.data(), kl, kr, m);
                for (int i = 0; i < m; ++i)
                {
                    f = juce::jlimit (0.0f, 1.0f, f + (now[size_t (s)] ? step : -step));
                    l[i] += f * (wetL_[size_t (i)] - l[i]);
                    r[i] += f * (wetR_[size_t (i)] - r[i]);
                }
            }
        }
        for (int i = 0; i < m; ++i)
        {
            const float g = out_.getNextValue();
            l[i] *= g;
            r[i] *= g;
        }
    }
    meter (fade_[2] > 0 ? blockReduction_ : 0.0f, n);
}

void PluginProcessor::meter (float db, int samples)
{
    meterDb_ = juce::jlimit (0.0f, kMeterTop, std::max (db, meterDb_ - kMeterFall * float (samples / rate_)));
    if (meterDb_ < kMeterStep)
        meterDb_ = 0;
    shownReduction_ = meterDb_;
    const float before = reduction_->convertFrom0to1 (reduction_->getValue());
    if (std::abs (meterDb_ - before) >= kMeterStep || (meterDb_ == 0 && before != 0)) // read-only: a host shows it, records nothing
        reduction_->setValueNotifyingHost (reduction_->convertTo0to1 (meterDb_));
}

void PluginProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto tree = state.copyState();
    tree.removeChild (tree.getChildWithProperty ("id", ids::duckReduction), nullptr); // a meter, not a setting
    if (const auto xml = tree.createXml())
        copyXmlToBinary (*xml, dest);
}

void PluginProcessor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size); xml != nullptr && xml->hasTagName (state.state.getType()))
        state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* PluginProcessor::createEditor() { return new PluginEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PluginProcessor(); }
