// OTTO - motore FM a 8 operatori, 16 voci. Nessuna dipendenza da JUCE: si prova anche fuori dal plugin.
#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>
#include "Patch.h"

namespace otto
{
class Engine
{
public:
    static constexpr int numVoices = 16;

    void prepare (double sampleRate);
    void setPatch (const Patch& p) { patch = p; }       // chiamato a inizio blocco, thread audio
    const Patch& getPatch() const { return patch; }

    void noteOn (int note, int velocity);
    void noteOff (int note);
    void sustain (bool down);
    void pitchBend (float minus1to1) { bend = minus1to1; }
    void modWheel (float zeroTo1) { wheel = zeroTo1; }
    void panic();                                       // tutto spento subito, senza code

    void render (float* out, int numSamples);           // mono, la stereofonia la fanno gli effetti

    int activeVoices() const;

private:
    struct Eg
    {
        int stage = 4;                  // 0-2 attacco/decadimenti, 3 rilascio, 4 fermo
        double db = -120.0;             // livello attuale in dB
    };
    struct Voice
    {
        bool active = false, keyDown = false, sustained = false;
        int note = 60, velocity = 100;
        uint32_t age = 0;
        std::array<double, numOps + 1> phase {};
        std::array<float, numOps + 1> out {};
        std::array<Eg, numOps + 1> eg {};
        float fb0 = 0, fb1 = 0;
        int pegStage = 4; double pegSemis = 0;
        double lfoDelayTime = 0;
    };

    void startVoice (Voice&, int note, int velocity);
    void releaseVoice (Voice&);
    void stepEg (Eg&, const OpParams&, int note, double dt) const;
    void stepPeg (Voice&, double dt) const;
    float lfoValue();                                   // -1..1, avanza di un blocco

    Patch patch;
    std::array<Voice, numVoices> voices {};
    double sr = 48000.0;
    uint32_t ageCounter = 0;
    bool sustainDown = false;
    float bend = 0, wheel = 0;
    double lfoPhase = 0; float lfoHold = 0; uint32_t rng = 22222;
    float lastLfo = 0;
};
}
