#include "AlgorithmChart.h"
#include "MBStudioLookAndFeel.h"
#include <functional>

namespace otto
{
namespace
{
namespace ui = mbstudio::ui;
namespace C = mbstudio::ui::colours;

// Disposizione per il disegno: livelli dal basso (portanti) e colonne da sinistra
struct Graph
{
    std::array<uint16_t, numOps + 1> modulators {};
    uint16_t carriers = 0;
    int fbFrom = 0, fbTo = 0;
    std::array<int, numOps + 1> level {};
    std::array<float, numOps + 1> column {};
    int columns = 1, levels = 1;
};

Graph build (int a)
{
    const auto& A = algorithm (a);
    Graph G;
    G.modulators = A.modulators; G.carriers = A.carriers; G.fbFrom = A.fbFrom; G.fbTo = A.fbTo;
    uint16_t targets[numOps + 1] = {};
    for (int op = 1; op <= numOps; ++op)
        for (int m = 1; m <= numOps; ++m)
            if ((G.modulators[(size_t) op] >> m) & 1) targets[m] |= (uint16_t) (1 << op);
    for (int pass = 0; pass < numOps; ++pass)
        for (int m = 1; m <= numOps; ++m)
            for (int op = 1; op <= numOps; ++op)
                if ((targets[m] >> op) & 1) G.level[(size_t) m] = std::max (G.level[(size_t) m], G.level[(size_t) op] + 1);
    bool placed[numOps + 1] = {};
    float next = 0;
    std::function<float (int)> place = [&] (int op) -> float
    {
        placed[op] = true;
        float sum = 0; int n = 0;
        for (int m = 1; m <= numOps; ++m)
            if (((G.modulators[(size_t) op] >> m) & 1) && ! placed[m] && G.level[(size_t) m] == G.level[(size_t) op] + 1)
            { sum += place (m); ++n; }
        G.column[(size_t) op] = n > 0 ? sum / (float) n : next++;
        return G.column[(size_t) op];
    };
    for (int op = 1; op <= numOps; ++op) if ((G.carriers >> op) & 1) place (op);
    for (int op = 1; op <= numOps; ++op) if (! placed[op]) place (op);
    for (int m = 1; m <= numOps; ++m)
        if (juce::countNumberOfBits ((uint32_t) targets[m]) > 1)
        {
            float s = 0; int n = 0;
            for (int op = 1; op <= numOps; ++op) if ((targets[m] >> op) & 1) { s += G.column[(size_t) op]; ++n; }
            G.column[(size_t) m] = s / (float) n;
        }
    G.columns = std::max (1, (int) next);
    for (int op = 1; op <= numOps; ++op) G.levels = std::max (G.levels, G.level[(size_t) op] + 1);
    return G;
}

const Graph& graph (int index)
{
    static const std::array<Graph, numAlgorithms> all = []
    {
        std::array<Graph, numAlgorithms> t {};
        for (int a = 0; a < numAlgorithms; ++a) t[(size_t) a] = build (a);
        return t;
    }();
    return all[(size_t) juce::jlimit (0, numAlgorithms - 1, index)];
}
}

void paintAlgorithm (juce::Graphics& g, juce::Rectangle<float> area, int index, bool small, bool active,
                     uint16_t operatorsOn, int feedback)
{
    const auto& G = graph (index);
    const auto ink = active ? C::print : C::printDim.withAlpha (0.55f);
    const float numberH = small ? 11.f : 20.f;

    // numero dell'algoritmo
    g.setColour (active ? C::print : C::printDim);
    g.setFont (ui::Fonts::display (numberH));
    g.drawText (juce::String (index + 1), area.removeFromTop (numberH), juce::Justification::centredLeft, false);

    auto draw = area.reduced (small ? 2.f : 6.f, small ? 1.f : 4.f);
    draw.removeFromBottom (small ? 5.f : 10.f);   // spazio per la barra d'uscita
    draw.removeFromRight (small ? 4.f : 10.f);    // spazio per l'anello di feedback
    const float box = std::min ({ small ? 11.f : 24.f, draw.getWidth() / (float) G.columns * 0.82f,
                                  draw.getHeight() / (float) G.levels * 0.72f });
    const float stepX = G.columns > 1 ? (draw.getWidth() - box) / (float) (G.columns - 1) : 0.f;
    const float stepY = G.levels > 1 ? (draw.getHeight() - box) / (float) (G.levels - 1) : 0.f;
    const float sx = std::min (stepX, box * 1.9f), sy = std::min (stepY, box * 1.7f);
    const float usedW = box + sx * (float) (G.columns - 1), usedH = box + sy * (float) (G.levels - 1);
    const float ox = draw.getCentreX() - usedW * 0.5f + box * 0.5f;
    const float oy = draw.getCentreY() + usedH * 0.5f - box * 0.5f;
    auto centre = [&] (int op) { return juce::Point<float> (ox + G.column[(size_t) op] * sx, oy - (float) G.level[(size_t) op] * sy); };
    const float lw = small ? 1.f : 1.6f;

    g.setColour (ink);
    for (int op = 1; op <= numOps; ++op)                       // linee di modulazione
        for (int m = 1; m <= numOps; ++m)
            if ((G.modulators[(size_t) op] >> m) & 1)
            {
                const auto a = centre (m), b = centre (op);
                g.drawLine (a.x, a.y + box * 0.5f, b.x, b.y - box * 0.5f, lw);
            }

    float minX = 1e9f, maxX = -1e9f;                       // barra d'uscita sotto i portanti
    const float busY = oy + box * 0.5f + (small ? 3.f : 7.f);
    for (int op = 1; op <= numOps; ++op)
        if ((G.carriers >> op) & 1)
        {
            const auto c = centre (op);
            g.drawLine (c.x, c.y + box * 0.5f, c.x, busY, lw);
            minX = std::min (minX, c.x); maxX = std::max (maxX, c.x);
        }
    g.drawLine (minX - (small ? 0.f : 2.f), busY, maxX + (small ? 0.f : 2.f), busY, lw);

    if (G.fbTo > 0)                                        // anello di feedback
    {
        const auto from = centre (G.fbFrom), to = centre (G.fbTo);
        const float gap = small ? 2.5f : 6.f;
        const float right = std::max (from.x, to.x) + box * 0.5f + gap;
        juce::Path p;
        p.startNewSubPath (from.x + box * 0.5f, from.y);
        p.lineTo (right, from.y);
        p.lineTo (right, to.y - box * 0.5f - gap);
        p.lineTo (to.x, to.y - box * 0.5f - gap);
        p.lineTo (to.x, to.y - box * 0.5f);
        g.strokePath (p, juce::PathStrokeType (lw));
    }

    for (int op = 1; op <= numOps; ++op)                        // operatori
    {
        const auto c = centre (op);
        const auto r = juce::Rectangle<float> (box, box).withCentre (c);
        const bool on = (operatorsOn >> (op - 1)) & 1;
        const bool carrier = (G.carriers >> op) & 1;
        g.setColour (active && on ? (carrier ? C::print : C::keyTop) : C::recess);
        g.fillRect (r);
        g.setColour (active ? (on ? C::print : C::ledRed) : ink);
        g.drawRect (r, small ? 0.8f : 1.2f);
        if (box >= 8.f)   // nelle caselle piu' piccole il numero non si leggerebbe
        {
            g.setColour (active && on && carrier ? C::chipText : (active ? C::print : ink));
            g.setFont (ui::Fonts::display (box * 0.86f));
            g.drawText (juce::String (op), r, juce::Justification::centred, false);
        }
    }

    if (! small && feedback >= 0)
    {
        g.setColour (C::printDim);
        g.setFont (ui::Fonts::label (12.f));
        g.drawText ("FEEDBACK " + juce::String (feedback), area.withTrimmedBottom (-2.f).removeFromBottom (14.f),
                    juce::Justification::centredRight, false);
    }
}
}
