// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <juce_core/juce_core.h>

#include <atomic>
#include <memory>

namespace fx
{
/** A guitar amp (or a pedal, or a cabinet) as a Neural Amp Modeler model: a .nam file, or a .wav impulse response. Mono: the two sides
    are mixed, played through the model and come out on both.

    Models are not part of the plug-in: a user puts them in a folder (PluginProcessor::ampFolder). One is read on the loader thread or
    in prepare, made ready for the rate and handed to the audio thread through `pending_`; the one it replaces goes to `retired_` and is
    freed on the message thread (`collect`). The audio thread allocates and frees nothing. Without a model it passes the sound through. */
class Amp
{
public:
    static constexpr int kChunk = 512; // the most process() takes at once

    Amp();
    ~Amp();

    /** Not on the audio thread. Reads the file, readies it for the rate and hands it over; false (and the one before stays) if it cannot
        be read. An empty file unloads. */
    bool load (const juce::File& file, double rate);
    /** The file of the model playing, or wanted: the last load() that succeeded. */
    juce::File file() const;
    /** Why the last load() failed; empty when it did not. */
    juce::String error() const;
    /** The message thread: frees what the audio thread let go. */
    void collect();

    /** The audio thread. n <= kChunk. inGain before the model, outGain after. */
    void process (float* l, float* r, int n, float inGain, float outGain);
    /** The audio thread, while the section is off: feeds the model silence until what it held has died away, so it starts empty. */
    void idle (int n);
    /** The audio thread, when the section is switched on: anything still held is flushed now. */
    void clear();
    bool ready() const; // the audio thread: a model is playing

private:
    struct Model;
    void takePending();
    Model* current_ = nullptr;                    // the audio thread's
    std::atomic<Model*> pending_ { nullptr }, retired_ { nullptr };
    juce::File file_;
    juce::String error_;
    mutable juce::CriticalSection fileLock_;      // file_ only; never on the audio thread
    int held_ = 0;                                // samples of silence still to feed before it is empty
    float mono_[kChunk] {}, out_[kChunk] {}, zero_[kChunk] {};
};
} // namespace fx
