// SPDX-License-Identifier: GPL-3.0-or-later
#include "PluginEditor.h"

namespace
{
// a grid of five columns: the shape on top; squish and the output; the ducker and its meter
constexpr int kMargin = 12, kTop = 48, kCell = 92, kRow = 104, kTitle = 26, kGap = 8, kColumns = 5;
constexpr int kWidth = 2 * kMargin + kColumns * kCell + (kColumns - 1) * kGap;

struct BoxPlace
{
    const char *title, *on, *help;
    int x, y, columns; // in cells, from the top left; one row each
};
constexpr BoxPlace kBoxes[] {
    { "SHAPE", ids::shapeOn, "A low shelf and a bell: less of the boom, more of the note.", 0, 0, 5 },
    { "SQUISH", ids::squishOn, "Airwindows PurestSquish: evens the bass out, cleanly. Drive brings a quiet bass up to where it works, and down again after.", 0, 1, 3 },
    { "OUTPUT", nullptr, "", 3, 1, 2 },
    { "DUCK", ids::duckOn, "The bass's low end gives way while the kick drum sounds: route the drums to the side input (Drums). Without them it does nothing.", 0, 2, 3 },
    { "DUCKING", nullptr, "", 3, 2, 2 },
};
struct KnobPlace
{
    const char *id, *name, *help;
    int x, y;
};
constexpr KnobPlace kKnobs[] {
    { ids::shapeLowHz, "Low Freq", "Where the low shelf starts.", 0, 0 },
    { ids::shapeLowDb, "Low", "Raises or lowers what is below it. Down takes the boom away.", 1, 0 },
    { ids::shapePunchHz, "Punch Freq", "The middle of the bell: where the note is.", 2, 0 },
    { ids::shapePunchDb, "Punch", "Raises or lowers the bell.", 3, 0 },
    { ids::shapePunchQ, "Width", "The bell's Q: higher is narrower.", 4, 0 },
    { ids::squishDrive, "Drive", "How far up the bass goes into the compressor (and down after): more is more even.", 0, 1 },
    { ids::squishAmount, "Amount", "PurestSquish's Squish: how hard it compresses.", 1, 1 },
    { ids::squishBloom, "Bloom", "PurestSquish's bass bloom: lets the lowest notes through less squeezed.", 2, 1 },
    { ids::output, "Output", "The level out.", 3, 1 },
    { ids::duckDepth, "Depth", "How far the low end goes down at a strong kick.", 0, 2 },
    { ids::duckHz, "Freq", "What counts as the low end: below it is ducked, above it never.", 1, 2 },
    { ids::duckRelease, "Release", "How fast the low end comes back after the kick.", 2, 2 },
};
juce::Rectangle<int> cell (int x, int y) { return { kMargin + x * (kCell + kGap), kTop + kTitle + y * (kRow + kTitle + kGap), kCell, kRow - 4 }; }
juce::Rectangle<int> box (const BoxPlace& b)
{
    const auto first = cell (b.x, b.y), last = cell (b.x + b.columns - 1, b.y);
    return first.getUnion (last).withTop (first.getY() - kTitle).withHeight (kRow + kTitle);
}
juce::Rectangle<int> meterBar() { return cell (3, 2).getUnion (cell (4, 2)).reduced (14, 0).withY (cell (3, 2).getY() + 18).withHeight (12); }
} // namespace

PluginEditor::PluginEditor (PluginProcessor& p) : AudioProcessorEditor (p), processor_ (p)
{
    setLookAndFeel (&look_);
    for (const auto& b : kBoxes)
    {
        auto& made = boxes_.emplace_back (Box { b.title, box (b), nullptr, nullptr });
        if (b.on == nullptr)
            continue;
        made.on = std::make_unique<juce::ToggleButton>();
        made.on->setTooltip (b.help);
        addAndMakeVisible (*made.on);
        made.onAttachment = std::make_unique<State::ButtonAttachment> (p.state, b.on, *made.on);
    }
    for (const auto& k : kKnobs)
    {
        auto& made = knobs_.emplace_back (Knob { std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow), nullptr, k.name });
        auto& s = *made.slider;
        s.setName (k.name);
        s.setTooltip (k.help);
        s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        s.setColour (juce::Slider::textBoxTextColourId, tw::colours::dim);
        addAndMakeVisible (s);
        made.attachment = std::make_unique<State::SliderAttachment> (p.state, k.id, s);
        auto* parameter = p.state.getParameter (k.id);
        s.setDoubleClickReturnValue (true, parameter->convertFrom0to1 (parameter->getDefaultValue()));
        s.setBounds (cell (k.x, k.y).reduced (4, 0));
    }
    setSize (kWidth, cell (0, 2).getBottom() + 4 + kMargin);
    shownReduction_ = processor_.reduction();
    shownDrums_ = processor_.hearsDrums();
    startTimerHz (30);
}

PluginEditor::~PluginEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void PluginEditor::timerCallback()
{
    const float db = processor_.reduction();
    const bool drums = processor_.hearsDrums();
    if (std::abs (db - shownReduction_) > 0.05f || (db == 0 && shownReduction_ != 0) || drums != shownDrums_)
    {
        shownReduction_ = db;
        shownDrums_ = drums;
        repaint (box (kBoxes[4]));
    }
}

void PluginEditor::resized()
{
    for (auto& b : boxes_)
        if (b.on != nullptr)
            b.on->setBounds (b.area.getRight() - 38, b.area.getY() + 3, 34, 20);
}

void PluginEditor::paint (juce::Graphics& g)
{
    using namespace tw::colours;
    g.fillAll (background);
    g.setColour (text);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("TOMMYLOWEND", kMargin, 10, 260, 26, juce::Justification::centredLeft);
    for (const auto& b : boxes_)
    {
        g.setColour (panel);
        g.fillRoundedRectangle (b.area.toFloat(), 6.0f);
        g.setColour (panelEdge);
        g.drawRoundedRectangle (b.area.toFloat(), 6.0f, 1.0f);
        g.setColour (dim);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (b.title, b.area.withHeight (kTitle).withTrimmedLeft (10), juce::Justification::centredLeft);
    }
    g.setColour (text);
    g.setFont (juce::FontOptions (13.5f));
    for (const auto& k : knobs_)
    {
        const auto b = k.slider->getBounds();
        g.drawText (k.name, b.getX(), b.getY() + tw::knobDiameter (b.getWidth(), b.getHeight()) + tw::kKnobGap, b.getWidth(), tw::kKnobNameHeight,
            juce::Justification::centred);
    }
    // the ducking now: a bar from the left, full at 12 dB, and whether drums come in at all
    const auto r = meterBar().toFloat();
    g.setColour (module);
    g.fillRoundedRectangle (r, 3.0f);
    if (shownReduction_ > 0)
    {
        g.setColour (accent);
        g.fillRoundedRectangle (r.withWidth (r.getWidth() * juce::jlimit (0.0f, 1.0f, shownReduction_ / 12)), 3.0f);
    }
    g.setColour (text);
    g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    g.drawText ((shownReduction_ < 0.05f ? juce::String ("0.0") : juce::String (-shownReduction_, 1)) + " dB", r.toNearestInt().translated (0, 18).withHeight (22),
        juce::Justification::centred);
    g.setColour (shownDrums_ ? dim : hot);
    g.setFont (juce::FontOptions (12.0f));
    g.drawFittedText (shownDrums_ ? "Drums come in on the side input." : "No drums on the side input: nothing to duck from.",
        r.toNearestInt().translated (0, 44).withHeight (40), juce::Justification::centred, 2);
}
