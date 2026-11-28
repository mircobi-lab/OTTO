#include "Algorithms.h"
#include <cstring>

namespace otto
{
namespace
{
// Tabella dell'MSFA: 6 voci per algoritmo, in ordine OP6 ... OP1.
// bit 0-1 bus d'uscita (0 = audio), bit 2 somma al bus, bit 4-5 bus d'ingresso, bit 6 riceve feedback, bit 7 lo manda.
const uint8_t msfa[32][6] = {
    { 0xc1, 0x11, 0x11, 0x14, 0x01, 0x14 }, { 0x01, 0x11, 0x11, 0x14, 0xc1, 0x14 },
    { 0xc1, 0x11, 0x14, 0x01, 0x11, 0x14 }, { 0xc1, 0x11, 0x94, 0x01, 0x11, 0x14 },
    { 0xc1, 0x14, 0x01, 0x14, 0x01, 0x14 }, { 0xc1, 0x94, 0x01, 0x14, 0x01, 0x14 },
    { 0xc1, 0x11, 0x05, 0x14, 0x01, 0x14 }, { 0x01, 0x11, 0xc5, 0x14, 0x01, 0x14 },
    { 0x01, 0x11, 0x05, 0x14, 0xc1, 0x14 }, { 0x01, 0x05, 0x14, 0xc1, 0x11, 0x14 },
    { 0xc1, 0x05, 0x14, 0x01, 0x11, 0x14 }, { 0x01, 0x05, 0x05, 0x14, 0xc1, 0x14 },
    { 0xc1, 0x05, 0x05, 0x14, 0x01, 0x14 }, { 0xc1, 0x05, 0x11, 0x14, 0x01, 0x14 },
    { 0x01, 0x05, 0x11, 0x14, 0xc1, 0x14 }, { 0xc1, 0x11, 0x02, 0x25, 0x05, 0x14 },
    { 0x01, 0x11, 0x02, 0x25, 0xc5, 0x14 }, { 0x01, 0x11, 0x11, 0xc5, 0x05, 0x14 },
    { 0xc1, 0x14, 0x14, 0x01, 0x11, 0x14 }, { 0x01, 0x05, 0x14, 0xc1, 0x14, 0x14 },
    { 0x01, 0x14, 0x14, 0xc1, 0x14, 0x14 }, { 0xc1, 0x14, 0x14, 0x14, 0x01, 0x14 },
    { 0xc1, 0x14, 0x14, 0x01, 0x14, 0x04 }, { 0xc1, 0x14, 0x14, 0x14, 0x04, 0x04 },
    { 0xc1, 0x14, 0x14, 0x04, 0x04, 0x04 }, { 0xc1, 0x05, 0x14, 0x01, 0x14, 0x04 },
    { 0x01, 0x05, 0x14, 0xc1, 0x14, 0x04 }, { 0x04, 0xc1, 0x11, 0x14, 0x01, 0x14 },
    { 0xc1, 0x14, 0x01, 0x14, 0x04, 0x04 }, { 0x04, 0xc1, 0x11, 0x14, 0x04, 0x04 },
    { 0xc1, 0x14, 0x04, 0x04, 0x04, 0x04 }, { 0xc4, 0x04, 0x04, 0x04, 0x04, 0x04 },
};

// Strutture a 8 operatori di OTTO: "modulatore>bersaglio", portanti, operatore con feedback su se stesso.
// I modulatori hanno sempre un numero piu' alto dei bersagli: si calcolano dall'8 all'1.
struct Spec { const char* edges; const char* carriers; int fb; };
const Spec otto8[16] = {
    { "8>7 7>6 6>5 5>4 4>3 3>2 2>1",            "1",       8 },  // 33 una pila di 8
    { "4>3 3>2 2>1 8>7 7>6 6>5",                "15",      8 },  // 34 due pile di 4
    { "2>1 4>3 6>5 8>7",                        "1357",    8 },  // 35 quattro coppie
    { "",                                       "12345678", 8 }, // 36 additivo: 8 portanti
    { "2>1 3>1 4>1 5>1 6>1 7>1 8>1",            "1",       8 },  // 37 sette modulatori su un portante
    { "8>7 7>1 6>5 5>1 4>3 3>1 2>1",            "1",       8 },  // 38 tre pile da 2 e uno sul portante
    { "3>2 2>1 6>5 5>4 8>7",                    "147",     8 },  // 39 due pile da 3 e una coppia
    { "8>1 8>2 8>3 8>4 8>5 8>6 8>7",            "1234567", 8 },  // 40 un modulatore su sette portanti
    { "4>3 3>2 2>1 8>5 8>6 8>7",                "1567",    8 },  // 41 pila da 4 e uno su tre
    { "2>1 3>2 4>2 5>4 6>4 7>6 8>6",            "1",       8 },  // 42 albero
    { "5>1 5>2 5>3 5>4 8>7 7>6",                "12346",   8 },  // 43 uno su quattro e pila da 3
    { "3>1 3>2 6>4 6>5 8>7",                    "12457",   8 },  // 44 due "uno su due" e una coppia
    { "4>1 4>2 4>3 8>5 8>6 8>7",                "123567",  8 },  // 45 due "uno su tre"
    { "4>3 3>2 2>1 7>6 6>5 5>1 8>1",            "1",       8 },  // 46 due pile da 3 e uno su un portante
    { "8>7 6>5 4>3 2>1 7>5 5>3 3>1",            "1",       8 },  // 47 scala
    { "8>7 8>6 8>5 7>4 6>3 5>2 4>1 3>1 2>1",    "1",       8 },  // 48 diamante
};

Algorithm fromMsfa (int a)
{
    Algorithm A;
    uint16_t bus[3] = { 0, 0, 0 };
    for (int i = 0; i < 6; ++i)
    {
        const uint8_t f = msfa[a][i];
        const int op = 6 - i, in = (f >> 4) & 3, out = f & 3;
        if (in) A.modulators[(size_t) op] |= bus[in];
        if (out == 0) A.carriers |= (uint16_t) (1 << op);
        else bus[out] = (uint16_t) (((f & 4) ? bus[out] : 0) | (1 << op));
        if (f & 0x40) A.fbTo = op;
        if (f & 0x80) A.fbFrom = op;
    }
    if (A.fbFrom == 0) A.fbFrom = A.fbTo;
    A.modulators[7] |= 1 << 8;          // coppia aggiunta: 8 modula 7, il 7 esce
    A.carriers |= 1 << 7;
    return A;
}

Algorithm fromSpec (const Spec& s)
{
    Algorithm A;
    for (const char* p = s.edges; *p; )
    {
        if (p[0] >= '1' && p[0] <= '8' && p[1] == '>' && p[2] >= '1' && p[2] <= '8')
        {
            A.modulators[(size_t) (p[2] - '0')] |= (uint16_t) (1 << (p[0] - '0'));
            p += 3;
        }
        else ++p;
    }
    for (const char* p = s.carriers; *p; ++p) A.carriers |= (uint16_t) (1 << (*p - '0'));
    A.fbFrom = A.fbTo = s.fb;
    return A;
}
}

const Algorithm& algorithm (int index)
{
    static const std::array<Algorithm, numAlgorithms> all = []
    {
        std::array<Algorithm, numAlgorithms> t {};
        for (int a = 0; a < 32; ++a) t[(size_t) a] = fromMsfa (a);
        for (int a = 0; a < 16; ++a) t[(size_t) (32 + a)] = fromSpec (otto8[a]);
        for (auto& A : t)
        {
            A.numCarriers = 0;
            for (int op = 1; op <= numOps; ++op) if ((A.carriers >> op) & 1) ++A.numCarriers;
        }
        return t;
    }();
    return all[(size_t) (index < 0 ? 0 : index >= numAlgorithms ? numAlgorithms - 1 : index)];
}
}
