// SPDX-License-Identifier: GPL-3.0-or-later
// WebConvolver.h - what Web Audio's ConvolverNode does, for comparing with the Airwindows halls (the user, 2026-12-28): a plain
// convolution with an impulse response, at the node's own level (Chromium's normalisation: reverb.cc, BSD-3, CREDITS.md). The
// impulse is generated (white noise dying away, as web pages usually make one) or a WAV of the user's in %APPDATA%/TommyFX/Reverbs.
// The audio thread only notes what is wanted; update() reads or makes it, on a thread that may allocate.
#pragma once

#include <audioeffectx.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>

#include <atomic>

namespace fx
{
class WebConvolver final : public AudioEffect
{
public:
    static inline juce::File folderForTests;
    static juce::File folder()
    {
        if (folderForTests != juce::File())
            return folderForTests;
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("TommyFX").getChildFile ("Reverbs");
    }
    /** The user's impulses, by name: number 1 is the first. */
    static juce::Array<juce::File> files()
    {
        auto found = folder().findChildFiles (juce::File::findFiles, false, "*.wav");
        found.sort();
        return found;
    }

    WebConvolver() : AudioEffect (nullptr, 0, 0) {}

    void setImpulse (int number) { wantedImpulse_ = number; } // 0: generated
    void setParameter (VstInt32, float length) override { wantedLength_ = length; }

    void setSampleRate (float rate) override
    {
        AudioEffect::setSampleRate (rate);
        ready_ = false; // update (true) prepares it
    }

    /** Allocates. now: before playing starts, so that it is in place at the first sample. */
    void update (bool now)
    {
        const int impulse = wantedImpulse_;
        const float length = wantedLength_;
        const bool changed = impulse != impulse_ || (impulse == 0 && length != length_) || !ready_;
        if (!changed)
            return;
        if (engine_ == nullptr) // made when first wanted: an instance on another hall pays nothing for it
            engine_ = std::make_unique<Engine>();
        impulse_ = impulse;
        length_ = length;
        load();
        if (now || !ready_)
        {
            engine_->convolution.prepare ({ double (getSampleRate()), 512, 2 }); // takes up what was just loaded, at once
            ready_ = true;
        }
    }

    void reset()
    {
        if (ready_)
            engine_->convolution.reset();
    }

    void processReplacing (float** in, float** out, VstInt32 n) override
    {
        if (!ready_)
        {
            for (int c = 0; c < 2; ++c)
                std::fill (out[c], out[c] + n, 0.0f);
            return;
        }
        const float* const from[2] { in[0], in[1] };
        const juce::dsp::AudioBlock<const float> input (from, 2, size_t (n));
        juce::dsp::AudioBlock<float> output (out, 2, size_t (n));
        engine_->convolution.process (juce::dsp::ProcessContextNonReplacing<float> (input, output));
    }

private:
    void load()
    {
        double rate = getSampleRate();
        juce::AudioBuffer<float> ir;
        const auto user = files();
        if (impulse_ >= 1 && impulse_ <= user.size())
        {
            juce::AudioFormatManager formats;
            formats.registerBasicFormats();
            if (std::unique_ptr<juce::AudioFormatReader> reader { formats.createReaderFor (user[impulse_ - 1]) })
            {
                ir.setSize (2, int (std::min<juce::int64> (reader->lengthInSamples, juce::int64 (10 * reader->sampleRate))));
                reader->read (&ir, 0, ir.getNumSamples(), 0, true, true); // a mono file goes to both sides
                rate = reader->sampleRate;
            }
        }
        if (ir.getNumSamples() == 0) // generated: noise, dying away as (1 - t / T) cubed, T from 0.2 to 4 s by the length
        {
            ir.setSize (2, int ((0.2 + 3.8 * length_) * rate));
            juce::Random random (20261228); // the same every time
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < ir.getNumSamples(); ++i)
                    ir.setSample (c, i, (2 * random.nextFloat() - 1) * std::pow (1 - float (i) / float (ir.getNumSamples()), 3.0f));
        }
        double power = 0; // the node's level: by the impulse's RMS power, 58 dB down, and by its sample rate
        for (int c = 0; c < ir.getNumChannels(); ++c)
            for (int i = 0; i < ir.getNumSamples(); ++i)
                power += double (ir.getSample (c, i)) * ir.getSample (c, i);
        power = std::max (0.000125, std::sqrt (power / (ir.getNumChannels() * double (ir.getNumSamples()))));
        ir.applyGain (float (std::pow (10.0, -58 * 0.05) / power * 44100 / rate));
        engine_->convolution.loadImpulseResponse (std::move (ir), rate, juce::dsp::Convolution::Stereo::yes, juce::dsp::Convolution::Trim::no,
            juce::dsp::Convolution::Normalise::no);
    }

    struct Engine
    {
        juce::SharedResourcePointer<juce::dsp::ConvolutionMessageQueue> queue; // one loading thread for every instance
        juce::dsp::Convolution convolution { juce::dsp::Convolution::Latency { 0 }, *queue };
    };
    std::unique_ptr<Engine> engine_;
    std::atomic<int> wantedImpulse_ { 0 };
    std::atomic<float> wantedLength_ { 0.4f };
    std::atomic<bool> ready_ { false };
    int impulse_ = -1;
    float length_ = -1;
};
} // namespace fx
