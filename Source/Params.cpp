#include "Params.h"

namespace otto
{
namespace
{
const char* opNames[19] = { "on", "wave", "fix", "crs", "fine", "det", "lvl", "vel",
                            "r1", "r2", "r3", "r4", "l1", "l2", "l3", "l4", "rs", "ks", "ams" };
const char* globalIds[20] = { "alg", "fb", "trans", "lfow", "lfos", "lfod", "pmd", "amd", "pms",
                              "pr1", "pr2", "pr3", "pr4", "pl1", "pl2", "pl3", "pl4", "chorus", "reverb", "volume" };
}

juce::String opId (int n, const char* name) { return "o" + juce::String (n) + name; }

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto I = [&] (const String& id, const String& name, int lo, int hi, int def)
    { l.add (std::make_unique<AudioParameterInt> (ParameterID { id, 1 }, name, lo, hi, def)); };
    const auto def = initPatch();
    const auto pct = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.f)) + "%"; })
                                                    .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue() / 100.f; });
    for (int n = 1; n <= numOps; ++n)
    {
        const auto& o = def.op[(size_t) n - 1];
        const String p = "OP" + String (n) + " ";
        l.add (std::make_unique<AudioParameterBool> (ParameterID { opId (n, "on"), 1 }, p + "On", o.on));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { opId (n, "wave"), 1 }, p + "Wave", StringArray { "SINE", "HALF", "ABS", "ALT" }, o.wave));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { opId (n, "fix"), 1 }, p + "Fixed", o.fixed));
        I (opId (n, "crs"), p + "Coarse", 0, 31, o.coarse);
        I (opId (n, "fine"), p + "Fine", 0, 99, o.fine);
        I (opId (n, "det"), p + "Detune", -7, 7, o.detune);
        I (opId (n, "lvl"), p + "Level", 0, 99, o.level);
        I (opId (n, "vel"), p + "Velocity", 0, 7, o.velocity);
        for (int k = 0; k < 4; ++k) I (opId (n, opNames[8 + k]), p + "Rate " + String (k + 1), 0, 99, o.rate[(size_t) k]);
        for (int k = 0; k < 4; ++k) I (opId (n, opNames[12 + k]), p + "Level " + String (k + 1), 0, 99, o.lvl[(size_t) k]);
        I (opId (n, "rs"), p + "Rate Scale", 0, 7, o.rateScale);
        I (opId (n, "ks"), p + "Key Scale", -99, 99, o.keyScale);
        I (opId (n, "ams"), p + "AM Sens", 0, 3, o.ams);
    }
    I ("alg", "Algorithm", 1, numAlgorithms, def.algorithm + 1);
    I ("fb", "Feedback", 0, 7, def.feedback);
    I ("trans", "Transpose", -24, 24, def.transpose);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "lfow", 1 }, "LFO Wave", StringArray { "TRI", "SAW DN", "SAW UP", "SQUARE", "SINE", "S&H" }, def.lfoWave));
    I ("lfos", "LFO Speed", 0, 99, def.lfoSpeed);
    I ("lfod", "LFO Delay", 0, 99, def.lfoDelay);
    I ("pmd", "LFO Pitch Depth", 0, 99, def.lfoPmd);
    I ("amd", "LFO Amp Depth", 0, 99, def.lfoAmd);
    I ("pms", "Pitch Mod Sens", 0, 7, def.pms);
    for (int k = 0; k < 4; ++k) I ("pr" + String (k + 1), "Pitch EG Rate " + String (k + 1), 0, 99, def.pegRate[(size_t) k]);
    for (int k = 0; k < 4; ++k) I ("pl" + String (k + 1), "Pitch EG Level " + String (k + 1), 0, 99, def.pegLvl[(size_t) k]);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "chorus", 1 }, "Chorus", NormalisableRange<float> (0.f, 1.f), def.chorus, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "reverb", 1 }, "Reverb", NormalisableRange<float> (0.f, 1.f), def.reverb, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "volume", 1 }, "Volume", NormalisableRange<float> (0.f, 1.f), def.volume, pct));
    return l;
}

ParamCache::ParamCache (juce::AudioProcessorValueTreeState& s) : state (s)
{
    for (int n = 1; n <= numOps; ++n)
        for (int k = 0; k < 19; ++k)
            ops[(size_t) n - 1].v[k] = state.getRawParameterValue (opId (n, opNames[k]));
    for (int k = 0; k < 20; ++k) g[k] = state.getRawParameterValue (globalIds[k]);
}

Patch ParamCache::read() const
{
    auto iv = [] (std::atomic<float>* p) { return juce::roundToInt (p->load()); };
    Patch p;
    for (int n = 0; n < numOps; ++n)
    {
        auto& o = p.op[(size_t) n];
        const auto& v = ops[(size_t) n].v;
        o.on = v[0]->load() > 0.5f; o.wave = iv (v[1]); o.fixed = v[2]->load() > 0.5f;
        o.coarse = iv (v[3]); o.fine = iv (v[4]); o.detune = iv (v[5]); o.level = iv (v[6]); o.velocity = iv (v[7]);
        for (int k = 0; k < 4; ++k) { o.rate[(size_t) k] = iv (v[8 + k]); o.lvl[(size_t) k] = iv (v[12 + k]); }
        o.rateScale = iv (v[16]); o.keyScale = iv (v[17]); o.ams = iv (v[18]);
    }
    p.algorithm = iv (g[0]) - 1; p.feedback = iv (g[1]); p.transpose = iv (g[2]);
    p.lfoWave = iv (g[3]); p.lfoSpeed = iv (g[4]); p.lfoDelay = iv (g[5]); p.lfoPmd = iv (g[6]); p.lfoAmd = iv (g[7]); p.pms = iv (g[8]);
    for (int k = 0; k < 4; ++k) { p.pegRate[(size_t) k] = iv (g[9 + k]); p.pegLvl[(size_t) k] = iv (g[13 + k]); }
    p.chorus = g[17]->load(); p.reverb = g[18]->load(); p.volume = g[19]->load();
    return p;
}

void ParamCache::write (const Patch& p)
{
    auto set = [&] (const juce::String& id, float plainValue)
    {
        if (auto* par = state.getParameter (id))
            par->setValueNotifyingHost (par->convertTo0to1 (plainValue));
    };
    for (int n = 1; n <= numOps; ++n)
    {
        const auto& o = p.op[(size_t) n - 1];
        set (opId (n, "on"), o.on ? 1.f : 0.f); set (opId (n, "wave"), (float) o.wave); set (opId (n, "fix"), o.fixed ? 1.f : 0.f);
        set (opId (n, "crs"), (float) o.coarse); set (opId (n, "fine"), (float) o.fine); set (opId (n, "det"), (float) o.detune);
        set (opId (n, "lvl"), (float) o.level); set (opId (n, "vel"), (float) o.velocity);
        for (int k = 0; k < 4; ++k) { set (opId (n, opNames[8 + k]), (float) o.rate[(size_t) k]); set (opId (n, opNames[12 + k]), (float) o.lvl[(size_t) k]); }
        set (opId (n, "rs"), (float) o.rateScale); set (opId (n, "ks"), (float) o.keyScale); set (opId (n, "ams"), (float) o.ams);
    }
    set ("alg", (float) p.algorithm + 1); set ("fb", (float) p.feedback); set ("trans", (float) p.transpose);
    set ("lfow", (float) p.lfoWave); set ("lfos", (float) p.lfoSpeed); set ("lfod", (float) p.lfoDelay);
    set ("pmd", (float) p.lfoPmd); set ("amd", (float) p.lfoAmd); set ("pms", (float) p.pms);
    for (int k = 0; k < 4; ++k) { set ("pr" + juce::String (k + 1), (float) p.pegRate[(size_t) k]); set ("pl" + juce::String (k + 1), (float) p.pegLvl[(size_t) k]); }
    set ("chorus", p.chorus); set ("reverb", p.reverb); set ("volume", p.volume);
}

// ------------------------------------------------------------------ preset di fabbrica (originali MBStudio91)
namespace
{
struct B
{
    Patch p;
    explicit B (const char* name, int alg, int fb = 0) { p = Patch {}; p.name = name; p.algorithm = alg - 1; p.feedback = fb; for (auto& o : p.op) { o.on = true; o.level = 0; } }
    B& op (int n, int level, int coarse, int fine, std::array<int, 4> r, std::array<int, 4> l, int vel = 0, int det = 0, int wave = 0)
    {
        auto& o = p.op[(size_t) n - 1];
        o.level = level; o.coarse = coarse; o.fine = fine; o.rate = r; o.lvl = l; o.velocity = vel; o.detune = det; o.wave = wave;
        return *this;
    }
    B& keys (int n, int rateScale, int keyScale) { p.op[(size_t) n - 1].rateScale = rateScale; p.op[(size_t) n - 1].keyScale = keyScale; return *this; }
    B& fixed (int n, int range, int fine) { auto& o = p.op[(size_t) n - 1]; o.fixed = true; o.coarse = range; o.fine = fine; return *this; }
    B& lfo (int wave, int speed, int delay, int pmd, int amd, int pms) { p.lfoWave = wave; p.lfoSpeed = speed; p.lfoDelay = delay; p.lfoPmd = pmd; p.lfoAmd = amd; p.pms = pms; return *this; }
    B& fx (float chorus, float reverb, float volume = 0.8f) { p.chorus = chorus; p.reverb = reverb; p.volume = volume; return *this; }
    B& ams (int n, int a) { p.op[(size_t) n - 1].ams = a; return *this; }
};
}

std::vector<Patch> factoryPresets()
{
    std::vector<Patch> v;
    // 1 piano elettrico a lamelle: tre coppie, il 2 da' il "tine" brillante dell'attacco
    v.push_back (B ("MB TINE PIANO", 5, 5)
        .op (1, 99, 1, 0, { 96, 28, 22, 50 }, { 99, 82, 0, 0 }, 2).keys (1, 2, 20)
        .op (2, 62, 14, 0, { 95, 62, 35, 50 }, { 99, 0, 0, 0 }, 5).keys (2, 3, 30)
        .op (3, 99, 1, 0, { 95, 30, 22, 50 }, { 99, 80, 0, 0 }, 2, 3)
        .op (4, 80, 1, 0, { 95, 42, 22, 50 }, { 99, 70, 0, 0 }, 4)
        .op (5, 84, 1, 0, { 95, 32, 22, 50 }, { 99, 78, 0, 0 }, 2, -3)
        .op (6, 56, 1, 0, { 95, 50, 30, 50 }, { 99, 60, 0, 0 }, 3)
        .lfo (4, 40, 0, 0, 0, 2).fx (0.35f, 0.18f).p);
    // 2 basso: pila corta a mezza ottava sotto, attacco percussivo
    v.push_back (B ("CUNEO FM BASS", 1, 6)
        .op (1, 99, 0, 0, { 99, 40, 25, 70 }, { 99, 88, 70, 0 }, 3)
        .op (2, 86, 0, 0, { 99, 55, 30, 70 }, { 99, 62, 40, 0 }, 4)
        .op (3, 92, 0, 0, { 99, 35, 25, 70 }, { 99, 85, 70, 0 }, 2)
        .op (4, 78, 1, 0, { 99, 60, 35, 70 }, { 99, 50, 20, 0 }, 5)
        .op (5, 70, 1, 0, { 99, 70, 40, 70 }, { 99, 40, 0, 0 }, 5)
        .op (6, 60, 3, 0, { 99, 75, 45, 70 }, { 99, 20, 0, 0 }, 6)
        .fx (0.0f, 0.05f, 0.85f).p);
    // 3 campane: quattro coppie con rapporti non armonici e code lunghe
    v.push_back (B ("GLASS BELLS 8", 35, 2)
        .op (1, 95, 1, 0, { 99, 30, 20, 30 }, { 99, 70, 0, 0 }, 3).op (2, 72, 3, 50, { 99, 35, 20, 30 }, { 99, 60, 0, 0 }, 4)
        .op (3, 85, 2, 0, { 99, 28, 18, 28 }, { 99, 65, 0, 0 }, 3).op (4, 66, 5, 41, { 99, 40, 22, 30 }, { 99, 50, 0, 0 }, 4)
        .op (5, 80, 4, 0, { 99, 26, 18, 28 }, { 99, 60, 0, 0 }, 3, 2).op (6, 60, 7, 7, { 99, 45, 25, 30 }, { 99, 40, 0, 0 }, 5)
        .op (7, 70, 1, 0, { 99, 22, 15, 25 }, { 99, 55, 0, 0 }, 3, -2).op (8, 58, 9, 30, { 99, 50, 25, 30 }, { 99, 30, 0, 0 }, 5)
        .fx (0.25f, 0.45f, 0.75f).p);
    // 4 ottoni: un modulatore su tre portanti, l'indice cresce con l'attacco come il fiato
    v.push_back (B ("BRASS ALPINO", 22, 7)
        .op (1, 92, 1, 0, { 70, 40, 30, 55 }, { 99, 92, 90, 0 }, 2).op (2, 76, 1, 0, { 60, 45, 30, 55 }, { 95, 85, 80, 0 }, 3)
        .op (3, 99, 1, 0, { 72, 40, 30, 55 }, { 99, 94, 92, 0 }, 2, 2).op (4, 96, 1, 0, { 72, 40, 30, 55 }, { 99, 94, 92, 0 }, 2, -2)
        .op (5, 90, 2, 0, { 72, 40, 30, 55 }, { 99, 92, 90, 0 }, 2).op (6, 82, 1, 0, { 55, 40, 35, 55 }, { 92, 85, 82, 0 }, 4)
        .lfo (0, 34, 30, 8, 0, 3).fx (0.2f, 0.25f).p);
    // 5 organo additivo: otto portanti come registri (16', 8', 5 1/3', 4', 2 2/3', 2', 1 3/5', 1')
    v.push_back (B ("ORGANO 8 PIEDI", 36, 0)
        .op (1, 90, 0, 0, { 99, 99, 99, 80 }, { 99, 99, 99, 0 }).op (2, 96, 1, 0, { 99, 99, 99, 80 }, { 99, 99, 99, 0 })
        .op (3, 82, 1, 50, { 99, 99, 99, 80 }, { 99, 99, 99, 0 }).op (4, 88, 2, 0, { 99, 99, 99, 80 }, { 99, 99, 99, 0 })
        .op (5, 76, 3, 0, { 99, 99, 99, 80 }, { 99, 99, 99, 0 }).op (6, 80, 4, 0, { 99, 99, 99, 80 }, { 99, 99, 99, 0 })
        .op (7, 66, 5, 0, { 99, 99, 99, 80 }, { 99, 99, 99, 0 }).op (8, 72, 8, 0, { 99, 99, 99, 80 }, { 99, 99, 99, 0 })
        .lfo (4, 60, 0, 6, 0, 2).fx (0.45f, 0.2f, 0.7f).p);
    // 6 pad: due pile da quattro leggermente scordate, attacco e rilascio lenti
    v.push_back (B ("PAD PIEMONTE", 34, 3)
        .op (1, 92, 1, 0, { 35, 30, 30, 30 }, { 99, 92, 90, 0 }, 1, 3).op (2, 70, 2, 0, { 30, 25, 25, 30 }, { 90, 80, 75, 0 }, 1)
        .op (3, 60, 1, 0, { 28, 25, 25, 30 }, { 85, 75, 70, 0 }).op (4, 50, 3, 0, { 25, 25, 25, 30 }, { 80, 70, 65, 0 })
        .op (5, 92, 1, 0, { 33, 30, 30, 30 }, { 99, 92, 90, 0 }, 1, -3).op (6, 68, 1, 0, { 30, 25, 25, 30 }, { 90, 80, 75, 0 }, 1)
        .op (7, 58, 2, 0, { 28, 25, 25, 30 }, { 85, 75, 70, 0 }).op (8, 46, 4, 0, { 25, 25, 25, 30 }, { 80, 70, 65, 0 })
        .lfo (0, 25, 40, 10, 12, 3).ams (1, 1).ams (5, 1).fx (0.6f, 0.45f, 0.7f).p);
    // 7 solista: pila di otto con modulazione moderata e vibrato che entra dopo
    v.push_back (B ("OTTO STACK LEAD", 33, 4)
        .op (1, 99, 1, 0, { 90, 50, 40, 60 }, { 99, 95, 92, 0 }, 1).op (2, 78, 1, 0, { 85, 50, 40, 60 }, { 99, 90, 85, 0 }, 2)
        .op (3, 66, 2, 0, { 85, 50, 40, 60 }, { 99, 85, 80, 0 }, 2).op (4, 58, 1, 0, { 85, 50, 40, 60 }, { 99, 80, 75, 0 }, 2)
        .op (5, 50, 3, 0, { 85, 50, 40, 60 }, { 99, 75, 70, 0 }, 3).op (6, 44, 1, 0, { 85, 50, 40, 60 }, { 99, 70, 65, 0 }, 3)
        .op (7, 38, 2, 0, { 85, 50, 40, 60 }, { 99, 65, 60, 0 }, 3).op (8, 34, 1, 0, { 85, 50, 40, 60 }, { 99, 60, 55, 0 }, 3)
        .lfo (4, 45, 45, 14, 0, 4).fx (0.2f, 0.3f, 0.7f).p);
    // 8 archi: struttura classica a due rami, attacco morbido e leggero vibrato
    v.push_back (B ("STRING FM", 2, 5)
        .op (1, 96, 1, 0, { 45, 35, 30, 40 }, { 99, 95, 92, 0 }, 1, 2).op (2, 70, 1, 0, { 50, 40, 30, 40 }, { 92, 85, 80, 0 }, 1)
        .op (3, 96, 1, 0, { 45, 35, 30, 40 }, { 99, 95, 92, 0 }, 1, -2).op (4, 62, 3, 0, { 50, 40, 30, 40 }, { 90, 82, 78, 0 }, 1)
        .op (5, 56, 1, 0, { 50, 40, 30, 40 }, { 88, 80, 75, 0 }, 1).op (6, 50, 2, 0, { 50, 40, 30, 40 }, { 85, 78, 72, 0 }, 1)
        .lfo (0, 38, 35, 9, 0, 3).fx (0.55f, 0.4f, 0.75f).p);
    // 9 marimba: portante breve e modulatore a 4 che si spegne subito
    v.push_back (B ("MARIMBA LEGNO", 5, 0)
        .op (1, 99, 1, 0, { 99, 45, 30, 50 }, { 99, 0, 0, 0 }, 3).keys (1, 4, 0).op (2, 70, 4, 0, { 99, 75, 50, 50 }, { 99, 0, 0, 0 }, 5).keys (2, 5, 30)
        .op (3, 80, 3, 0, { 99, 55, 35, 50 }, { 99, 0, 0, 0 }, 3).op (4, 52, 1, 0, { 99, 80, 50, 50 }, { 99, 0, 0, 0 }, 4)
        .fx (0.0f, 0.25f, 0.85f).p);
    // 10 clavi sintetico: brillante e corto
    v.push_back (B ("SYNTH CLAV", 3, 6)
        .op (1, 99, 1, 0, { 99, 50, 35, 70 }, { 99, 70, 0, 0 }, 3).op (2, 80, 3, 0, { 99, 60, 40, 70 }, { 99, 50, 0, 0 }, 4)
        .op (3, 76, 1, 0, { 99, 55, 40, 70 }, { 99, 45, 0, 0 }, 5).op (4, 92, 1, 0, { 99, 50, 35, 70 }, { 99, 70, 0, 0 }, 3, 3)
        .op (5, 74, 5, 0, { 99, 65, 40, 70 }, { 99, 40, 0, 0 }, 4).op (6, 64, 1, 0, { 99, 70, 45, 70 }, { 99, 30, 0, 0 }, 5)
        .fx (0.3f, 0.15f).p);
    // 11 pad di campane: pila da quattro e un modulatore su tre portanti, coda lunga
    v.push_back (B ("BELL PAD 8", 41, 3)
        .op (1, 94, 1, 0, { 60, 25, 25, 25 }, { 99, 85, 80, 0 }, 1).op (2, 66, 3, 50, { 60, 30, 25, 25 }, { 95, 60, 50, 0 }, 2)
        .op (3, 58, 1, 0, { 55, 30, 25, 25 }, { 90, 60, 50, 0 }).op (4, 48, 7, 0, { 55, 30, 25, 25 }, { 85, 50, 40, 0 })
        .op (5, 84, 2, 0, { 40, 25, 25, 25 }, { 99, 88, 85, 0 }, 1, 3).op (6, 82, 3, 0, { 40, 25, 25, 25 }, { 99, 88, 85, 0 }, 1, -3)
        .op (7, 78, 4, 0, { 40, 25, 25, 25 }, { 99, 85, 80, 0 }, 1).op (8, 60, 1, 0, { 35, 25, 25, 25 }, { 90, 75, 70, 0 })
        .lfo (4, 30, 30, 6, 10, 2).ams (5, 1).ams (6, 1).fx (0.5f, 0.55f, 0.65f).p);
    // 12 coro digitale: due modulatori comuni su tre portanti ciascuno, rapporti da formanti
    v.push_back (B ("DIGITAL CHOIR", 45, 2)
        .op (1, 92, 1, 0, { 40, 30, 30, 35 }, { 99, 92, 90, 0 }, 1, 2).op (2, 80, 3, 0, { 40, 30, 30, 35 }, { 95, 88, 85, 0 }, 1)
        .op (3, 70, 5, 0, { 40, 30, 30, 35 }, { 92, 85, 80, 0 }, 1).op (4, 46, 1, 0, { 45, 35, 30, 35 }, { 85, 75, 70, 0 })
        .op (5, 90, 1, 0, { 40, 30, 30, 35 }, { 99, 92, 90, 0 }, 1, -2).op (6, 76, 2, 0, { 40, 30, 30, 35 }, { 95, 88, 85, 0 }, 1)
        .op (7, 66, 4, 0, { 40, 30, 30, 35 }, { 92, 85, 80, 0 }, 1).op (8, 42, 1, 0, { 45, 35, 30, 35 }, { 85, 75, 70, 0 })
        .lfo (4, 42, 30, 8, 0, 3).fx (0.6f, 0.5f, 0.65f).p);
    // 13 sub basso: due seni puri, un'ottava sotto e all'unisono
    v.push_back (B ("SUB BASS SINE", 32, 0)
        .op (1, 99, 0, 0, { 99, 50, 40, 75 }, { 99, 92, 85, 0 }, 2).op (2, 80, 1, 0, { 99, 50, 40, 75 }, { 99, 85, 75, 0 }, 3)
        .fx (0.0f, 0.0f, 0.9f).p);
    // 14 arpa pizzicata: due pile da tre e una coppia, decadimenti con la tastiera
    v.push_back (B ("PLUCK HARP", 39, 3)
        .op (1, 99, 1, 0, { 99, 40, 25, 45 }, { 99, 50, 0, 0 }, 3).keys (1, 3, 15).op (2, 70, 2, 0, { 99, 55, 30, 45 }, { 99, 30, 0, 0 }, 4)
        .op (3, 50, 5, 0, { 99, 70, 35, 45 }, { 99, 0, 0, 0 }, 5).op (4, 92, 2, 0, { 99, 42, 25, 45 }, { 99, 45, 0, 0 }, 3, 2)
        .op (5, 60, 1, 0, { 99, 60, 30, 45 }, { 99, 20, 0, 0 }, 4).op (6, 44, 3, 0, { 99, 75, 40, 45 }, { 99, 0, 0, 0 }, 5)
        .op (7, 78, 1, 0, { 99, 38, 25, 45 }, { 99, 50, 0, 0 }, 3, -2).op (8, 50, 1, 0, { 99, 60, 30, 45 }, { 99, 10, 0, 0 }, 4)
        .fx (0.25f, 0.35f, 0.8f).p);
    // 15 percussione metallica: un modulatore fisso su sette portanti non armonici
    v.push_back (B ("METAL PERC", 40, 5)
        .op (1, 90, 1, 0, { 99, 45, 30, 50 }, { 99, 0, 0, 0 }, 4).op (2, 82, 2, 41, { 99, 48, 30, 50 }, { 99, 0, 0, 0 }, 4)
        .op (3, 78, 3, 73, { 99, 50, 30, 50 }, { 99, 0, 0, 0 }, 4).op (4, 74, 5, 19, { 99, 52, 30, 50 }, { 99, 0, 0, 0 }, 4)
        .op (5, 70, 6, 83, { 99, 55, 30, 50 }, { 99, 0, 0, 0 }, 4).op (6, 66, 8, 59, { 99, 58, 30, 50 }, { 99, 0, 0, 0 }, 4)
        .op (7, 62, 11, 29, { 99, 60, 30, 50 }, { 99, 0, 0, 0 }, 4).op (8, 70, 2, 50, { 99, 70, 40, 50 }, { 99, 0, 0, 0 }, 5).fixed (8, 2, 40)
        .fx (0.1f, 0.3f, 0.75f).p);
    // 16 punto di partenza
    auto init = initPatch();
    init.name = "INIT";
    v.push_back (init);
    return v;
}

// ------------------------------------------------------------------ banchi DX7 (formato pubblico del SysEx a 32 voci)
std::vector<Patch> readDx7Bank (const juce::MemoryBlock& mb)
{
    std::vector<Patch> out;
    const auto* d = static_cast<const uint8_t*> (mb.getData());
    if (mb.getSize() < 4104 || d[0] != 0xF0 || d[1] != 0x43 || d[3] != 0x09 || d[4] != 0x20 || d[5] != 0x00) return out;
    for (int v = 0; v < 32; ++v)
    {
        const uint8_t* b = d + 6 + v * 128;
        Patch p;
        for (int op = 0; op < 6; ++op)          // nel SysEx il primo blocco e' l'OP6
        {
            const uint8_t* o = b + (5 - op) * 17;
            auto& q = p.op[(size_t) op];
            q.on = true;
            for (int k = 0; k < 4; ++k) { q.rate[(size_t) k] = std::min<int> (99, o[k]); q.lvl[(size_t) k] = std::min<int> (99, o[4 + k]); }
            const int bp = o[8]; juce::ignoreUnused (bp);
            const int ld = std::min<int> (99, o[9]), rd = std::min<int> (99, o[10]);
            const int lc = o[11] & 3, rc = (o[11] >> 2) & 3;
            // scala di livello semplificata: curve negative = il livello scende allontanandosi dal punto di rottura
            if (rd >= ld && rc <= 1) q.keyScale = rd;
            else if (lc <= 1) q.keyScale = -ld;
            q.rateScale = o[12] & 7;
            q.detune = juce::jlimit (-7, 7, ((o[12] >> 3) & 15) - 7);
            q.ams = o[13] & 3;
            q.velocity = (o[13] >> 2) & 7;
            q.level = std::min<int> (99, o[14]);
            q.fixed = (o[15] & 1) != 0;
            q.coarse = (o[15] >> 1) & 31;
            q.fine = std::min<int> (99, o[16]);
            q.wave = 0;
        }
        for (int op = 6; op < numOps; ++op) { p.op[(size_t) op].on = false; p.op[(size_t) op].level = 0; }
        for (int k = 0; k < 4; ++k) { p.pegRate[(size_t) k] = std::min<int> (99, b[102 + k]); p.pegLvl[(size_t) k] = std::min<int> (99, b[106 + k]); }
        p.algorithm = b[110] & 31;
        p.feedback = b[111] & 7;
        p.lfoSpeed = std::min<int> (99, b[112]); p.lfoDelay = std::min<int> (99, b[113]);
        p.lfoPmd = std::min<int> (99, b[114]); p.lfoAmd = std::min<int> (99, b[115]);
        p.lfoWave = juce::jlimit (0, 5, (b[116] >> 1) & 7);
        p.pms = (b[116] >> 4) & 7;
        p.transpose = juce::jlimit (-24, 24, (int) b[117] - 24);
        char name[11] {};
        for (int k = 0; k < 10; ++k) name[k] = (b[118 + k] >= 32 && b[118 + k] < 127) ? (char) b[118 + k] : ' ';
        p.name = juce::String (name).trimEnd().toStdString();
        p.chorus = 0.1f; p.reverb = 0.15f; p.volume = 0.8f;
        out.push_back (p);
    }
    return out;
}
}
