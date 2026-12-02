#pragma once
// Motor de chops: independiente de JUCE (solo std), para poder testearlo aparte.
#include <vector>
#include <string>
#include <cmath>
#include <algorithm>
#include <cstdint>

namespace vaiven
{
enum class Style
{
    Vaiven = 0,     // adelante / atrás recorriendo la selección
    Stutter,        // repite el primer corte con decay
    ReverseEcho,    // corte normal + ecos en reversa que decaen
    ReverseSwell,   // selección entera en reversa con fade-in (tipo reverse reverb)
    Shuffle,        // cortes en orden aleatorio
    GateChop        // cortes alternando sonido / silencio
};

enum class PitchMode
{
    Normal = 0,
    Up,             // +pitchAmount semitonos
    Down,           // -pitchAmount semitonos
    LadderUp,       // sube pitchAmount semitonos por paso
    LadderDown,
    Alternate,      // 0 / +pitchAmount
    Random          // notas al azar (escala menor pentatónica)
};

struct Params
{
    Style style = Style::Vaiven;
    PitchMode pitchMode = PitchMode::Normal;
    int numChops = 8;               // cantidad de pasos de salida (1..64)
    double stepBeats = 0.25;        // duración de cada paso en negros (0.25 = 1/16)
    double pitchAmount = 12.0;      // semitonos
    float decay = 0.5f;             // 0..1  (0 = sin decay, 1 = decae rápido)
    int seed = 1;
    double bpm = 120.0;
    double sampleRate = 44100.0;
};

struct Audio
{
    std::vector<float> l, r;
    size_t size() const { return l.size(); }
};

// Lee una "rebanada" con velocidad (resample lineal). Devuelve cuántas muestras escribió.
inline float readLinear (const std::vector<float>& v, double pos)
{
    if (pos < 0.0 || v.empty()) return 0.0f;
    size_t i = (size_t) pos;
    if (i + 1 >= v.size()) return i < v.size() ? v[i] : 0.0f;
    float f = (float) (pos - (double) i);
    return v[i] + (v[i + 1] - v[i]) * f;
}

struct Step
{
    int slice = 0;          // índice de rebanada
    bool reversed = false;
    float gain = 1.0f;
    double semitones = 0.0;
    bool mute = false;
};

inline uint32_t lcg (uint32_t& s) { s = s * 1664525u + 1013904223u; return s >> 8; }

inline std::vector<Step> buildPattern (const Params& p, int numSlices)
{
    std::vector<Step> steps;
    uint32_t rng = (uint32_t) p.seed * 2654435761u + 12345u;
    const int n = std::max (1, p.numChops);
    const float dec = std::clamp (p.decay, 0.0f, 1.0f);

    for (int i = 0; i < n; ++i)
    {
        Step s;
        const float t = n > 1 ? (float) i / (float) (n - 1) : 0.0f;
        s.gain = 1.0f - dec * 0.9f * t;   // decay lineal

        switch (p.style)
        {
            case Style::Vaiven:
            {
                // 0,1,2..K-1,K-2..0,1.. ; en el viaje de vuelta va en reversa
                const int period = std::max (1, 2 * (numSlices - 1));
                int k = i % period;
                if (k < numSlices) { s.slice = k; s.reversed = false; }
                else { s.slice = period - k; s.reversed = true; }
                s.gain = 1.0f - dec * 0.6f * t;
                break;
            }
            case Style::Stutter:
                s.slice = 0; s.reversed = false;
                break;
            case Style::ReverseEcho:
                s.slice = 0;
                s.reversed = (i % 2 == 1) && i > 0;
                if (i == 0) s.gain = 1.0f;
                break;
            case Style::ReverseSwell:
                s.slice = (numSlices - 1) - (i % numSlices);
                s.reversed = true;
                s.gain = 0.25f + 0.75f * t;  // sube: swell
                break;
            case Style::Shuffle:
                s.slice = (int) (lcg (rng) % (uint32_t) numSlices);
                s.reversed = (lcg (rng) % 5u) == 0u;
                break;
            case Style::GateChop:
                s.slice = i % numSlices;
                s.mute = (i % 2 == 1);
                break;
        }

        switch (p.pitchMode)
        {
            case PitchMode::Normal: s.semitones = 0.0; break;
            case PitchMode::Up: s.semitones = p.pitchAmount; break;
            case PitchMode::Down: s.semitones = -p.pitchAmount; break;
            case PitchMode::LadderUp: s.semitones = p.pitchAmount * (double) i / std::max (1, n - 1); break;
            case PitchMode::LadderDown: s.semitones = -p.pitchAmount * (double) i / std::max (1, n - 1); break;
            case PitchMode::Alternate: s.semitones = (i % 2) ? p.pitchAmount : 0.0; break;
            case PitchMode::Random:
            {
                static const int scale[] = { 0, 3, 5, 7, 10, 12, -5, -12 };
                s.semitones = (double) scale[lcg (rng) % 8u];
                break;
            }
        }
        steps.push_back (s);
    }
    return steps;
}

// Renderiza el chop completo. `src` es la zona elegida; el resultado dura numChops * stepLen.
inline Audio render (const Audio& src, const Params& p)
{
    Audio out;
    if (src.size() < 64 || p.bpm <= 0.0) return out;

    const double stepLen = (60.0 / p.bpm) * p.stepBeats * p.sampleRate;   // muestras por paso (fraccional)
    // limites de cada paso redondeados desde el origen: el largo total es exacto al BPM (sin deriva)
    auto startOf = [stepLen] (size_t i) { return (int) std::llround (stepLen * (double) i); };

    // Cantidad de rebanadas: tantas como pasos, máx 16 para que sigan siendo audibles
    const int numSlices = std::clamp (p.numChops, 1, 16);
    const double sliceSrc = (double) src.size() / (double) numSlices;

    // ReverseSwell usa la selección entera como una sola pieza en reversa
    const bool swell = (p.style == Style::ReverseSwell);

    const auto steps = buildPattern (p, swell ? 1 : numSlices);
    const int total = std::max (32, startOf (steps.size()));
    out.l.assign ((size_t) total, 0.0f);
    out.r.assign ((size_t) total, 0.0f);

    for (size_t si = 0; si < steps.size(); ++si)
    {
        const Step& st = steps[si];
        if (st.mute) continue;

        const int stepStart = startOf (si);
        const int stepSamples = std::max (1, startOf (si + 1) - stepStart);
        const int fade = std::max (1, std::min (stepSamples / 4, (int) (0.003 * p.sampleRate))); // ~3 ms

        const double rate = std::pow (2.0, st.semitones / 12.0);
        double a = swell ? 0.0 : st.slice * sliceSrc;
        double b = swell ? (double) src.size() : a + sliceSrc;
        const double len = b - a;

        // Cuántas muestras de salida dura el material: len / rate, limitado al paso
        const int avail = (int) std::min ((double) stepSamples, len / rate);
        // En swell la pieza entera se estira para llenar todo el paso con el pitch que sea
        const double localRate = swell ? len / (double) stepSamples : rate;
        const int outCount = swell ? stepSamples : avail;

        for (int n = 0; n < outCount; ++n)
        {
            const double off = (double) n * localRate;
            const double pos = st.reversed ? (b - 1.0 - off) : (a + off);
            float gl = readLinear (src.l, pos);
            float gr = readLinear (src.r, pos);

            float env = 1.0f;
            if (n < fade) env = (float) n / (float) fade;
            const int left = outCount - n;
            if (left < fade) env = std::min (env, (float) left / (float) fade);

            const size_t o = (size_t) stepStart + (size_t) n;
            if (o >= out.l.size()) break;
            out.l[o] += gl * env * st.gain;
            out.r[o] += gr * env * st.gain;
        }
    }

    // Normaliza a -1 dBFS si hace falta
    float peak = 0.0f;
    for (size_t i = 0; i < out.size(); ++i)
        peak = std::max ({ peak, std::abs (out.l[i]), std::abs (out.r[i]) });
    if (peak > 0.891f)
    {
        const float g = 0.891f / peak;
        for (size_t i = 0; i < out.size(); ++i) { out.l[i] *= g; out.r[i] *= g; }
    }
    return out;
}

// -------- Presets --------
struct Preset
{
    const char* name;
    Style style;
    PitchMode pitch;
    int chops;
    double stepBeats;
    double semis;
    float decay;
};

inline const std::vector<Preset>& presets()
{
    static const std::vector<Preset> p = {
        { "Vaiven Clasico 1/16",      Style::Vaiven,       PitchMode::Normal,     8, 0.25,  12.0, 0.3f },
        { "Vaiven Lento 1/8",         Style::Vaiven,       PitchMode::Normal,     8, 0.5,   12.0, 0.2f },
        { "Vaiven Pitcheado",         Style::Vaiven,       PitchMode::Alternate,  8, 0.25,  12.0, 0.3f },
        { "Stutter Trap 1/32",        Style::Stutter,      PitchMode::Normal,    16, 0.125, 12.0, 0.6f },
        { "Stutter Escalera Arriba",  Style::Stutter,      PitchMode::LadderUp,  12, 0.25,   7.0, 0.4f },
        { "Reverse Echo",             Style::ReverseEcho,  PitchMode::Normal,     6, 0.5,   12.0, 0.7f },
        { "Reverse Echo Octava",      Style::ReverseEcho,  PitchMode::Up,         6, 0.5,   12.0, 0.7f },
        { "Reverse Swell",            Style::ReverseSwell, PitchMode::Normal,     1, 4.0,   12.0, 0.0f },
        { "Reverse Swell 2 Compases", Style::ReverseSwell, PitchMode::Normal,     1, 8.0,   12.0, 0.0f },
        { "Shuffle Vocal",            Style::Shuffle,      PitchMode::Normal,    12, 0.25,  12.0, 0.2f },
        { "Shuffle Melodico",         Style::Shuffle,      PitchMode::Random,    12, 0.25,  12.0, 0.2f },
        { "Gate Chop 1/8",            Style::GateChop,     PitchMode::Normal,     8, 0.5,   12.0, 0.0f },
        { "Gate Chop Pitch Down",     Style::GateChop,     PitchMode::Down,      16, 0.25,  12.0, 0.3f },
        { "Escalera Cayendo",         Style::Vaiven,       PitchMode::LadderDown,12, 0.25,  12.0, 0.5f },
    };
    return p;
}

// Divisiones en negras: nombre + valor
struct Division { const char* name; double beats; };
inline const std::vector<Division>& divisions()
{
    static const std::vector<Division> d = {
        { "1/4", 1.0 }, { "1/8", 0.5 }, { "1/16", 0.25 }, { "1/32", 0.125 },
        { "1/8T", 1.0 / 3.0 }, { "1/16T", 1.0 / 6.0 }, { "1/2", 2.0 }, { "1 compas", 4.0 }, { "2 compases", 8.0 }
    };
    return d;
}
} // namespace vaiven
