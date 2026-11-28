// OTTO - disegno di un algoritmo (operatori, modulazioni, feedback, barra d'uscita) nello stile MBStudio91.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Algorithms.h"

namespace otto
{
// small = versione compatta; operatorsOn: bit 0 = OP1 ... bit 7 = OP8
void paintAlgorithm (juce::Graphics&, juce::Rectangle<float> area, int index, bool small, bool active,
                     uint16_t operatorsOn, int feedback);
}
