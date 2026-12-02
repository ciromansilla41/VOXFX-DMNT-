#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <deque>
#include <memory>
#include "ChopEngine.h"

class VaivenProcessor : public juce::AudioProcessor
{
public:
    static constexpr int fftOrder = 11;
    static constexpr int fftSize = 1 << fftOrder;

    VaivenProcessor();
    ~VaivenProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Vaiven"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================
    juce::AudioProcessorValueTreeState apvts;

    // Captura: copia de los ultimos `seconds` segundos (stereo)
    std::shared_ptr<juce::AudioBuffer<float>> grabRecent (double seconds) const;
    double getCaptureSeconds() const;

    // Preview: el editor publica el chop renderizado, el audio thread lo reproduce
    void setPreviewBuffer (std::shared_ptr<juce::AudioBuffer<float>> buf);
    void setPreviewPlaying (bool shouldPlay, bool restart);
    std::atomic<bool> previewOn { false };
    std::atomic<bool> previewLoop { true };
    std::atomic<int> previewPosForUi { 0 };
    std::atomic<int> previewLenForUi { 0 };

    // Info del host
    std::atomic<double> hostBpm { 120.0 };

    // Espectro
    std::atomic<bool> fftReady { false };
    float fftOut[fftSize] {};

    void applyPreset (int index);
    void setParamPlain (const juce::String& id, float plainValue);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // ring buffer de captura (40 s)
    juce::AudioBuffer<float> ring;
    int ringSize = 0;
    std::atomic<int> ringWrite { 0 };
    int silentRun = 0;

    // FIFO para FFT
    float fifo[fftSize] {};
    int fifoIndex = 0;

    // preview
    juce::SpinLock previewLock;
    std::shared_ptr<juce::AudioBuffer<float>> previewPending;
    std::deque<std::shared_ptr<juce::AudioBuffer<float>>> retired;   // solo message thread
    std::atomic<int> previewVersion { 0 };
    std::atomic<bool> previewRestart { false };
    int localVersion = 0;
    int previewPos = 0;
    std::shared_ptr<juce::AudioBuffer<float>> audioPreview;          // solo audio thread

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VaivenProcessor)
};
