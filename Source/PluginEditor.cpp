#include "PluginEditor.h"

using namespace juce;

//==============================================================================
// LookAndFeel
//==============================================================================
VaivenLookAndFeel::VaivenLookAndFeel()
{
    setColour (ResizableWindow::backgroundColourId, ui::bg);
    setColour (ComboBox::backgroundColourId, ui::panel2);
    setColour (ComboBox::textColourId, ui::text);
    setColour (ComboBox::outlineColourId, ui::line);
    setColour (ComboBox::arrowColourId, ui::accentHi);
    setColour (PopupMenu::backgroundColourId, ui::panel);
    setColour (PopupMenu::textColourId, ui::text);
    setColour (PopupMenu::highlightedBackgroundColourId, ui::accentLo);
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (TextButton::textColourOffId, ui::text);
    setColour (TextButton::textColourOnId, Colours::white);
    setColour (Slider::textBoxTextColourId, ui::text);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Label::textColourId, ui::text);
}

void VaivenLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                          float startAngle, float endAngle, Slider&)
{
    auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);

    Path track;
    track.addCentredArc (c.x, c.y, r - 2.0f, r - 2.0f, 0.0f, startAngle, endAngle, true);
    g.setColour (ui::line);
    g.strokePath (track, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));

    Path val;
    val.addCentredArc (c.x, c.y, r - 2.0f, r - 2.0f, 0.0f, startAngle, angle, true);
    g.setColour (ui::accent);
    g.strokePath (val, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));

    const float kr = r - 9.0f;
    g.setGradientFill (ColourGradient (ui::panel2.brighter (0.15f), c.x, c.y - kr, ui::panel, c.x, c.y + kr, false));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
    g.setColour (ui::line);
    g.drawEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f, 1.0f);

    Path p;
    p.addRoundedRectangle (-1.5f, -kr + 3.0f, 3.0f, kr * 0.5f, 1.5f);
    p.applyTransform (AffineTransform::rotation (angle).translated (c.x, c.y));
    g.setColour (ui::accentHi);
    g.fillPath (p);
}

void VaivenLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    Colour fill = on ? ui::accentLo : ui::panel2;
    if (highlighted) fill = fill.brighter (0.12f);
    if (down) fill = fill.brighter (0.2f);
    g.setColour (fill);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (on ? ui::accent : ui::line);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
}

void VaivenLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    auto r = Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
    g.setColour (ui::panel2);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (box.hasKeyboardFocus (true) ? ui::accent : ui::line);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);

    Path arrow;
    const float cx = (float) w - 15.0f, cy = (float) h * 0.5f;
    arrow.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
    g.setColour (ui::accentHi);
    g.fillPath (arrow);
}

void VaivenLookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    label.setBounds (8, 1, box.getWidth() - 28, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}

//==============================================================================
// Espectro en tiempo real
//==============================================================================
SpectrumView::SpectrumView (VaivenProcessor& p) : proc (p)
{
    data.assign ((size_t) VaivenProcessor::fftSize * 2, 0.0f);
}

void SpectrumView::tick()
{
    if (! proc.fftReady.exchange (false))
        return;

    constexpr int N = VaivenProcessor::fftSize;
    std::copy (proc.fftOut, proc.fftOut + N, data.begin());
    std::fill (data.begin() + N, data.end(), 0.0f);
    window.multiplyWithWindowingTable (data.data(), (size_t) N);
    fft.performFrequencyOnlyForwardTransform (data.data());

    const double sr = jmax (8000.0, proc.getSampleRate());
    const double fMin = 30.0, fMax = jmin (18000.0, sr * 0.49);

    for (int b = 0; b < numBands; ++b)
    {
        const double f0 = fMin * std::pow (fMax / fMin, (double) b / numBands);
        const double f1 = fMin * std::pow (fMax / fMin, (double) (b + 1) / numBands);
        int k0 = (int) std::floor (f0 / sr * N);
        int k1 = (int) std::ceil  (f1 / sr * N);
        k0 = jlimit (1, N / 2 - 1, k0);
        k1 = jlimit (k0 + 1, N / 2, k1);

        float m = 0.0f;
        for (int k = k0; k < k1; ++k) m = jmax (m, data[(size_t) k]);

        const float db = Decibels::gainToDecibels (m / (N * 0.25f), -100.0f);
        // pequena inclinacion (+3 dB/oct aprox) para que los agudos se vean
        const float tilt = (float) (3.0 * std::log2 (f0 / 1000.0));
        const float v = jmap (jlimit (-85.0f, -5.0f, db + tilt), -85.0f, -5.0f, 0.0f, 1.0f);

        bands[b] = v > bands[b] ? v : bands[b] * 0.85f + v * 0.15f;
    }
    repaint();
}

void SpectrumView::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (ui::panel);
    g.fillRoundedRectangle (r, 8.0f);

    auto area = r.reduced (10.0f, 8.0f);
    area.removeFromBottom (12.0f);

    // grilla
    g.setColour (ui::line.withAlpha (0.55f));
    for (double f : { 100.0, 1000.0, 10000.0 })
    {
        const float x = area.getX() + area.getWidth() * (float) (std::log (f / 30.0) / std::log (18000.0 / 30.0));
        g.drawVerticalLine ((int) x, area.getY(), area.getBottom());
    }
    g.setColour (ui::dim);
    g.setFont (ui::font (10.0f));
    for (auto [f, label] : { std::pair<double, const char*> { 100.0, "100" }, { 1000.0, "1k" }, { 10000.0, "10k" } })
    {
        const float x = area.getX() + area.getWidth() * (float) (std::log (f / 30.0) / std::log (18000.0 / 30.0));
        g.drawText (label, Rectangle<float> (x + 3.0f, area.getBottom(), 36.0f, 12.0f), Justification::left);
    }

    Path p;
    p.startNewSubPath (area.getX(), area.getBottom());
    for (int b = 0; b < numBands; ++b)
    {
        const float x = area.getX() + area.getWidth() * (b + 0.5f) / numBands;
        p.lineTo (x, area.getBottom() - bands[b] * area.getHeight());
    }
    p.lineTo (area.getRight(), area.getBottom());
    p.closeSubPath();

    g.setGradientFill (ColourGradient (ui::accent.withAlpha (0.85f), 0.0f, area.getY(),
                                       ui::accentLo.withAlpha (0.10f), 0.0f, area.getBottom(), false));
    g.fillPath (p);
    g.setColour (ui::accentHi.withAlpha (0.9f));
    g.strokePath (p, PathStrokeType (1.2f));

    g.setColour (ui::dim);
    g.setFont (ui::font (10.5f, true));
    g.drawText ("ESPECTRO EN VIVO", r.reduced (12.0f, 6.0f), Justification::topRight);
}

//==============================================================================
// Onda
//==============================================================================
WaveView::WaveView (bool sel) : selectable (sel) {}

void WaveView::setAudio (std::shared_ptr<AudioBuffer<float>> a)
{
    audio = std::move (a);
    rebuildPeaks();
    repaint();
}

void WaveView::setPlayhead (float norm)
{
    if (norm != playhead) { playhead = norm; repaint(); }
}

void WaveView::rebuildPeaks()
{
    peaks.clear();
    const int W = getWidth();
    if (audio == nullptr || W <= 0 || audio->getNumSamples() == 0) return;

    const int n = audio->getNumSamples();
    const int nCh = audio->getNumChannels();
    peaks.resize ((size_t) W);

    for (int x = 0; x < W; ++x)
    {
        const int s0 = (int) ((int64) x * n / W);
        const int s1 = jmax (s0 + 1, (int) ((int64) (x + 1) * n / W));
        const int stride = jmax (1, (s1 - s0) / 48);
        float lo = 0.0f, hi = 0.0f;
        for (int ch = 0; ch < nCh; ++ch)
        {
            const float* d = audio->getReadPointer (ch);
            for (int s = s0; s < s1 && s < n; s += stride)
            {
                lo = jmin (lo, d[s]);
                hi = jmax (hi, d[s]);
            }
        }
        peaks[(size_t) x] = { lo, hi };
    }

    // solo para dibujar: escala para que la onda ocupe el alto (sin amplificar ruido de fondo)
    float maxAbs = 0.0f;
    for (auto& pk : peaks) maxAbs = jmax (maxAbs, std::abs (pk.first), std::abs (pk.second));
    viewGain = 0.95f / jmax (maxAbs, 0.02f);
}

void WaveView::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (ui::panel);
    g.fillRoundedRectangle (r, 8.0f);

    const float midY = r.getCentreY();
    const float halfH = r.getHeight() * 0.5f - 8.0f;

    g.setColour (ui::line);
    g.drawHorizontalLine ((int) midY, r.getX() + 6.0f, r.getRight() - 6.0f);

    if (peaks.empty())
    {
        g.setColour (ui::dim);
        g.setFont (ui::font (13.0f));
        g.drawText (hint, getLocalBounds().reduced (12), Justification::centred);
    }
    else
    {
        const float sx0 = (float) selStart * (float) getWidth();
        const float sx1 = (float) selEnd * (float) getWidth();
        const bool sel = selectable && hasSelection();

        for (size_t x = 0; x < peaks.size(); ++x)
        {
            const float fx = (float) x + 0.5f;
            const float top = midY - peaks[x].second * viewGain * halfH;
            const float bot = midY - peaks[x].first * viewGain * halfH;
            const bool inSel = ! selectable || ! sel || (fx >= sx0 && fx <= sx1);
            g.setColour (inSel ? ui::accentHi : ui::dim.withAlpha (0.45f));
            g.drawVerticalLine ((int) x, top, jmax (bot, top + 1.0f));
        }

        if (sel)
        {
            Rectangle<float> sr (sx0, r.getY() + 2.0f, sx1 - sx0, r.getHeight() - 4.0f);
            g.setColour (ui::accent.withAlpha (0.16f));
            g.fillRect (sr);
            g.setColour (ui::accent);
            g.drawRect (sr, 1.5f);
            g.fillRect (sx0 - 2.0f, r.getY() + 2.0f, 4.0f, r.getHeight() - 4.0f);
            g.fillRect (sx1 - 2.0f, r.getY() + 2.0f, 4.0f, r.getHeight() - 4.0f);

            if (audio != nullptr)
            {
                const double secs = (selEnd - selStart) * audio->getNumSamples() / sampleRate;
                const double beats = secs * bpm / 60.0;
                g.setColour (ui::text);
                g.setFont (ui::font (11.5f, true));
                g.drawText (String (secs, 2) + " s  |  " + String (beats, 2) + " beats",
                            Rectangle<float> (jmax (r.getX() + 4.0f, sx0 + 6.0f), r.getBottom() - 20.0f, 160.0f, 16.0f),
                            Justification::left);
            }
        }
    }

    if (playhead >= 0.0f)
    {
        g.setColour (Colours::white.withAlpha (0.9f));
        g.drawVerticalLine ((int) (playhead * (float) getWidth()), r.getY() + 2.0f, r.getBottom() - 2.0f);
    }
}

void WaveView::mouseMove (const MouseEvent& e)
{
    if (! selectable || audio == nullptr) return;
    const double x = (double) e.x / jmax (1, getWidth());
    const double tol = 7.0 / jmax (1, getWidth());
    if (hasSelection() && (std::abs (x - selStart) < tol || std::abs (x - selEnd) < tol))
        setMouseCursor (MouseCursor::LeftRightResizeCursor);
    else if (hasSelection() && x > selStart && x < selEnd)
        setMouseCursor (MouseCursor::DraggingHandCursor);
    else
        setMouseCursor (MouseCursor::CrosshairCursor);
}

void WaveView::mouseDown (const MouseEvent& e)
{
    if (! selectable || audio == nullptr) return;
    const double x = xToNorm (e.x);
    const double tol = 7.0 / jmax (1, getWidth());

    if (hasSelection() && std::abs (x - selStart) < tol)      drag = Drag::Left;
    else if (hasSelection() && std::abs (x - selEnd) < tol)   drag = Drag::Right;
    else if (hasSelection() && x > selStart && x < selEnd)    { drag = Drag::Move; moveOffset = x - selStart; }
    else                                                      { drag = Drag::New; dragAnchor = x; selStart = selEnd = x; }
    repaint();
}

void WaveView::mouseDrag (const MouseEvent& e)
{
    if (! selectable || drag == Drag::None) return;
    const double x = xToNorm (e.x);

    switch (drag)
    {
        case Drag::New:   selStart = jmin (dragAnchor, x); selEnd = jmax (dragAnchor, x); break;
        case Drag::Left:  selStart = jmin (x, selEnd - 0.002); break;
        case Drag::Right: selEnd = jmax (x, selStart + 0.002); break;
        case Drag::Move:
        {
            const double len = selEnd - selStart;
            selStart = jlimit (0.0, 1.0 - len, x - moveOffset);
            selEnd = selStart + len;
            break;
        }
        default: break;
    }
    repaint();
    if (onSelectionChanged) onSelectionChanged();
}

void WaveView::mouseUp (const MouseEvent&)
{
    if (! selectable || drag == Drag::None) return;
    drag = Drag::None;
    if (! hasSelection()) { selStart = selEnd = 0.0; repaint(); return; }
    if (onSelectionFinished) onSelectionFinished();
}

//==============================================================================
// Boton de arrastrar WAV
//==============================================================================
void DragWavButton::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = active;
    g.setGradientFill (ColourGradient (on ? ui::accent : ui::panel2, 0.0f, r.getY(),
                                       on ? ui::accentLo : ui::panel, 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (on ? (hover ? Colours::white : ui::accentHi) : ui::line);
    g.drawRoundedRectangle (r, 10.0f, 1.5f);

    // icono de archivo
    auto icon = Rectangle<float> (r.getX() + 16.0f, r.getCentreY() - 20.0f, 32.0f, 40.0f);
    g.setColour (on ? Colours::white : ui::dim);
    g.drawRoundedRectangle (icon, 4.0f, 1.8f);
    g.setFont (ui::font (11.0f, true));
    g.drawText ("WAV", icon, Justification::centred);

    g.setFont (ui::font (16.0f, true));
    g.drawText ("ARRASTRAR WAV", r.withTrimmedLeft (58.0f).withTrimmedBottom (r.getHeight() * 0.35f), Justification::centredLeft);
    g.setFont (ui::font (11.0f));
    g.setColour (on ? Colours::white.withAlpha (0.8f) : ui::dim);
    g.drawText (on ? "agarra y soltalo en el Playlist" : "elegi una parte primero",
                r.withTrimmedLeft (58.0f).withTrimmedTop (r.getHeight() * 0.55f), Justification::centredLeft);
}

void DragWavButton::mouseDrag (const MouseEvent& e)
{
    if (! active || dragging || e.getDistanceFromDragStart() < 6 || ! getFile) return;

    const File f = getFile();
    if (f.existsAsFile())
    {
        dragging = true;
        DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
    }
}

//==============================================================================
// Editor
//==============================================================================
VaivenEditor::VaivenEditor (VaivenProcessor& p)
    : AudioProcessorEditor (&p), proc (p), spectrum (p)
{
    setLookAndFeel (&lnf);
    setSize (920, 625);

    addAndMakeVisible (spectrum);
    addAndMakeVisible (sourceView);
    addAndMakeVisible (resultView);

    sourceView.setHint ("Reproduci la cancion: aca aparece lo ultimo que sono");
    resultView.setHint ("Resultado del chop");

    // presets
    {
        int id = 1;
        for (auto& pr : vaiven::presets()) presetBox.addItem (pr.name, id++);
        presetBox.setText ("Presets", dontSendNotification);
        presetBox.onChange = [this]
        {
            const int idx = presetBox.getSelectedId() - 1;
            if (idx >= 0) proc.applyPreset (idx);
        };
    }
    addAndMakeVisible (presetBox);
    addAndMakeVisible (prevBtn);
    addAndMakeVisible (nextBtn);
    prevBtn.onClick = [this] { stepPreset (-1); };
    nextBtn.onClick = [this] { stepPreset (+1); };

    // combos de parametros
    styleBox.addItemList ({ "Vaiven", "Stutter", "Reverse Echo", "Reverse Swell", "Shuffle", "Gate Chop" }, 1);
    pitchBox.addItemList ({ "Normal", "Arriba", "Abajo", "Escalera arriba", "Escalera abajo", "Alternado", "Aleatorio" }, 1);
    {
        StringArray d; for (auto& x : vaiven::divisions()) d.add (x.name);
        divisionBox.addItemList (d, 1);
    }
    capLenBox.addItemList ({ "4 s", "8 s", "16 s", "30 s" }, 1);
    for (auto* c : { &styleBox, &pitchBox, &divisionBox, &capLenBox }) addAndMakeVisible (c);

    styleAtt = std::make_unique<CA> (proc.apvts, "style", styleBox);
    pitchAtt = std::make_unique<CA> (proc.apvts, "pitchMode", pitchBox);
    divAtt   = std::make_unique<CA> (proc.apvts, "division", divisionBox);
    capAtt   = std::make_unique<CA> (proc.apvts, "capLen", capLenBox);

    // knobs
    for (auto* s : { &chopsKnob, &semisKnob, &decayKnob })
    {
        s->setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        s->setTextBoxStyle (Slider::TextBoxBelow, false, 70, 18);
        s->setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
        s->setColour (Slider::textBoxTextColourId, ui::text);
        s->setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
        s->setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
        s->setColour (Slider::textBoxHighlightColourId, ui::accentLo);
        addAndMakeVisible (s);
    }
    chopsAtt = std::make_unique<SA> (proc.apvts, "chops", chopsKnob);
    semisAtt = std::make_unique<SA> (proc.apvts, "semis", semisKnob);
    decayAtt = std::make_unique<SA> (proc.apvts, "decay", decayKnob);
    // el attachment pisa las funciones de texto: se definen despues
    semisKnob.textFromValueFunction = [] (double v) { return String (juce::roundToInt (v)) + " st"; };
    decayKnob.textFromValueFunction = [] (double v) { return String (juce::roundToInt (v * 100.0)) + " %"; };
    for (auto* s : { &semisKnob, &decayKnob }) s->updateText();

    // botones
    for (auto* b : { &captureBtn, &listenBtn, &loopBtn, &saveBtn, &diceBtn }) addAndMakeVisible (b);
    listenBtn.setClickingTogglesState (true);
    loopBtn.setClickingTogglesState (true);
    loopBtn.setToggleState (true, dontSendNotification);
    captureBtn.setClickingTogglesState (false);

    captureBtn.onClick = [this] { toggleCapture(); };
    listenBtn.onClick = [this]
    {
        if (resultAudio == nullptr) { listenBtn.setToggleState (false, dontSendNotification); return; }
        proc.setPreviewPlaying (listenBtn.getToggleState(), true);
    };
    loopBtn.onClick = [this] { proc.previewLoop.store (loopBtn.getToggleState()); };
    saveBtn.onClick = [this] { saveWavAs(); };
    diceBtn.onClick = [this] { proc.setParamPlain ("seed", (float) Random::getSystemRandom().nextInt (Range<int> (1, 1000))); };

    // drag wav
    addAndMakeVisible (dragBtn);
    dragBtn.getFile = [this] { return prepareDragFile(); };

    bpmLabel.setJustificationType (Justification::centredRight);
    bpmLabel.setFont (ui::font (13.0f, true));
    bpmLabel.setColour (Label::textColourId, ui::accentHi);
    addAndMakeVisible (bpmLabel);

    sourceView.onSelectionChanged = [this] { needsRender.store (true); };
    sourceView.onSelectionFinished = [this]
    {
        renderNow();
        listenBtn.setToggleState (true, dontSendNotification);
        proc.setPreviewPlaying (true, true);
    };

    for (auto* id : { "style", "pitchMode", "chops", "division", "semis", "decay", "seed" })
        proc.apvts.addParameterListener (id, this);

    proc.previewLoop.store (true);
    startTimerHz (30);
}

VaivenEditor::~VaivenEditor()
{
    stopTimer();
    for (auto* id : { "style", "pitchMode", "chops", "division", "semis", "decay", "seed" })
        proc.apvts.removeParameterListener (id, this);
    proc.setPreviewPlaying (false, false);
    setLookAndFeel (nullptr);
}

void VaivenEditor::paint (Graphics& g)
{
    g.fillAll (ui::bg);

    g.setColour (ui::accentHi);
    g.setFont (ui::font (26.0f, true));
    g.drawText ("VAIVEN", Rectangle<int> (18, 12, 160, 34), Justification::centredLeft);
    g.setColour (ui::dim);
    g.setFont (ui::font (11.0f, true));
    g.drawText ("VOICE CHOPPER", Rectangle<int> (128, 22, 160, 18), Justification::centredLeft);

    g.setColour (ui::dim);
    g.setFont (ui::font (10.5f, true));
    for (auto& c : captions)
        g.drawText (c.text, c.r, c.j);
}

void VaivenEditor::resized()
{
    captions.clear();
    auto r = getLocalBounds().reduced (18);

    auto header = r.removeFromTop (40);
    capLenBox.setBounds (header.removeFromRight (84).withSizeKeepingCentre (84, 26));
    header.removeFromRight (6);
    captions.push_back ({ "CAPTURA", header.removeFromRight (62), Justification::centredRight });
    header.removeFromRight (10);
    bpmLabel.setBounds (header.removeFromRight (150));

    r.removeFromTop (8);
    auto bar = r.removeFromTop (32);
    prevBtn.setBounds (bar.removeFromLeft (32));
    bar.removeFromLeft (4);
    presetBox.setBounds (bar.removeFromLeft (340));
    bar.removeFromLeft (4);
    nextBtn.setBounds (bar.removeFromLeft (32));
    captureBtn.setBounds (bar.removeFromRight (190));

    r.removeFromTop (8);
    spectrum.setBounds (r.removeFromTop (96));
    r.removeFromTop (8);
    sourceView.setBounds (r.removeFromTop (150));
    r.removeFromTop (8);
    resultView.setBounds (r.removeFromTop (80));
    r.removeFromTop (10);

    // fila de controles
    auto row = r;
    auto left = row.removeFromLeft (200);
    row.removeFromLeft (16);
    const int rowH = 46;
    for (auto [label, box] : { std::pair<const char*, ComboBox*> { "ESTILO", &styleBox },
                               { "PITCH", &pitchBox }, { "DIVISION", &divisionBox } })
    {
        auto cell = left.removeFromTop (rowH);
        captions.push_back ({ label, cell.removeFromTop (14), Justification::centredLeft });
        box->setBounds (cell.withTrimmedTop (2).withHeight (28));
    }

    auto knobsArea = row.removeFromLeft (288);
    row.removeFromLeft (16);
    const int kw = knobsArea.getWidth() / 3;
    int i = 0; (void) i;
    for (auto [label, knob] : { std::pair<const char*, Slider*> { "CORTES", &chopsKnob },
                                { "SEMITONOS", &semisKnob }, { "DECAY", &decayKnob } })
    {
        auto cell = knobsArea.removeFromLeft (kw);
        captions.push_back ({ label, cell.removeFromTop (14), Justification::centred });
        knob->setBounds (cell.removeFromTop (120));
        ++i;
    }

    auto diceArea = row.removeFromLeft (72);
    row.removeFromLeft (16);
    captions.push_back ({ "AZAR", diceArea.removeFromTop (14), Justification::centred });
    diceBtn.setBounds (diceArea.removeFromTop (64).withSizeKeepingCentre (72, 34));

    auto btnRow = row.removeFromTop (34);
    listenBtn.setBounds (btnRow.removeFromLeft (130));
    btnRow.removeFromLeft (8);
    loopBtn.setBounds (btnRow.removeFromLeft (64));
    btnRow.removeFromLeft (8);
    saveBtn.setBounds (btnRow);
    row.removeFromTop (10);
    dragBtn.setBounds (row.removeFromTop (76));
}

//------------------------------------------------------------------------------
void VaivenEditor::stepPreset (int delta)
{
    const int n = (int) vaiven::presets().size();
    int cur = presetBox.getSelectedId() - 1;
    cur = cur < 0 ? (delta > 0 ? 0 : n - 1) : (cur + delta + n) % n;
    presetBox.setSelectedId (cur + 1, sendNotification);
}

void VaivenEditor::toggleCapture()
{
    if (! frozen)
    {
        auto snap = proc.grabRecent (proc.getCaptureSeconds());
        if (snap == nullptr) return;
        frozen = true;
        frozenAudio = snap;
        frozenSampleRate = proc.getSampleRate();
        sourceView.setSampleRate (frozenSampleRate);
        sourceView.setAudio (frozenAudio);
        sourceView.clearSelection();
        sourceView.setHint ("");
        resultView.setAudio (nullptr);
        resultAudio = nullptr;
        dragBtn.active = false; dragBtn.repaint();
        captureBtn.setButtonText ("VOLVER A LIVE");
        captureBtn.setToggleState (true, dontSendNotification);
    }
    else
    {
        frozen = false;
        frozenAudio = nullptr;
        resultAudio = nullptr;
        sourceView.clearSelection();
        resultView.setAudio (nullptr);
        proc.setPreviewBuffer (nullptr);
        proc.setPreviewPlaying (false, false);
        listenBtn.setToggleState (false, dontSendNotification);
        dragBtn.active = false; dragBtn.repaint();
        captureBtn.setButtonText ("CAPTURAR");
        captureBtn.setToggleState (false, dontSendNotification);
    }
}

void VaivenEditor::renderNow()
{
    if (! frozen || frozenAudio == nullptr || ! sourceView.hasSelection())
        return;

    const int N = frozenAudio->getNumSamples();
    const int s0 = jlimit (0, N - 1, (int) (sourceView.getSelStart() * N));
    const int s1 = jlimit (s0 + 1, N, (int) (sourceView.getSelEnd() * N));
    if (s1 - s0 < 256) return;

    vaiven::Audio src;
    src.l.assign (frozenAudio->getReadPointer (0) + s0, frozenAudio->getReadPointer (0) + s1);
    src.r.assign (frozenAudio->getReadPointer (1) + s0, frozenAudio->getReadPointer (1) + s1);

    auto getI = [this] (const char* id) { return (int) proc.apvts.getRawParameterValue (id)->load(); };
    auto getF = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };

    vaiven::Params p;
    p.style      = (vaiven::Style) getI ("style");
    p.pitchMode  = (vaiven::PitchMode) getI ("pitchMode");
    p.numChops   = getI ("chops");
    p.stepBeats  = vaiven::divisions()[(size_t) jlimit (0, (int) vaiven::divisions().size() - 1, getI ("division"))].beats;
    p.pitchAmount = getF ("semis");
    p.decay      = getF ("decay");
    p.seed       = getI ("seed");
    p.bpm        = proc.hostBpm.load();
    p.sampleRate = frozenSampleRate;

    const auto out = vaiven::render (src, p);
    if (out.size() == 0) return;

    auto buf = std::make_shared<AudioBuffer<float>> (2, (int) out.size());
    std::copy (out.l.begin(), out.l.end(), buf->getWritePointer (0));
    std::copy (out.r.begin(), out.r.end(), buf->getWritePointer (1));

    resultAudio = buf;
    resultView.setAudio (buf);
    proc.setPreviewBuffer (buf);

    dragBtn.active = true;
    dragBtn.repaint();
}

bool VaivenEditor::writeWav (const File& f) const
{
    if (resultAudio == nullptr) return false;
    f.deleteFile();
    std::unique_ptr<FileOutputStream> fos (f.createOutputStream());
    if (fos == nullptr) return false;

    WavAudioFormat wav;
    std::unique_ptr<AudioFormatWriter> w (wav.createWriterFor (fos.get(), frozenSampleRate, 2, 24, {}, 0));
    if (w == nullptr) return false;
    fos.release();   // el writer ahora es dueno del stream
    return w->writeFromAudioSampleBuffer (*resultAudio, 0, resultAudio->getNumSamples());
}

File VaivenEditor::prepareDragFile()
{
    if (resultAudio == nullptr) return {};
    static int counter = 0;

    auto dir = File::getSpecialLocation (File::tempDirectory).getChildFile ("Vaiven");
    dir.createDirectory();

    const String style = styleBox.getText().replaceCharacter (' ', '-');
    const String name = style + "_" + String (juce::roundToInt (proc.hostBpm.load())) + "bpm_"
                        + String (++counter).paddedLeft ('0', 3) + ".wav";
    auto f = dir.getChildFile (name);
    return writeWav (f) ? f : File();
}

void VaivenEditor::saveWavAs()
{
    if (resultAudio == nullptr) return;
    chooser = std::make_unique<FileChooser> ("Guardar chop como WAV",
                  File::getSpecialLocation (File::userMusicDirectory).getChildFile ("Vaiven_chop.wav"), "*.wav");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles
                              | FileBrowserComponent::warnAboutOverwriting,
                          [this] (const FileChooser& fc)
                          {
                              auto f = fc.getResult();
                              if (f != File()) writeWav (f.withFileExtension ("wav"));
                          });
}

void VaivenEditor::timerCallback()
{
    spectrum.tick();

    const double bpm = proc.hostBpm.load();
    const String t = "HOST  " + String (bpm, 1) + " BPM";
    if (t != lastBpmText) { lastBpmText = t; bpmLabel.setText (t, dontSendNotification); }
    sourceView.setBpm (bpm);

    if (! frozen)
    {
        if (++liveTick >= 6)
        {
            liveTick = 0;
            sourceView.setSampleRate (proc.getSampleRate());
            sourceView.setAudio (proc.grabRecent (proc.getCaptureSeconds()));
        }
    }
    else if (needsRender.exchange (false))
    {
        renderNow();
    }

    const bool playing = proc.previewOn.load();
    if (listenBtn.getToggleState() != playing)
        listenBtn.setToggleState (playing, dontSendNotification);

    const int len = proc.previewLenForUi.load();
    resultView.setPlayhead (playing && len > 0 ? (float) proc.previewPosForUi.load() / (float) len : -1.0f);
}
