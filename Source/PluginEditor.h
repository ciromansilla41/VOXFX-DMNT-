#pragma once
#include "PluginProcessor.h"
#include <functional>
#include <vector>

namespace ui
{
    const juce::Colour bg       { 0xff0c0a13 };
    const juce::Colour panel    { 0xff151221 };
    const juce::Colour panel2   { 0xff1d1930 };
    const juce::Colour line     { 0xff2c2646 };
    const juce::Colour accent   { 0xff9b6cff };
    const juce::Colour accentHi { 0xffc4a6ff };
    const juce::Colour accentLo { 0xff4b2f93 };
    const juce::Colour text     { 0xffe9e4f7 };
    const juce::Colour dim      { 0xff8a82a8 };

    inline juce::Font font (float h, bool bold = false)
    {
        return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
    }
}

//==============================================================================
struct VaivenLookAndFeel : public juce::LookAndFeel_V4
{
    VaivenLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return ui::font (12.5f, true); }
    void drawComboBox (juce::Graphics&, int w, int h, bool isDown, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return ui::font (13.0f); }
    juce::Font getPopupMenuFont() override { return ui::font (13.0f); }
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
};

//==============================================================================
class SpectrumView : public juce::Component
{
public:
    explicit SpectrumView (VaivenProcessor& p);
    void tick();
    void paint (juce::Graphics&) override;
private:
    VaivenProcessor& proc;
    juce::dsp::FFT fft { VaivenProcessor::fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) VaivenProcessor::fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> data;
    static constexpr int numBands = 160;
    float bands[numBands] {};
};

//==============================================================================
class WaveView : public juce::Component
{
public:
    explicit WaveView (bool selectable);

    void setAudio (std::shared_ptr<juce::AudioBuffer<float>> a);
    void setHint (const juce::String& s) { hint = s; repaint(); }
    void setSampleRate (double sr) { sampleRate = sr; }
    void setBpm (double b) { bpm = b; }
    void setPlayhead (float norm);               // <0 = oculto
    bool hasSelection() const { return selEnd - selStart > 0.002; }
    double getSelStart() const { return selStart; }
    double getSelEnd() const { return selEnd; }
    void clearSelection() { selStart = selEnd = 0.0; repaint(); }

    std::function<void()> onSelectionChanged;    // mientras arrastra
    std::function<void()> onSelectionFinished;   // al soltar

    void paint (juce::Graphics&) override;
    void resized() override { rebuildPeaks(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

private:
    void rebuildPeaks();
    double xToNorm (int x) const { return juce::jlimit (0.0, 1.0, (double) x / (double) juce::jmax (1, getWidth())); }

    bool selectable;
    std::shared_ptr<juce::AudioBuffer<float>> audio;
    std::vector<std::pair<float, float>> peaks;
    float viewGain = 1.0f;
    double selStart = 0.0, selEnd = 0.0;
    enum class Drag { None, New, Left, Right, Move } drag = Drag::None;
    double dragAnchor = 0.0, moveOffset = 0.0;
    float playhead = -1.0f;
    juce::String hint;
    double sampleRate = 44100.0, bpm = 120.0;
};

//==============================================================================
class DragWavButton : public juce::Component
{
public:
    std::function<juce::File()> getFile;
    bool active = false;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { dragging = false; }
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
private:
    bool dragging = false, hover = false;
};

//==============================================================================
class VaivenEditor : public juce::AudioProcessorEditor,
                     private juce::Timer,
                     private juce::AudioProcessorValueTreeState::Listener
{
public:
    explicit VaivenEditor (VaivenProcessor&);
    ~VaivenEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void parameterChanged (const juce::String&, float) override { needsRender.store (true); }

    void toggleCapture();
    void renderNow();
    bool writeWav (const juce::File&) const;
    juce::File prepareDragFile();
    void saveWavAs();
    void stepPreset (int delta);

    VaivenProcessor& proc;
    VaivenLookAndFeel lnf;

    SpectrumView spectrum;
    WaveView sourceView { true };
    WaveView resultView { false };

    juce::ComboBox presetBox, styleBox, pitchBox, divisionBox, capLenBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, captureBtn { "CAPTURAR" },
                     listenBtn { "ESCUCHAR" }, loopBtn { "LOOP" }, saveBtn { "GUARDAR" }, diceBtn { "DADO" };
    juce::Slider chopsKnob, semisKnob, decayKnob;
    juce::Label bpmLabel;
    DragWavButton dragBtn;

    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<CA> styleAtt, pitchAtt, divAtt, capAtt;
    std::unique_ptr<SA> chopsAtt, semisAtt, decayAtt;

    struct Caption { juce::String text; juce::Rectangle<int> r; juce::Justification j; };
    std::vector<Caption> captions;

    bool frozen = false;
    int liveTick = 0;
    std::atomic<bool> needsRender { false };
    std::shared_ptr<juce::AudioBuffer<float>> frozenAudio, resultAudio;
    double frozenSampleRate = 44100.0;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String lastBpmText;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VaivenEditor)
};
