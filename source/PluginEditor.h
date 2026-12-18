// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "PluginProcessor.h"

#include <LookAndFeel.h>

class PluginEditor final : public juce::AudioProcessorEditor
{
public:
    explicit PluginEditor (PluginProcessor&);
    ~PluginEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using State = juce::AudioProcessorValueTreeState;
    struct Cell // a knob or a list in one place of a section
    {
        std::unique_ptr<juce::Slider> knob;
        std::unique_ptr<State::SliderAttachment> knobAttachment;
        std::unique_ptr<juce::ComboBox> list;
        std::unique_ptr<State::ComboBoxAttachment> listAttachment;
        juce::Rectangle<int> area;
        const char* name = "";
    };
    struct Section
    {
        const char* title;
        juce::ToggleButton on;
        std::unique_ptr<State::ButtonAttachment> onAttachment;
        juce::Rectangle<int> area;
    };
    void showTime();

    PluginProcessor& processor_;
    tw::LookAndFeel look_;
    std::vector<std::unique_ptr<Section>> sections_;
    std::vector<std::unique_ptr<Cell>> cells_;
    juce::ToggleButton pingPong_ { "Ping-pong" };
    std::unique_ptr<State::ButtonAttachment> pingPongAttachment_;
    juce::Slider* delayMs_ = nullptr;
    juce::ComboBox* delayNote_ = nullptr;
    juce::ComboBox *verbType_ = nullptr, *verbPlate_ = nullptr;
    juce::TooltipWindow tips_ { this };
};
