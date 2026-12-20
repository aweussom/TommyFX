// SPDX-License-Identifier: GPL-3.0-or-later
#include "Amp.h"

#include <NAM/dsp.h>
#include <NAM/get_dsp.h>

namespace fx
{
namespace
{
constexpr double kMemorySeconds = 0.5; // longer than any model's memory: after this much silence it holds nothing
}

struct Amp::Model
{
    std::unique_ptr<nam::DSP> dsp;
    int memory = 0; // samples
};

Amp::Amp() = default;

Amp::~Amp()
{
    delete current_;
    delete pending_.exchange (nullptr);
    delete retired_.exchange (nullptr);
}

bool Amp::ready() const { return current_ != nullptr && current_->dsp != nullptr; }

bool Amp::load (const juce::File& file, double rate)
{
    auto m = std::make_unique<Model>(); // without a dsp when unloading: it is handed over all the same
    if (file != juce::File())
    {
        try
        {
            m->dsp = nam::get_dsp (std::filesystem::path (file.getFullPathName().toWideCharPointer()));
            if (m->dsp == nullptr || m->dsp->NumInputChannels() != 1)
            {
                const juce::ScopedLock lock (fileLock_);
                error_ = file.getFileName() + ": not a model with one input";
                return false;
            }
            m->dsp->Reset (rate, kChunk); // readies its buffers for this rate and block, and settles it on silence
            m->memory = int (kMemorySeconds * rate);
        }
        catch (const std::exception& e)
        {
            const juce::ScopedLock lock (fileLock_);
            error_ = file.getFileName() + ": " + e.what();
            return false;
        }
    }
    collect();
    delete pending_.exchange (m.release()); // one not yet taken is replaced
    const juce::ScopedLock lock (fileLock_);
    file_ = file;
    error_.clear();
    return true;
}

juce::String Amp::error() const
{
    const juce::ScopedLock lock (fileLock_);
    return error_;
}

juce::File Amp::file() const
{
    const juce::ScopedLock lock (fileLock_);
    return file_;
}

void Amp::collect() { delete retired_.exchange (nullptr); }

void Amp::takePending()
{
    if (pending_.load (std::memory_order_acquire) == nullptr) // nothing new
        return;
    if (retired_.load() != nullptr) // the last one is not freed yet: take the new one next time
        return;
    Model* next = pending_.exchange (nullptr);
    if (next == nullptr)
        return;
    retired_.store (current_);
    current_ = next; // after an unload, a Model without a dsp: the audio thread frees nothing
    held_ = 0; // a new model starts settled
}

void Amp::process (float* l, float* r, int n, float inGain, float outGain)
{
    takePending();
    if (!ready() || n <= 0)
        return;
    const int outs = current_->dsp->NumOutputChannels();
    for (int i = 0; i < n; ++i)
        mono_[i] = 0.5f * (l[i] + r[i]) * inGain;
    float* in[1] { mono_ };
    float* out[2] { out_, r }; // a stereo model writes its right side straight into r
    current_->dsp->process (in, out, n);
    for (int i = 0; i < n; ++i)
    {
        l[i] = out_[i] * outGain;
        r[i] = outs > 1 ? r[i] * outGain : l[i];
    }
    held_ = current_->memory;
}

void Amp::idle (int n)
{
    takePending();
    if (!ready() || held_ <= 0)
        return;
    const int m = std::min (n, kChunk);
    float* in[1] { zero_ };
    float* out[2] { out_, mono_ };
    current_->dsp->process (in, out, m);
    held_ -= m;
}

void Amp::clear()
{
    takePending();
    while (ready() && held_ > 0)
        idle (kChunk);
}
} // namespace fx
