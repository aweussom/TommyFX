// SPDX-License-Identifier: GPL-3.0-or-later
#include "PluginEditor.h"

namespace
{
struct Place
{
    const char *id, *name, *help;
    int section, row, column; // section: its tab, -1 for the output; row is not used; column within the section
    bool list = false;
};
// a tall, narrow strip, for racks side by side: the sections are tabs standing down the left, their names on their side; the open one's
// controls to the right in two columns; the output below
constexpr int kMargin = 12, kTop = 48, kTabWidth = 40, kCell = 96, kRow = 104, kColumns = 2, kRows = 4, kTitle = 26;
constexpr int kContentX = kMargin + kTabWidth + 6, kHeight = kTitle + kRows * kRow, kOutputY = kTop + kHeight + 8, kOutputHeight = kTitle + kRow;
constexpr int kTabHeight = (kOutputY + kOutputHeight - kTop + 4) / 5; // the tabs run the whole height, so their names fit
struct SectionPlace
{
    const char *title, *on, *help;
};
constexpr SectionPlace kSections[] {
    { "EQUALIZER", ids::eqOn, "Low cut, low shelf, a bell and a high shelf. A band at 0 dB does nothing." },
    { "COMPRESSOR", ids::compOn, "Airwindows ButterComp2: evens out the level, gently." },
    { "MODULATION", ids::modOn, "Chorus, flanger, phaser, tremolo, auto-pan or a wah that opens with the level." },
    { "DELAY", ids::delayOn, "Echoes in time with the song. Each repeat is darker than the last." },
    { "REVERB", ids::verbOn, "Halls, a room and three plates by Airwindows. The low cut keeps the bass drum out." },
};
constexpr Place kPlaces[] {
    { ids::eqLowCut, "Low Cut", "Takes away what is below. 20 Hz is off.", 0, 0, 0 },
    { ids::eqLowHz, "Low Freq", "Where the low shelf starts.", 0, 0, 1 },
    { ids::eqLowDb, "Low", "Raises or lowers what is below the low frequency.", 0, 0, 2 },
    { ids::eqMidHz, "Mid Freq", "The middle of the bell. Around 3 kHz it is presence.", 0, 0, 3 },
    { ids::eqMidDb, "Mid", "Raises or lowers the bell.", 0, 0, 4 },
    { ids::eqMidQ, "Width", "The bell's Q: higher is narrower.", 0, 0, 5 },
    { ids::eqHighHz, "High Freq", "Where the high shelf starts.", 0, 0, 6 },
    { ids::eqHighDb, "High", "Raises or lowers what is above the high frequency.", 0, 0, 7 },
    { ids::compAmount, "Amount", "How hard it compresses.", 1, 0, 0 },
    { ids::compMix, "Mix", "Less than 100 % blends in the sound as it came: parallel compression.", 1, 0, 1 },
    { ids::output, "Output", "The level out of the whole plug-in.", -1, 2, 8 },
    { ids::modType, "Type", "Which modulation.", 2, 1, 0, true },
    { ids::modRate, "Rate", "How fast it moves.", 2, 1, 1 },
    { ids::modDepth, "Depth", "How far it moves. For the wah: how easily it opens.", 2, 1, 2 },
    { ids::modFeedback, "Feedback", "Chorus, flanger and phaser: what comes out goes in again. Stronger, more metallic.", 2, 1, 3 },
    { ids::modMix, "Mix", "How much is heard. For auto-pan: how far apart the two sides go.", 2, 1, 4 },
    { ids::delayNote, "Time", "A note value at the song's tempo, or Free for the milliseconds.", 3, 1, 0, true },
    { ids::delayMs, "ms", "The time when Time is Free.", 3, 1, 1 },
    { ids::delayFeedback, "Repeats", "How much of each echo comes back.", 3, 1, 2 },
    { ids::delayTone, "Tone", "How dark the echoes are.", 3, 1, 3 },
    { ids::delayMix, "Level", "How loud the echoes are. The sound itself stays.", 3, 1, 4 },
    { ids::verbType, "Type", "Which hall, room or plate.", 4, 2, 0, true },
    { ids::verbPlate, "Plate", "Which plate: short, soft and dark, or big.", 4, 2, 1, true },
    { ids::verbLength, "Length", "How long it rings.", 4, 2, 2 },
    { ids::verbPreDelay, "Pre-Delay", "Time before the hall starts. Keeps the sound itself clear.", 4, 2, 3 },
    { ids::verbTone, "Tone", "Takes the top off the hall.", 4, 2, 4 },
    { ids::verbLowCut, "Low Cut", "Keeps the bass out of the hall. 200 Hz keeps a bass drum dry.", 4, 2, 5 },
    { ids::verbMix, "Level", "How loud the hall is. The sound itself stays.", 4, 2, 6 },
};
} // namespace

PluginEditor::PluginEditor (PluginProcessor& p) : AudioProcessorEditor (p), processor_ (p)
{
    setLookAndFeel (&look_);
    for (size_t i = 0; i < std::size (kSections); ++i)
    {
        const auto& s = kSections[i];
        auto& section = *sections_.emplace_back (std::make_unique<Section>());
        section.title = s.title;
        section.area = { kMargin, kTop + int (i) * kTabHeight, kTabWidth, kTabHeight - 4 };
        section.tab.onClick = [this, i] { open (int (i)); };
        section.tab.setTooltip (s.help);
        section.tab.setMouseCursor (juce::MouseCursor::PointingHandCursor);
        addAndMakeVisible (section.tab);
        section.on.setTooltip ("On or off. Taking hold of a control switches it on.");
        addAndMakeVisible (section.on);
        section.onAttachment = std::make_unique<State::ButtonAttachment> (p.state, s.on, section.on);
    }
    for (const auto& place : kPlaces)
    {
        auto& cell = *cells_.emplace_back (std::make_unique<Cell>());
        cell.name = place.name;
        cell.section = place.section;
        cell.area = place.section < 0 ? juce::Rectangle<int> { kContentX + kCell / 2, kOutputY + kTitle, kCell, kRow - 4 }
                                      : juce::Rectangle<int> { kContentX + place.column % kColumns * kCell, kTop + kTitle + place.column / kColumns * kRow, kCell, kRow - 4 };
        auto* parameter = p.state.getParameter (place.id);
        if (place.list)
        {
            cell.list = std::make_unique<juce::ComboBox>();
            cell.list->addItemList (parameter->getAllValueStrings(), 1);
            cell.list->setTooltip (place.help);
            addAndMakeVisible (*cell.list);
            cell.listAttachment = std::make_unique<State::ComboBoxAttachment> (p.state, place.id, *cell.list);
            if (juce::StringRef (place.id) == juce::StringRef (ids::delayNote))
                delayNote_ = cell.list.get();
            if (juce::StringRef (place.id) == juce::StringRef (ids::verbType))
                verbType_ = cell.list.get();
            if (juce::StringRef (place.id) == juce::StringRef (ids::verbPlate))
                verbPlate_ = cell.list.get();
        }
        else
        {
            cell.knob = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            cell.knob->setName (place.name);
            cell.knob->setTooltip (place.help);
            cell.knob->setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            cell.knob->setColour (juce::Slider::textBoxTextColourId, tw::colours::dim);
            addAndMakeVisible (*cell.knob);
            cell.knobAttachment = std::make_unique<State::SliderAttachment> (p.state, place.id, *cell.knob);
            cell.knob->setDoubleClickReturnValue (true, parameter->convertFrom0to1 (parameter->getDefaultValue()));
            if (juce::StringRef (place.id) == juce::StringRef (ids::delayMs))
                delayMs_ = cell.knob.get();
        }
    }
    pingPong_.setTooltip ("Each echo on the other side.");
    addAndMakeVisible (pingPong_);
    pingPongAttachment_ = std::make_unique<State::ButtonAttachment> (p.state, ids::delayPingPong, pingPong_);
    if (delayNote_ != nullptr)
        delayNote_->onChange = [this] { showTime(); };
    if (verbType_ != nullptr)
        verbType_->onChange = [this] { showTime(); };
    showTime();
    open (processor_.page);
    setSize (kContentX + kColumns * kCell + kMargin, kOutputY + kOutputHeight + kMargin);
}

PluginEditor::~PluginEditor() { setLookAndFeel (nullptr); }

void PluginEditor::open (int section)
{
    processor_.page = section;
    for (auto& c : cells_)
    {
        const bool shown = c->section < 0 || c->section == section;
        if (c->knob != nullptr)
            c->knob->setVisible (shown);
        else
            c->list->setVisible (shown);
    }
    pingPong_.setVisible (section == 3);
    repaint();
}

void PluginEditor::showTime()
{
    if (delayMs_ != nullptr && delayNote_ != nullptr)
    {
        const bool free = delayNote_->getSelectedItemIndex() == 0;
        delayMs_->setEnabled (free);
        delayMs_->setAlpha (free ? 1.0f : 0.35f);
    }
    if (verbType_ != nullptr && verbPlate_ != nullptr) // the plate list counts only for Plate
    {
        const bool plate = verbType_->getSelectedItemIndex() == int (std::size (kReverbTypes)) - 1;
        verbPlate_->setEnabled (plate);
        verbPlate_->setAlpha (plate ? 1.0f : 0.35f);
    }
}

void PluginEditor::resized()
{
    for (auto& s : sections_)
    {
        s->tab.setBounds (s->area);
        s->on.setBounds (s->area.getX() + 4, s->area.getY() + 6, s->area.getWidth() - 8, 22);
    }
    for (auto& c : cells_)
    {
        if (c->knob != nullptr)
            c->knob->setBounds (c->area.reduced (4, 0));
        else
            c->list->setBounds (c->area.getX() + 6, c->area.getY() + 26, c->area.getWidth() - 12, 28);
    }
    for (auto& c : cells_)
        if (c->list != nullptr && delayNote_ == c->list.get())
            pingPong_.setBounds (c->area.getX() + 6, c->area.getY() + 62, c->area.getWidth() - 6, 22);
}

void PluginEditor::paint (juce::Graphics& g)
{
    using namespace tw::colours;
    g.fillAll (background);
    g.setColour (text);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("TOMMYFX", kMargin, 10, 140, 26, juce::Justification::centredLeft);
    g.setColour (dim);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("one track", getWidth() - kMargin - 100, 10, 100, 26, juce::Justification::centredRight);
    auto box = [&] (juce::Rectangle<int> b, const char* title) {
        g.setColour (panel);
        g.fillRoundedRectangle (b.toFloat(), 6.0f);
        g.setColour (panelEdge);
        g.drawRoundedRectangle (b.toFloat(), 6.0f, 1.0f);
        g.setColour (dim);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (title, b.withHeight (26), juce::Justification::centred);
    };
    for (size_t i = 0; i < sections_.size(); ++i)
    {
        const auto& s = *sections_[i];
        const bool open = int (i) == processor_.page;
        g.setColour (open ? moduleOn : module);
        g.fillRoundedRectangle (s.area.toFloat(), 5.0f);
        g.setColour (open ? accent : panelEdge);
        g.drawRoundedRectangle (s.area.toFloat().reduced (0.5f), 5.0f, open ? 1.5f : 1.0f);
        g.setColour (open ? text : dim);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        // the name stands on its side, read from below, under the switch
        const auto room = s.area.withTrimmedTop (32).toFloat();
        juce::Graphics::ScopedSaveState keep (g);
        g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, room.getCentreX(), room.getCentreY()));
        g.drawText (s.title, juce::Rectangle<float> (room.getHeight(), room.getWidth()).withCentre (room.getCentre()), juce::Justification::centred);
    }
    box ({ kContentX, kTop, kColumns * kCell, kHeight }, kSections[size_t (processor_.page)].title);
    box ({ kContentX, kOutputY, kColumns * kCell, kOutputHeight }, "OUTPUT");
    g.setColour (text);
    g.setFont (juce::FontOptions (13.5f));
    for (auto& c : cells_)
    {
        if (c->section >= 0 && c->section != processor_.page)
            continue;
        if (c->knob != nullptr)
        {
            const auto b = c->knob->getBounds();
            g.drawText (c->name, b.getX(), b.getY() + tw::knobDiameter (b.getWidth(), b.getHeight()) + tw::kKnobGap, b.getWidth(), tw::kKnobNameHeight,
                juce::Justification::centred);
        }
        else
            g.drawText (c->name, c->list->getBounds().translated (0, -24), juce::Justification::centredLeft);
    }
}
