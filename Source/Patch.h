// OTTO - un suono: 8 operatori + parametri comuni. Valori nelle stesse scale del pannello (0-99 come sui synth FM classici).
#pragma once
#include <array>
#include <string>
#include "Algorithms.h"

namespace otto
{
struct OpParams
{
    bool on = true;
    int wave = 0;                    // 0 SINE, 1 HALF, 2 ABS, 3 ALT
    bool fixed = false;              // frequenza fissa invece del rapporto
    int coarse = 1;                  // rapporto: 0 = 0.5, poi 1..31; fissa: 0-3 = 1, 10, 100, 1000 Hz
    int fine = 0;                    // 0-99
    int detune = 0;                  // -7..+7
    int level = 0;                   // 0-99
    int velocity = 0;                // sensibilita' 0-7
    std::array<int, 4> rate { 99, 99, 99, 99 };
    std::array<int, 4> lvl  { 99, 99, 99, 0 };
    int rateScale = 0;               // 0-7: inviluppi piu' rapidi verso l'acuto
    int keyScale = 0;                // -99..+99: livello che scende (positivo) o sale (negativo) verso l'acuto
    int ams = 0;                     // 0-3: quanto l'LFO muove il livello
};

struct Patch
{
    std::string name = "INIT";
    std::array<OpParams, numOps> op {};
    int algorithm = 0;               // 0-47
    int feedback = 0;                // 0-7
    int transpose = 0;               // -24..+24 semitoni
    int lfoWave = 0;                 // 0 TRI, 1 SAW DN, 2 SAW UP, 3 SQUARE, 4 SINE, 5 S&H
    int lfoSpeed = 35, lfoDelay = 0, lfoPmd = 0, lfoAmd = 0;
    int pms = 3;                     // 0-7
    std::array<int, 4> pegRate { 99, 99, 99, 99 };
    std::array<int, 4> pegLvl  { 50, 50, 50, 50 };   // 50 = nessuno spostamento
    float chorus = 0.15f, reverb = 0.2f, volume = 0.8f;
};

Patch initPatch();
}
