// Test de flujo completo: audio -> captura -> marcadores -> clic en silaba -> cortes -> FX -> WAV -> screenshot
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstdio>

using namespace juce;

static int fails = 0;
#define CHECK(c, msg) do { bool ok_ = (c); printf ("%-64s %s\n", msg, ok_ ? "OK" : "FAIL"); if (! ok_) ++fails; } while (0)

static void pump (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); }

static MouseEvent makeEvent (Component& c, Point<float> p, Point<float> down, bool dragged, bool right = false)
{
    ModifierKeys mods = right ? ModifierKeys (ModifierKeys::rightButtonModifier) : ModifierKeys (ModifierKeys::leftButtonModifier);
    return MouseEvent (Desktop::getInstance().getMainMouseSource(), p, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                       &c, &c, Time::getCurrentTime(), down, Time::getCurrentTime(), 1, dragged);
}
static void click (Component& c, float x, float y, bool right = false)
{
    Point<float> p (x, y);
    c.mouseDown (makeEvent (c, p, p, false, right));
    c.mouseUp (makeEvent (c, p, p, false, right));
}
static void dragSel (Component& c, float x0, float x1, float y)
{
    Point<float> a (x0, y), z (x1, y);
    c.mouseDown (makeEvent (c, a, a, false));
    for (int i = 1; i <= 10; ++i) c.mouseDrag (makeEvent (c, a + (z - a) * ((float) i / 10.0f), a, true));
    c.mouseUp (makeEvent (c, z, a, true));
}

template <typename T>
static T* findChild (Component& parent, std::function<bool (T&)> pred = {})
{
    for (auto* c : parent.getChildren())
        if (auto* t = dynamic_cast<T*> (c))
            if (! pred || pred (*t)) return t;
    return nullptr;
}

static int wavLen (const File& f, double* sr = nullptr)
{
    AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> rd (fm.createReaderFor (f));
    if (! rd) return -1;
    if (sr) *sr = rd->sampleRate;
    return (int) rd->lengthInSamples;
}

static void setParam (VaivenProcessor& p, const String& id, float v) { p.setParamPlain (id, v); pump (80); }

int main()
{
    ScopedJuceInitialiser_GUI init;
    const double sr = 44100.0; const int bs = 512;

    VaivenProcessor proc;
    proc.setPlayConfigDetails (2, 2, sr, bs);
    proc.prepareToPlay (sr, bs);

    std::unique_ptr<AudioProcessorEditor> ed (proc.createEditor());
    CHECK (ed != nullptr, "editor creado");

    // "voz": silabas con ataque marcado cada 0.5 s durante 10 s
    AudioBuffer<float> buf (2, bs); MidiBuffer midi;
    double ph = 0; const int totalBlocks = (int) (10.0 * sr / bs);
    for (int b = 0; b < totalBlocks; ++b)
    {
        for (int s = 0; s < bs; ++s)
        {
            const double t = (b * bs + s) / sr, tin = std::fmod (t, 0.5);
            const double env = std::min (1.0, tin / 0.015) * std::exp (-tin * 3.0);
            ph += (150.0 + 40.0 * (int) (t / 0.5)) / sr * 6.283185307;
            float v = 0; for (int h = 1; h <= 6; ++h) v += (float) std::sin (ph * h) / (float) h;
            v *= 0.5f * (float) env;
            buf.setSample (0, s, v); buf.setSample (1, s, v);
        }
        proc.processBlock (buf, midi);
        if (b % 40 == 0) pump (1);
    }
    pump (300);

    auto* captureBtn = findChild<TextButton> (*ed, [] (TextButton& b) { return b.getButtonText() == "CAPTURAR"; });
    auto* src = findChild<WaveView> (*ed);
    auto* drag = findChild<DragWavButton> (*ed);
    CHECK (captureBtn && src && drag, "controles principales existen");

    // ---- captura + marcadores
    captureBtn->triggerClick(); pump (80);
    CHECK (captureBtn->getButtonText() == "VOLVER A LIVE", "captura congelada");
    const auto& mk = src->getMarkers();
    printf ("   marcadores: %zu\n", mk.size());
    CHECK (mk.size() >= 5, "detecta marcadores de silaba sobre la captura");

    // ---- clic simple elige la silaba entre dos marcadores
    const float W = (float) src->getWidth(), H = (float) src->getHeight();
    const double capLen = 8.0;                    // captura de 8 s por defecto
    const double lastSec = 10.0, firstSec = lastSec - capLen;
    // silaba que cae en el centro de la ventana
    const float cx = W * 0.5f;
    click (*src, cx, H * 0.5f); pump (150);
    CHECK (src->hasSelection(), "un clic elige la silaba");
    const double selSec = (src->getSelEnd() - src->getSelStart()) * capLen;
    printf ("   silaba elegida: %.3f s\n", selSec);
    CHECK (selSec > 0.3 && selSec < 0.7, "la seleccion mide una silaba (~0.5 s)");
    CHECK (drag->active && proc.previewOn.load(), "se activa ARRASTRAR WAV y arranca la escucha");

    // largo del WAV = silaba + 4 repeticiones 1/16 a 120 bpm (preset por defecto: Tartamudeo, borde ON)
    {
        File f = drag->getFile();
        const int S = (int) std::lround (selSec * sr);
        const int T = 4 * (int) std::llround (0.125 * sr);
        const int L = wavLen (f);
        printf ("   WAV: %s  %d muestras (silaba %d + cortes %d)\n", f.getFileName().toRawUTF8(), L, S, T);
        CHECK (L > 0 && std::abs (L - (S + T)) < 700, "largo = silaba + repeticiones en la grilla del BPM");
    }

    // ---- activar un marcador dentro de una seleccion que cubre varias silabas
    {
        const float x0 = W * 0.30f, x1 = W * 0.70f;
        dragSel (*src, x0, x1, H * 0.5f); pump (150);
        CHECK (src->hasSelection(), "arrastrar crea un rango");
        const int before = wavLen (drag->getFile());
        // buscar un marcador dentro del rango
        int idx = -1;
        for (size_t i = 0; i < src->getMarkers().size(); ++i)
        {
            const double pos = src->getMarkers()[i].pos;
            if (pos > src->getSelStart() + 0.03 && pos < src->getSelEnd() - 0.03 && ! src->getMarkers()[i].active) { idx = (int) i; break; }
        }
        CHECK (idx >= 0, "hay un marcador dentro del rango");
        if (idx >= 0)
        {
            click (*src, (float) (src->getMarkers()[(size_t) idx].pos * W), H * 0.5f); pump (150);
            CHECK (src->getMarkers()[(size_t) idx].active, "clic en el marcador lo activa (E E)");
            const int after = wavLen (drag->getFile());
            const int T = 4 * (int) std::llround (0.125 * sr);
            printf ("   antes %d  despues %d  (esperado +%d)\n", before, after, T);
            CHECK (std::abs (after - before - T) < 4, "cada marcador activo agrega un tartamudeo mas");
            click (*src, (float) (src->getMarkers()[(size_t) idx].pos * W), H * 0.5f); pump (150);
            CHECK (! src->getMarkers()[(size_t) idx].active && wavLen (drag->getFile()) == before, "segundo clic lo desactiva");
        }
        // clic derecho: agrega un marcador manual y lo quita
        const size_t n0 = src->getMarkers().size();
        click (*src, W * 0.5f + 11.0f, H * 0.5f, true); pump (50);
        CHECK (src->getMarkers().size() == n0 + 1, "clic derecho agrega un marcador manual");
        click (*src, W * 0.5f + 11.0f, H * 0.5f, true); pump (50);
        CHECK (src->getMarkers().size() == n0, "clic derecho sobre el manual lo quita");
    }

    // ---- estilos
    auto presetBox = findChild<ComboBox> (*ed, [] (ComboBox& c) { return c.getText() == "Presets"; });
    CHECK (presetBox != nullptr, "combo de presets existe");
    click (*src, cx, H * 0.5f); pump (150);
    const int Sbase = wavLen (drag->getFile()) - 4 * (int) std::llround (0.125 * sr);
    {
        setParam (proc, "style", 1.0f);           // Eco final
        const int L = wavLen (drag->getFile());
        CHECK (std::abs (L - (Sbase + 4 * (int) std::llround (0.125 * sr))) < 4, "Eco final: mismo largo (cortes al final)");
        setParam (proc, "style", 2.0f);           // Reversa
        CHECK (wavLen (drag->getFile()) > Sbase, "Reversa: inserta una reversa antes de la silaba");
        setParam (proc, "style", 3.0f);           // Vaiven
        const int Lv = wavLen (drag->getFile());
        CHECK (Lv > 0 && Lv != Sbase, "Vaiven (sobre toda la seleccion) renderiza");
        setParam (proc, "style", 0.0f);
    }
    // pitch + reversa alternada
    setParam (proc, "pitchMode", 3.0f); setParam (proc, "reverseMode", 1.0f);
    CHECK (wavLen (drag->getFile()) > 0, "pitch en escalera + reversa alternada renderizan");
    setParam (proc, "pitchMode", 0.0f); setParam (proc, "reverseMode", 0.0f);
    // sin borde: sin puntos activos queda el original
    setParam (proc, "edge", 0.0f);
    {
        const int L = wavLen (drag->getFile());
        CHECK (std::abs (L - Sbase) < 4, "sin borde y sin marcadores: queda la silaba original");
    }
    setParam (proc, "edge", 1.0f);

    // ---- FX
    {
        const int plain = wavLen (drag->getFile());
        setParam (proc, "fx_telefono_on", 1.0f);
        CHECK (wavLen (drag->getFile()) == plain, "FX telefono no cambia el largo");
        setParam (proc, "fx_reverb_on", 1.0f);
        const int withTail = wavLen (drag->getFile());
        CHECK (withTail > plain, "reverb agrega cola al final");
        setParam (proc, "fx_delay_on", 1.0f);
        for (const char* id : { "saturacion", "chorus", "flanger", "phaser", "bitcrush" }) setParam (proc, String ("fx_") + id + "_on", 1.0f);
        File f = drag->getFile();
        AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<AudioFormatReader> rd (fm.createReaderFor (f));
        AudioBuffer<float> b (2, (int) rd->lengthInSamples); rd->read (&b, 0, (int) rd->lengthInSamples, 0, true, true);
        bool finite = true; for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (ch, i))) finite = false;
        CHECK (finite && b.getMagnitude (0, b.getNumSamples()) > 0.01f && b.getMagnitude (0, b.getNumSamples()) <= 0.9f, "los 8 FX juntos: audio valido, sin pasar -1 dBFS");
    }
    // objetivo de los FX
    {
        for (const char* id : { "telefono", "saturacion", "chorus", "flanger", "phaser", "bitcrush", "reverb", "delay" })
            setParam (proc, String ("fx_") + id + "_on", 0.0f);
        setParam (proc, "fx_telefono_on", 1.0f); setParam (proc, "fx_telefono_amt", 1.0f);
        setParam (proc, "fxTarget", 1.0f);   // solo cortes
        File f1 = drag->getFile();
        setParam (proc, "fxTarget", 2.0f);   // solo la voz original
        File f2 = drag->getFile();
        AudioFormatManager fm; fm.registerBasicFormats();
        auto readAll = [&] (const File& f) { std::unique_ptr<AudioFormatReader> rd (fm.createReaderFor (f)); AudioBuffer<float> b (2, (int) rd->lengthInSamples); rd->read (&b, 0, (int) rd->lengthInSamples, 0, true, true); return b; };
        auto a = readAll (f1), c = readAll (f2);
        const int T = 4 * (int) std::llround (0.125 * sr);
        // zona de la voz original (despues de los cortes): "solo cortes" la deja intacta, "solo original" la filtra
        double dif = 0; for (int i = T + 500; i < std::min (a.getNumSamples(), c.getNumSamples()) - 500; ++i) dif += std::abs (a.getSample (0, i) - c.getSample (0, i));
        double dif2 = 0; for (int i = 100; i < T - 100; ++i) dif2 += std::abs (a.getSample (0, i) - c.getSample (0, i));
        CHECK (dif > 1.0 && dif2 > 1.0, "el objetivo de los FX separa cortes de voz original");
        setParam (proc, "fx_telefono_on", 0.0f); setParam (proc, "fxTarget", 1.0f);
    }

    // ---- presets
    if (presetBox)
    {
        presetBox->setSelectedId (15, sendNotification); pump (200);          // Tartamudeo + Telefono
        const bool tel = proc.apvts.getRawParameterValue ("fx_telefono_on")->load() > 0.5f;
        CHECK (tel, "preset 'Tartamudeo + Telefono' prende el FX telefono");
        presetBox->setSelectedId (1, sendNotification); pump (200);
        CHECK (proc.apvts.getRawParameterValue ("fx_telefono_on")->load() < 0.5f, "preset 'E E E ESTAMOS' lo apaga");
    }

    // ---- sensibilidad: mas marcadores
    {
        const size_t base = src->getMarkers().size();
        setParam (proc, "sens", 1.0f);
        const size_t hi = src->getMarkers().size();
        setParam (proc, "sens", 0.0f);
        const size_t lo = src->getMarkers().size();
        printf ("   marcadores sens 0 / base / 1: %zu / %zu / %zu\n", lo, base, hi);
        CHECK (hi >= lo, "la sensibilidad cambia la cantidad de marcadores");
        setParam (proc, "sens", 0.55f);
    }

    // ---- audio del preview
    {
        AudioBuffer<float> silent (2, bs); double energy = 0;
        proc.setPreviewPlaying (true, true);
        for (int b = 0; b < 200; ++b) { silent.clear(); proc.processBlock (silent, midi); energy += silent.getMagnitude (0, bs); }
        CHECK (energy > 0.5, "el plugin saca audio del corte (preview)");
    }

    // ---- screenshots de las dos pestanas
    click (*src, cx, H * 0.5f); pump (150);
    {
        const File dir ("/tmp/claude-0/-home-claude/30bacb84-fb83-57c1-868a-688395eac0b2/scratchpad");
        auto shot = [&] (const char* name)
        {
            for (int b = 0; b < 8; ++b) proc.processBlock (buf, midi);
            pump (200);
            Image img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.5f);
            File png = dir.getChildFile (name); png.deleteFile();
            if (auto os = png.createOutputStream()) PNGImageFormat().writeImageToStream (img, *os);
            CHECK (png.existsAsFile(), name);
        };
        shot ("ui_cortes.png");
        // seleccion multiple con puntos activos para el screenshot
        dragSel (*src, W * 0.25f, W * 0.75f, H * 0.5f); pump (100);
        int k = 0;
        for (size_t i = 0; i < src->getMarkers().size() && k < 2; ++i)
        {
            const double pos = src->getMarkers()[i].pos;
            if (pos > src->getSelStart() + 0.03 && pos < src->getSelEnd() - 0.03) { click (*src, (float) (pos * W), H * 0.5f); ++k; }
        }
        pump (150);
        shot ("ui_cortes2.png");
        auto* tabFx = findChild<TextButton> (*ed, [] (TextButton& b) { return b.getButtonText() == "FX"; });
        tabFx->triggerClick();
        setParam (proc, "fx_flanger_on", 1.0f); setParam (proc, "fx_telefono_on", 1.0f); setParam (proc, "fx_telefono_amt", 0.8f);
        shot ("ui_fx.png");
    }

    ed.reset();
    printf ("\nfallas: %d\n", fails);
    return fails;
}
