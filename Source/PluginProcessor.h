// MBStudio91 OTTO - synth FM a 8 operatori.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "Engine.h"
#include "Params.h"
#include "Limiter.h"

class OttoProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    OttoProcessor();
    ~OttoProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "OTTO"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return (int) programs.size(); }
    int getCurrentProgram() override { return current; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::String loadDx7Bank (const juce::File&);     // vuota se tutto bene
    int numFactory() const { return numFactoryPresets; }
    void requestPanic() { panicRequested = true; }

    juce::AudioProcessorValueTreeState params;
    juce::MidiKeyboardState keyboardState;
    std::atomic<int> voicesPlaying { 0 };
    std::atomic<float> limiterGain { 1.f };     // 1 = il limitatore non interviene

private:
    void handleAsyncUpdate() override;
    void rebuildProgramList();

    otto::ParamCache cache;
    otto::Engine engine;
    juce::dsp::Chorus<float> chorus;
    juce::Reverb reverb;
    otto::Limiter limiter;
    std::vector<float> mono;
    std::vector<otto::Patch> programs;
    int numFactoryPresets = 0;
    int current = 0;
    juce::MemoryBlock userBank;                       // il banco .syx caricato, salvato nel progetto
    std::atomic<bool> panicRequested { false };
    std::atomic<int> pendingProgram { -1 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OttoProcessor)
};
