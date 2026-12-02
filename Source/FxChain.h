#pragma once
// FX finales, aplicados offline sobre el corte ya renderizado (preview y WAV suenan igual).
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <memory>
#include <functional>
#include "ChopEngine.h"

namespace vaiven
{
struct FxSettings
{
    bool on[8] {};
    float amt[8] { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f };
    int target = 0;           // 0 todo, 1 solo cortes, 2 solo final
    double bpm = 120.0;
    double sampleRate = 44100.0;

    bool any() const { for (bool b : on) if (b) return true; return false; }
    bool needsTail() const { return on[6] || on[7]; }   // reverb / delay
};

namespace fx
{
    inline void runBlocks (juce::AudioBuffer<float>& buf, const std::function<void (juce::dsp::AudioBlock<float>&)>& fn)
    {
        const int n = buf.getNumSamples();
        constexpr int block = 512;
        juce::dsp::AudioBlock<float> all (buf);
        for (int pos = 0; pos < n; pos += block)
        {
            auto sub = all.getSubBlock ((size_t) pos, (size_t) std::min (block, n - pos));
            fn (sub);
        }
    }

    // out = dry*(1-mix) + wet*mix
    inline void blend (juce::AudioBuffer<float>& wet, const juce::AudioBuffer<float>& dry, float mix)
    {
        for (int ch = 0; ch < wet.getNumChannels(); ++ch)
        {
            auto* w = wet.getWritePointer (ch);
            auto* d = dry.getReadPointer (ch);
            for (int i = 0; i < wet.getNumSamples(); ++i) w[i] = d[i] + (w[i] - d[i]) * mix;
        }
    }

    inline void telefono (juce::AudioBuffer<float>& b, double sr, float amt)
    {
        juce::AudioBuffer<float> dry; dry.makeCopyOf (b);
        juce::dsp::ProcessSpec spec { sr, 512u, 2u };
        juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> hp, lp;
        hp.state = juce::dsp::IIR::Coefficients<float>::makeHighPass (sr, 450.0f, 0.8f);
        lp.state = juce::dsp::IIR::Coefficients<float>::makeLowPass  (sr, 3300.0f, 0.8f);
        hp.prepare (spec); lp.prepare (spec);
        runBlocks (b, [&] (juce::dsp::AudioBlock<float>& blk)
        {
            juce::dsp::ProcessContextReplacing<float> ctx (blk);
            hp.process (ctx); lp.process (ctx);
        });
        for (int ch = 0; ch < b.getNumChannels(); ++ch)   // un poco de rugosidad + compensa el nivel perdido
        {
            auto* w = b.getWritePointer (ch);
            for (int i = 0; i < b.getNumSamples(); ++i) w[i] = std::tanh (w[i] * 2.2f) * 0.9f;
        }
        blend (b, dry, juce::jlimit (0.0f, 1.0f, amt * 1.25f));
    }

    inline void saturacion (juce::AudioBuffer<float>& b, float amt)
    {
        const float drive = 1.0f + amt * 14.0f;
        const float comp = 1.0f / std::sqrt (drive);
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
        {
            auto* w = b.getWritePointer (ch);
            for (int i = 0; i < b.getNumSamples(); ++i) w[i] = std::tanh (w[i] * drive) * (0.55f + 0.45f * comp);
        }
    }

    inline void bitcrush (juce::AudioBuffer<float>& b, float amt)
    {
        const float bits = 12.0f - amt * 8.0f;              // 12..4 bits
        const float levels = std::pow (2.0f, bits);
        const int hold = 1 + (int) (amt * 9.0f);            // 1..10 muestras
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
        {
            auto* w = b.getWritePointer (ch);
            float held = 0.0f;
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                if (i % hold == 0) held = std::round (w[i] * levels) / levels;
                w[i] = held;
            }
        }
    }

    inline void chorus (juce::AudioBuffer<float>& b, double sr, float amt, bool flanger)
    {
        juce::dsp::Chorus<float> c;
        c.prepare ({ sr, 512u, 2u });
        if (flanger) { c.setRate (0.25f); c.setDepth (0.85f); c.setCentreDelay (2.0f); c.setFeedback (0.65f); c.setMix (0.25f + 0.5f * amt); }
        else         { c.setRate (1.1f);  c.setDepth (0.4f);  c.setCentreDelay (8.0f); c.setFeedback (0.0f);  c.setMix (0.15f + 0.55f * amt); }
        runBlocks (b, [&] (juce::dsp::AudioBlock<float>& blk) { juce::dsp::ProcessContextReplacing<float> ctx (blk); c.process (ctx); });
    }

    inline void phaser (juce::AudioBuffer<float>& b, double sr, float amt)
    {
        juce::dsp::Phaser<float> ph;
        ph.prepare ({ sr, 512u, 2u });
        ph.setRate (0.45f); ph.setDepth (0.9f); ph.setCentreFrequency (900.0f); ph.setFeedback (0.6f);
        ph.setMix (0.2f + 0.7f * amt);
        runBlocks (b, [&] (juce::dsp::AudioBlock<float>& blk) { juce::dsp::ProcessContextReplacing<float> ctx (blk); ph.process (ctx); });
    }

    inline void delay (juce::AudioBuffer<float>& b, double sr, double bpm, float amt)
    {
        const int D = std::max (1, (int) std::llround (60.0 / std::max (20.0, bpm) * 0.75 * sr));   // 1/8 con puntillo
        const float fb = 0.42f, mix = 0.15f + 0.65f * amt;
        const int n = b.getNumSamples();
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
        {
            auto* w = b.getWritePointer (ch);
            std::vector<float> line ((size_t) n, 0.0f);
            for (int i = 0; i < n; ++i)
            {
                const float delayed = i >= D ? line[(size_t) (i - D)] : 0.0f;
                line[(size_t) i] = w[i] + fb * delayed;
                w[i] = w[i] + mix * delayed;
            }
        }
    }

    inline void reverb (juce::AudioBuffer<float>& b, double sr, float amt)
    {
        juce::dsp::Reverb rv;
        juce::dsp::Reverb::Parameters p;
        p.roomSize = 0.62f; p.damping = 0.5f; p.width = 1.0f; p.freezeMode = 0.0f;
        p.wetLevel = 0.08f + 0.42f * amt; p.dryLevel = 1.0f - 0.25f * amt;
        rv.setParameters (p);
        rv.prepare ({ sr, 512u, 2u });
        runBlocks (b, [&] (juce::dsp::AudioBlock<float>& blk) { juce::dsp::ProcessContextReplacing<float> ctx (blk); rv.process (ctx); });
    }
} // namespace fx

// Aplica en serie los FX activos
inline void applyFx (juce::AudioBuffer<float>& b, const FxSettings& s)
{
    if (b.getNumSamples() == 0) return;
    if (s.on[0]) fx::telefono (b, s.sampleRate, s.amt[0]);
    if (s.on[1]) fx::saturacion (b, s.amt[1]);
    if (s.on[5]) fx::bitcrush (b, s.amt[5]);
    if (s.on[2]) fx::chorus (b, s.sampleRate, s.amt[2], false);
    if (s.on[3]) fx::chorus (b, s.sampleRate, s.amt[3], true);
    if (s.on[4]) fx::phaser (b, s.sampleRate, s.amt[4]);
    if (s.on[7]) fx::delay (b, s.sampleRate, s.bpm, s.amt[7]);
    if (s.on[6]) fx::reverb (b, s.sampleRate, s.amt[6]);
}

// Arma el audio final desde las dos pistas (cortes + original) aplicando FX segun el objetivo.
inline std::shared_ptr<juce::AudioBuffer<float>> buildFinal (const RenderResult& r, const FxSettings& s)
{
    const int n = (int) r.size();
    if (n == 0) return nullptr;

    int tail = 0;
    if (s.any() && s.needsTail())
        tail = std::min ((int) (3.0 * s.sampleRate), (int) std::llround (60.0 / std::max (20.0, s.bpm) * 4.0 * s.sampleRate));
    const int total = n + tail;

    juce::AudioBuffer<float> lead (2, total), mainB (2, total);
    lead.clear(); mainB.clear();
    std::copy (r.lead.l.begin(), r.lead.l.end(), lead.getWritePointer (0));
    std::copy (r.lead.r.begin(), r.lead.r.end(), lead.getWritePointer (1));
    std::copy (r.main.l.begin(), r.main.l.end(), mainB.getWritePointer (0));
    std::copy (r.main.r.begin(), r.main.r.end(), mainB.getWritePointer (1));

    auto sum = [&] (juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b2)
    {
        for (int ch = 0; ch < 2; ++ch) a.addFrom (ch, 0, b2, ch, 0, total);
    };

    auto out = std::make_shared<juce::AudioBuffer<float>> (2, total);
    if (! s.any())
    {
        *out = lead; sum (*out, mainB);
    }
    else if (s.target == 1)      { applyFx (lead, s);  *out = lead; sum (*out, mainB); }
    else if (s.target == 2)      { applyFx (mainB, s); *out = lead; sum (*out, mainB); }
    else                         { *out = lead; sum (*out, mainB); applyFx (*out, s); }

    // nunca pasar de -1 dBFS
    const float peak = out->getMagnitude (0, total);
    if (peak > 0.891f) out->applyGain (0.891f / peak);
    return out;
}
} // namespace vaiven
