// OTTO - prova del motore senza JUCE: suona un accordo con ogni algoritmo e scrive un WAV mono.
// Uso: otto_render <uscita.wav> [algoritmo 1-48, 0 = tutti]
#include "Engine.h"
#include "Algorithms.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

static void writeWav (const char* path, const std::vector<float>& s, int sr)
{
    FILE* f = std::fopen (path, "wb");
    if (! f) return;
    auto u32 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto u16 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + (uint32_t) s.size() * 2); std::fwrite ("WAVEfmt ", 1, 8, f);
    u32 (16); u16 (1); u16 (1); u32 ((uint32_t) sr); u32 ((uint32_t) sr * 2); u16 (2); u16 (16);
    std::fwrite ("data", 1, 4, f); u32 ((uint32_t) s.size() * 2);
    for (float x : s) { int v = (int) std::lround (std::fmax (-1.f, std::fmin (1.f, x)) * 32767.f); u16 ((uint16_t) (int16_t) v); }
    std::fclose (f);
}

int main (int argc, char** argv)
{
    const int sr = 48000;
    const int only = argc > 2 ? std::atoi (argv[2]) : 0;
    otto::Engine e;
    e.prepare (sr);
    std::vector<float> all;
    float peak = 0;
    for (int a = 1; a <= otto::numAlgorithms; ++a)
    {
        if (only && a != only) continue;
        auto p = otto::initPatch();
        p.algorithm = a - 1; p.feedback = 5;
        for (int k = 0; k < otto::numOps; ++k) { p.op[(size_t) k].on = true; p.op[(size_t) k].level = 80; p.op[(size_t) k].coarse = 1 + (k % 3); }
        e.setPatch (p);
        for (int n : { 48, 55, 60, 64 }) e.noteOn (n, 100);
        std::vector<float> buf ((size_t) sr / 2);
        e.render (buf.data(), (int) buf.size());
        for (int n : { 48, 55, 60, 64 }) e.noteOff (n);
        std::vector<float> tail ((size_t) sr / 4);
        e.render (tail.data(), (int) tail.size());
        float pk = 0; bool bad = false;
        for (float x : buf) { if (! std::isfinite (x)) bad = true; pk = std::fmax (pk, std::fabs (x)); }
        std::printf ("ALG %2d  picco %.3f %s\n", a, pk, bad ? "NAN!" : "");
        peak = std::fmax (peak, pk);
        all.insert (all.end(), buf.begin(), buf.end());
        all.insert (all.end(), tail.begin(), tail.end());
        e.panic();
    }
    std::printf ("picco massimo %.3f\n", peak);
    if (argc > 1) writeWav (argv[1], all, sr);
    return 0;
}
