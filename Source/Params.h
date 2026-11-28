// OTTO - parametri della DAW, preset di fabbrica, banchi DX7 (.syx).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>
#include "Patch.h"

namespace otto
{
juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

// ID dei parametri di un operatore (n = 1..8) e comuni
juce::String opId (int n, const char* name);

// Legge e scrive un suono intero dai parametri
class ParamCache
{
public:
    explicit ParamCache (juce::AudioProcessorValueTreeState&);
    Patch read() const;                                   // thread audio: solo letture atomiche
    void write (const Patch&);                            // thread dei messaggi: avvisa la DAW
private:
    juce::AudioProcessorValueTreeState& state;
    struct OpPtr { std::atomic<float>* v[21] {}; };
    std::array<OpPtr, numOps> ops;
    std::atomic<float>* g[22] {};
};

std::vector<Patch> factoryPresets();

// Banco DX7 da 32 voci (SysEx 4104 byte): voci sugli operatori 1-6, il 7 e l'8 spenti.
// Restituisce un vettore vuoto se il file non e' un banco DX7.
std::vector<Patch> readDx7Bank (const juce::MemoryBlock&);
}
