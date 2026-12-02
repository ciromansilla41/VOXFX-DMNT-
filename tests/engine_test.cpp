#include "../Source/ChopEngine.h"
#include <cstdio>
#include <numeric>
using namespace vaiven;

static int fails = 0;
#define CHECK(c, msg) do { bool ok_ = (c); printf ("%-62s %s\n", msg, ok_ ? "OK" : "FAIL"); if (! ok_) ++fails; } while (0)

// correlacion normalizada
static double ncorr (const std::vector<float>& a, size_t ao, const std::vector<float>& b, size_t bo, size_t n)
{
    double sab = 0, saa = 0, sbb = 0;
    for (size_t i = 0; i < n; ++i) { double x = a[ao + i], y = b[bo + i]; sab += x * y; saa += x * x; sbb += y * y; }
    return sab / (std::sqrt (saa * sbb) + 1e-12);
}

static int gridStart (double sr, double beats, double bpm, int i) { return (int) std::llround ((60.0 / bpm) * beats * sr * (double) i); }

int main()
{
    const double sr = 44100.0;
    // "voz": una silaba cada 0.5 s con ataque marcado, tono distinto por silaba
    Audio voice; const int N = (int) (4.0 * sr);
    voice.l.resize ((size_t) N); voice.r.resize ((size_t) N);
    double ph = 0;
    for (int i = 0; i < N; ++i)
    {
        const double t = i / sr, tin = std::fmod (t, 0.5);
        const int syl = (int) (t / 0.5);
        const double env = std::min (1.0, tin / 0.015) * std::exp (-tin * 3.0);
        ph += (150.0 + 40.0 * syl) / sr * 6.283185307;
        float v = 0; for (int h = 1; h <= 6; ++h) v += (float) std::sin (ph * h) / (float) h;
        voice.l[(size_t) i] = voice.r[(size_t) i] = 0.5f * (float) env * v;
    }

    // ---- deteccion de silabas
    auto on = detectOnsets (voice.l.data(), voice.r.data(), N, sr, 0.5f);
    printf ("   onsets detectados: %zu ->", on.size());
    for (int o : on) printf (" %.3f", o / sr);
    printf ("\n");
    int near = 0;
    for (int k = 1; k < 8; ++k)
        for (int o : on) if (std::abs (o / sr - k * 0.5) < 0.04) { ++near; break; }
    CHECK (near >= 6, "detecta >=6 de 7 inicios de silaba (tol 40 ms)");
    auto lo = detectOnsets (voice.l.data(), voice.r.data(), N, sr, 0.0f);
    auto hi = detectOnsets (voice.l.data(), voice.r.data(), N, sr, 1.0f);
    CHECK (hi.size() >= lo.size(), "mas sensibilidad => igual o mas marcadores");

    // ---- seleccion: de 0.5 s a 2.5 s, puntos en silabas 1,2,3 (relativos a la seleccion)
    const int s0 = (int) (0.5 * sr), s1 = (int) (2.5 * sr);
    Audio sel; sel.l.assign (voice.l.begin() + s0, voice.l.begin() + s1); sel.r = sel.l;
    const int S = (int) sel.size();
    std::vector<int> pts = { (int) (0.5 * sr), (int) (1.0 * sr) };

    Params p; p.bpm = 120.0; p.sampleRate = sr;

    // ---- todos los presets: largo exacto y sin NaN
    for (const auto& pr : presets())
    {
        p.style = pr.style; p.pitchMode = pr.pitch; p.reverseMode = pr.rev; p.numChops = pr.chops;
        p.stepBeats = pr.stepBeats; p.pitchAmount = pr.semis; p.decay = pr.decay; p.edgePoint = true;
        auto res = renderPoints (sel, p, pts);

        const bool legacy = pr.style == Style::Vaiven || pr.style == Style::Shuffle || pr.style == Style::Gate;
        size_t expect;
        if (legacy) expect = (size_t) std::llround ((60.0 / 120.0) * pr.stepBeats * sr * std::clamp (pr.chops, 1, 16));
        else        expect = (size_t) S + (size_t) insertionLength (p) * 3;   // 2 puntos + borde
        float pk = 0; bool bad = false;
        for (size_t i = 0; i < res.size(); ++i)
        {
            const float v = res.lead.l[i] + res.main.l[i];
            if (! std::isfinite (v)) bad = true;
            pk = std::max (pk, std::abs (v));
        }
        bool ok = res.size() == expect && ! bad && pk > 0.0f && pk <= 0.9f;
        printf ("%-34s len=%zu expect=%zu peak=%.3f %s\n", pr.name, res.size(), expect, pk, ok ? "OK" : "FAIL");
        if (! ok) ++fails;
    }

    // ---- Tartamudeo "E E E E ESTAMOS": las repeticiones son copias del inicio del punto
    p = Params(); p.bpm = 120.0; p.sampleRate = sr; p.style = Style::Tartamudeo; p.numChops = 4; p.stepBeats = 0.25; p.decay = 0.0f;
    {
        auto res = renderPoints (sel, p, {});             // solo borde (punto 0)
        const int step = gridStart (sr, 0.25, 120.0, 1), T = gridStart (sr, 0.25, 120.0, 4);
        CHECK ((int) res.size() == S + T, "tartamudeo: largo = seleccion + 4 repeticiones");
        const size_t n = (size_t) (step - 200);
        CHECK (ncorr (res.lead.l, 100, sel.l, 100, n) > 0.999, "1ra repeticion == inicio de la palabra");
        CHECK (ncorr (res.lead.l, (size_t) step + 100, sel.l, 100, n) > 0.999, "2da repeticion == inicio de la palabra");
        CHECK (ncorr (res.lead.l, (size_t) gridStart (sr, 0.25, 120.0, 3) + 100, sel.l, 100, n) > 0.999, "4ta repeticion == inicio de la palabra");
        CHECK (ncorr (res.main.l, (size_t) T + 200, sel.l, 200, (size_t) S - 400) > 0.9999, "despues del tartamudeo sigue la palabra completa");
        // no hay solapamiento: en la zona del lead la pista main esta en silencio y viceversa
        double eMain = 0; for (int i = 0; i < T; ++i) eMain += std::abs (res.main.l[(size_t) i]);
        double eLead = 0; for (int i = T; i < (int) res.size(); ++i) eLead += std::abs (res.lead.l[(size_t) i]);
        CHECK (eMain == 0.0 && eLead == 0.0, "cortes y original no se pisan (para FX por separado)");
    }
    // reversa en repeticiones alternas
    p.reverseMode = ReverseMode::Alternadas;
    {
        auto res = renderPoints (sel, p, {});
        const int step = (int) std::llround (0.125 * sr);
        // la 2da repeticion es la 1ra dada vuelta
        std::vector<float> a (res.lead.l.begin() + 100, res.lead.l.begin() + step - 100);
        std::vector<float> b (res.lead.l.begin() + step + 100, res.lead.l.begin() + 2 * step - 100);
        std::reverse (b.begin(), b.end());
        CHECK (ncorr (a, 0, b, 0, std::min (a.size(), b.size())) > 0.99, "reversa alternada: la 2da repeticion es la 1ra al reves");
    }
    // pitch: octava arriba => la repeticion dura la mitad de material
    p.reverseMode = ReverseMode::Ninguna; p.pitchMode = PitchMode::Up; p.pitchAmount = 12.0;
    {
        auto res = renderPoints (sel, p, {});
        const int step = (int) std::llround (0.125 * sr);
        // a 2x, la muestra n del corte == muestra 2n del original
        std::vector<float> dec; for (int n = 200; n < step / 2 - 200; ++n) dec.push_back (sel.l[(size_t) (2 * n)]);
        CHECK (ncorr (res.lead.l, 200, dec, 0, dec.size()) > 0.99, "pitch +12: lee al doble de velocidad");
        double e1 = 0; for (int i = 0; i < step; ++i) e1 += std::abs (res.lead.l[(size_t) i]);
        CHECK (e1 > 0, "pitch +12: hay audio");
    }
    // eco final: la palabra y despues repite su final
    p.pitchMode = PitchMode::Normal; p.style = Style::EcoFinal; p.numChops = 3; p.stepBeats = 0.25;
    {
        auto res = renderPoints (sel, p, {});
        const int step = gridStart (sr, 0.25, 120.0, 1), T = gridStart (sr, 0.25, 120.0, 3);
        CHECK ((int) res.size() == S + T, "eco final: largo = seleccion + repeticiones");
        CHECK (ncorr (res.main.l, 100, sel.l, 100, (size_t) S - 200) > 0.9999, "eco final: primero la palabra completa");
        CHECK (ncorr (res.lead.l, (size_t) S + 100, sel.l, (size_t) S - step + 100, (size_t) step - 200) > 0.999, "eco final: repite el final de la palabra");
    }
    // reversa: lo insertado es el inicio dado vuelta, termina en la palabra
    p.style = Style::Reversa; p.numChops = 4; p.stepBeats = 0.25; p.decay = 0.0f;
    {
        auto res = renderPoints (sel, p, {});
        const int T = gridStart (sr, 0.25, 120.0, 4);
        std::vector<float> rv (res.lead.l.begin(), res.lead.l.begin() + T);
        std::reverse (rv.begin(), rv.end());
        // sacar la envolvente de swell para comparar forma
        for (int n = 0; n < T; ++n)
        {
            const double tt = (double) (T - 1 - n) / T;
            rv[(size_t) n] /= (float) (0.15 + 0.85 * std::pow (tt, 1.6));
        }
        CHECK (ncorr (rv, 2000, sel.l, 2000, (size_t) T - 6000) > 0.99, "reversa: es el inicio de la palabra dado vuelta");
    }
    // sin puntos y sin borde => devuelve el original tal cual
    p.style = Style::Tartamudeo; p.edgePoint = false;
    {
        auto res = renderPoints (sel, p, {});
        CHECK ((int) res.size() == S && ncorr (res.main.l, 0, sel.l, 0, (size_t) S) > 0.99999, "sin puntos: queda el original intacto");
    }

    printf ("\nfallas: %d\n", fails);
    return fails;
}
