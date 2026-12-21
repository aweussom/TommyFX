// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "PluginProcessor.h"

#include <LookAndFeel.h>

class PluginEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PluginEditor (PluginProcessor&);
    ~PluginEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using State = juce::AudioProcessorValueTreeState;
    struct Box // a section: its title, its switch (none for the output), its knobs
    {
        const char* title;
        juce::Rectangle<int> area;
        std::unique_ptr<juce::ToggleButton> on;
        std::unique_ptr<State::ButtonAttachment> onAttachment;
    };
    struct Knob
    {
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<State::SliderAttachment> attachment;
        const char* name;
    };
    void timerCallback() override;

    PluginProcessor& processor_;
    tw::LookAndFeel look_;
    std::vector<Box> boxes_;
    std::vector<Knob> knobs_;
    float shownReduction_ = 0;
    bool shownDrums_ = false;
    juce::TooltipWindow tips_ { this };
};
