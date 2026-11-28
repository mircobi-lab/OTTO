// OTTO - i 48 algoritmi: chi modula chi tra gli 8 operatori.
// 1-32: le 32 strutture del DX7 sugli operatori 1-6 (dalla tabella a bus dell'MSFA, Apache 2.0),
//       piu' la coppia 8 -> 7 con il 7 portante.
// 33-48: strutture a 8 operatori disegnate per OTTO.
#pragma once
#include <array>
#include <cstdint>

namespace otto
{
constexpr int numOps = 8;
constexpr int numAlgorithms = 48;

struct Algorithm
{
    std::array<uint16_t, numOps + 1> modulators {};   // [op 1..8] bit m = OPm modula OP op
    uint16_t carriers = 0;                            // bit n = OPn esce all'audio
    int fbFrom = 0, fbTo = 0;                         // feedback: uscita di fbFrom nell'ingresso di fbTo
    int numCarriers = 1;
};

const Algorithm& algorithm (int index /* 0..47 */);
}
