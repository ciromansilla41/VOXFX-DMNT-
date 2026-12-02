#pragma once
// Motor de cortes de voz: independiente de JUCE (solo std), para poder testearlo aparte.
//
// Idea: sobre la parte elegida hay "puntos" (inicio de silaba/palabra). En cada punto se INSERTA un
// corte en la grilla del BPM:
//   Tartamudeo : "E E E E ESTAMOS"  (repite el inicio del punto y despues sigue la palabra)
//   Eco final  : "ESTAMOS MOS MOS"  (la palabra y despues repite su final)
//   Reversa    : "<<ESTAMOS"        (una reversa que desemboca en la palabra)
// Vaiven / Shuffle / Gate trabajan sobre toda la seleccion (sin puntos).
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdint>

namespace vaiven
{
enum class Style
{
    Tartamudeo = 0,
    EcoFinal,
    Reversa,
    Vaiven,
    Shuffle,
    Gate
};

enum class PitchMode { Normal = 0, Up, Down, LadderUp, LadderDown, Alternate, Random };
enum class ReverseMode { Ninguna = 0, Alternadas, Ultima, Todas };

struct Params
{
    Style style = Style::Tartamudeo;
    PitchMode pitchMode = PitchMode::Normal;
    ReverseMode reverseMode = ReverseMode::Ninguna;
    int numChops = 4;               // repeticiones (o cortes para Vaiven/Shuffle/Gate), 1..16
    double stepBeats = 0.25;        // largo de cada repeticion en negras (0.25 = 1/16)
    double pitchAmount = 12.0;      // semitonos
    float decay = 0.3f;             // 0..1: cuanto baja el volumen a lo largo de las repeticiones
    int seed = 1;
    double bpm = 120.0;
    double sampleRate = 44100.0;
    bool edgePoint = true;          // corte tambien en el borde (inicio; en Eco final, el final)
};

struct Audio
{
    std::vector<float> l, r;
    size_t size() const { return l.size(); }
};

// El resultado va en dos pistas para poder aplicar FX solo a los cortes o solo a lo original.
struct RenderResult
{
    Audio lead;   // lo insertado (cortes)
    Audio main;   // la voz original
    size_t size() const { return lead.size(); }
};

//------------------------------------------------------------------------------
inline float readLinear (const std::vector<float>& v, double pos)
{
    if (pos < 0.0 || v.empty()) return 0.0f;
    const size_t i = (size_t) pos;
    if (i >= v.size()) return 0.0f;
    if (i + 1 >= v.size()) return v[i];
    const float f = (float) (pos - (double) i);
    return v[i] + (v[i + 1] - v[i]) * f;
}

inline uint32_t lcg (uint32_t& s) { s = s * 1664525u + 1013904223u; return s >> 8; }

inline double pitchFor (const Params& p, int i, int n, uint32_t& rng)
{
    const double t = n > 1 ? (double) i / (double) (n - 1) : 0.0;
    switch (p.pitchMode)
    {
        case PitchMode::Normal:     return 0.0;
        case PitchMode::Up:         return p.pitchAmount;
        case PitchMode::Down:       return -p.pitchAmount;
        case PitchMode::LadderUp:   return p.pitchAmount * t;
        case PitchMode::LadderDown: return -p.pitchAmount * t;
        case PitchMode::Alternate:  return (i % 2) ? p.pitchAmount : 0.0;
        case PitchMode::Random:
        {
            static const int scale[] = { 0, 3, 5, 7, 10, 12, -5, -12 };
            return (double) scale[lcg (rng) % 8u];
        }
    }
    return 0.0;
}

inline bool reversedFor (ReverseMode m, int i, int n)
{
    switch (m)
    {
        case ReverseMode::Ninguna:    return false;
        case ReverseMode::Alternadas: return (i % 2) == 1;
        case ReverseMode::Ultima:     return i == n - 1;
        case ReverseMode::Todas:      return true;
    }
    return false;
}

//------------------------------------------------------------------------------
// Estilos que trabajan sobre toda la seleccion (sin puntos)
inline Audio renderLegacy (const Audio& src, const Params& p)
{
    Audio out;
    if (src.size() < 64 || p.bpm <= 0.0) return out;

    const double stepLen = (60.0 / p.bpm) * p.stepBeats * p.sampleRate;
    auto startOf = [stepLen] (size_t i) { return (int) std::llround (stepLen * (double) i); };

    const int n = std::clamp (p.numChops, 1, 16);
    const int numSlices = n;
    const double sliceSrc = (double) src.size() / (double) numSlices;
    const float dec = std::clamp (p.decay, 0.0f, 1.0f);
    uint32_t rng = (uint32_t) p.seed * 2654435761u + 12345u;

    out.l.assign ((size_t) std::max (32, startOf ((size_t) n)), 0.0f);
    out.r = out.l;

    for (int i = 0; i < n; ++i)
    {
        const float t = n > 1 ? (float) i / (float) (n - 1) : 0.0f;
        int slice = 0; bool reversed = false; bool mute = false;
        float gain = 1.0f - dec * 0.9f * t;

        switch (p.style)
        {
            case Style::Shuffle:
                slice = (int) (lcg (rng) % (uint32_t) numSlices);
                reversed = (lcg (rng) % 5u) == 0u;
                break;
            case Style::Gate:
                slice = i % numSlices;
                mute = (i % 2 == 1);
                break;
            default: // Vaiven: 0,1,2..K-1,K-2..0 ; la vuelta va en reversa
            {
                const int period = std::max (1, 2 * (numSlices - 1));
                const int k = i % period;
                if (k < numSlices) { slice = k; reversed = false; }
                else { slice = period - k; reversed = true; }
                gain = 1.0f - dec * 0.6f * t;
                break;
            }
        }
        if (mute) continue;

        const double rate = std::pow (2.0, pitchFor (p, i, n, rng) / 12.0);
        const int stepStart = startOf ((size_t) i);
        const int stepSamples = std::max (1, startOf ((size_t) i + 1) - stepStart);
        const int fade = std::max (1, std::min (stepSamples / 4, (int) (0.003 * p.sampleRate)));

        const double a = slice * sliceSrc, b = a + sliceSrc;
        const int outCount = (int) std::min ((double) stepSamples, (b - a) / rate);

        for (int k = 0; k < outCount; ++k)
        {
            const double off = (double) k * rate;
            const double pos = reversed ? (b - 1.0 - off) : (a + off);
            float env = 1.0f;
            if (k < fade) env = (float) k / (float) fade;
            const int left = outCount - k;
            if (left < fade) env = std::min (env, (float) left / (float) fade);
            const size_t o = (size_t) stepStart + (size_t) k;
            if (o >= out.l.size()) break;
            out.l[o] += readLinear (src.l, pos) * env * gain;
            out.r[o] += readLinear (src.r, pos) * env * gain;
        }
    }
    return out;
}

//------------------------------------------------------------------------------
// Genera el corte de un punto y lo escribe en `out` (que ya tiene tamano) desde `outBase`.
inline void makeInsertion (const Audio& src, const Params& p, int point, int R, double stepLen,
                           Audio& out, int outBase, uint32_t& rng)
{
    const int N = (int) src.size();
    auto startOf = [stepLen] (int i) { return (int) std::llround (stepLen * (double) i); };
    const int T = startOf (R);
    const int fadeMax = std::max (1, (int) (0.003 * p.sampleRate));
    const float dec = std::clamp (p.decay, 0.0f, 1.0f);

    if (p.style == Style::Reversa)
    {
        // una sola reversa de largo R*paso que termina justo en el inicio del punto (swell hacia la palabra)
        std::vector<double> cum ((size_t) T + 1, 0.0);
        for (int n = 0; n < T; ++n)
        {
            const double t = T > 1 ? (double) n / (double) (T - 1) : 0.0;
            double semi = 0.0;
            switch (p.pitchMode)
            {
                case PitchMode::Up: semi = p.pitchAmount; break;
                case PitchMode::Down: semi = -p.pitchAmount; break;
                case PitchMode::LadderUp: semi = p.pitchAmount * t; break;
                case PitchMode::LadderDown: semi = -p.pitchAmount * t; break;
                default: break;
            }
            cum[(size_t) n + 1] = cum[(size_t) n] + std::pow (2.0, semi / 12.0);
        }
        const double total = cum[(size_t) T];
        const int fade = std::max (1, std::min (T / 4, fadeMax));

        for (int n = 0; n < T; ++n)
        {
            const double pos = (double) point + (total - cum[(size_t) n]) - 1.0;
            const double tt = (double) n / (double) T;
            float g = (float) (0.15 + 0.85 * std::pow (tt, 1.6));
            if (n < fade) g *= (float) n / (float) fade;
            const int left = T - n;
            if (left < fade) g *= (float) left / (float) fade;
            const size_t o = (size_t) (outBase + n);
            if (o >= out.l.size()) break;
            out.l[o] += readLinear (src.l, pos) * g;
            out.r[o] += readLinear (src.r, pos) * g;
        }
        return;
    }

    const bool eco = (p.style == Style::EcoFinal);
    const int avail = eco ? point : (N - point);

    for (int i = 0; i < R; ++i)
    {
        const int st = startOf (i);
        const int len = startOf (i + 1) - st;
        if (len <= 0) continue;

        const double rate = std::pow (2.0, pitchFor (p, i, R, rng) / 12.0);
        const double winSrc = (double) len * rate;
        const double win = std::min (winSrc, (double) avail);
        const int outCount = (int) std::min ((double) len, std::floor (win / rate));
        if (outCount <= 0) continue;

        const double w0 = eco ? (double) point - win : (double) point;
        const bool rev = reversedFor (p.reverseMode, i, R);
        const float t = R > 1 ? (float) i / (float) (R - 1) : 0.0f;
        const float g = 1.0f - dec * 0.9f * t;
        const int fade = std::max (1, std::min (outCount / 4, fadeMax));

        for (int n = 0; n < outCount; ++n)
        {
            const double off = (double) n * rate;
            const double pos = rev ? (w0 + win - 1.0 - off) : (w0 + off);
            float env = 1.0f;
            if (n < fade) env = (float) n / (float) fade;
            const int left = outCount - n;
            if (left < fade) env = std::min (env, (float) left / (float) fade);

            const size_t o = (size_t) (outBase + st + n);
            if (o >= out.l.size()) break;
            out.l[o] += readLinear (src.l, pos) * env * g;
            out.r[o] += readLinear (src.r, pos) * env * g;
        }
    }
}

// Cuanto agrega cada punto a la duracion (en muestras)
inline int insertionLength (const Params& p)
{
    const double stepLen = (60.0 / p.bpm) * p.stepBeats * p.sampleRate;
    return (int) std::llround (stepLen * (double) std::clamp (p.numChops, 1, 16));
}

// `points`: posiciones (en muestras, relativas al inicio de `src`) donde va un corte.
inline RenderResult renderPoints (const Audio& src, const Params& p, std::vector<int> points)
{
    RenderResult res;
    const int N = (int) src.size();
    if (N < 64 || p.bpm <= 0.0) return res;

    if (p.style == Style::Vaiven || p.style == Style::Shuffle || p.style == Style::Gate)
    {
        res.lead = renderLegacy (src, p);
        res.main.l.assign (res.lead.size(), 0.0f);
        res.main.r = res.main.l;
        return res;
    }

    const bool eco = (p.style == Style::EcoFinal);
    if (p.edgePoint) points.push_back (eco ? N : 0);
    for (auto& pt : points) pt = std::clamp (pt, 0, N);
    std::sort (points.begin(), points.end());
    points.erase (std::unique (points.begin(), points.end()), points.end());
    // sin audio detras (o delante) no hay nada que repetir
    points.erase (std::remove_if (points.begin(), points.end(),
                                  [&] (int v) { return eco ? v <= 0 : v >= N; }), points.end());

    const int R = std::clamp (p.numChops, 1, 16);
    const double stepLen = (60.0 / p.bpm) * p.stepBeats * p.sampleRate;
    const int T = (int) std::llround (stepLen * (double) R);
    const size_t total = (size_t) N + (size_t) T * points.size();

    res.lead.l.assign (total, 0.0f); res.lead.r = res.lead.l;
    res.main.l.assign (total, 0.0f); res.main.r = res.main.l;

    uint32_t rng = (uint32_t) p.seed * 2654435761u + 12345u;
    const int fade = std::max (1, (int) (0.0015 * p.sampleRate));
    size_t outPos = 0;

    auto copyMain = [&] (int a, int b, bool fadeIn, bool fadeOut)
    {
        for (int i = a; i < b; ++i)
        {
            float env = 1.0f;
            const int k = i - a;
            if (fadeIn && k < fade) env = (float) k / (float) fade;
            const int left = b - i;
            if (fadeOut && left <= fade) env = std::min (env, (float) left / (float) fade);
            res.main.l[outPos + (size_t) k] = src.l[(size_t) i] * env;
            res.main.r[outPos + (size_t) k] = src.r[(size_t) i] * env;
        }
    };

    int srcPos = 0;
    bool fadeInNext = false;
    for (int pt : points)
    {
        copyMain (srcPos, pt, fadeInNext, true);
        outPos += (size_t) (pt - srcPos);
        srcPos = pt;
        makeInsertion (src, p, pt, R, stepLen, res.lead, (int) outPos, rng);
        outPos += (size_t) T;
        fadeInNext = true;
    }
    copyMain (srcPos, N, fadeInNext, false);

    // limita a -1 dBFS (sobre la suma)
    float peak = 0.0f;
    for (size_t i = 0; i < total; ++i)
        peak = std::max (peak, std::abs (res.lead.l[i] + res.main.l[i]));
    for (size_t i = 0; i < total; ++i)
        peak = std::max (peak, std::abs (res.lead.r[i] + res.main.r[i]));
    if (peak > 0.891f)
    {
        const float g = 0.891f / peak;
        for (size_t i = 0; i < total; ++i)
        {
            res.lead.l[i] *= g; res.lead.r[i] *= g;
            res.main.l[i] *= g; res.main.r[i] *= g;
        }
    }
    return res;
}

//------------------------------------------------------------------------------
// Deteccion de inicios de silaba/palabra. Devuelve posiciones en muestras.
// sensitivity 0..1 (mas alto = mas marcadores).
inline std::vector<int> detectOnsets (const float* l, const float* r, int n, double sr, float sensitivity)
{
    std::vector<int> out;
    const int hop = std::max (1, (int) (0.005 * sr));
    const int win = std::max (hop * 2, (int) (0.020 * sr));
    if (n <= win) return out;
    const int frames = (n - win) / hop;
    if (frames < 16) return out;

    std::vector<float> env ((size_t) frames);
    for (int k = 0; k < frames; ++k)
    {
        double s = 0.0; int cnt = 0;
        for (int i = k * hop; i < k * hop + win; i += 2)
        {
            const double m = 0.5 * ((double) l[i] + (double) r[i]);
            s += m * m; ++cnt;
        }
        env[(size_t) k] = (float) (20.0 * std::log10 (std::sqrt (s / (double) std::max (1, cnt)) + 1e-6));
    }
    // suavizado de 3 puntos
    std::vector<float> sm = env;
    for (int k = 1; k + 1 < frames; ++k) sm[(size_t) k] = (env[(size_t) k - 1] + env[(size_t) k] + env[(size_t) k + 1]) / 3.0f;
    env = sm;

    float maxEnv = -200.0f;
    for (float v : env) maxEnv = std::max (maxEnv, v);

    std::vector<float> flux ((size_t) frames, 0.0f);
    for (int k = 4; k < frames; ++k) flux[(size_t) k] = std::max (0.0f, env[(size_t) k] - env[(size_t) k - 4]);

    double mean = 0.0, var = 0.0;
    for (float f : flux) mean += f;
    mean /= (double) frames;
    for (float f : flux) var += (f - mean) * (f - mean);
    const double sd = std::sqrt (var / (double) frames);

    const double kSd = 2.4 - 1.9 * (double) std::clamp (sensitivity, 0.0f, 1.0f);
    const float thr = (float) std::max (3.0, mean + kSd * sd);
    const int minDist = std::max (1, (int) (0.080 / 0.005));

    struct Cand { int k; float f; };
    std::vector<Cand> kept;
    for (int k = 4; k < frames - 4; ++k)
    {
        const float f = flux[(size_t) k];
        if (f < thr) continue;
        bool isMax = true;
        for (int j = std::max (0, k - 6); j <= std::min (frames - 1, k + 6) && isMax; ++j)
            if (flux[(size_t) j] > f || (flux[(size_t) j] == f && j < k)) isMax = false;
        if (! isMax) continue;
        if (env[(size_t) std::min (frames - 1, k + 4)] < maxEnv - 35.0f) continue;   // ruido de fondo

        if (! kept.empty() && k - kept.back().k < minDist)
        {
            if (f > kept.back().f) kept.back() = { k, f };
        }
        else kept.push_back ({ k, f });
    }

    for (auto& c : kept)
    {
        int kmin = c.k;
        for (int j = std::max (0, c.k - 8); j <= c.k; ++j)
            if (env[(size_t) j] < env[(size_t) kmin]) kmin = j;
        const int pos = std::max (0, kmin * hop + win / 2 - (int) (0.004 * sr));
        out.push_back (std::min (pos, n - 1));
    }
    return out;
}

//------------------------------------------------------------------------------
// FX: nombres (el orden importa: bit i del fxMask de los presets)
inline const char* const* fxIds()
{
    static const char* ids[8] = { "telefono", "saturacion", "chorus", "flanger", "phaser", "bitcrush", "reverb", "delay" };
    return ids;
}
inline const char* const* fxLabels()
{
    static const char* l[8] = { "TELEFONO", "SATURACION", "CHORUS", "FLANGER", "PHASER", "BITCRUSH", "REVERB", "DELAY" };
    return l;
}

// -------- Presets --------
struct Preset
{
    const char* name;
    Style style;
    PitchMode pitch;
    ReverseMode rev;
    int chops;
    double stepBeats;
    double semis;
    float decay;
    unsigned fxMask;     // bit i = fxIds()[i]
    int fxTarget;        // 0 todo, 1 solo cortes, 2 solo final
};

inline const std::vector<Preset>& presets()
{
    using S = Style; using P = PitchMode; using R = ReverseMode;
    static const std::vector<Preset> p = {
        // Tartamudeo: "E E E E ESTAMOS"
        { "E E E ESTAMOS  (1/16)",       S::Tartamudeo, P::Normal,     R::Ninguna,    4, 0.25,  12.0, 0.2f, 0,        0 },
        { "Tartamudeo rapido 1/32",      S::Tartamudeo, P::Normal,     R::Ninguna,    6, 0.125, 12.0, 0.3f, 0,        0 },
        { "Tartamudeo lento 1/8",        S::Tartamudeo, P::Normal,     R::Ninguna,    3, 0.5,   12.0, 0.2f, 0,        0 },
        { "Tartamudeo sube",             S::Tartamudeo, P::LadderUp,   R::Ninguna,    5, 0.25,   7.0, 0.1f, 0,        0 },
        { "Tartamudeo cae",              S::Tartamudeo, P::LadderDown, R::Ninguna,    5, 0.25,  12.0, 0.4f, 0,        0 },
        { "Tartamudeo octava arriba",    S::Tartamudeo, P::Up,         R::Ninguna,    4, 0.25,  12.0, 0.2f, 0,        0 },
        { "Tartamudeo alterno + reversa",S::Tartamudeo, P::Normal,     R::Alternadas, 6, 0.25,  12.0, 0.2f, 0,        0 },
        { "Tartamudeo ida y vuelta",     S::Tartamudeo, P::Alternate,  R::Alternadas, 6, 0.25,  12.0, 0.2f, 0,        0 },
        // Eco final: "ESTAMOS MOS MOS"
        { "Eco final MOS MOS MOS 1/8",   S::EcoFinal,   P::Normal,     R::Ninguna,    3, 0.5,   12.0, 0.4f, 0,        0 },
        { "Eco final rapido 1/16",       S::EcoFinal,   P::Normal,     R::Ninguna,    4, 0.25,  12.0, 0.5f, 0,        0 },
        { "Eco final cae de tono",       S::EcoFinal,   P::LadderDown, R::Ninguna,    4, 0.25,  12.0, 0.5f, 0,        0 },
        // Reversa que desemboca en la palabra
        { "Reversa corta (1 beat)",      S::Reversa,    P::Normal,     R::Ninguna,    4, 0.25,  12.0, 0.0f, 0,        0 },
        { "Reversa 1 compas",            S::Reversa,    P::Normal,     R::Ninguna,    4, 1.0,   12.0, 0.0f, 0,        0 },
        { "Reversa riser (sube de tono)",S::Reversa,    P::LadderUp,   R::Ninguna,    4, 1.0,   12.0, 0.0f, 0,        0 },
        // Con FX
        { "Tartamudeo + Telefono",       S::Tartamudeo, P::Normal,     R::Ninguna,    4, 0.25,  12.0, 0.2f, 1u << 0,  1 },
        { "Tartamudeo + Flanger",        S::Tartamudeo, P::Normal,     R::Ninguna,    4, 0.25,  12.0, 0.2f, 1u << 3,  1 },
        { "Reversa + Reverb",            S::Reversa,    P::Normal,     R::Ninguna,    4, 1.0,   12.0, 0.0f, 1u << 6,  1 },
        { "Eco final + Delay + Chorus",  S::EcoFinal,   P::Normal,     R::Ninguna,    3, 0.5,   12.0, 0.4f, (1u << 7) | (1u << 2), 1 },
        // Sobre toda la seleccion
        { "Vaiven clasico",              S::Vaiven,     P::Normal,     R::Ninguna,    8, 0.25,  12.0, 0.3f, 0,        0 },
        { "Shuffle vocal",               S::Shuffle,    P::Normal,     R::Ninguna,   12, 0.25,  12.0, 0.2f, 0,        0 },
        { "Shuffle melodico",            S::Shuffle,    P::Random,     R::Ninguna,   12, 0.25,  12.0, 0.2f, 0,        0 },
        { "Gate chop 1/8",               S::Gate,       P::Normal,     R::Ninguna,    8, 0.5,   12.0, 0.0f, 0,        0 },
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
