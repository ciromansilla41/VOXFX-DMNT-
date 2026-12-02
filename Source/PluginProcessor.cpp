#include "PluginProcessor.h"
#include "PluginEditor.h"

static const double kCaptureSeconds[] = { 4.0, 8.0, 16.0, 30.0 };

juce::AudioProcessorValueTreeState::ParameterLayout VaivenProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "style", 2 }, "Estilo",
        StringArray { "Tartamudeo", "Eco final", "Reversa", "Vaiven", "Shuffle", "Gate" }, 0));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "pitchMode", 1 }, "Pitch",
        StringArray { "Normal", "Arriba", "Abajo", "Escalera arriba", "Escalera abajo", "Alternado", "Aleatorio" }, 0));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "reverseMode", 1 }, "Reversa",
        StringArray { "Ninguna", "Alternadas", "Ultima", "Todas" }, 0));

    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "chops", 2 }, "Repeticiones", 1, 16, 4));

    StringArray divNames;
    for (auto& d : vaiven::divisions()) divNames.add (d.name);
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "division", 1 }, "Largo del corte", divNames, 2));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "semis", 1 }, "Semitonos",
        NormalisableRange<float> (1.0f, 24.0f, 1.0f), 12.0f));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "decay", 1 }, "Rampa de volumen",
        NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.2f));

    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "seed", 1 }, "Semilla", 1, 999, 1));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "capLen", 1 }, "Captura",
        StringArray { "4 s", "8 s", "16 s", "30 s" }, 1));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "sens", 1 }, "Sensibilidad marcadores",
        NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.55f));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "snap", 1 }, "Iman a marcadores", true));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "edge", 1 }, "Corte en el borde", true));

    // FX finales
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "fxTarget", 1 }, "FX aplican a",
        StringArray { "Todo", "Solo los cortes", "Solo la voz original" }, 1));
    for (int i = 0; i < 8; ++i)
    {
        const String id (vaiven::fxIds()[i]), label (vaiven::fxLabels()[i]);
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { "fx_" + id + "_on", 1 }, label, false));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "fx_" + id + "_amt", 1 }, label + " cantidad",
            NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f));
    }
    return layout;
}

VaivenProcessor::VaivenProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VAIVEN", createLayout())
{
}

bool VaivenProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo();
}

void VaivenProcessor::prepareToPlay (double sampleRate, int)
{
    ringSize = (int) (sampleRate * 40.0);
    ring.setSize (2, ringSize);
    ring.clear();
    ringWrite.store (0);
    silentRun = 0;
    fifoIndex = 0;
}

double VaivenProcessor::getCaptureSeconds() const
{
    const int idx = juce::jlimit (0, 3, (int) apvts.getRawParameterValue ("capLen")->load());
    return kCaptureSeconds[idx];
}

void VaivenProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int ns = buffer.getNumSamples();
    const int nCh = buffer.getNumChannels();
    const double sr = getSampleRate();

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, ns);

    if (nCh < 2 || ringSize <= 0)
        return;

    // BPM del proyecto
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm())
                if (*bpm > 20.0 && *bpm < 400.0)
                    hostBpm.store (*bpm);

    // ---- captura al ring buffer (si hay audio; con silencio largo se congela para no perder la cancion)
    const float* inL = buffer.getReadPointer (0);
    const float* inR = buffer.getReadPointer (1);

    const float peak = juce::jmax (buffer.getMagnitude (0, 0, ns), buffer.getMagnitude (1, 0, ns));
    if (peak > 0.0001f) silentRun = 0; else silentRun += ns;

    if (silentRun < (int) (1.5 * sr))
    {
        int w = ringWrite.load();
        float* rL = ring.getWritePointer (0);
        float* rR = ring.getWritePointer (1);
        for (int s = 0; s < ns; ++s)
        {
            rL[w] = inL[s];
            rR[w] = inR[s];
            if (++w >= ringSize) w = 0;
        }
        ringWrite.store (w);
    }

    // ---- espectro (mono)
    for (int s = 0; s < ns; ++s)
    {
        fifo[fifoIndex++] = 0.5f * (inL[s] + inR[s]);
        if (fifoIndex >= fftSize)
        {
            if (! fftReady.load())
            {
                std::copy (fifo, fifo + fftSize, fftOut);
                fftReady.store (true);
            }
            fifoIndex = 0;
        }
    }

    // ---- preview
    if (previewVersion.load() != localVersion)
    {
        const juce::SpinLock::ScopedTryLockType lk (previewLock);
        if (lk.isLocked())
        {
            audioPreview = previewPending;
            localVersion = previewVersion.load();
            previewPos = 0;
        }
    }
    if (previewRestart.exchange (false))
        previewPos = 0;

    if (previewOn.load() && audioPreview != nullptr && audioPreview->getNumSamples() > 0)
    {
        const int len = audioPreview->getNumSamples();
        const float* pL = audioPreview->getReadPointer (0);
        const float* pR = audioPreview->getReadPointer (audioPreview->getNumChannels() > 1 ? 1 : 0);
        float* oL = buffer.getWritePointer (0);
        float* oR = buffer.getWritePointer (1);
        const bool loop = previewLoop.load();
        bool playing = true;

        for (int s = 0; s < ns; ++s)
        {
            if (playing && previewPos >= len)
            {
                if (loop) previewPos = 0;
                else { playing = false; previewOn.store (false); }
            }
            if (playing) { oL[s] = pL[previewPos]; oR[s] = pR[previewPos]; ++previewPos; }
            else         { oL[s] = 0.0f; oR[s] = 0.0f; }
        }
        previewPosForUi.store (previewPos);
        previewLenForUi.store (len);
    }
}

std::shared_ptr<juce::AudioBuffer<float>> VaivenProcessor::grabRecent (double seconds) const
{
    if (ringSize <= 0) return nullptr;
    const double sr = getSampleRate();
    const int n = juce::jlimit (1, ringSize - (int) (sr * 2.0), (int) (seconds * sr));
    auto out = std::make_shared<juce::AudioBuffer<float>> (2, n);

    const int w = ringWrite.load();
    int idx = w - n; if (idx < 0) idx += ringSize;
    for (int ch = 0; ch < 2; ++ch)
    {
        const float* src = ring.getReadPointer (ch);
        float* dst = out->getWritePointer (ch);
        int i = idx;
        for (int s = 0; s < n; ++s)
        {
            dst[s] = src[i];
            if (++i >= ringSize) i = 0;
        }
    }
    return out;
}

void VaivenProcessor::setPreviewBuffer (std::shared_ptr<juce::AudioBuffer<float>> buf)
{
    {
        const juce::SpinLock::ScopedLockType lk (previewLock);
        if (previewPending != nullptr)
        {
            retired.push_back (previewPending);          // el audio thread puede seguir usandolo: lo liberamos aca, no alla
            while (retired.size() > 4) retired.pop_front();
        }
        previewPending = std::move (buf);
        previewVersion.fetch_add (1);
    }
}

void VaivenProcessor::setPreviewPlaying (bool shouldPlay, bool restart)
{
    if (restart) previewRestart.store (true);
    previewOn.store (shouldPlay);
}

void VaivenProcessor::setParamPlain (const juce::String& id, float plainValue)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (plainValue));
}

void VaivenProcessor::applyPreset (int index)
{
    const auto& all = vaiven::presets();
    if (index < 0 || index >= (int) all.size()) return;
    const auto& pr = all[(size_t) index];

    int divIdx = 2; double best = 1e9;
    const auto& divs = vaiven::divisions();
    for (size_t i = 0; i < divs.size(); ++i)
    {
        const double d = std::abs (divs[i].beats - pr.stepBeats);
        if (d < best) { best = d; divIdx = (int) i; }
    }

    setParamPlain ("style", (float) (int) pr.style);
    setParamPlain ("pitchMode", (float) (int) pr.pitch);
    setParamPlain ("reverseMode", (float) (int) pr.rev);
    setParamPlain ("chops", (float) pr.chops);
    setParamPlain ("division", (float) divIdx);
    setParamPlain ("semis", (float) pr.semis);
    setParamPlain ("decay", pr.decay);
    setParamPlain ("fxTarget", (float) pr.fxTarget);
    for (int i = 0; i < 8; ++i)
        setParamPlain ("fx_" + juce::String (vaiven::fxIds()[i]) + "_on", (pr.fxMask >> i) & 1u ? 1.0f : 0.0f);
}

juce::AudioProcessorEditor* VaivenProcessor::createEditor()
{
    return new VaivenEditor (*this);
}

void VaivenProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void VaivenProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VaivenProcessor();
}
