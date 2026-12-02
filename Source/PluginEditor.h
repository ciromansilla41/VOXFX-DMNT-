#pragma once
#include "PluginProcessor.h"
#include "FxChain.h"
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
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float sliderPos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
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
struct Marker
{
    double pos = 0.0;        // 0..1 sobre el ancho de la onda
    bool active = false;     // true = aca se inserta un corte
    bool manual = false;     // agregado a mano (clic derecho)
};

class WaveView : public juce::Component
{
public:
    explicit WaveView (bool selectable);

    void setAudio (std::shared_ptr<juce::AudioBuffer<float>> a);
    void setHint (const juce::String& s) { hint = s; repaint(); }
    void setInfo (const juce::String& s) { info = s; repaint(); }
    void setSampleRate (double sr) { sampleRate = sr; }
    void setBpm (double b) { bpm = b; }
    void setSnap (bool b) { snap = b; }
    void setPlayhead (float norm);               // <0 = oculto

    bool hasSelection() const { return selEnd - selStart > 0.002; }
    double getSelStart() const { return selStart; }
    double getSelEnd() const { return selEnd; }
    void clearSelection() { selStart = selEnd = 0.0; repaint(); }

    // marcadores de silaba
    void setAutoMarkers (const std::vector<double>& norm);   // conserva los manuales y los activos cercanos
    void clearMarkers() { markers.clear(); repaint(); }
    const std::vector<Marker>& getMarkers() const { return markers; }
    int countActiveInSelection() const;

    std::function<void()> onSelectionChanged;    // mientras arrastra
    std::function<void()> onSelectionFinished;   // al soltar
    std::function<void()> onMarkersChanged;      // se activo/desactivo/agrego/quito un marcador

    void paint (juce::Graphics&) override;
    void resized() override { rebuildPeaks(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

private:
    void rebuildPeaks();
    double xToNorm (int x) const { return juce::jlimit (0.0, 1.0, (double) x / (double) juce::jmax (1, getWidth())); }
    int findMarker (int x) const;
    double snapNorm (double x) const;
    void selectSegmentAt (double x);
    void deactivateAll() { for (auto& m : markers) m.active = false; }
    bool insideSelection (double pos) const { return hasSelection() && pos > selStart && pos < selEnd; }

    bool selectable;
    std::shared_ptr<juce::AudioBuffer<float>> audio;
    std::vector<std::pair<float, float>> peaks;
    float viewGain = 1.0f;
    std::vector<Marker> markers;
    double selStart = 0.0, selEnd = 0.0;
    enum class Drag { None, New, Left, Right, Move, MarkerClick } drag = Drag::None;
    double dragAnchor = 0.0, moveOffset = 0.0;
    int downX = 0, markerIdx = -1;
    bool moved = false, snap = true;
    float playhead = -1.0f;
    juce::String hint, info;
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
    void parameterChanged (const juce::String& id, float) override
    {
        if (id == "sens") needsMarkers.store (true);
        needsRender.store (true);
    }

    void toggleCapture();
    void refreshMarkers();
    void renderNow();
    void showTab (int tab);
    vaiven::FxSettings readFx() const;
    bool writeWav (const juce::File&) const;
    juce::File prepareDragFile();
    void saveWavAs();
    void stepPreset (int delta);

    VaivenProcessor& proc;
    VaivenLookAndFeel lnf;

    SpectrumView spectrum;
    WaveView sourceView { true };
    WaveView resultView { false };

    juce::ComboBox presetBox, styleBox, divisionBox, pitchBox, reverseBox, capLenBox, fxTargetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, captureBtn { "CAPTURAR" },
                     listenBtn { "ESCUCHAR" }, loopBtn { "LOOP" }, saveBtn { "GUARDAR" }, diceBtn { "DADO" },
                     tabCutsBtn { "CORTES" }, tabFxBtn { "FX" },
                     edgeBtn { "EN BORDE" }, snapBtn { "IMAN" };
    juce::Slider chopsKnob, semisKnob, decayKnob, sensKnob;
    juce::TextButton fxBtn[8];
    juce::Slider fxSlider[8];
    juce::Label bpmLabel;
    DragWavButton dragBtn;

    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<CA> styleAtt, divAtt, pitchAtt, revAtt, capAtt, fxTargetAtt;
    std::unique_ptr<SA> chopsAtt, semisAtt, decayAtt, sensAtt, fxAmtAtt[8];
    std::unique_ptr<BA> edgeAtt, snapAtt, fxOnAtt[8];

    struct Caption { juce::String text; juce::Rectangle<int> r; juce::Justification j; int panel; };
    std::vector<Caption> captions;
    std::vector<juce::Component*> cutsPanel, fxPanel;
    int currentTab = 0;

    bool frozen = false;
    int liveTick = 0;
    std::atomic<bool> needsRender { false }, needsMarkers { false };
    std::shared_ptr<juce::AudioBuffer<float>> frozenAudio, resultAudio;
    double frozenSampleRate = 44100.0;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String lastBpmText;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VaivenEditor)
};
