// OTTO - limitatore d'uscita con anticipo di 1,5 ms: tiene il picco sotto la soglia senza tagliare l'onda.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace otto
{
class Limiter
{
public:
    void prepare (double sampleRate)
    {
        look = std::max (8, (int) std::lround (sampleRate * 0.0015));
        buf[0].assign ((size_t) look, 0.f); buf[1].assign ((size_t) look, 0.f); peaks.assign ((size_t) look, 0.f);
        pos = 0; gain = 1.f;
        attack = 1.f - std::exp (-1.f / (float) look * 3.f);
        release = 1.f - std::exp (-1.f / (float) (sampleRate * 0.18));
    }
    int latency() const { return look; }
    void reset() { for (auto& b : buf) std::fill (b.begin(), b.end(), 0.f); std::fill (peaks.begin(), peaks.end(), 0.f); gain = 1.f; }
    float reduction() const { return gain; }

    void process (float* l, float* r, int n, float ceiling = 0.89f)    // 0,89 = -1 dBFS
    {
        for (int i = 0; i < n; ++i)
        {
            peaks[(size_t) pos] = std::max (std::fabs (l[i]), std::fabs (r[i]));
            float pk = 0.f;
            for (float p : peaks) pk = std::max (pk, p);           // picco dei prossimi 1,5 ms
            const float target = pk > ceiling ? ceiling / pk : 1.f;
            gain += (target - gain) * (target < gain ? attack : release);
            const float dl = buf[0][(size_t) pos], dr = buf[1][(size_t) pos];
            buf[0][(size_t) pos] = l[i]; buf[1][(size_t) pos] = r[i];
            pos = (pos + 1) % look;
            l[i] = safety (dl * gain, ceiling); r[i] = safety (dr * gain, ceiling);
        }
    }

private:
    static float safety (float x, float c)      // rete di sicurezza morbida, interviene solo oltre la soglia
    {
        const float a = std::fabs (x);
        if (a <= c) return x;
        const float y = c + (1.f - c) * std::tanh ((a - c) / (1.f - c));
        return x < 0 ? -y : y;
    }
    std::vector<float> buf[2], peaks;
    int look = 64, pos = 0;
    float gain = 1.f, attack = 0.1f, release = 0.0001f;
};
}
