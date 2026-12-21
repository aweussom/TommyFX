// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "LowEnd.h"

#include <audioeffectx.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <atomic>
#include <memory>

AudioEffect* aw_create_PurestSquish (audioMasterCallback);

namespace ids
{
// saved in projects: never renamed, new ones at the end. A section is the id up to the first underscore, its switch <section>_on.
inline constexpr const char *shapeOn = "shape_on", *shapeLowHz = "shape_low_hz", *shapeLowDb = "shape_low_db", *shapePunchHz = "shape_punch_hz",
                            *shapePunchDb = "shape_punch_db", *shapePunchQ = "shape_punch_q", *squishOn = "squish_on", *squishDrive = "squish_drive",
                            *squishAmount = "squish_amount", *squishBloom = "squish_bloom", *duckOn = "duck_on", *duckDepth = "duck_depth",
                            *duckHz = "duck_hz", *duckRelease = "duck_release", *output = "output";
inline constexpr std::array all { shapeOn, shapeLowHz, shapeLowDb, shapePunchHz, shapePunchDb, shapePunchQ, squishOn, squishDrive, squishAmount,
    squishBloom, duckOn, duckDepth, duckHz, duckRelease, output };
/** A meter, not a control and not in `all`: how much the ducker takes now (dB), read-only for the host, never saved. */
inline constexpr const char* duckReduction = "duck_reduction";
} // namespace ids

/** On a bass: a low shelf and a bell (Shape), Airwindows PurestSquish to even it out (Squish), and its low end giving way to the kick drum
    (Duck), which it hears from the drums on its side input. Without drums on that input the ducker does nothing. */
class PluginProcessor final : public juce::AudioProcessor
{
public:
    PluginProcessor();
    ~PluginProcessor() override = default;

    void prepareToPlay (double rate, int block) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    /** The host's bypass: the bass goes through as it came. Every section starts empty when it ends. */
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override { bypassed_ = true; }
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Bass"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState state;

    /** For the panel: what the ducker takes now (dB), and whether drums come in on the side input. */
    float reduction() const { return shownReduction_.load(); }
    bool hearsDrums() const { return hearsDrums_.load(); }

private:
    static constexpr int kChunk = 512, kSections = 3; // shape, squish, duck
    float get (const char* id) const { return raw_[size_t (std::find (ids::all.begin(), ids::all.end(), id) - ids::all.begin())]->load(); }
    bool on (const char* id) const { return get (id) > 0.5f; }
    void run (int section, float* l, float* r, const float* keyL, const float* keyR, int n);
    void meter (float db, int samples);

    std::array<std::atomic<float>*, ids::all.size()> raw_ {};
    juce::RangedAudioParameter* reduction_ = nullptr;
    lowend::Shape shape_;
    std::unique_ptr<AudioEffect> squish_;
    lowend::Ducker duck_;
    std::array<float, kSections> fade_ {};
    std::array<float, kChunk> wetL_ {}, wetR_ {};
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> out_ { 1.0f };
    double rate_ = 48000;
    double powerIn_ = 0, powerOut_ = 0, makeup_ = 1; // Squish's level, in and out, and what sets it back
    bool bypassed_ = false;
    float blockReduction_ = 0, meterDb_ = 0;
    std::atomic<float> shownReduction_ { 0 };
    std::atomic<bool> hearsDrums_ { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginProcessor)
};
