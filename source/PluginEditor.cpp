// SPDX-License-Identifier: GPL-3.0-or-later
#include "PluginEditor.h"

namespace
{
struct Place
{
    const char *id, *name, *help;
    int section, row, column; // section: its tab, -1 for the output box; row is not used; column within the section or the box
    bool list = false;
};
// a tall, narrow strip, for racks side by side: the sections are tabs standing down the left, their names on their side; the open one's
// controls to the right in two columns; the output below
constexpr int kMargin = 12, kPresetY = 42, kTop = 78, kTabWidth = 40, kCell = 96, kRow = 104, kColumns = 2, kRows = 5, kTitle = 26;
constexpr int kContentX = kMargin + kTabWidth + 6, kHeight = kTitle + kRows * kRow, kOutputY = kTop + kHeight + 8, kOutputHeight = kTitle + kRow;
constexpr int kTabCount = 8, kTabHeight = (kOutputY + kOutputHeight - kTop + 4) / kTabCount; // the tabs run the whole height, so their names fit
struct SectionPlace
{
    const char *title, *on, *help, *tab = nullptr; // tab: a shorter name on the tab, where eight have to fit
};
constexpr SectionPlace kSections[] {
    { "EQUALIZER", ids::eqOn, "Low cut, low shelf, a bell and a high shelf. A band at 0 dB does nothing.", "EQ" },
    { "COMPRESSOR", ids::compOn, "Airwindows ButterComp2: evens out the level, gently.", "COMP" },
    { "MODULATION", ids::modOn, "Chorus, flanger, phaser, tremolo, auto-pan, a wah that opens with the level, or a famous chorus: Juno, Dimension, Ensemble.", "MOD" },
    { "DELAY", ids::delayOn, "Echoes in time with the song. Each repeat is darker than the last." },
    { "REVERB", ids::verbOn, "Halls, a room and three plates by Airwindows. The low cut keeps the bass drum out." },
    { "AMP", ids::ampOn, "A guitar amp, pedal or cabinet: a Neural Amp Modeler model of your own, from %APPDATA%\\TommyFX\\Amps. It plays first, before "
                          "the equalizer. Without a model the sound goes through." },
    { "PEQ 1-2", ids::peqOn, "The parametric equalizer, bands 1 and 2 (both tabs switch it): over the whole range, 20 Hz to 20 kHz. Band 1 is a low shelf or a bell. "
                             "It plays after the first equalizer. A band at 0 dB does nothing." },
    { "PEQ 3-4", ids::peqOn, "The parametric equalizer, bands 3 and 4 (both tabs switch it). Band 4 is a high shelf or a bell." },
};
static_assert (std::size (kSections) == kTabCount && std::size (kPages) == kTabCount);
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
    { ids::output, "Output", "The level out of the whole plug-in.", -1, 2, 0 },
    { ids::limitCeiling, "Ceiling", "The limiter's: no sample goes above it. -1 dB leaves room for the peaks between the samples.", -1, 2, 1 },
    { ids::modType, "Type", "Which modulation.", 2, 1, 0, true },
    { ids::modRate, "Rate", "How fast it moves.", 2, 1, 1 },
    { ids::modDepth, "Depth", "How far it moves. For the wah: how easily it opens. Juno and Ensemble move as the hardware did; for Dimension it picks the button, 1 to 4.", 2, 1, 2 },
    { ids::modFeedback, "Feedback", "Chorus, flanger and phaser: what comes out goes in again. Stronger, more metallic.", 2, 1, 3 },
    { ids::modMix, "Mix", "How much is heard. For auto-pan: how far apart the two sides go.", 2, 1, 4 },
    { ids::modSync, "Time", "Auto-pan: one round in a note value at the song's tempo, or Free for the rate in Hz.", 2, 1, 5, true },
    { ids::delayNote, "Time", "A note value at the song's tempo, or Free for the milliseconds.", 3, 1, 0, true },
    { ids::delayMs, "ms", "The time when Time is Free.", 3, 1, 1 },
    { ids::delayFeedback, "Repeats", "How much of each echo comes back.", 3, 1, 2 },
    { ids::delayTone, "Tone", "How dark the echoes are.", 3, 1, 3 },
    { ids::delayMix, "Level", "How loud the echoes are. The sound itself stays.", 3, 1, 4 },
    { ids::verbType, "Type", "Which hall, room or plate.", 4, 2, 0, true },
    { ids::verbPlate, "Plate", "Which plate: short, soft and dark, or big.", 4, 2, 1, true },
    { ids::verbImpulse, "Impulse", "What the Web Audio convolver plays: generated noise dying away, or a WAV of yours in %APPDATA%\\TommyFX\\Reverbs.", 4, 2, 1, true },
    { ids::verbLength, "Length", "How long it rings.", 4, 2, 2 },
    { ids::verbPreDelay, "Pre-Delay", "Time before the hall starts. Keeps the sound itself clear.", 4, 2, 3 },
    { ids::verbTone, "Tone", "Takes the top off the hall.", 4, 2, 4 },
    { ids::verbLowCut, "Low Cut", "Keeps the bass out of the hall. 200 Hz keeps a bass drum dry.", 4, 2, 5 },
    { ids::verbMix, "Level", "How loud the hall is. The sound itself stays.", 4, 2, 6 },
    { ids::ampModel, "Model", "Which of your amp models: the names in amps.tsv in %APPDATA%\\TommyFX\\Amps.", 5, 3, 0, true },
    { ids::ampInput, "Input", "How hard the amp is driven: more is dirtier.", 5, 3, 2 },
    { ids::ampOutput, "Output", "The amp's level out.", 5, 3, 3 },
    { ids::peq1Type, "1 Type", "Band 1: a low shelf (all below the frequency) or a bell (around it).", 6, 0, 0, true },
    { ids::peq1Q, "1 Q", "Band 1's width: higher is narrower. For a shelf, how steep: 0.71 is the usual.", 6, 0, 1 },
    { ids::peq1Hz, "1 Freq", "Band 1's frequency.", 6, 0, 2 },
    { ids::peq1Db, "1 Gain", "Raises or lowers band 1.", 6, 0, 3 },
    { ids::peq2Hz, "2 Freq", "Band 2's frequency: the middle of its bell.", 6, 0, 4 },
    { ids::peq2Db, "2 Gain", "Raises or lowers band 2.", 6, 0, 5 },
    { ids::peq2Q, "2 Q", "Band 2's width: higher is narrower.", 6, 0, 6 },
    { ids::peq3Hz, "3 Freq", "Band 3's frequency: the middle of its bell.", 7, 0, 0 },
    { ids::peq3Db, "3 Gain", "Raises or lowers band 3.", 7, 0, 1 },
    { ids::peq3Q, "3 Q", "Band 3's width: higher is narrower.", 7, 0, 2 },
    { ids::peq4Type, "4 Type", "Band 4: a high shelf (all above the frequency) or a bell (around it).", 7, 0, 4, true },
    { ids::peq4Q, "4 Q", "Band 4's width: higher is narrower. For a shelf, how steep: 0.71 is the usual.", 7, 0, 5 },
    { ids::peq4Hz, "4 Freq", "Band 4's frequency.", 7, 0, 6 },
    { ids::peq4Db, "4 Gain", "Raises or lowers band 4.", 7, 0, 7 },
};
} // namespace

PluginEditor::PluginEditor (PluginProcessor& p) : AudioProcessorEditor (p), processor_ (p)
{
    setLookAndFeel (&look_);
    for (size_t i = 0; i < std::size (kSections); ++i)
    {
        const auto& s = kSections[i];
        auto& section = *sections_.emplace_back (std::make_unique<Section>());
        section.title = s.tab != nullptr ? s.tab : s.title;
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
        cell.area = place.section < 0 ? juce::Rectangle<int> { kContentX + place.column * kCell, kOutputY + kTitle, kCell, kRow - 4 }
                                      : juce::Rectangle<int> { kContentX + place.column % kColumns * kCell, kTop + kTitle + place.column / kColumns * kRow, kCell, kRow - 4 };
        auto* parameter = p.state.getParameter (place.id);
        if (juce::StringRef (place.id) == juce::StringRef (ids::ampModel)) // the user's own models, by their number; both columns, for long names
        {
            cell.area.setWidth (kColumns * kCell);
            cell.list = std::make_unique<juce::ComboBox>();
            for (const auto& m : PluginProcessor::ampModels())
                cell.list->addItem (juce::String (m.number) + "  " + m.name, m.number + 1);
            cell.list->setTextWhenNothingSelected ("(none)");
            cell.list->setTextWhenNoChoicesAvailable ("(no models)");
            cell.list->setTooltip (place.help);
            addAndMakeVisible (*cell.list);
            auto* list = cell.list.get();
            ampModel_ = std::make_unique<juce::ParameterAttachment> (*parameter, [list] (float v) {
                list->setSelectedId (int (std::lround (v)) + 1, juce::dontSendNotification);
            });
            list->onChange = [this, list] {
                if (list->getSelectedId() > 0)
                    ampModel_->setValueAsCompleteGesture (float (list->getSelectedId() - 1));
            };
            ampModel_->sendInitialUpdate();
        }
        else if (juce::StringRef (place.id) == juce::StringRef (ids::verbImpulse)) // in the plate list's place, for Web Audio
        {
            cell.list = std::make_unique<juce::ComboBox>();
            cell.list->addItem ("Generated", 1);
            const auto files = fx::WebConvolver::files();
            for (int i = 0; i < files.size(); ++i)
                cell.list->addItem (files[i].getFileNameWithoutExtension(), i + 2);
            cell.list->setTooltip (place.help);
            addChildComponent (*cell.list);
            auto* list = cell.list.get();
            impulse_ = std::make_unique<juce::ParameterAttachment> (*parameter, [list] (float v) {
                list->setSelectedId (int (std::lround (v)) + 1, juce::dontSendNotification);
            });
            list->onChange = [this, list] {
                if (list->getSelectedId() > 0)
                    impulse_->setValueAsCompleteGesture (float (list->getSelectedId() - 1));
            };
            impulse_->sendInitialUpdate();
            verbImpulse_ = list;
        }
        else if (place.list)
        {
            cell.list = std::make_unique<juce::ComboBox>();
            cell.list->addItemList (parameter->getAllValueStrings(), 1);
            cell.list->setTooltip (place.help);
            addAndMakeVisible (*cell.list);
            cell.listAttachment = std::make_unique<State::ComboBoxAttachment> (p.state, place.id, *cell.list);
            if (juce::StringRef (place.id) == juce::StringRef (ids::delayNote))
                delayNote_ = cell.list.get();
            if (juce::StringRef (place.id) == juce::StringRef (ids::modType))
                modType_ = cell.list.get();
            if (juce::StringRef (place.id) == juce::StringRef (ids::modSync))
                modSync_ = cell.list.get();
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
            if (juce::StringRef (place.id) == juce::StringRef (ids::modRate))
                modRate_ = cell.knob.get();
        }
    }
    limiter_.setTooltip ("A brickwall limiter, last of all: nothing goes above the ceiling. The sound comes 1.5 ms late while it is on. "
                         "Taking hold of the ceiling switches it on.");
    addAndMakeVisible (limiter_);
    limiterAttachment_ = std::make_unique<State::ButtonAttachment> (p.state, ids::limitOn, limiter_);
    dry_.setTooltip ("The sound itself. Off on an effect bus that tracks send to: only the delay's echoes and the reverb's hall come out.");
    addAndMakeVisible (dry_);
    dryAttachment_ = std::make_unique<State::ButtonAttachment> (p.state, ids::dry, dry_);
    pingPong_.setTooltip ("Each echo on the other side.");
    addAndMakeVisible (pingPong_);
    pingPongAttachment_ = std::make_unique<State::ButtonAttachment> (p.state, ids::delayPingPong, pingPong_);
    if (delayNote_ != nullptr)
        delayNote_->onChange = [this] { showTime(); };
    for (auto* list : { modType_, modSync_ })
        if (list != nullptr)
            list->onChange = [this] { showTime(); };
    if (verbType_ != nullptr)
        verbType_->onChange = [this] { showTime(); };
    preset_.setTooltip ("Presets: the factory's, and your own, saved in %APPDATA%\\TommyFX\\Presets. A star: changed since it was chosen.");
    preset_.onClick = [this] { presetMenu(); };
    addAndMakeVisible (preset_);
    meterTip_.setTooltip ("How much the limiter turns the sound down, now: 0 to 12 dB, from the top. It falls 20 dB a second.");
    meterTip_.setInterceptsMouseClicks (true, false);
    addAndMakeVisible (meterTip_);
    timerCallback();
    startTimerHz (30);
    showTime();
    auto on = [this] (int section) { return processor_.state.getRawParameterValue (kSections[section].on)->load() > 0.5f; };
    int first = 0;
    while (first < kTabCount && !on (first))
        ++first;
    // the tab left open, unless its section is off and another is on: the window then shows what is at work
    // the host's own asking goes before both
    const int asked = processor_.takeAskedPage();
    open (asked >= 0 ? asked : first < kTabCount && !on (processor_.page) ? first : processor_.page);
    setSize (kContentX + kColumns * kCell + kMargin, kOutputY + kOutputHeight + kMargin);
}

PluginEditor::~PluginEditor()
{
    stopTimer();
    asking_.reset();
    setLookAndFeel (nullptr);
}

void PluginEditor::timerCallback()
{
    if (const int asked = processor_.takeAskedPage(); asked >= 0)
        open (asked);
    const auto text = (processor_.presetName().isEmpty() ? juce::String ("(no preset)") : processor_.presetName())
                      + (processor_.presetChanged() ? " *" : "");
    if (preset_.getButtonText() != text)
        preset_.setButtonText (text);
    if (const float db = processor_.reduction(); std::abs (db - shownReduction_) > 0.05f || (db == 0 && shownReduction_ != 0))
    {
        shownReduction_ = db;
        repaint (meterArea());
    }
}

juce::Rectangle<int> PluginEditor::meterArea() const // a thin bar at the right of the limiter's column, under its switch
{
    return { kContentX + kColumns * kCell - 12, kOutputY + kTitle + 2, 6, kRow - 14 };
}

void PluginEditor::presetMenu()
{
    juce::PopupMenu menu, factory;
    const int programs = processor_.getNumPrograms();
    for (int i = 0; i < programs; ++i)
        factory.addItem (1 + i, processor_.getProgramName (i), true, processor_.getCurrentProgram() == i && processor_.presetName() == processor_.getProgramName (i));
    menu.addSubMenu ("Factory", factory);
    const auto own = PluginProcessor::userPresets();
    menu.addSectionHeader ("Your own");
    for (int i = 0; i < own.size(); ++i)
        menu.addItem (1000 + i, own[i], true, own[i] == processor_.presetName());
    if (own.isEmpty())
        menu.addItem (-1, "(none yet)", false);
    menu.addSeparator();
    menu.addItem (9000, "Save as...");
    const bool mine = own.contains (processor_.presetName());
    menu.addItem (9001, "Save over \"" + processor_.presetName() + "\"", mine);
    menu.addItem (9002, "Delete \"" + processor_.presetName() + "\"", mine);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (preset_), [this, own, self = juce::Component::SafePointer<PluginEditor> (this)] (int chosen) {
        if (self == nullptr)
            return;
        if (chosen >= 1 && chosen <= processor_.getNumPrograms())
            processor_.chooseFactory (chosen - 1);
        else if (chosen >= 1000 && chosen < 1000 + own.size())
            processor_.loadUser (own[chosen - 1000]);
        else if (chosen == 9000)
            saveAs();
        else if (chosen == 9001)
            processor_.saveUser (processor_.presetName());
        else if (chosen == 9002)
        {
            const auto name = processor_.presetName();
            juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                              .withIconType (juce::MessageBoxIconType::QuestionIcon)
                                              .withTitle ("Delete preset")
                                              .withMessage ("Delete your preset \"" + name + "\"?")
                                              .withButton ("Delete", 1)
                                              .withButton ("Cancel", 0)
                                              .withAssociatedComponent (this),
                [name] (int button) {
                    if (button == 1)
                        PluginProcessor::deleteUser (name);
                });
        }
        timerCallback();
    });
}

void PluginEditor::saveAs()
{
    asking_ = std::make_unique<juce::AlertWindow> ("Save preset", "A name for this preset:", juce::MessageBoxIconType::NoIcon, this);
    asking_->addTextEditor ("name", processor_.presetName());
    asking_->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    asking_->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    asking_->enterModalState (true, juce::ModalCallbackFunction::create ([self = juce::Component::SafePointer<PluginEditor> (this)] (int button) {
        if (self == nullptr || self->asking_ == nullptr)
            return;
        const auto name = self->asking_->getTextEditorContents ("name").trim();
        self->asking_.reset(); // the window is ours, so nobody else takes it off the screen: ending the modal state does not
        if (button == 1 && name.isNotEmpty())
            self->processor_.saveUser (name);
        self->timerCallback();
    }),
        false);
}

void PluginEditor::open (int section)
{
    processor_.showPage (section);
    for (auto& c : cells_)
    {
        const bool shown = c->section < 0 || c->section == section;
        if (c->knob != nullptr)
            c->knob->setVisible (shown);
        else
            c->list->setVisible (shown);
    }
    pingPong_.setVisible (section == 3);
    showTime();
}

void PluginEditor::showTime()
{
    if (delayMs_ != nullptr && delayNote_ != nullptr)
    {
        const bool free = delayNote_->getSelectedItemIndex() == 0;
        delayMs_->setEnabled (free);
        delayMs_->setAlpha (free ? 1.0f : 0.35f);
    }
    if (modType_ != nullptr && modSync_ != nullptr && modRate_ != nullptr) // the time counts only for auto-pan, and takes the rate's place
    {
        const bool pan = modType_->getSelectedItemIndex() == fx::Modulation::AutoPan, synced = pan && modSync_->getSelectedItemIndex() > 0;
        modSync_->setEnabled (pan);
        modSync_->setAlpha (pan ? 1.0f : 0.35f);
        modRate_->setEnabled (!synced);
        modRate_->setAlpha (synced ? 0.35f : 1.0f);
    }
    if (verbType_ != nullptr && verbPlate_ != nullptr) // the plate list counts only for Plate
    {
        const bool plate = verbType_->getSelectedItemIndex() == kPlateType;
        verbPlate_->setEnabled (plate);
        verbPlate_->setAlpha (plate ? 1.0f : 0.35f);
    }
    if (verbType_ != nullptr && verbPlate_ != nullptr && verbImpulse_ != nullptr)
    {
        const bool web = verbType_->getSelectedItemIndex() == kPlateType + 2, shown = processor_.page == 4;
        verbImpulse_->setVisible (shown && web);
        verbPlate_->setVisible (shown && !web);
    }
    repaint(); // the cell's name
}

void PluginEditor::resized()
{
    preset_.setBounds (kMargin, kPresetY, getWidth() - 2 * kMargin, 28);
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
    limiter_.setBounds (kContentX + kCell + 6, kOutputY + 2, kCell - 12, 22);
    dry_.setBounds (kContentX + 6, kOutputY + 2, kCell - 12, 22);
    meterTip_.setBounds (meterArea().expanded (3, 0));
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
    box ({ kContentX, kOutputY, kColumns * kCell, kOutputHeight }, ""); // the Dry switch over the left column, the limiter's over the right
    {
        const auto m = meterArea().toFloat(); // the limiter's reduction, down from the top; full at 12 dB
        g.setColour (module);
        g.fillRoundedRectangle (m, 2.0f);
        if (shownReduction_ > 0)
        {
            g.setColour (accent);
            g.fillRoundedRectangle (m.withHeight (m.getHeight() * juce::jlimit (0.0f, 1.0f, shownReduction_ / 12)), 2.0f);
        }
    }
    g.setColour (text);
    g.setFont (juce::FontOptions (13.5f));
    for (auto& c : cells_)
    {
        if ((c->section >= 0 && c->section != processor_.page) || (c->list != nullptr && !c->list->isVisible()))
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
