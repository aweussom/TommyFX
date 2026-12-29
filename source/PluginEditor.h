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
    void saveAs(); // the preset menu's "Save as...": asks for a name in a window of ours, which goes away at Save and at Cancel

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
        int section = -1;
    };
    struct Tab final : juce::Component, juce::SettableTooltipClient
    {
        std::function<void()> onClick;
        void mouseDown (const juce::MouseEvent&) override
        {
            if (onClick)
                onClick();
        }
    };
    struct Section
    {
        const char* title;
        Tab tab; // the whole tab: a click opens it; drawn by the editor
        juce::ToggleButton on;
        std::unique_ptr<State::ButtonAttachment> onAttachment;
        juce::Rectangle<int> area;
    };
    void showTime();
    void open (int section);
    void timerCallback() override; // the preset's name, with a star once a control has moved; the limiter's meter
    juce::Rectangle<int> meterArea() const;
    float shownReduction_ = 0;
    void presetMenu();

    PluginProcessor& processor_;
    tw::LookAndFeel look_;
    std::vector<std::unique_ptr<Section>> sections_;
    std::vector<std::unique_ptr<Cell>> cells_;
    juce::ToggleButton pingPong_ { "Ping-pong" }, limiter_ { "Limiter" }, dry_ { "Dry" };
    std::unique_ptr<State::ButtonAttachment> limiterAttachment_, dryAttachment_;
    std::unique_ptr<State::ButtonAttachment> pingPongAttachment_;
    std::unique_ptr<juce::ParameterAttachment> ampModel_;
    juce::Slider* delayMs_ = nullptr;
    juce::ComboBox* delayNote_ = nullptr;
    juce::Slider* modRate_ = nullptr;
    juce::ComboBox *modType_ = nullptr, *modSync_ = nullptr;
    juce::ComboBox *verbType_ = nullptr, *verbPlate_ = nullptr;
    juce::ComboBox* verbImpulse_ = nullptr; // the convolver's, in the plate list's place
    std::unique_ptr<juce::ParameterAttachment> impulse_;
    juce::TextButton preset_;
    std::unique_ptr<juce::AlertWindow> asking_;
    juce::TooltipWindow tips_ { this };
    struct Tip final : juce::Component, juce::SettableTooltipClient {} meterTip_; // over the meter, for its tooltip
};
