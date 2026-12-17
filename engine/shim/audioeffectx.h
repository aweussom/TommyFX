// SPDX-License-Identifier: GPL-3.0-or-later
// audioeffectx.h - a stand-in for the VST 2 SDK header of the same name. Ours, not Airwindows'.
//
// Airwindows' sources are written against the VST 2 base class AudioEffectX. This gives them the few names they use, so they compile
// unchanged and without the SDK. AudioEffect also declares, as virtual, the three calls TommyFX makes, so one pointer type serves all.
#pragma once
#define __audioeffect__

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

typedef int32_t VstInt32;
typedef void* audioMasterCallback;

enum VstPlugCategory { kPlugCategUnknown = 0, kPlugCategEffect, kPlugCategRoomFx };

// lengths as in the SDK; a buffer is one longer than its length
const int kVstMaxProgNameLen = 24;
const int kVstMaxParamStrLen = 8;
const int kVstMaxVendorStrLen = 64;
const int kVstMaxProductStrLen = 64;
const int kVstMaxEffectNameLen = 32;

inline char* vst_strncpy (char* destination, const char* source, size_t maxLength)
{
    strncpy (destination, source, maxLength);
    destination[maxLength] = 0;
    return destination;
}

class AudioEffect
{
public:
    AudioEffect (audioMasterCallback, VstInt32, VstInt32) {}
    virtual ~AudioEffect() = default;

    virtual float getSampleRate() { return sampleRate; }
    virtual void setSampleRate (float rate) { sampleRate = rate; }
    virtual void setParameter (VstInt32, float) {}
    virtual void processReplacing (float**, float**, VstInt32) {}

    void setNumInputs (VstInt32) {}
    void setNumOutputs (VstInt32) {}
    void setUniqueID (VstInt32) {}
    void canProcessReplacing (bool = true) {}
    void canDoubleReplacing (bool = true) {}
    void programsAreChunks (bool = true) {}

    void float2string (float value, char* text, VstInt32 maxLength)
    {
        char buffer[64];
        snprintf (buffer, sizeof (buffer), "%.4f", (double) value);
        vst_strncpy (text, buffer, (size_t) maxLength);
    }
    void dB2string (float value, char* text, VstInt32 maxLength) { float2string (value <= 0.0f ? -100.0f : 20.0f * (float) log10 (value), text, maxLength); }
    void int2string (VstInt32 value, char* text, VstInt32 maxLength)
    {
        char buffer[64];
        snprintf (buffer, sizeof (buffer), "%d", (int) value);
        vst_strncpy (text, buffer, (size_t) maxLength);
    }

private:
    float sampleRate = 44100.0f;
};

class AudioEffectX : public AudioEffect
{
public:
    AudioEffectX (audioMasterCallback master, VstInt32 programs, VstInt32 parameters) : AudioEffect (master, programs, parameters) {}
};
