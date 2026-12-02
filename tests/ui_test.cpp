// Test de flujo completo: audio -> captura -> seleccion -> render -> preview -> WAV arrastrable -> screenshot
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstdio>

using namespace juce;

static int fails = 0;
#define CHECK(c, msg) do { bool ok_ = (c); printf ("%-58s %s\n", msg, ok_ ? "OK" : "FAIL"); if (! ok_) ++fails; } while (0)

static void pump (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); }

static MouseEvent makeEvent (Component& c, Point<float> p, Point<float> down, bool dragged)
{
    return MouseEvent (Desktop::getInstance().getMainMouseSource(), p, ModifierKeys(), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                       &c, &c, Time::getCurrentTime(), down, Time::getCurrentTime(), 1, dragged);
}

template <typename T>
static T* findChild (Component& parent, std::function<bool (T&)> pred = {})
{
    for (auto* c : parent.getChildren())
        if (auto* t = dynamic_cast<T*> (c))
            if (! pred || pred (*t)) return t;
    return nullptr;
}

int main()
{
    ScopedJuceInitialiser_GUI init;
    const double sr = 44100.0; const int bs = 512;

    VaivenProcessor proc;
    proc.setPlayConfigDetails (2, 2, sr, bs);
    proc.prepareToPlay (sr, bs);

    std::unique_ptr<AudioProcessorEditor> ed (proc.createEditor());
    auto* editor = dynamic_cast<VaivenEditor*> (ed.get());
    CHECK (editor != nullptr, "editor creado");
    ed->setBounds (0, 0, ed->getWidth(), ed->getHeight());

    // "voz" sintetica: silabas con formantes + algo de ruido, 10 s
    Random rnd (42);
    double ph = 0; const int totalBlocks = (int) (10.0 * sr / bs);
    AudioBuffer<float> buf (2, bs); MidiBuffer midi;
    for (int b = 0; b < totalBlocks; ++b)
    {
        for (int s = 0; s < bs; ++s)
        {
            const double t = (b * bs + s) / sr;
            const double syl = std::fmod (t, 0.5) / 0.5;
            const float env = (float) (std::sin (syl * MathConstants<double>::pi) * (0.4 + 0.3 * std::sin (t * 1.7)));
            const double f0 = 180.0 + 60.0 * std::sin (t * 2.0);
            ph += f0 / sr * MathConstants<double>::twoPi;
            float v = 0.0f;
            for (int h = 1; h <= 8; ++h) v += (float) std::sin (ph * h) / (float) h;
            v = v * 0.35f * env + 0.01f * (rnd.nextFloat() - 0.5f);
            buf.setSample (0, s, v); buf.setSample (1, s, v * 0.9f);
        }
        proc.processBlock (buf, midi);
        if (b % 40 == 0) pump (1);
    }
    pump (400);

    auto* captureBtn = findChild<TextButton> (*ed, [] (TextButton& b) { return b.getButtonText() == "CAPTURAR"; });
    CHECK (captureBtn != nullptr, "boton CAPTURAR existe");
    auto* src = findChild<WaveView> (*ed);
    CHECK (src != nullptr && ! src->hasSelection(), "onda fuente sin seleccion al inicio");

    captureBtn->triggerClick();
    pump (50);
    CHECK (captureBtn->getButtonText() == "VOLVER A LIVE", "captura congelada");

    // seleccionar con el mouse entre 25% y 60% del ancho
    const float w = (float) src->getWidth(), y = (float) src->getHeight() * 0.5f;
    Point<float> a (w * 0.25f, y), z (w * 0.60f, y);
    src->mouseDown (makeEvent (*src, a, a, false));
    for (int i = 1; i <= 10; ++i) { auto p = a + (z - a) * ((float) i / 10.0f); src->mouseDrag (makeEvent (*src, p, a, true)); }
    src->mouseUp (makeEvent (*src, z, a, true));
    pump (100);
    CHECK (src->hasSelection(), "seleccion creada con el mouse");
    CHECK (std::abs (src->getSelStart() - 0.25) < 0.01 && std::abs (src->getSelEnd() - 0.60) < 0.01, "limites de seleccion correctos");

    auto* drag = findChild<DragWavButton>(*ed);
    CHECK (drag != nullptr && drag->active, "boton ARRASTRAR WAV activado tras elegir");
    CHECK (proc.previewOn.load(), "preview arranca solo al elegir");

    // el audio thread reproduce el chop
    AudioBuffer<float> silent (2, bs); double energy = 0;
    for (int b = 0; b < 200; ++b) { silent.clear(); proc.processBlock (silent, midi); energy += silent.getMagnitude (0, bs); }
    CHECK (energy > 0.5, "el plugin saca audio del chop (preview)");

    // WAV para arrastrar
    File f = drag->getFile();
    CHECK (f.existsAsFile() && f.hasFileExtension ("wav"), "WAV generado para arrastrar");
    AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> rd (fm.createReaderFor (f));
    CHECK (rd != nullptr && rd->numChannels == 2 && rd->bitsPerSample == 24 && std::abs (rd->sampleRate - sr) < 1, "WAV valido: estereo 24-bit, sr correcto");
    if (rd)
    {
        const double bpm = proc.hostBpm.load();
        const double expectLen = 8 * (60.0 / bpm) * 0.25 * sr;   // preset por defecto: 8 cortes 1/16
        printf ("   WAV: %s  %lld muestras (esperado ~%.0f)  bpm=%.1f\n", f.getFileName().toRawUTF8(), (long long) rd->lengthInSamples, expectLen, bpm);
        CHECK (std::abs ((double) rd->lengthInSamples - expectLen) < 64, "duracion del WAV sincronizada al BPM");
    }

    // cambiar preset -> re-render automatico
    auto* presetBox = findChild<ComboBox> (*ed, [] (ComboBox& c) { return c.getText() == "Presets"; });
    CHECK (presetBox != nullptr, "combo de presets existe");
    if (presetBox) { presetBox->setSelectedId (8, sendNotification); pump (200); }   // Reverse Swell
    File f2 = drag->getFile();
    std::unique_ptr<AudioFormatReader> rd2 (fm.createReaderFor (f2));
    CHECK (rd2 != nullptr && rd2->lengthInSamples > 0 && rd2->lengthInSamples != (rd ? rd->lengthInSamples : 0), "cambiar de preset re-renderiza el WAV");

    // screenshot
    for (int b = 0; b < 8; ++b) proc.processBlock (buf, midi);
    pump (200);
    Image img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.5f);
    File png ("/tmp/claude-0/-home-claude/30bacb84-fb83-57c1-868a-688395eac0b2/scratchpad/ui.png");
    png.deleteFile();
    if (auto os = png.createOutputStream()) { PNGImageFormat().writeImageToStream (img, *os); }
    CHECK (png.existsAsFile(), "screenshot guardado");

    // volver a live
    captureBtn->triggerClick(); pump (50);
    CHECK (captureBtn->getButtonText() == "CAPTURAR" && ! drag->active, "volver a LIVE limpia el estado");

    ed.reset();
    printf ("\nfallas: %d\n", fails);
    return fails;
}
