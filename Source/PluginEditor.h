#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "MBStudioLookAndFeel.h"

#include "MBStudioAccess.h"
// Manopola con etichetta stampata e collegamento al parametro
struct OttoKnob
{
    juce::Slider slider;
    juce::String label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
    void bind (juce::AudioProcessorValueTreeState& s, const juce::String& id)
    {
        attach.reset();
        attach = mbstudio::ui::attach<juce::AudioProcessorValueTreeState::SliderAttachment> (s, id, slider);
    }
};

class OttoEditor : public juce::AudioProcessorEditor, private juce::Timer, private juce::AudioProcessorValueTreeState::Listener
{
public:
    explicit OttoEditor (OttoProcessor&);
    ~OttoEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void parameterChanged (const juce::String&, float) override { dirty = true; }
    void selectOperator (int n);
    void refreshPresetBox();
    void chooseBank();
    void setupKnob (OttoKnob&, const juce::String& label);
    void paintKnobLabels (juce::Graphics&, juce::OwnedArray<OttoKnob>&);
    void paintEg (juce::Graphics&, juce::Rectangle<float>);

    OttoProcessor& proc;
    mbstudio::ui::HardwareLookAndFeel lnf;

    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, syxButton { "CARICA .SYX" }, panicButton { "PANIC" };
    juce::String bankMessage;

    // comuni
    juce::OwnedArray<OttoKnob> common;     // ALG, FEEDBACK, TRANSPOSE
    juce::OwnedArray<OttoKnob> lfo;        // SPEED, DELAY, PMD, AMD, PMS
    juce::ComboBox lfoWave;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> lfoWaveAttach;
    juce::OwnedArray<OttoKnob> peg;        // R1-4, L1-4
    juce::OwnedArray<OttoKnob> fx;         // CHORUS, REVERB, VOLUME

    // operatori
    juce::OwnedArray<juce::TextButton> opSelect, opOn;
    juce::OwnedArray<juce::Slider> opLevel;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> opOnAttach;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> opLevelAttach;
    int selected = 1;

    // operatore selezionato
    juce::OwnedArray<OttoKnob> opKnobs;    // COARSE, FINE, DETUNE, VELOCITY, RATE SC, KEY SC, AMS
    juce::OwnedArray<OttoKnob> egKnobs;    // R1-4, L1-4
    juce::TextButton fixedButton { "FIXED" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> fixedAttach;
    juce::ComboBox waveBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> waveAttach;

    juce::MidiKeyboardComponent keyboard;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> header, algArea, opsArea, lfoArea, opEditArea, egArea, pegArea, fxArea;
    bool dirty = true;
    int panicFlash = 0, lastVoices = -1, lastProgram = -1, lastPrograms = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OttoEditor)
};
