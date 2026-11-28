#include "Engine.h"
#include <algorithm>
#include <cmath>

namespace otto
{
namespace
{
constexpr int sub = 16;                       // inviluppi, LFO e intonazione si aggiornano ogni 16 campioni
constexpr double twoPi = 6.283185307179586;

// Tabella del seno con un punto di guardia, letta con interpolazione lineare
struct SineTable
{
    static constexpr int size = 4096;
    float t[size + 1];
    SineTable() { for (int i = 0; i <= size; ++i) t[i] = (float) std::sin (twoPi * i / size); }
};
const SineTable sine;

inline float wave (int shape, double phase)  // phase in cicli
{
    double p = phase - std::floor (phase);
    const double x = p * SineTable::size;
    const int i = (int) x;
    const float s = sine.t[i] + (sine.t[i + 1] - sine.t[i]) * (float) (x - i);
    switch (shape)
    {
        case 1:  return s > 0 ? s : 0.f;                       // HALF: solo la semionda positiva
        case 2:  return std::abs (s);                          // ABS: semionde raddrizzate
        case 3:  return p < 0.5 ? (float) std::sin (twoPi * 2 * p) : 0.f;   // ALT: seno al doppio, poi silenzio
        default: return s;
    }
}

inline double levelDb (int level) { return level <= 0 ? -120.0 : (level - 99) * 0.75; }   // 0.75 dB per passo
inline double dbToAmp (double db) { return db <= -96.0 ? 0.0 : std::pow (10.0, db / 20.0); }
inline double rateDbPerSec (double rate) { return std::pow (2.0, std::clamp (rate, 0.0, 99.0) * 0.135); }  // 99 ~ istantaneo, 0 ~ 1 dB/s

double opFrequency (const OpParams& o, double noteHz)
{
    double f;
    if (o.fixed)
        f = std::pow (10.0, (double) (o.coarse & 3)) * std::pow (10.0, o.fine / 100.0);
    else
        f = noteHz * (o.coarse == 0 ? 0.5 : (double) o.coarse) * (1.0 + o.fine * 0.01);
    return f * std::pow (2.0, o.detune * 1.2 / 1200.0);
}
}

Patch initPatch()
{
    Patch p;
    p.name = "INIT";
    p.op[0].level = 99;              // un seno puro sull'operatore 1
    for (int i = 1; i < numOps; ++i) p.op[(size_t) i].level = 0;
    p.algorithm = 31;                // tutti portanti: si sente solo l'1
    return p;
}

void Engine::prepare (double sampleRate)
{
    sr = sampleRate > 0 ? sampleRate : 48000.0;
    panic();
}

void Engine::panic()
{
    for (auto& v : voices) v = Voice {};
    sustainDown = false;
    bend = 0; wheel = 0;
}

int Engine::activeVoices() const
{
    int n = 0;
    for (auto& v : voices) n += v.active ? 1 : 0;
    return n;
}

void Engine::startVoice (Voice& v, int note, int velocity)
{
    const bool retrigger = v.active;
    v.active = true; v.keyDown = true; v.sustained = false;
    v.note = note; v.velocity = velocity; v.age = ++ageCounter;
    v.fb0 = v.fb1 = 0;
    v.lfoDelayTime = 0;
    for (int op = 1; op <= numOps; ++op)
    {
        auto& e = v.eg[(size_t) op];
        if (! retrigger) { e.db = levelDb (patch.op[(size_t) op - 1].lvl[3]); v.phase[(size_t) op] = 0; v.out[(size_t) op] = 0; }
        e.stage = 0;     // come sui DX, l'inviluppo parte dal livello in cui si trova
    }
    v.pegStage = 0;
    if (! retrigger) v.pegSemis = (patch.pegLvl[3] - 50) * 0.96;
}

void Engine::releaseVoice (Voice& v)
{
    v.keyDown = false;
    for (int op = 1; op <= numOps; ++op) v.eg[(size_t) op].stage = 3;
    v.pegStage = 3;
}

void Engine::noteOn (int note, int velocity)
{
    if (velocity <= 0) { noteOff (note); return; }
    Voice* target = nullptr;
    for (auto& v : voices) if (v.active && v.note == note) { target = &v; break; }        // stessa nota: riattacca
    if (! target) for (auto& v : voices) if (! v.active) { target = &v; break; }
    if (! target)   // ruba la voce piu' vecchia, preferendo quelle gia' rilasciate
    {
        uint32_t best = UINT32_MAX;
        for (auto& v : voices) if (! v.keyDown && ! v.sustained && v.age < best) { best = v.age; target = &v; }
        if (! target) for (auto& v : voices) if (v.age < best) { best = v.age; target = &v; }
    }
    startVoice (*target, note, velocity);
}

void Engine::noteOff (int note)
{
    for (auto& v : voices)
        if (v.active && v.keyDown && v.note == note)
        {
            if (sustainDown) { v.keyDown = false; v.sustained = true; }
            else releaseVoice (v);
        }
}

void Engine::sustain (bool down)
{
    sustainDown = down;
    if (! down)
        for (auto& v : voices)
            if (v.active && v.sustained) { v.sustained = false; releaseVoice (v); }
}

void Engine::stepEg (Eg& e, const OpParams& o, int note, double dt) const
{
    if (e.stage >= 4) return;
    const int stage = e.stage;
    const double target = levelDb (o.lvl[(size_t) stage]);
    const double rate = o.rate[(size_t) stage] + o.rateScale * (note - 60) / 6.0;
    double speed = rateDbPerSec (rate);
    if (target > e.db) speed *= 2.5;              // le salite sono piu' rapide delle discese, come sui DX
    const double step = speed * dt;
    if (std::abs (target - e.db) <= step || rate >= 99.0)
    {
        e.db = target;
        if (stage < 2) e.stage = stage + 1;       // 0 -> 1 -> 2 (sostegno), il 3 resta fino alla fine
        else if (stage == 3) e.stage = 4;
    }
    else e.db += target > e.db ? step : -step;
}

void Engine::stepPeg (Voice& v, double dt) const
{
    if (v.pegStage >= 4) return;
    const int stage = v.pegStage;
    const double target = (patch.pegLvl[(size_t) stage] - 50) * 0.96;
    const double rate = patch.pegRate[(size_t) stage];
    const double step = 0.5 * std::pow (2.0, rate * 0.12) * dt;   // semitoni al secondo
    if (std::abs (target - v.pegSemis) <= step || rate >= 99.0)
    {
        v.pegSemis = target;
        if (stage < 2) v.pegStage = stage + 1;
        else if (stage == 3) v.pegStage = 4;
    }
    else v.pegSemis += target > v.pegSemis ? step : -step;
}

float Engine::lfoValue()
{
    const double hz = 0.062 * std::pow (2.0, patch.lfoSpeed * 0.0905);   // ~0.06 Hz .. ~31 Hz
    const double before = lfoPhase;
    lfoPhase += hz * sub / sr;
    if (lfoPhase >= 1.0) lfoPhase -= std::floor (lfoPhase);
    const double p = lfoPhase;
    switch (patch.lfoWave)
    {
        case 1: return (float) (1.0 - 2.0 * p);
        case 2: return (float) (2.0 * p - 1.0);
        case 3: return p < 0.5 ? 1.f : -1.f;
        case 4: return (float) std::sin (twoPi * p);
        case 5:
            if (p < before) { rng = rng * 1664525u + 1013904223u; lfoHold = (float) ((rng >> 8) / 8388608.0 - 1.0); }
            return lfoHold;
        default: return (float) (p < 0.5 ? 4.0 * p - 1.0 : 3.0 - 4.0 * p);
    }
}

void Engine::render (float* out, int numSamples)
{
    std::fill (out, out + numSamples, 0.f);
    const auto& alg = algorithm (patch.algorithm);
    static const double pmsSemis[8] = { 0, 0.05, 0.1, 0.2, 0.35, 0.6, 1.2, 4.0 };
    static const double amsDb[4] = { 0, 4, 10, 20 };
    const double fbScale = patch.feedback <= 0 ? 0.0 : 0.5 * std::pow (2.0, patch.feedback - 7);
    const float carrierGain = (float) (0.35 / std::sqrt ((double) std::max (1, alg.numCarriers)));
    const double dt = sub / sr;

    for (int start = 0; start < numSamples; start += sub)
    {
        const int len = std::min (sub, numSamples - start);
        const float lfo = lfoValue();
        lastLfo = lfo;

        for (auto& v : voices)
        {
            if (! v.active) continue;

            // LFO con ritardo: silenzio per "delay", poi entra con una rampa della stessa durata
            const double delay = patch.lfoDelay * 0.04;
            v.lfoDelayTime += dt;
            const double lfoFade = delay <= 0 ? 1.0 : std::clamp ((v.lfoDelayTime - delay) / delay, 0.0, 1.0);
            const double pmDepth = std::min (1.0, patch.lfoPmd / 99.0 + wheel) * lfoFade;
            const double pitchSemis = lfo * pmDepth * pmsSemis[std::clamp (patch.pms, 0, 7)] + bend * 2.0 + v.pegSemis;
            const double noteHz = 440.0 * std::pow (2.0, (v.note + patch.transpose - 69 + pitchSemis) / 12.0);
            const double ampLfo = (0.5 + 0.5 * lfo) * (patch.lfoAmd / 99.0) * lfoFade;   // 0..1

            stepPeg (v, dt);

            float ampStart[numOps + 1], ampEnd[numOps + 1];
            double inc[numOps + 1];
            bool anyLive = false;
            for (int op = 1; op <= numOps; ++op)
            {
                const auto& o = patch.op[(size_t) op - 1];
                auto& e = v.eg[(size_t) op];
                if (! o.on || o.level <= 0) { ampStart[op] = ampEnd[op] = 0; inc[op] = 0; if (e.stage < 4) stepEg (e, o, v.note, dt); continue; }
                const double velDb = -(1.0 - v.velocity / 127.0) * o.velocity * 6.0;
                const double keyDb = -o.keyScale * 0.12 * (v.note - 60) / 12.0;
                const double lfoDb = -ampLfo * amsDb[std::clamp (o.ams, 0, 3)];
                const double fixedDb = levelDb (o.level) + velDb + std::min (0.0, keyDb) + lfoDb;
                const double before = e.db;
                stepEg (e, o, v.note, dt);
                ampStart[op] = (float) dbToAmp (before + fixedDb);
                ampEnd[op] = (float) dbToAmp (e.db + fixedDb);
                inc[op] = opFrequency (o, noteHz) / sr;
                if ((alg.carriers >> op) & 1) anyLive = anyLive || e.stage < 4 || ampEnd[op] > 1e-5f;
            }

            if (! anyLive && ! v.keyDown && ! v.sustained) { v.active = false; continue; }

            for (int j = 0; j < len; ++j)
            {
                const float t = (float) j / (float) len;
                float mix = 0;
                for (int op = numOps; op >= 1; --op)       // i modulatori hanno numeri piu' alti: prima loro
                {
                    const float amp = ampStart[op] + (ampEnd[op] - ampStart[op]) * t;
                    if (amp <= 0.f) { v.out[(size_t) op] = 0; continue; }
                    double mod = 0;
                    const uint16_t m = alg.modulators[(size_t) op];
                    if (m) for (int k = op + 1; k <= numOps; ++k) if ((m >> k) & 1) mod += v.out[(size_t) k];
                    mod *= 2.0;                              // modulatore pieno = 2 cicli di deviazione
                    if (op == alg.fbTo && fbScale > 0) mod += fbScale * 0.5 * (v.fb0 + v.fb1);
                    v.phase[(size_t) op] += inc[op];
                    if (v.phase[(size_t) op] >= 1.0) v.phase[(size_t) op] -= 1.0;
                    const float s = wave (patch.op[(size_t) op - 1].wave, v.phase[(size_t) op] + mod) * amp;
                    v.out[(size_t) op] = s;
                    if (op == alg.fbFrom) { v.fb1 = v.fb0; v.fb0 = s; }
                    if ((alg.carriers >> op) & 1) mix += s;
                }
                out[start + j] += mix * carrierGain;
            }
        }
    }
}
}
