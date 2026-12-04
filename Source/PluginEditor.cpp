#include "PluginEditor.h"
#include "AlgorithmChart.h"

#include "MBStudioAccess.h"
#include "MBStudioLookAndFeel.h"
namespace ui = mbstudio::ui;
namespace C = mbstudio::ui::colours;

namespace
{
constexpr int W = 1180, H = 790;
const char* opKnobNames[7] = { "COARSE", "FINE", "DETUNE", "VELOCITY", "RATE SC", "KEY SC", "AMS" };
const char* opKnobIds[7]   = { "crs", "fine", "det", "vel", "rs", "ks", "ams" };
const char* egIds[8]       = { "r1", "r2", "r3", "r4", "l1", "l2", "l3", "l4" };
const char* egNames[8]     = { "R1", "R2", "R3", "R4", "L1", "L2", "L3", "L4" };
}

OttoEditor::OttoEditor (OttoProcessor& p)
    : AudioProcessorEditor (p), proc (p),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lnf);
    auto& s = proc.params;

    addAndMakeVisible (presetBox);
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0 && id - 1 != proc.getCurrentProgram()) proc.setCurrentProgram (id - 1);
    };
    for (auto* b : { &prevButton, &nextButton, &syxButton, &panicButton }) addAndMakeVisible (*b);
    prevButton.onClick = [this] { proc.setCurrentProgram (juce::jmax (0, proc.getCurrentProgram() - 1)); };
    nextButton.onClick = [this] { proc.setCurrentProgram (juce::jmin (proc.getNumPrograms() - 1, proc.getCurrentProgram() + 1)); };
    syxButton.onClick = [this] { chooseBank(); };
    panicButton.getProperties().set ("led", true);
    panicButton.getProperties().set ("ledColour", "ffff3b30");
    panicButton.onClick = [this]
    {
        proc.requestPanic();
        proc.keyboardState.allNotesOff (0);
        panicFlash = 15;
    };

    auto addKnobs = [&] (juce::OwnedArray<OttoKnob>& arr, std::initializer_list<std::pair<const char*, const char*>> list)
    {
        for (auto& [id, label] : list)
        {
            auto* k = arr.add (new OttoKnob());
            setupKnob (*k, label);
            k->bind (s, id);
        }
    };
    addKnobs (common, { { "alg", "ALGORITHM" }, { "fb", "FEEDBACK" }, { "trans", "TRANSPOSE" } });
    addKnobs (lfo, { { "lfos", "SPEED" }, { "lfod", "DELAY" }, { "pmd", "PITCH" }, { "amd", "AMP" }, { "pms", "P SENS" } });
    addKnobs (peg, { { "pr1", "R1" }, { "pr2", "R2" }, { "pr3", "R3" }, { "pr4", "R4" }, { "pl1", "L1" }, { "pl2", "L2" }, { "pl3", "L3" }, { "pl4", "L4" } });
    addKnobs (fx, { { "chorus", "CHORUS" }, { "reverb", "REVERB" }, { "volume", "VOLUME" } });

    lfoWave.addItemList ({ "TRI", "SAW DN", "SAW UP", "SQUARE", "SINE", "S&H" }, 1);
    addAndMakeVisible (lfoWave);
    lfoWaveAttach = mbstudio::ui::attach<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, "lfow", lfoWave);

    for (int n = 1; n <= otto::numOps; ++n)
    {
        auto* sel = opSelect.add (new juce::TextButton (juce::String (n)));
        sel->setRadioGroupId (91);
        sel->setClickingTogglesState (true);
        sel->getProperties().set ("ledColour", "ff3d8bff");
        sel->onClick = [this, n] { selectOperator (n); };
        addAndMakeVisible (sel);

        auto* on = opOn.add (new juce::TextButton ("ON"));
        on->setClickingTogglesState (true);
        addAndMakeVisible (on);
        opOnAttach.add (mbstudio::ui::attach<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, otto::opId (n, "on"), *on).release());

        auto* lv = opLevel.add (new juce::Slider (juce::Slider::LinearVertical, juce::Slider::TextBoxBelow));
        lv->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 40, 16);
        addAndMakeVisible (lv);
        opLevelAttach.add (mbstudio::ui::attach<juce::AudioProcessorValueTreeState::SliderAttachment> (s, otto::opId (n, "lvl"), *lv).release());
    }

    for (int k = 0; k < 7; ++k) { auto* kn = opKnobs.add (new OttoKnob()); setupKnob (*kn, opKnobNames[k]); }
    for (int k = 0; k < 8; ++k) { auto* kn = egKnobs.add (new OttoKnob()); setupKnob (*kn, egNames[k]); }
    opKnobs[5]->slider.getProperties().set ("bipolar", true);
    opKnobs[2]->slider.getProperties().set ("bipolar", true);
    fixedButton.setClickingTogglesState (true);
    addAndMakeVisible (fixedButton);
    waveBox.addItemList ({ "SINE", "HALF", "ABS", "ALT" }, 1);
    addAndMakeVisible (waveBox);

    keyboard.setKeyWidth (16.f);
    keyboard.setScrollButtonWidth (22);   // frecce delle ottave cliccabili: almeno 20 pt (regole Apple)
    keyboard.setLowestVisibleKey (24);
    addAndMakeVisible (keyboard);

    for (auto* id : { "alg", "fb" }) s.addParameterListener (id, this);
    for (int n = 1; n <= otto::numOps; ++n)
    {
        s.addParameterListener (otto::opId (n, "on"), this);
        for (auto* id : egIds) s.addParameterListener (otto::opId (n, id), this);
    }

    selectOperator (1);
    refreshPresetBox();
    setSize (W, H);
    startTimerHz (20);

    // regole Apple: VoiceOver e Tab su tutti i controlli, menu standard nell'app Standalone del Mac
    mbstudio::ui::makeAccessible (*this);
    mbstudio::ui::installStandaloneMenu ("https://github.com/mircobi-lab/OTTO#readme");
}

OttoEditor::~OttoEditor()
{
    auto& s = proc.params;
    for (auto* id : { "alg", "fb" }) s.removeParameterListener (id, this);
    for (int n = 1; n <= otto::numOps; ++n)
    {
        s.removeParameterListener (otto::opId (n, "on"), this);
        for (auto* id : egIds) s.removeParameterListener (otto::opId (n, id), this);
    }
    setLookAndFeel (nullptr);
}

void OttoEditor::setupKnob (OttoKnob& k, const juce::String& label)
{
    k.label = label;
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 46, 15);
    addAndMakeVisible (k.slider);
}

void OttoEditor::selectOperator (int n)
{
    selected = n;
    opSelect[n - 1]->setToggleState (true, juce::dontSendNotification);
    auto& s = proc.params;
    for (int k = 0; k < 7; ++k) opKnobs[k]->bind (s, otto::opId (n, opKnobIds[k]));
    for (int k = 0; k < 8; ++k) egKnobs[k]->bind (s, otto::opId (n, egIds[k]));
    fixedAttach.reset();
    fixedAttach = mbstudio::ui::attach<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, otto::opId (n, "fix"), fixedButton);
    waveAttach.reset();
    waveAttach = mbstudio::ui::attach<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, otto::opId (n, "wave"), waveBox);
    dirty = true;
    repaint();
}

void OttoEditor::refreshPresetBox()
{
    presetBox.clear (juce::dontSendNotification);
    const int nf = proc.numFactory();
    for (int i = 0; i < proc.getNumPrograms(); ++i)
    {
        if (i == 0) presetBox.addSectionHeading ("MBSTUDIO91");
        if (i == nf) presetBox.addSectionHeading ("BANCO DX7");
        const juce::String num = i < nf ? juce::String (i + 1).paddedLeft ('0', 2) : "D" + juce::String (i - nf + 1).paddedLeft ('0', 2);
        presetBox.addItem (num + "  " + proc.getProgramName (i), i + 1);
    }
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    lastProgram = proc.getCurrentProgram();
    lastPrograms = proc.getNumPrograms();
}

void OttoEditor::chooseBank()
{
    chooser = std::make_unique<juce::FileChooser> ("Banco DX7 (.syx da 32 voci)", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.syx");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (! f.existsAsFile()) return;
        const auto err = proc.loadDx7Bank (f);
        bankMessage = err.isEmpty() ? mbstudio::ui::upper (f.getFileNameWithoutExtension()) : err;
        refreshPresetBox();
        repaint();
    });
}

void OttoEditor::timerCallback()
{
    if (proc.getNumPrograms() != lastPrograms || proc.getCurrentProgram() != lastProgram) refreshPresetBox();
    const int v = proc.voicesPlaying.load();
    bool rp = dirty;
    if (v != lastVoices) { lastVoices = v; rp = true; }
    if (panicFlash > 0) { --panicFlash; panicButton.setToggleState (panicFlash > 0, juce::dontSendNotification); rp = true; }
    if (rp) { dirty = false; repaint(); }
}

void OttoEditor::resized()
{
    auto r = getLocalBounds().reduced (14, 10);
    header = r.removeFromTop (54);
    {
        auto h = header;
        panicButton.setBounds (h.removeFromRight (80).withSizeKeepingCentre (80, 28));
        h.removeFromRight (8);
        syxButton.setBounds (h.removeFromRight (110).withSizeKeepingCentre (110, 28));
        h.removeFromRight (8);
        nextButton.setBounds (h.removeFromRight (30).withSizeKeepingCentre (30, 28));
        presetBox.setBounds (h.removeFromRight (280).withSizeKeepingCentre (280, 28));
        prevButton.setBounds (h.removeFromRight (30).withSizeKeepingCentre (30, 28));
    }
    r.removeFromTop (8);

    keyboard.setBounds (r.removeFromBottom (70));
    r.removeFromBottom (10);

    auto top = r.removeFromTop (300);
    algArea = top.removeFromLeft (390);
    top.removeFromLeft (14);
    opsArea = top;
    {
        auto o = opsArea.withTrimmedTop (24);
        const int cw = o.getWidth() / otto::numOps;
        for (int i = 0; i < otto::numOps; ++i)
        {
            auto c = o.removeFromLeft (cw).reduced (6, 0);
            opSelect[i]->setBounds (c.removeFromTop (30));
            c.removeFromTop (6);
            opOn[i]->setBounds (c.removeFromTop (24));
            c.removeFromTop (6);
            opLevel[i]->setBounds (c.withSizeKeepingCentre (48, c.getHeight()));
        }
    }

    r.removeFromTop (12);
    auto mid = r.removeFromTop (178);
    opEditArea = mid.removeFromLeft (470);
    mid.removeFromLeft (14);
    egArea = mid;
    {
        auto e = opEditArea.withTrimmedTop (24);
        auto row = e.removeFromTop (28);
        waveBox.setBounds (row.removeFromLeft (110));
        row.removeFromLeft (8);
        fixedButton.setBounds (row.removeFromLeft (80));
        e.removeFromTop (12);
        const int kw = e.getWidth() / 7;
        for (int k = 0; k < 7; ++k) opKnobs[k]->slider.setBounds (e.removeFromLeft (kw).withTrimmedTop (16).reduced (2, 0));
    }
    {
        auto e = egArea.withTrimmedTop (24);
        auto knobs = e.removeFromRight (360);
        const int kw = knobs.getWidth() / 4, kh = knobs.getHeight() / 2;
        for (int k = 0; k < 8; ++k)
            egKnobs[k]->slider.setBounds (knobs.getX() + (k % 4) * kw + 2, knobs.getY() + (k / 4) * kh + 14, kw - 4, kh - 16);
    }

    r.removeFromTop (12);
    auto bot = r;
    auto place = [] (juce::OwnedArray<OttoKnob>& arr, juce::Rectangle<int> area)
    {
        const int kw = area.getWidth() / arr.size();
        for (auto* k : arr) k->slider.setBounds (area.removeFromLeft (kw).withTrimmedTop (16).reduced (2, 0));
    };
    auto commonArea = bot.removeFromLeft (190);
    place (common, commonArea.withTrimmedTop (24));
    bot.removeFromLeft (14);
    lfoArea = bot.removeFromLeft (360);
    {
        auto l = lfoArea.withTrimmedTop (24);
        lfoWave.setBounds (l.removeFromLeft (70).withSizeKeepingCentre (70, 26));
        place (lfo, l);
    }
    bot.removeFromLeft (14);
    fxArea = bot.removeFromRight (190);
    place (fx, fxArea.withTrimmedTop (24));
    bot.removeFromRight (14);
    pegArea = bot;
    place (peg, pegArea.withTrimmedTop (24));
    // l'area dei comuni serve anche al disegno del titolo
    common.getFirst()->slider.getProperties().set ("area", commonArea.toString());
}

void OttoEditor::paintKnobLabels (juce::Graphics& g, juce::OwnedArray<OttoKnob>& arr)
{
    for (auto* k : arr)
    {
        auto b = k->slider.getBounds().toFloat();
        ui::paintPrinted (g, b.withY (b.getY() - 15.f).withHeight (13.f), k->label, 11.f);
    }
}

void OttoEditor::paintEg (juce::Graphics& g, juce::Rectangle<float> area)
{
    ui::paintRecess (g, area);
    const auto& o = proc.params;
    auto val = [&] (const char* id) { return o.getRawParameterValue (otto::opId (selected, id))->load(); };
    const float r[4] = { val ("r1"), val ("r2"), val ("r3"), val ("r4") };
    const float l[4] = { val ("l1"), val ("l2"), val ("l3"), val ("l4") };
    auto in = area.reduced (10.f, 12.f);
    // larghezza dei segmenti: piu' il rate e' basso, piu' il tratto e' lungo
    float wseg[5];
    float total = 0;
    for (int k = 0; k < 4; ++k) { wseg[k] = 0.15f + (99.f - r[k]) / 99.f * 1.2f; total += wseg[k]; }
    wseg[4] = 0.6f; total += wseg[4];          // tratto del sustain, prima del rilascio
    const float sx = in.getWidth() / total;
    auto y = [&] (float lv) { return in.getBottom() - lv / 99.f * in.getHeight(); };
    juce::Path p;
    float x = in.getX();
    p.startNewSubPath (x, y (l[3]));
    for (int k = 0; k < 3; ++k) { x += wseg[k] * sx; p.lineTo (x, y (l[k])); }
    x += wseg[4] * sx; p.lineTo (x, y (l[2]));
    const float keyOff = x;
    x += wseg[3] * sx; p.lineTo (x, y (l[3]));
    g.setColour (C::engrave);
    g.drawVerticalLine ((int) keyOff, in.getY(), in.getBottom());
    g.setColour (C::ledGreen.withAlpha (0.18f));
    juce::Path fill (p);
    fill.lineTo (x, in.getBottom()); fill.lineTo (in.getX(), in.getBottom()); fill.closeSubPath();
    g.fillPath (fill);
    g.setColour (C::ledGreen);
    g.strokePath (p, juce::PathStrokeType (1.8f));
    g.setColour (C::printDim);
    g.setFont (ui::Fonts::label (11.f));
    g.drawText ("KEY OFF", juce::Rectangle<float> (keyOff + 3.f, in.getY(), 60.f, 12.f), juce::Justification::left, false);
    g.drawText ("OP " + juce::String (selected), in.removeFromTop (12.f), juce::Justification::right, false);
}

void OttoEditor::paint (juce::Graphics& g)
{
    ui::paintChassis (g, getLocalBounds());
    ui::paintBrand (g, header.toFloat().removeFromLeft (300).withSizeKeepingCentre (300, 36), "OTTO");

    // voci attive
    {
        auto v = header.toFloat().withTrimmedLeft (320).removeFromLeft (120).withSizeKeepingCentre (120, 20);
        ui::paintLed (g, { v.getX() + 6.f, v.getCentreY() }, 4.f, C::ledGreen, lastVoices > 0 ? 1.f : 0.f);
        ui::paintPrinted (g, v.withTrimmedLeft (16), "VOCI " + juce::String (juce::jmax (0, lastVoices)), 13.f, juce::Justification::left);
    }
    if (bankMessage.isNotEmpty())
        ui::paintPrinted (g, juce::Rectangle<float> ((float) presetBox.getX(), (float) presetBox.getBottom() + 1.f, (float) presetBox.getWidth(), 12.f),
                          bankMessage, 10.f);

    auto section = [&] (juce::Rectangle<int> a, const juce::String& title)
    {
        auto f = a.toFloat();
        ui::paintEngravedLine (g, f.getTopLeft(), f.getTopRight());
        ui::paintChip (g, juce::Rectangle<float> (f.getX(), f.getY() + 5.f, 10.f + (float) title.length() * 7.4f, 15.f), title);
    };

    // algoritmo
    section (algArea, "ALGORITMO");
    const auto patch = [&]
    {
        const auto& s = proc.params;
        uint16_t on = 0;
        for (int n = 1; n <= otto::numOps; ++n) if (s.getRawParameterValue (otto::opId (n, "on"))->load() > 0.5f) on |= (uint16_t) (1 << (n - 1));
        return std::tuple<int, int, uint16_t> (juce::roundToInt (s.getRawParameterValue ("alg")->load()) - 1,
                                               juce::roundToInt (s.getRawParameterValue ("fb")->load()), on);
    }();
    auto [alg, fb, on] = patch;
    auto aa = algArea.toFloat().withTrimmedTop (26.f);
    ui::paintRecess (g, aa);
    otto::paintAlgorithm (g, aa.reduced (12.f, 22.f), alg, false, true, on, fb);

    section (opsArea, "OPERATORI");

    section (opEditArea, "OPERATORE " + juce::String (selected));
    paintKnobLabels (g, opKnobs);
    section (egArea, "INVILUPPO");
    paintEg (g, egArea.toFloat().withTrimmedTop (26.f).withTrimmedRight (370.f));
    paintKnobLabels (g, egKnobs);

    section (juce::Rectangle<int> (common.getFirst()->slider.getX() - 2, lfoArea.getY(), 190, 10), "COMUNI");
    paintKnobLabels (g, common);
    section (lfoArea, "LFO");
    paintKnobLabels (g, lfo);
    ui::paintPrinted (g, lfoWave.getBounds().toFloat().translated (0.f, -18.f).withHeight (13.f), "WAVE", 11.f);
    section (pegArea, "PITCH EG");
    paintKnobLabels (g, peg);
    section (fxArea, "EFFETTI");
    paintKnobLabels (g, fx);

    ui::paintLogo (g, getLocalBounds().toFloat().removeFromBottom (12.f).removeFromRight (120.f), false, ui::Imprint::debossed, juce::Justification::right);
}
