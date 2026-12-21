// Pruebas de STUTER.byMatoo: motor (grilla, rampa, fades, estéreo, tono, nivel), plugin (carga, audición,
// estado, exportar) y capturas PNG de la interfaz. Sale con código 1 si algo falla.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"

static int fails = 0;
static void check (bool ok, const juce::String& what)
{
    std::printf ("[%s] %s\n", ok ? " OK " : "FAIL", what.toRawUTF8());
    if (! ok) ++fails;
}

static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

static void snap (juce::Component& c, const juce::String& name)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    auto f = juce::File::getCurrentWorkingDirectory().getChildFile (name);
    f.deleteFile();
    juce::FileOutputStream os (f);
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::printf ("captura: %s\n", f.getFullPathName().toRawUTF8());
}

// batería sintética: bombo en cada negra y redoblante en las corcheas de en medio, 120 BPM, 2 s
static juce::AudioBuffer<float> drums (double sr)
{
    const int n = (int) (2.0 * sr);
    juce::AudioBuffer<float> b (2, n);
    b.clear();
    juce::Random rng (3);
    const double pi = juce::MathConstants<double>::pi;
    for (int hit = 0; hit < 8; ++hit)
    {
        const int s0 = (int) (hit * 0.25 * sr);
        const bool kick = hit % 2 == 0;
        double ph = 0.0;
        for (int i = 0; s0 + i < n && i < (int) (0.24 * sr); ++i)
        {
            const double t = i / sr;
            float v;
            if (kick)
            {
                const double f = 50.0 + 110.0 * std::exp (-t / 0.03);
                ph += 2.0 * pi * f / sr;
                v = (float) (0.8 * std::exp (-t / 0.12) * std::sin (ph));
            }
            else
            {
                ph += 2.0 * pi * 200.0 / sr;
                v = (float) (std::exp (-t / 0.06) * (0.35 * (rng.nextFloat() * 2.0f - 1.0f) + 0.25 * std::sin (ph)));
                v *= (float) std::min (1.0, t / 0.001);
            }
            b.addSample (0, s0 + i, v);
            b.addSample (1, s0 + i, v);
        }
    }
    return b;
}

static juce::AudioBuffer<float> sine (double sr, double hz, double secs, float amp)
{
    juce::AudioBuffer<float> b (2, (int) (secs * sr));
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const float v = amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / sr) * (float) std::min (1.0, i / (0.002 * sr));
        b.setSample (0, i, v);
        b.setSample (1, i, v);
    }
    return b;
}

static int zeroCrossings (const juce::AudioBuffer<float>& b, int s0, int s1)
{
    int z = 0;
    for (int i = s0 + 1; i < s1; ++i)
        if ((b.getSample (0, i - 1) < 0.0f) != (b.getSample (0, i) < 0.0f)) ++z;
    return z;
}

static double energy (const juce::AudioBuffer<float>& b, int ch, int s0, int s1)
{
    double e = 0.0;
    for (int i = s0; i < s1; ++i) e += (double) b.getSample (ch, i) * b.getSample (ch, i);
    return e;
}

static juce::File writeWav (const juce::AudioBuffer<float>& b, double sr, const juce::String& name)
{
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (name);
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::FileOutputStream> os (f.createOutputStream());
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), sr, 2, 24, {}, 0));
    os.release();
    w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    return f;
}

static void setParam (StuterProcessor& p, const char* id, float v)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    const double sr = 48000.0;

    std::printf ("\n=== Motor ===\n");
    const auto src = drums (sr);
    const auto on = stuter::detectOnsets (src, sr);
    check (on.size() == 8, "detecta los 8 golpes de la bateria (" + juce::String ((int) on.size()) + ")");
    bool onsetsOk = on.size() == 8;
    for (size_t i = 0; onsetsOk && i < on.size(); ++i)
        onsetsOk = std::abs (on[i] - (int) (i * 0.25 * sr)) < (int) (0.012 * sr);
    check (onsetsOk, "cada golpe en su lugar (+-12 ms)");

    stuter::Settings s;
    s.bpm = 120.0; s.grid = 4; s.length = 2; s.fadeOutPct = 0.0f; s.fadeInMs = 0.0f;
    stuter::Render r;
    stuter::render (src, on, sr, s, r);
    check (r.audio.getNumSamples() == 96000, "1 compas a 120 BPM = 2,000 s exactos (" + juce::String (r.audio.getNumSamples()) + " muestras)");
    check (r.starts.size() == 16, "1/16 en un compas = 16 repeticiones (" + juce::String ((int) r.starts.size()) + ")");
    bool grid = r.starts.size() == 16;
    for (size_t i = 0; grid && i < r.starts.size(); ++i) grid = r.starts[i] == (int) (i * 6000);
    check (grid, "repeticiones clavadas a la grilla (cada 125 ms)");
    check (std::abs (r.sliceMs - 125.0) < 0.01, "CORTE muestra 125 ms");
    bool allHit = true;
    for (auto st : r.starts) allHit = allHit && r.audio.getMagnitude (0, st, 480) > 0.3f;
    check (allHit, "cada repeticion arranca con el golpe");

    float maxJump = 0.0f;
    for (int i = 1; i < r.audio.getNumSamples(); ++i)
        maxJump = std::max (maxJump, std::abs (r.audio.getSample (0, i) - r.audio.getSample (0, i - 1)));
    check (maxJump < 0.05f, "sin clicks aun con fades en 0 (salto max " + juce::String (maxJump, 3) + ")");

    s.grid = 2; s.ramp = 2;
    stuter::render (src, on, sr, s, r);
    std::vector<int> expect;
    for (int i = 0; i < 4; ++i) expect.push_back (i * 12000);
    for (int i = 0; i < 4; ++i) expect.push_back (48000 + i * 6000);
    for (int i = 0; i < 8; ++i) expect.push_back (72000 + i * 3000);
    check (r.starts == expect, "RAMPA x4 desde 1/8: corcheas, semicorcheas y fusas (" + juce::String ((int) r.starts.size()) + " repeticiones)");

    s.grid = 3; s.ramp = 0;
    stuter::render (src, on, sr, s, r);
    check (r.starts.size() == 12 && r.starts[1] == 8000, "tresillos 1/12: 12 por compas");

    // tono: un seno de 220 Hz, 1/4 en un compás -> la última repetición sube 9 semitonos
    const auto tone = sine (sr, 220.0, 1.0, 0.5f);
    const auto toneOn = stuter::detectOnsets (tone, sr);
    stuter::Settings sp;
    sp.bpm = 120.0; sp.grid = 1; sp.length = 2; sp.pitchSt = 12.0f; sp.fadeOutPct = 0.0f;
    stuter::render (tone, toneOn, sr, sp, r);
    const int z0 = zeroCrossings (r.audio, 4000, 20000), z3 = zeroCrossings (r.audio, 76000, 92000);
    const double ratio = (double) z3 / std::max (1, z0), want = std::pow (2.0, 9.0 / 12.0);
    check (r.starts.size() == 4 && std::abs (ratio / want - 1.0) < 0.05,
           "TONO +12: la ultima repeticion suena 9 semitonos arriba (x" + juce::String (ratio, 3) + ", esperado x" + juce::String (want, 3) + ")");

    stuter::Settings ss;
    ss.bpm = 120.0; ss.grid = 2; ss.stereoPct = 100.0f;
    stuter::render (src, on, sr, ss, r);
    const double l0 = energy (r.audio, 0, 0, 12000), r0 = energy (r.audio, 1, 0, 12000);
    const double l1 = energy (r.audio, 0, 12000, 24000), r1 = energy (r.audio, 1, 12000, 24000);
    check (l0 > 1.0 && r0 < 1.0e-6 && r1 > 1.0 && l1 < 1.0e-6, "ESTEREO 100 %: una repeticion a la izquierda, la otra a la derecha");
    ss.stereoPct = 0.0f;
    stuter::render (src, on, sr, ss, r);
    float lr = 0.0f;
    for (int i = 0; i < r.audio.getNumSamples(); ++i) lr = std::max (lr, std::abs (r.audio.getSample (0, i) - r.audio.getSample (1, i)));
    check (lr < 1.0e-6f, "ESTEREO 0 %: queda igual que el original");

    juce::AudioBuffer<float> square (2, 48000);
    for (int i = 0; i < 48000; ++i) { const float v = (i / 100) % 2 ? 1.0f : -1.0f; square.setSample (0, i, v); square.setSample (1, i, v); }
    stuter::Settings sq;
    sq.bpm = 120.0; sq.grid = 4; sq.fadeOutPct = 100.0f; sq.fadeInMs = 20.0f;   // las repeticiones se pisan con colas largas
    stuter::render (square, stuter::detectOnsets (square, sr), sr, sq, r);
    check (r.audio.getMagnitude (0, r.audio.getNumSamples()) <= juce::Decibels::decibelsToGain (-0.2f) + 1.0e-4f, "nunca pasa de -0,2 dBFS");

    stuter::Settings sl;
    sl.bpm = 90.0; sl.length = 0;
    stuter::render (src, on, sr, sl, r);
    check (r.audio.getNumSamples() == 32000, "1/4 de compas a 90 BPM = 0,667 s (" + juce::String (r.audio.getNumSamples()) + ")");

    // KEY: 1/32 con RAMPA x8 a 120 BPM -> etapas de 16, 32, 64 y 128 Hz; con KEY = A quedan en 16 (no zumba), 27,5, 55 y 110 Hz
    stuter::Settings sk;
    sk.bpm = 120.0; sk.grid = 6; sk.ramp = 3; sk.length = 2;
    stuter::render (src, on, sr, sk, r);
    const auto offStarts = r.starts;
    check (r.buzzHz == 0.0 && offStarts.size() >= 2 && offStarts.back() - offStarts[offStarts.size() - 2] == 375,
           "KEY OFF: el zumbido final queda en la grilla (128 Hz, cada 375 muestras)");
    sk.key = 10;   // A
    stuter::render (src, on, sr, sk, r);
    check (std::abs (r.buzzHz - 110.0) < 1.0e-6, "KEY A: el zumbido mas rapido queda en La (110 Hz) (" + juce::String (r.buzzHz, 2) + " Hz)");
    auto contains = [] (const std::vector<int>& v, int x) { return std::find (v.begin(), v.end(), x) != v.end(); };
    check (contains (r.starts, 0) && contains (r.starts, 48000) && contains (r.starts, 72000) && contains (r.starts, 84000)
               && r.starts.back() < 96000 && r.audio.getNumSamples() == 96000,
           "KEY: cada etapa sigue arrancando en la grilla y el fill dura lo mismo");
    bool tuned = true;
    double maxErr = 0.0;
    for (size_t i = 1; i < r.starts.size(); ++i)
    {
        const int a = r.starts[i - 1], b = r.starts[i];
        if (a < 84000 || b >= 96000 - 437) continue;   // solo la ultima etapa, sin la repeticion cortada del final
        const double err = std::abs ((b - a) - sr / 110.0);
        maxErr = std::max (maxErr, err);
        tuned = tuned && err <= 1.0;
    }
    bool stage1 = true;
    for (size_t i = 1; i < r.starts.size(); ++i)
        if (r.starts[i - 1] >= 48000 && r.starts[i] < 72000 - 1746)
            stage1 = stage1 && std::abs ((r.starts[i] - r.starts[i - 1]) - sr / 27.5) <= 1.0;
    bool stage0 = true;
    for (size_t i = 1; i < r.starts.size() && r.starts[i] < 48000; ++i)
        stage0 = stage0 && r.starts[i] - r.starts[i - 1] == 3000;
    check (tuned && stage1 && stage0, "KEY A: repeticiones cada 436,4 muestras (110 Hz) y 1745,5 (27,5 Hz); lo que no zumba no cambia (error max "
                                          + juce::String (maxErr, 2) + ")");
    check (r.audio.getMagnitude (0, r.audio.getNumSamples()) <= juce::Decibels::decibelsToGain (-0.2f) + 1.0e-4f, "KEY: nunca pasa de -0,2 dBFS");
    sk.key = 1;    // C
    stuter::render (src, on, sr, sk, r);
    check (std::abs (r.buzzHz - 440.0 * std::pow (2.0, -21.0 / 12.0)) < 1.0e-6, "KEY C: el zumbido queda en Do (130,81 Hz) (" + juce::String (r.buzzHz, 2) + " Hz)");
    sk.ramp = 0; sk.grid = 4; sk.key = 10;
    stuter::render (src, on, sr, sk, r);
    check (r.buzzHz == 0.0 && r.starts.size() == 16 && r.starts[1] == 6000, "KEY sin zumbido (1/16 sin rampa): no cambia nada");

    std::printf ("\n=== Plugin ===\n");
    auto wavFile = writeWav (drums (44100.0), 44100.0, "stuter_test_drums.wav");
    auto proc = std::make_unique<StuterProcessor>();
    proc->stopTimerForTest();
    proc->setPlayConfigDetails (2, 2, sr, 512);
    proc->prepareToPlay (sr, 512);
    juce::String err;
    check (proc->loadFile (wavFile, err), "carga un WAV a 44,1 kHz " + err);
    const auto& pr = proc->getRender();
    check (pr.numHits == 8, "encuentra los 8 golpes despues de convertir a 48 kHz (" + juce::String (pr.numHits) + ")");
    check (pr.audio.getNumSamples() == 90000, "sin Ableton usa el BPM manual (128): 1 compas = 90000 muestras (" + juce::String (pr.audio.getNumSamples()) + ")");

    juce::AudioBuffer<float> io (2, 512);
    juce::MidiBuffer midi;
    proc->play (StuterProcessor::kStop);
    for (int i = 0; i < 512; ++i) { io.setSample (0, i, 0.3f * std::sin (i * 0.05f)); io.setSample (1, i, -0.2f); }
    juce::AudioBuffer<float> in (io);
    proc->processBlock (io, midi);
    bool same = true;
    for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < 512; ++i) same = same && io.getSample (ch, i) == in.getSample (ch, i);
    check (same, "el audio del canal pasa sin tocar");

    proc->play (StuterProcessor::kResult);
    io.clear();
    proc->processBlock (io, midi);
    bool plays = true;
    for (int i = 0; i < 512; ++i) plays = plays && std::abs (io.getSample (0, i) - pr.audio.getSample (0, i)) < 1.0e-6f;
    check (plays && io.getMagnitude (0, 512) > 0.01f, "RESULTADO suena el fill");
    for (int b = 0; b < 200 && proc->playing() != StuterProcessor::kStop; ++b) { io.clear(); proc->processBlock (io, midi); }
    check (proc->playing() == StuterProcessor::kStop, "al terminar el fill se frena solo");

    setParam (*proc, "grid", 6.0f);
    setParam (*proc, "hit", 2.0f);
    proc->refresh();
    check (proc->getRender().starts.size() == 32 && proc->getRender().hitUsed == 2, "cambiar la grilla a 1/32 y el golpe re-renderiza solo");

    juce::MemoryBlock state;
    proc->getStateInformation (state);
    {
        auto p2 = std::make_unique<StuterProcessor>();
        p2->stopTimerForTest();
        p2->prepareToPlay (sr, 512);
        p2->setStateInformation (state.getData(), (int) state.getSize());
        p2->refresh();
        check (p2->hasSource() && p2->getSourceFile() == wavFile && (int) p2->apvts.getRawParameterValue ("grid")->load() == 6
                   && p2->getRender().hitUsed == 2,
               "al reabrir el proyecto vuelve el sonido, la grilla y el golpe");
    }

    const auto out = proc->writeRenderToFile();
    {
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (out));
        check (rd != nullptr && rd->lengthInSamples == proc->getRender().audio.getNumSamples() && (int) rd->sampleRate == 48000,
               "EXPORTAR / arrastrar escribe el WAV del fill (" + out.getFileName() + ")");
        rd.reset();
        out.deleteFile();
    }
    check (! proc->loadFile (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("no-existe.wav"), err) && err.isNotEmpty(),
           "un archivo que no es audio avisa sin romper nada");

    std::printf ("\n=== Interfaz ===\n");
    {
        auto empty = std::make_unique<StuterProcessor>();
        empty->stopTimerForTest();
        empty->prepareToPlay (sr, 512);
        std::unique_ptr<juce::AudioProcessorEditor> ed (empty->createEditor());
        pump (100);
        snap (*ed, "stuter_ui_empty.png");
    }
    setParam (*proc, "grid", 4.0f);
    setParam (*proc, "hit", 0.0f);
    setParam (*proc, "ramp", 3.0f);
    setParam (*proc, "key", 10.0f);
    setParam (*proc, "fade_out", 45.0f);
    setParam (*proc, "stereo", 35.0f);
    setParam (*proc, "pitch", 5.0f);
    proc->refresh();
    check (std::abs (proc->getRender().buzzHz - 55.0) < 1.0e-6 && proc->describeRender().contains ("KEY A"),
           "plugin: KEY A con 1/16 x8 a 128 BPM afina el zumbido a 55 Hz (" + proc->describeRender() + ")");
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditor());
    proc->play (StuterProcessor::kResult);
    for (int b = 0; b < 40; ++b) { io.clear(); proc->processBlock (io, midi); }
    pump (150);
    snap (*ed, "stuter_ui.png");
    check (ed->getWidth() == 980 && ed->getHeight() == 640, "interfaz 980 x 640");
    ed.reset();
    wavFile.deleteFile();

    std::printf ("\n%s (%d fallas)\n", fails == 0 ? "TODO OK" : "HAY FALLAS", fails);
    return fails == 0 ? 0 : 1;
}
