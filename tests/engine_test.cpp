#include "../Source/ChopEngine.h"
#include <cstdio>
#include <cassert>
using namespace vaiven;
int main()
{
    Audio src; const int N = 44100;
    for (int i = 0; i < N; ++i) { float v = std::sin (i * 0.05f) * (float) i / N; src.l.push_back (v); src.r.push_back (v); }
    int fails = 0;
    for (size_t pi = 0; pi < presets().size(); ++pi)
    {
        const auto& pr = presets()[pi];
        Params p; p.style = pr.style; p.pitchMode = pr.pitch; p.numChops = pr.chops;
        p.stepBeats = pr.stepBeats; p.pitchAmount = pr.semis; p.decay = pr.decay; p.bpm = 140;
        Audio o = render (src, p);
        double step = 60.0 / 140 * pr.stepBeats * 44100;
        size_t expect = (size_t) std::llround (step * std::max (1, pr.chops));
        float pk = 0; bool bad = false;
        for (size_t i = 0; i < o.size(); ++i) { pk = std::max (pk, std::abs (o.l[i])); if (!std::isfinite (o.l[i])) bad = true; }
        bool ok = o.size() == expect && !bad && pk > 0.0f && pk <= 0.9f;
        if (!ok) ++fails;
        printf ("%-26s len=%zu expect=%zu peak=%.3f %s\n", pr.name, o.size(), expect, pk, ok ? "OK" : "FAIL");
    }
    return fails;
}
