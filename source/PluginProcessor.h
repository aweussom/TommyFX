// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <mutex>
#include <thread>

#include "Airwindows.h"
#include "Amp.h"
#include "Delay.h"
#include "Eq.h"
#include "ParamEq.h"
#include "Limiter.h"
#include "Modulation.h"
#include "Presets.h"
#include "Reverb.h"

#include <juce_audio_utils/juce_audio_utils.h>

namespace ids
{
// saved in projects: never renamed, new ones at the end
inline constexpr const char *eqOn = "eq_on", *eqLowCut = "eq_low_cut", *eqLowHz = "eq_low_hz", *eqLowDb = "eq_low_db", *eqMidHz = "eq_mid_hz",
                            *eqMidDb = "eq_mid_db", *eqMidQ = "eq_mid_q", *eqHighHz = "eq_high_hz", *eqHighDb = "eq_high_db",
                            *compOn = "comp_on", *compAmount = "comp_amount", *compMix = "comp_mix",
                            *modOn = "mod_on", *modType = "mod_type", *modRate = "mod_rate", *modDepth = "mod_depth", *modFeedback = "mod_feedback", *modMix = "mod_mix",
                            *delayOn = "delay_on", *delayNote = "delay_note", *delayMs = "delay_ms", *delayFeedback = "delay_feedback", *delayTone = "delay_tone",
                            *delayPingPong = "delay_ping_pong", *delayMix = "delay_mix",
                            *verbOn = "verb_on", *verbType = "verb_type", *verbLength = "verb_length", *verbPreDelay = "verb_pre_delay", *verbTone = "verb_tone",
                            *verbLowCut = "verb_low_cut", *verbMix = "verb_mix",
                            *output = "output", *verbPlate = "verb_plate", *limitOn = "limit_on", *limitCeiling = "limit_ceiling",
                            *ampOn = "amp_on", *ampModel = "amp_model", *ampInput = "amp_input", *ampOutput = "amp_output", *dry = "dry",
                            *peqOn = "peq_on", *peq1Type = "peq_1_type", *peq1Hz = "peq_1_hz", *peq1Db = "peq_1_db", *peq1Q = "peq_1_q",
                            *peq2Hz = "peq_2_hz", *peq2Db = "peq_2_db", *peq2Q = "peq_2_q", *peq3Hz = "peq_3_hz", *peq3Db = "peq_3_db", *peq3Q = "peq_3_q",
                            *peq4Type = "peq_4_type", *peq4Hz = "peq_4_hz", *peq4Db = "peq_4_db", *peq4Q = "peq_4_q",
                            *modSync = "mod_sync", *verbImpulse = "verb_impulse"; // the convolver's: 0 generated, else a WAV of the user's
inline constexpr std::array all { eqOn, eqLowCut, eqLowHz, eqLowDb, eqMidHz, eqMidDb, eqMidQ, eqHighHz, eqHighDb, compOn, compAmount, compMix, modOn, modType,
    modRate, modDepth, modFeedback, modMix, delayOn, delayNote, delayMs, delayFeedback, delayTone, delayPingPong, delayMix, verbOn, verbType, verbLength,
    verbPreDelay, verbTone, verbLowCut, verbMix, output, verbPlate, limitOn, limitCeiling, ampOn, ampModel, ampInput, ampOutput, dry,
    peqOn, peq1Type, peq1Hz, peq1Db, peq1Q, peq2Hz, peq2Db, peq2Q, peq3Hz, peq3Db, peq3Q, peq4Type, peq4Hz, peq4Db, peq4Q,
    modSync, verbImpulse };
/** Not a control and not in `all`: a meter the plug-in sets as it plays (the limiter's gain reduction, dB), read-only for the host,
    never saved in a project or a preset. Its place is after limit_ceiling, before the host's Bypass. */
inline constexpr const char* limitReduction = "limit_reduction";
/** Not a control of the sound either: the tab the window shows (kPages), for a host that lists the effects itself to ask for one.
    Not automatable, never saved in a project or a preset, not in the parameter table. */
inline constexpr const char* page = "page";
} // namespace ids

/** The panel's tabs, the values of ids::page: new ones at the end. */
inline constexpr const char* kPages[] { "EQ", "COMP", "MOD", "DELAY", "REVERB", "AMP", "PEQ 1-2", "PEQ 3-4" };

/** The reverb types on the panel, and the three plates behind "Plate". Saved in projects: new ones at the end. */
inline constexpr const char* kReverbTypes[] { "Cathedral", "Guitar Hall", "Verbity", "Wood Room", "Plate", "Space", "Web Audio" };
inline constexpr int kPlateType = 4; // the type whose plate list counts
inline constexpr const char* kPlates[] { "Short (A)", "Soft (240)", "Big (140)" };
/** Which of fx::Reverb's eight a type and a plate mean. */
inline int hallOf (int type, int plate)
{
    constexpr int halls[] { fx::Reverb::Cathedral, fx::Reverb::GuitarHall, fx::Reverb::Verbity, fx::Reverb::WoodRoom };
    constexpr int plates[] { fx::Reverb::PlateA, fx::Reverb::Plate240, fx::Reverb::Plate140 };
    return type < kPlateType ? halls[std::max (type, 0)] : type == kPlateType ? plates[std::clamp (plate, 0, 2)] : type == kPlateType + 1 ? fx::Reverb::Space : fx::Reverb::WebAudio;
}

/** The note values of the delay; "Free" uses the milliseconds. Saved in projects: new ones at the end. */
inline constexpr const char* kNotes[] { "Free", "1/16", "1/8 triplet", "1/8", "1/8 dotted", "1/4 triplet", "1/4", "1/4 dotted", "1/2", "1/2 dotted", "1/1" };
inline constexpr double kBeats[] { 0, 0.25, 1.0 / 3, 0.5, 0.75, 2.0 / 3, 1, 1.5, 2, 3, 4 };

/** How long one round of the auto-pan takes, in the song's time; "Free" uses the rate in Hz. Saved in projects: new ones at the end. */
inline constexpr const char* kPanNotes[] { "Free", "1/16", "1/8 triplet", "1/8", "1/8 dotted", "1/4 triplet", "1/4", "1/4 dotted", "1/2 triplet", "1/2",
    "1/2 dotted", "1/1", "2/1", "4/1" };
inline constexpr double kPanBeats[] { 0, 0.25, 1.0 / 3, 0.5, 0.75, 2.0 / 3, 1, 1.5, 4.0 / 3, 2, 3, 4, 8, 16 };
inline constexpr int kPanDefault = 6; // 1/4

/** One amp model the user has: its number (amp_model, saved in projects and presets), its name, its file. */
struct AmpModel
{
    int number = 0;
    juce::String name;
    juce::File file;
};

class PluginProcessor final : public juce::AudioProcessor, private juce::AudioProcessorParameter::Listener, private juce::AsyncUpdater
{
public:
    PluginProcessor();
    ~PluginProcessor() override;

    void prepareToPlay (double rate, int block) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    /** The host's bypass: the sound goes through as it came. What the effects held stops where it was, so when the bypass ends they start
        empty, each fading in, as when switched on: nothing old comes back. */
    void processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        bypassed_ = true;
        if (getTotalNumInputChannels() < 2 && buffer.getNumChannels() > 1)
            buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());
        meter (buffer.getNumSamples()); // nothing is limited: the meter falls
    }
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override; // from what is on
    // the factory presets are the host's programs; the user's own are files, chosen on the panel
    int getNumPrograms() override { return int (presets::factory().size()); }
    int getCurrentProgram() override { return program_; }
    void setCurrentProgram (int index) override; // the host's: the one in force again changes nothing, so a restored project keeps its own
    void chooseFactory (int index);              // the panel's: sets the preset, also the one in force
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState state;
    int page = 0; // the tab open on the panel, while the plug-in lives; not saved
    void showPage (int tab); // the panel's: the tab it opened, told to the host through ids::page
    /** The tab the host has asked for through ids::page since the last call; -1 when none. */
    int takeAskedPage() { return pageAsked_.exchange (false) ? page_->getIndex() : -1; }

    /** The user's presets: one file each in %APPDATA%/TommyFX/Presets, named after the preset. */
    static juce::File userFolder();
    static inline juce::File folderForTests; // the tests' own, so they never touch the user's
    static juce::StringArray userPresets();
    bool loadUser (const juce::String& name);
    bool saveUser (const juce::String& name);
    static bool deleteUser (const juce::String& name);
    /** The preset chosen last, and whether a control has moved since; saved with the project. */
    juce::String presetName() const { return presetName_; }
    bool presetChanged() const { return changed_.load(); }
    /** The amp models: never part of the plug-in (a model of someone's amp is theirs). %APPDATA%/TommyFX/Amps holds .nam files (or
        .wav impulse responses) and amps.tsv, a line each: number, tab, name, tab, file name. The number is what amp_model stores, so a
        number once given keeps its model; # starts a comment. */
    static juce::File ampFolder();
    static inline juce::File ampFolderForTests;
    static std::vector<AmpModel> ampModels();
    /** The model playing (or being read), its file; none when amp_model names none the user has. */
    juce::File ampFile() const { return amp_.file(); }
    juce::String ampError() const { return amp_.error(); }

    /** The limiter's gain reduction as the meter shows it, dB (0 or more). */
    float reduction() const { return shownReduction_.load(); }

    /** The tempo when the host gives none. */
    static constexpr double kDefaultBpm = 120;
    /** Seconds of the delay as it is set, at a tempo. */
    double delaySeconds (double bpm) const;
    /** Quarter notes to one round of the auto-pan as it is set; 0 when the rate in Hz counts. */
    double panBeats() const;
    std::atomic<double> bpm_ { 120 }; // the last tempo the host gave

private:
    // a user who takes hold of a section's control switches the section on; automation and a host's own settings do not (they make no gesture)
    void parameterValueChanged (int index, float) override
    {
        if (index == pageIndex_) // which tab is shown: not a setting
            pageAsked_ = pageAsked_ || (!applying_ && !showing_);
        else if (!applying_ && index != reductionIndex_) // the meter moves by itself
            changed_ = true;
    }
    void applyValues (const std::vector<std::pair<juce::String, float>>& values); // every control: these, the rest to their defaults
    void parameterGestureChanged (int index, bool starting) override;
    static constexpr int kChunk = 512; // the Airwindows effects and the reverb's buffers take at most this
    void apply (double bpm);
    float get (const char* id) const { return raw_[size_t (std::find (ids::all.begin(), ids::all.end(), id) - ids::all.begin())]->load(); }
    bool on (const char* id) const { return get (id) > 0.5f; }

    std::array<std::atomic<float>*, ids::all.size()> raw_ {};
    fx::Eq eq_;
    fx::ParamEq peq_;
    std::unique_ptr<AudioEffect> comp_;
    fx::Modulation mod_;
    fx::Delay delay_;
    fx::Reverb verb_;
    juce::SmoothedValue<float> out_;
    fx::Limiter limit_;
    float limitFade_ = 0;              // the limiter, last: 0 off, 1 on
    float dryFade_ = 1;                // 1: the sound itself is heard; 0: only the delay's and the reverb's (on an effect bus)
    std::atomic<bool> latencyOn_ { false }; // the latency the host was told is the limiter's
    juce::RangedAudioParameter* reduction_ = nullptr; // the meter: ids::limitReduction
    int reductionIndex_ = -1;
    juce::AudioParameterChoice* page_ = nullptr; // ids::page
    int pageIndex_ = -1;
    std::atomic<bool> pageAsked_ { false }, showing_ { false };
    float reductionDb_ = 0;                            // as shown: up at once, down at kMeterFall
    std::atomic<float> shownReduction_ { 0 };         // for the panel
    void meter (int samples);                          // after each block: the limiter's reduction to the meter
    void handleAsyncUpdate() override;    // tells the host the latency, on the message thread
    // The amp model wanted is read on a thread of its own, not by a timer: a host that renders without running JUCE's message
    // loop (JJazzLab's, with no sound card, 2026-12-21) never changed the model, and the amp let the guitar through as it came.
    // Offline a block waits for the model it needs.
    void loadAmp();                       // in prepare, on the loader thread, or offline in processBlock; reads the model if it changed
    fx::Amp amp_;
    std::mutex ampLock_;                  // loadAmp from the loader thread and from an offline processBlock
    std::atomic<int> ampWanted_ { -1 };   // the amp_model last read for, and the rate
    std::atomic<double> ampRate_ { 0 };
    std::thread ampThread_;
    std::atomic<bool> ampStop_ { false };
    void run (int section, float* l, float* r, int n);
    void limit (float* l, float* r, int n); // last, after the output
    std::array<float, 7> fade_ {}; // eq, comp, mod, delay, reverb, amp, parametric eq: 0 off, 1 on, between while switching. The amp plays first
    bool bypassed_ = false;        // the host bypassed it since the last processBlock
    std::array<float, kChunk> wetL_ {}, wetR_ {}, dryL_ {}, dryR_ {};
    double rate_ = 48000;
    int program_ = 0;
    juce::String presetName_ { "Dry" };
    std::atomic<bool> changed_ { false };
    bool applying_ = false;
};
