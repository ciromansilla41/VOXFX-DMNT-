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
    auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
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

    const float kr = r - 8.0f;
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

void VaivenLookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float sliderPos, float, float,
                                          Slider::SliderStyle style, Slider& s)
{
    if (style != Slider::LinearHorizontal)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, sliderPos, 0.0f, 0.0f, style, s);
        return;
    }
    const float cy = (float) y + (float) h * 0.5f;
    g.setColour (ui::line);
    g.fillRoundedRectangle ((float) x, cy - 2.0f, (float) w, 4.0f, 2.0f);
    g.setColour (s.isEnabled() ? ui::accent : ui::dim);
    g.fillRoundedRectangle ((float) x, cy - 2.0f, jmax (0.0f, sliderPos - (float) x), 4.0f, 2.0f);
    g.setColour (ui::accentHi);
    g.fillEllipse (sliderPos - 6.0f, cy - 6.0f, 12.0f, 12.0f);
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
// Onda con marcadores de silaba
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

    float maxAbs = 0.0f;
    for (auto& pk : peaks) maxAbs = jmax (maxAbs, std::abs (pk.first), std::abs (pk.second));
    viewGain = 0.95f / jmax (maxAbs, 0.02f);
}

void WaveView::setAutoMarkers (const std::vector<double>& norm)
{
    std::vector<Marker> out;
    for (auto& m : markers) if (m.manual) out.push_back (m);

    for (double pos : norm)
    {
        Marker nm; nm.pos = pos; nm.manual = false;
        for (auto& old : markers)
            if (! old.manual && std::abs (old.pos - pos) < 0.003 && old.active) { nm.active = true; break; }
        out.push_back (nm);
    }
    std::sort (out.begin(), out.end(), [] (const Marker& a, const Marker& b) { return a.pos < b.pos; });
    markers = std::move (out);
    repaint();
}

int WaveView::countActiveInSelection() const
{
    int n = 0;
    for (auto& m : markers) if (m.active && insideSelection (m.pos)) ++n;
    return n;
}

int WaveView::findMarker (int x) const
{
    int best = -1; float bd = 7.0f;
    for (size_t i = 0; i < markers.size(); ++i)
    {
        const float d = std::abs ((float) (markers[i].pos * (double) getWidth()) - (float) x);
        if (d < bd) { bd = d; best = (int) i; }
    }
    return best;
}

double WaveView::snapNorm (double x) const
{
    if (! snap || markers.empty()) return x;
    const double tol = 12.0 / (double) jmax (1, getWidth());
    double best = x, bd = tol;
    for (auto& m : markers)
    {
        const double d = std::abs (m.pos - x);
        if (d < bd) { bd = d; best = m.pos; }
    }
    return best;
}

void WaveView::selectSegmentAt (double x)
{
    double lo = 0.0, hi = 1.0;
    for (auto& m : markers)
    {
        if (m.pos <= x) lo = m.pos;
        else { hi = m.pos; break; }
    }
    selStart = lo; selEnd = hi;
    deactivateAll();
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
        }

        // marcadores de silaba
        if (selectable)
        {
            for (auto& m : markers)
            {
                const float x = (float) (m.pos * (double) getWidth());
                const bool inSel = sel && insideSelection (m.pos);
                const float top = r.getY() + 3.0f;

                if (m.active && inSel)
                {
                    g.setColour (ui::accentHi);
                    g.fillRect (x - 1.0f, top, 2.0f, r.getHeight() - 6.0f);
                    Path t; t.addTriangle (x - 6.0f, top, x + 6.0f, top, x, top + 10.0f);
                    g.fillPath (t);
                    g.setColour (Colours::white);
                    g.setFont (ui::font (9.5f, true));
                    g.drawText ("E E", Rectangle<float> (x + 5.0f, top, 30.0f, 12.0f), Justification::left);
                }
                else
                {
                    g.setColour (Colours::white.withAlpha (inSel ? 0.55f : (m.manual ? 0.55f : 0.28f)));
                    g.drawVerticalLine ((int) x, top + 8.0f, r.getBottom() - 4.0f);
                    Path t; t.addTriangle (x - 4.0f, top, x + 4.0f, top, x, top + 7.0f);
                    g.fillPath (t);
                }
            }
        }

        if (sel && audio != nullptr)
        {
            const double secs = (selEnd - selStart) * audio->getNumSamples() / sampleRate;
            const double beats = secs * bpm / 60.0;
            g.setColour (ui::text);
            g.setFont (ui::font (11.5f, true));
            g.drawText (String (secs, 2) + " s  |  " + String (beats, 2) + " beats  |  " + String (countActiveInSelection()) + " puntos",
                        Rectangle<float> (jmax (r.getX() + 4.0f, sx0 + 6.0f), r.getBottom() - 20.0f, 260.0f, 16.0f),
                        Justification::left);
        }

        if (selectable && ! sel)
        {
            g.setColour (ui::dim.withAlpha (0.85f));
            g.setFont (ui::font (10.0f));
            g.drawText ("clic: elegir silaba   |   arrastrar: rango   |   clic en marcador: tartamudeo ahi   |   clic derecho: agregar / quitar marcador",
                        r.reduced (10.0f, 3.0f), Justification::bottomRight);
        }
    }

    if (info.isNotEmpty())
    {
        g.setFont (ui::font (10.5f, true));
        const float tw = (float) ui::font (10.5f, true).getStringWidth (info) + 14.0f;
        Rectangle<float> pill (r.getX() + 8.0f, r.getY() + 5.0f, tw, 16.0f);
        g.setColour (ui::bg.withAlpha (0.8f));
        g.fillRoundedRectangle (pill, 5.0f);
        g.setColour (ui::accentHi);
        g.drawText (info, pill, Justification::centred);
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
    if (findMarker (e.x) >= 0)
        setMouseCursor (MouseCursor::PointingHandCursor);
    else if (hasSelection() && (std::abs (x - selStart) < tol || std::abs (x - selEnd) < tol))
        setMouseCursor (MouseCursor::LeftRightResizeCursor);
    else if (hasSelection() && x > selStart && x < selEnd)
        setMouseCursor (MouseCursor::DraggingHandCursor);
    else
        setMouseCursor (MouseCursor::CrosshairCursor);
}

void WaveView::mouseDown (const MouseEvent& e)
{
    drag = Drag::None;
    if (! selectable || audio == nullptr) return;

    // clic derecho: agregar / quitar marcador
    if (e.mods.isPopupMenu())
    {
        const int mi = findMarker (e.x);
        if (mi >= 0)
        {
            if (markers[(size_t) mi].manual) markers.erase (markers.begin() + mi);
            else markers[(size_t) mi].active = false;
        }
        else
        {
            Marker m; m.pos = xToNorm (e.x); m.manual = true; m.active = insideSelection (m.pos);
            markers.push_back (m);
            std::sort (markers.begin(), markers.end(), [] (const Marker& a, const Marker& b) { return a.pos < b.pos; });
        }
        repaint();
        if (onMarkersChanged) onMarkersChanged();
        return;
    }

    downX = e.x; moved = false;
    const double x = xToNorm (e.x);
    const double tol = 7.0 / jmax (1, getWidth());

    const int mi = findMarker (e.x);
    if (mi >= 0 && insideSelection (markers[(size_t) mi].pos))   { drag = Drag::MarkerClick; markerIdx = mi; }
    else if (hasSelection() && std::abs (x - selStart) < tol)    drag = Drag::Left;
    else if (hasSelection() && std::abs (x - selEnd) < tol)      drag = Drag::Right;
    else if (hasSelection() && x > selStart && x < selEnd)       { drag = Drag::Move; moveOffset = x - selStart; }
    else                                                         { drag = Drag::New; dragAnchor = x; }
}

void WaveView::mouseDrag (const MouseEvent& e)
{
    if (! selectable || drag == Drag::None || drag == Drag::MarkerClick) return;
    if (! moved && std::abs (e.x - downX) <= 3) return;
    moved = true;

    const double x = xToNorm (e.x);
    switch (drag)
    {
        case Drag::New:
        {
            const double a = snapNorm (dragAnchor), b = snapNorm (x);
            selStart = jmin (a, b); selEnd = jmax (a, b);
            deactivateAll();
            break;
        }
        case Drag::Left:  selStart = jmin (snapNorm (x), selEnd - 0.002); break;
        case Drag::Right: selEnd = jmax (snapNorm (x), selStart + 0.002); break;
        case Drag::Move:
        {
            const double len = selEnd - selStart;
            selStart = jlimit (0.0, 1.0 - len, snapNorm (x - moveOffset));
            selEnd = jmin (1.0, selStart + len);
            break;
        }
        default: break;
    }
    repaint();
    if (onSelectionChanged) onSelectionChanged();
}

void WaveView::mouseUp (const MouseEvent& e)
{
    if (! selectable || drag == Drag::None) return;
    const Drag d = drag;
    drag = Drag::None;

    if (d == Drag::MarkerClick)
    {
        if (markerIdx >= 0 && markerIdx < (int) markers.size())
            markers[(size_t) markerIdx].active = ! markers[(size_t) markerIdx].active;
        repaint();
        if (onMarkersChanged) onMarkersChanged();
        return;
    }

    if (! moved)
    {
        // clic simple: elige la silaba (entre dos marcadores)
        selectSegmentAt (xToNorm (e.x));
        repaint();
        if (hasSelection() && onSelectionFinished) onSelectionFinished();
        return;
    }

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

    auto icon = Rectangle<float> (r.getX() + 16.0f, r.getCentreY() - 20.0f, 32.0f, 40.0f);
    g.setColour (on ? Colours::white : ui::dim);
    g.drawRoundedRectangle (icon, 4.0f, 1.8f);
    g.setFont (ui::font (11.0f, true));
    g.drawText ("WAV", icon, Justification::centred);

    g.setFont (ui::font (16.0f, true));
    g.drawText ("ARRASTRAR WAV", r.withTrimmedLeft (58.0f).withTrimmedBottom (r.getHeight() * 0.35f), Justification::centredLeft);
    g.setFont (ui::font (11.0f));
    g.setColour (on ? Colours::white.withAlpha (0.8f) : ui::dim);
    g.drawText (on ? "agarralo y soltalo en el Playlist" : "elegi una silaba primero",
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
static void styleKnob (Slider& s)
{
    s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (Slider::TextBoxBelow, false, 64, 18);
    s.setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
    s.setColour (Slider::textBoxTextColourId, ui::text);
    s.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    s.setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    s.setColour (Slider::textBoxHighlightColourId, ui::accentLo);
}

VaivenEditor::VaivenEditor (VaivenProcessor& p)
    : AudioProcessorEditor (&p), proc (p), spectrum (p)
{
    setLookAndFeel (&lnf);
    setSize (920, 665);

    addAndMakeVisible (spectrum);
    addAndMakeVisible (sourceView);
    addAndMakeVisible (resultView);
    sourceView.setHint ("Reproduci la cancion: aca aparece lo ultimo que sono");
    resultView.setHint ("Resultado");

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
    addAndMakeVisible (diceBtn);
    prevBtn.onClick = [this] { stepPreset (-1); };
    nextBtn.onClick = [this] { stepPreset (+1); };

    // combos
    styleBox.addItemList ({ "Tartamudeo", "Eco final", "Reversa", "Vaiven", "Shuffle", "Gate" }, 1);
    pitchBox.addItemList ({ "Normal", "Arriba", "Abajo", "Escalera arriba", "Escalera abajo", "Alternado", "Aleatorio" }, 1);
    reverseBox.addItemList ({ "Ninguna", "Alternadas", "Ultima", "Todas" }, 1);
    {
        StringArray d; for (auto& x : vaiven::divisions()) d.add (x.name);
        divisionBox.addItemList (d, 1);
    }
    capLenBox.addItemList ({ "4 s", "8 s", "16 s", "30 s" }, 1);
    fxTargetBox.addItemList ({ "Todo", "Solo los cortes", "Solo la voz original" }, 1);

    addAndMakeVisible (capLenBox);
    for (auto* c : { &styleBox, &divisionBox, &pitchBox, &reverseBox }) { addChildComponent (c); cutsPanel.push_back (c); }
    addChildComponent (fxTargetBox); fxPanel.push_back (&fxTargetBox);

    styleAtt    = std::make_unique<CA> (proc.apvts, "style", styleBox);
    divAtt      = std::make_unique<CA> (proc.apvts, "division", divisionBox);
    pitchAtt    = std::make_unique<CA> (proc.apvts, "pitchMode", pitchBox);
    revAtt      = std::make_unique<CA> (proc.apvts, "reverseMode", reverseBox);
    capAtt      = std::make_unique<CA> (proc.apvts, "capLen", capLenBox);
    fxTargetAtt = std::make_unique<CA> (proc.apvts, "fxTarget", fxTargetBox);

    // perillas del panel CORTES
    for (auto* s : { &chopsKnob, &semisKnob, &decayKnob, &sensKnob })
    {
        styleKnob (*s);
        addChildComponent (s);
        cutsPanel.push_back (s);
    }
    chopsAtt = std::make_unique<SA> (proc.apvts, "chops", chopsKnob);
    semisAtt = std::make_unique<SA> (proc.apvts, "semis", semisKnob);
    decayAtt = std::make_unique<SA> (proc.apvts, "decay", decayKnob);
    sensAtt  = std::make_unique<SA> (proc.apvts, "sens", sensKnob);
    semisKnob.textFromValueFunction = [] (double v) { return String (juce::roundToInt (v)) + " st"; };
    decayKnob.textFromValueFunction = [] (double v) { return String (juce::roundToInt (v * 100.0)) + " %"; };
    sensKnob.textFromValueFunction  = [] (double v) { return String (juce::roundToInt (v * 100.0)) + " %"; };
    for (auto* s : { &semisKnob, &decayKnob, &sensKnob }) s->updateText();

    for (auto* b : { &edgeBtn, &snapBtn })
    {
        b->setClickingTogglesState (true);
        addChildComponent (b);
        cutsPanel.push_back (b);
    }
    edgeAtt = std::make_unique<BA> (proc.apvts, "edge", edgeBtn);
    snapAtt = std::make_unique<BA> (proc.apvts, "snap", snapBtn);
    edgeBtn.setTooltip ("Pone tambien un corte al borde de la seleccion (al inicio; en Eco final, al final)");
    snapBtn.setTooltip ("La seleccion se pega a los marcadores de silaba");

    // panel FX
    for (int i = 0; i < 8; ++i)
    {
        const String id (vaiven::fxIds()[i]);
        fxBtn[i].setButtonText (vaiven::fxLabels()[i]);
        fxBtn[i].setClickingTogglesState (true);
        addChildComponent (fxBtn[i]); fxPanel.push_back (&fxBtn[i]);

        fxSlider[i].setSliderStyle (Slider::LinearHorizontal);
        fxSlider[i].setTextBoxStyle (Slider::TextBoxRight, false, 44, 20);
        fxSlider[i].setColour (Slider::textBoxTextColourId, ui::text);
        fxSlider[i].setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
        addChildComponent (fxSlider[i]); fxPanel.push_back (&fxSlider[i]);

        fxOnAtt[i]  = std::make_unique<BA> (proc.apvts, "fx_" + id + "_on", fxBtn[i]);
        fxAmtAtt[i] = std::make_unique<SA> (proc.apvts, "fx_" + id + "_amt", fxSlider[i]);
        fxSlider[i].textFromValueFunction = [] (double v) { return String (juce::roundToInt (v * 100.0)) + " %"; };
        fxSlider[i].updateText();
    }

    // pestanas
    for (auto* b : { &tabCutsBtn, &tabFxBtn })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (1);
        addAndMakeVisible (b);
    }
    tabCutsBtn.onClick = [this] { showTab (0); };
    tabFxBtn.onClick   = [this] { showTab (1); };

    // botones principales
    for (auto* b : { &captureBtn, &listenBtn, &loopBtn, &saveBtn }) addAndMakeVisible (b);
    listenBtn.setClickingTogglesState (true);
    loopBtn.setClickingTogglesState (true);
    loopBtn.setToggleState (true, dontSendNotification);

    captureBtn.onClick = [this] { toggleCapture(); };
    listenBtn.onClick = [this]
    {
        if (resultAudio == nullptr) { listenBtn.setToggleState (false, dontSendNotification); return; }
        proc.setPreviewPlaying (listenBtn.getToggleState(), true);
    };
    loopBtn.onClick = [this] { proc.previewLoop.store (loopBtn.getToggleState()); };
    saveBtn.onClick = [this] { saveWavAs(); };
    diceBtn.onClick = [this] { proc.setParamPlain ("seed", (float) Random::getSystemRandom().nextInt (Range<int> (1, 1000))); };

    addAndMakeVisible (dragBtn);
    dragBtn.getFile = [this] { return prepareDragFile(); };

    bpmLabel.setJustificationType (Justification::centredRight);
    bpmLabel.setFont (ui::font (13.0f, true));
    bpmLabel.setColour (Label::textColourId, ui::accentHi);
    addAndMakeVisible (bpmLabel);

    // interaccion con la onda
    sourceView.onSelectionChanged = [this] { needsRender.store (true); };
    sourceView.onMarkersChanged   = [this] { needsRender.store (true); };
    sourceView.onSelectionFinished = [this]
    {
        renderNow();
        if (resultAudio != nullptr)
        {
            listenBtn.setToggleState (true, dontSendNotification);
            proc.setPreviewPlaying (true, true);
        }
    };

    // cualquier parametro (menos el largo de captura) re-renderiza
    for (auto* prm : proc.getParameters())
        if (auto* withId = dynamic_cast<AudioProcessorParameterWithID*> (prm))
            if (withId->paramID != "capLen")
                proc.apvts.addParameterListener (withId->paramID, this);

    proc.previewLoop.store (true);
    tabCutsBtn.setToggleState (true, dontSendNotification);
    showTab (0);
    startTimerHz (30);
}

VaivenEditor::~VaivenEditor()
{
    stopTimer();
    for (auto* prm : proc.getParameters())
        if (auto* withId = dynamic_cast<AudioProcessorParameterWithID*> (prm))
            if (withId->paramID != "capLen")
                proc.apvts.removeParameterListener (withId->paramID, this);
    proc.setPreviewPlaying (false, false);
    setLookAndFeel (nullptr);
}

void VaivenEditor::showTab (int tab)
{
    currentTab = tab;
    for (auto* c : cutsPanel) c->setVisible (tab == 0);
    for (auto* c : fxPanel)   c->setVisible (tab == 1);
    tabCutsBtn.setToggleState (tab == 0, dontSendNotification);
    tabFxBtn.setToggleState   (tab == 1, dontSendNotification);
    repaint();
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
        if (c.panel < 0 || c.panel == currentTab)
            g.drawText (c.text, c.r, c.j);
}

void VaivenEditor::resized()
{
    captions.clear();
    auto r = getLocalBounds().reduced (18);

    auto header = r.removeFromTop (40);
    capLenBox.setBounds (header.removeFromRight (84).withSizeKeepingCentre (84, 26));
    header.removeFromRight (6);
    captions.push_back ({ "CAPTURA", header.removeFromRight (62), Justification::centredRight, -1 });
    header.removeFromRight (10);
    bpmLabel.setBounds (header.removeFromRight (150));

    r.removeFromTop (8);
    auto bar = r.removeFromTop (32);
    prevBtn.setBounds (bar.removeFromLeft (32));
    bar.removeFromLeft (4);
    presetBox.setBounds (bar.removeFromLeft (320));
    bar.removeFromLeft (4);
    nextBtn.setBounds (bar.removeFromLeft (32));
    bar.removeFromLeft (8);
    diceBtn.setBounds (bar.removeFromLeft (64));
    captureBtn.setBounds (bar.removeFromRight (190));

    r.removeFromTop (8);
    spectrum.setBounds (r.removeFromTop (90));
    r.removeFromTop (8);
    sourceView.setBounds (r.removeFromTop (150));
    r.removeFromTop (8);
    resultView.setBounds (r.removeFromTop (70));
    r.removeFromTop (8);

    auto tabs = r.removeFromTop (28);
    tabCutsBtn.setBounds (tabs.removeFromLeft (120));
    tabs.removeFromLeft (6);
    tabFxBtn.setBounds (tabs.removeFromLeft (120));
    r.removeFromTop (8);

    // columna derecha comun
    auto right = r.removeFromRight (276);
    r.removeFromRight (16);
    auto btnRow = right.removeFromTop (34);
    listenBtn.setBounds (btnRow.removeFromLeft (130));
    btnRow.removeFromLeft (8);
    loopBtn.setBounds (btnRow.removeFromLeft (64));
    btnRow.removeFromLeft (8);
    saveBtn.setBounds (btnRow);
    right.removeFromTop (10);
    dragBtn.setBounds (right.removeFromTop (76));

    // ---- panel CORTES (592 de ancho)
    {
        auto area = r;
        auto combos = area.removeFromLeft (288);
        area.removeFromLeft (16);

        struct C { const char* label; ComboBox* box; };
        const C grid[4] = { { "ESTILO", &styleBox }, { "LARGO DEL CORTE", &divisionBox }, { "PITCH", &pitchBox }, { "REVERSA", &reverseBox } };
        for (int i = 0; i < 4; ++i)
        {
            const int col = i % 2, row = i / 2;
            Rectangle<int> cell (combos.getX() + col * 148, combos.getY() + row * 46, 140, 46);
            captions.push_back ({ grid[i].label, cell.removeFromTop (14), Justification::centredLeft, 0 });
            grid[i].box->setBounds (cell.withTrimmedTop (2).withHeight (28));
        }
        auto toggles = Rectangle<int> (combos.getX(), combos.getY() + 100, 288, 28);
        edgeBtn.setBounds (toggles.removeFromLeft (140));
        toggles.removeFromLeft (8);
        snapBtn.setBounds (toggles.removeFromLeft (140));

        const char* names[4] = { "REPETIC.", "SEMITONOS", "RAMPA", "SENSIB." };
        Slider* knobs[4] = { &chopsKnob, &semisKnob, &decayKnob, &sensKnob };
        for (int i = 0; i < 4; ++i)
        {
            auto cell = area.removeFromLeft (72);
            captions.push_back ({ names[i], cell.removeFromTop (14), Justification::centred, 0 });
            knobs[i]->setBounds (cell.removeFromTop (100));
        }
    }

    // ---- panel FX
    {
        for (int i = 0; i < 8; ++i)
        {
            const int col = i % 4, row = i / 4;
            Rectangle<int> cell (r.getX() + col * 148, r.getY() + row * 62, 140, 56);
            fxBtn[i].setBounds (cell.removeFromTop (26));
            fxSlider[i].setBounds (cell.withTrimmedTop (4).withHeight (24));
        }
        Rectangle<int> t (r.getX(), r.getY() + 128, 200, 44);
        captions.push_back ({ "APLICAR LOS FX A", t.removeFromTop (14), Justification::centredLeft, 1 });
        fxTargetBox.setBounds (t.withTrimmedTop (2).withHeight (28));
    }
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
        sourceView.clearMarkers();
        sourceView.clearSelection();
        sourceView.setAudio (frozenAudio);
        sourceView.setHint ("");
        resultView.setAudio (nullptr);
        resultView.setInfo ({});
        resultAudio = nullptr;
        dragBtn.active = false; dragBtn.repaint();
        captureBtn.setButtonText ("VOLVER A LIVE");
        captureBtn.setToggleState (true, dontSendNotification);
        refreshMarkers();
    }
    else
    {
        frozen = false;
        frozenAudio = nullptr;
        resultAudio = nullptr;
        sourceView.clearSelection();
        sourceView.clearMarkers();
        resultView.setAudio (nullptr);
        resultView.setInfo ({});
        proc.setPreviewBuffer (nullptr);
        proc.setPreviewPlaying (false, false);
        listenBtn.setToggleState (false, dontSendNotification);
        dragBtn.active = false; dragBtn.repaint();
        captureBtn.setButtonText ("CAPTURAR");
        captureBtn.setToggleState (false, dontSendNotification);
    }
}

void VaivenEditor::refreshMarkers()
{
    if (! frozen || frozenAudio == nullptr) return;
    const int N = frozenAudio->getNumSamples();
    const float sens = proc.apvts.getRawParameterValue ("sens")->load();
    const auto on = vaiven::detectOnsets (frozenAudio->getReadPointer (0), frozenAudio->getReadPointer (1), N, frozenSampleRate, sens);

    std::vector<double> norm;
    for (int o : on) norm.push_back ((double) o / (double) N);
    sourceView.setAutoMarkers (norm);
}

vaiven::FxSettings VaivenEditor::readFx() const
{
    vaiven::FxSettings s;
    for (int i = 0; i < 8; ++i)
    {
        const String id (vaiven::fxIds()[i]);
        s.on[i]  = proc.apvts.getRawParameterValue ("fx_" + id + "_on")->load() > 0.5f;
        s.amt[i] = proc.apvts.getRawParameterValue ("fx_" + id + "_amt")->load();
    }
    s.target = (int) proc.apvts.getRawParameterValue ("fxTarget")->load();
    s.bpm = proc.hostBpm.load();
    s.sampleRate = frozenSampleRate;
    return s;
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

    // puntos activos dentro de la seleccion
    std::vector<int> points;
    for (auto& m : sourceView.getMarkers())
    {
        const int pos = (int) (m.pos * N);
        if (m.active && pos > s0 && pos < s1) points.push_back (pos - s0);
    }

    auto getI = [this] (const char* id) { return (int) proc.apvts.getRawParameterValue (id)->load(); };
    auto getF = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };

    vaiven::Params p;
    p.style       = (vaiven::Style) getI ("style");
    p.pitchMode   = (vaiven::PitchMode) getI ("pitchMode");
    p.reverseMode = (vaiven::ReverseMode) getI ("reverseMode");
    p.numChops    = getI ("chops");
    p.stepBeats   = vaiven::divisions()[(size_t) jlimit (0, (int) vaiven::divisions().size() - 1, getI ("division"))].beats;
    p.pitchAmount = getF ("semis");
    p.decay       = getF ("decay");
    p.seed        = getI ("seed");
    p.edgePoint   = getF ("edge") > 0.5f;
    p.bpm         = proc.hostBpm.load();
    p.sampleRate  = frozenSampleRate;

    const auto res = vaiven::renderPoints (src, p, points);
    auto buf = vaiven::buildFinal (res, readFx());
    if (buf == nullptr) return;

    resultAudio = buf;
    resultView.setSampleRate (frozenSampleRate);
    resultView.setAudio (buf);
    proc.setPreviewBuffer (buf);

    const double secs = buf->getNumSamples() / frozenSampleRate;
    const double added = (double) ((int) res.size() - (s1 - s0)) / frozenSampleRate * p.bpm / 60.0;
    resultView.setInfo ("RESULTADO  " + String (secs, 2) + " s"
                        + (added > 0.0 ? "   |   +" + String (added, 2) + " beats de cortes" : String()));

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
    fos.release();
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
    chooser = std::make_unique<FileChooser> ("Guardar como WAV",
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
    sourceView.setSnap (proc.apvts.getRawParameterValue ("snap")->load() > 0.5f);

    if (! frozen)
    {
        if (++liveTick >= 6)
        {
            liveTick = 0;
            sourceView.setSampleRate (proc.getSampleRate());
            sourceView.setAudio (proc.grabRecent (proc.getCaptureSeconds()));
        }
    }
    else
    {
        if (needsMarkers.exchange (false)) refreshMarkers();
        if (needsRender.exchange (false))
        {
            renderNow();
            // si estaba escuchando, que arranque de nuevo con el cambio
            if (resultAudio != nullptr && listenBtn.getToggleState())
                proc.setPreviewPlaying (true, true);
        }
    }

    const bool playing = proc.previewOn.load();
    if (listenBtn.getToggleState() != playing)
        listenBtn.setToggleState (playing, dontSendNotification);

    const int len = proc.previewLenForUi.load();
    resultView.setPlayhead (playing && len > 0 ? (float) proc.previewPosForUi.load() / (float) len : -1.0f);
}
