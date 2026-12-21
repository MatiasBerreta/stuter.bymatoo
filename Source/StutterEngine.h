// STUTER.byMatoo · motor de stutter (sin interfaz, se prueba solo en Tests/StuterTest.cpp)
//
// Toma un sonido, busca sus golpes (transientes) y arma un fill a tempo: repite el golpe elegido
// en la grilla (1/2 a 1/32, con tresillos), con fades para que no haya clicks, paneo alternado,
// rampa de velocidad (cada etapa duplica la grilla) y rampa de tono. Todo se renderiza offline.
#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include <cmath>
#include <algorithm>

namespace stuter
{
inline const juce::StringArray& gridNames()
{
    static const juce::StringArray a { "1/2", "1/4", "1/8", "1/12", "1/16", "1/24", "1/32" };
    return a;
}
// duración de una repetición, en negras (1/12 = tresillo de corchea, 1/24 = tresillo de semicorchea)
inline double gridBeats (int i)
{
    static const double d[] { 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
    return d[juce::jlimit (0, 6, i)];
}

inline const juce::StringArray& lengthNames()
{
    static const juce::StringArray a { "1/4", "1/2", "1", "2", "4" };   // compases de 4/4
    return a;
}
inline double lengthBeats (int i)
{
    static const double d[] { 1.0, 2.0, 4.0, 8.0, 16.0 };
    return d[juce::jlimit (0, 4, i)];
}

inline const juce::StringArray& rampNames()
{
    static const juce::StringArray a { "OFF", "x2", "x4", "x8" };   // cuántas veces se duplica la grilla
    return a;
}

// KEY: cuando las repeticiones son tan rápidas que se oyen como un zumbido (20 Hz o más),
// su velocidad se ajusta a la nota elegida (en la octava más cercana), así el zumbido queda afinado.
inline const juce::StringArray& keyNames()
{
    static const juce::StringArray a { "OFF", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return a;
}
constexpr double buzzMinHz = 20.0;

// frecuencia de la nota `key` (1 = C ... 12 = B) más cercana a `hz`
inline double nearestKeyHz (int key, double hz)
{
    const double f0 = 440.0 * std::pow (2.0, ((juce::jlimit (1, 12, key) - 1) - 9) / 12.0);   // octava 4
    return f0 * std::pow (2.0, std::round (std::log2 (hz / f0)));
}

struct Settings
{
    int grid = 4;            // 1/16
    int length = 2;          // 1 compás
    int ramp = 0;            // sin rampa
    float fadeInMs = 1.0f;   // 0..20 ms (siempre hay al menos 0,5 ms)
    float fadeOutPct = 30.0f;// 0..100 % de cada repetición (siempre al menos 2 ms)
    float stereoPct = 0.0f;  // 0..100 % de paneo alternado
    float pitchSt = 0.0f;    // -12..+12 semitonos al final del fill
    double bpm = 128.0;
    int hit = 0;             // qué golpe del sonido se repite
    int key = 0;             // 0 = OFF, 1..12 = C..B
};

struct Render
{
    juce::AudioBuffer<float> audio;     // estéreo
    std::vector<int> starts;            // inicio de cada repetición (muestras)
    double sliceMs = 0.0;               // largo de una repetición de la grilla elegida
    int hitUsed = 0, numHits = 0;
    float gain = 1.0f;                  // ganancia aplicada para no pasar de -0,2 dBFS
    double buzzHz = 0.0;                // nota del zumbido más rápido afinado con KEY (0 = ninguno)
};

//==============================================================================
// Golpes: suba rápida de energía (más de 8 dB en 30 ms) por encima del piso de -35 dB del pico.
inline std::vector<int> detectOnsets (const juce::AudioBuffer<float>& src, double sr)
{
    std::vector<int> out;
    const int n = src.getNumSamples();
    if (n <= 0) return out;
    const int hop = std::max (1, (int) std::lround (sr * 0.005));
    const int frames = n / hop + 1;
    std::vector<float> e ((size_t) frames, -120.0f);
    float maxDb = -120.0f;
    for (int f = 0; f < frames; ++f)
    {
        double sum = 0.0;
        int cnt = 0;
        for (int i = f * hop; i < std::min (n, (f + 2) * hop); ++i, ++cnt)
            for (int ch = 0; ch < src.getNumChannels(); ++ch)
            {
                const double x = src.getSample (ch, i);
                sum += x * x;
            }
        const float db = cnt > 0 ? (float) (10.0 * std::log10 (sum / (cnt * src.getNumChannels()) + 1.0e-12)) : -120.0f;
        e[(size_t) f] = db;
        maxDb = std::max (maxDb, db);
    }
    const float floorDb = maxDb - 35.0f;
    const int pre = (int) std::lround (sr * 0.002);   // 2 ms antes del golpe (el fade de entrada lo suaviza)
    int last = -1000;
    for (int f = 0; f < frames; ++f)
    {
        if (e[(size_t) f] < floorDb) continue;
        float lo = 0.0f;
        bool first = true;
        for (int k = std::max (0, f - 6); k < f; ++k) { lo = first ? e[(size_t) k] : std::min (lo, e[(size_t) k]); first = false; }
        const bool rise = (f == 0) || (out.empty() && e[(size_t) std::max (0, f - 1)] < floorDb) || e[(size_t) f] - lo > 8.0f;
        if (rise && f - last >= 12)   // al menos 60 ms entre golpes
        {
            out.push_back (std::max (0, f * hop - pre));
            last = f;
        }
    }
    if (out.empty()) out.push_back (0);
    return out;
}

// interpolación cúbica (Hermite) para la rampa de tono
inline float readAt (const float* x, int n, double pos)
{
    const int i = (int) std::floor (pos);
    if (i < -1 || i >= n) return 0.0f;
    const float t = (float) (pos - i);
    auto s = [&] (int k) { return (k >= 0 && k < n) ? x[k] : 0.0f; };
    const float y0 = s (i - 1), y1 = s (i), y2 = s (i + 1), y3 = s (i + 2);
    const float c1 = 0.5f * (y2 - y0);
    const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * t + c2) * t + c1) * t + y1;
}

inline void render (const juce::AudioBuffer<float>& src, const std::vector<int>& onsets, double sr, const Settings& s, Render& out)
{
    const double bpm = juce::jlimit (20.0, 400.0, s.bpm);
    const double beat = 60.0 / bpm * sr;
    const int total = (int) std::lround (lengthBeats (s.length) * beat);
    out.audio.setSize (2, std::max (1, total), false, false, true);
    out.audio.clear();
    out.starts.clear();
    out.numHits = (int) onsets.size();
    out.sliceMs = gridBeats (s.grid) * 60.0 / bpm * 1000.0;
    out.gain = 1.0f;
    out.buzzHz = 0.0;
    if (src.getNumSamples() == 0 || onsets.empty() || total <= 0) { out.hitUsed = 0; return; }

    out.hitUsed = juce::jlimit (0, (int) onsets.size() - 1, s.hit);
    const int start = onsets[(size_t) out.hitUsed];
    const int srcN = src.getNumSamples();
    const float* in[2] { src.getReadPointer (0), src.getReadPointer (src.getNumChannels() > 1 ? 1 : 0) };

    // etapas de la rampa: cada una dura la mitad de lo que queda y duplica la velocidad
    struct Stage { double begin, end, slot; };
    std::vector<Stage> stages;
    double slot = gridBeats (s.grid) * beat;
    double t = 0.0;
    const int doublings = juce::jlimit (0, 3, s.ramp);
    for (int d = 0; d <= doublings && t < total - 0.5; ++d)
    {
        double dur = total - t;
        if (d < doublings)
            dur = std::min (dur, std::max (slot, std::round ((total - t) * 0.5 / slot) * slot));
        stages.push_back ({ t, t + dur, slot });
        t += dur;
        slot *= 0.5;
    }

    // KEY: las etapas que zumban repiten a la frecuencia de la nota (cada etapa sigue terminando en la grilla)
    if (s.key > 0)
        for (auto& st : stages)
        {
            const double hz = sr / st.slot;
            if (hz < buzzMinHz) continue;
            const double tuned = nearestKeyHz (s.key, hz);
            st.slot = sr / tuned;
            out.buzzHz = tuned;
        }

    float* o[2] { out.audio.getWritePointer (0), out.audio.getWritePointer (1) };
    const double pi = juce::MathConstants<double>::pi;
    int k = 0;
    for (auto& st : stages)
        for (int i = 0;; ++i, ++k)
        {
            const double ts = st.begin + i * st.slot;
            if (ts >= st.end - 0.5) break;
            const int t0 = (int) std::lround (ts);
            const int len = std::min ((int) std::lround (std::min (st.slot, st.end - ts)), total - t0);
            if (len <= 0) break;
            out.starts.push_back (t0);

            const double semis = s.pitchSt * (ts / total);
            const double rate = std::pow (2.0, semis / 12.0);
            const int fi = std::min (len / 2, std::max ((int) (0.0005 * sr), (int) (s.fadeInMs * 0.001 * sr)));
            const int fo = std::min (len - fi, std::max ((int) (0.002 * sr), (int) (s.fadeOutPct * 0.01 * len)));
            const float p = (k % 2 == 0 ? -1.0f : 1.0f) * juce::jlimit (0.0f, 1.0f, s.stereoPct * 0.01f);
            const float gl = p > 0.0f ? 1.0f - p : 1.0f;   // ley de balance: el centro no cambia de nivel
            const float gr = p < 0.0f ? 1.0f + p : 1.0f;

            for (int j = 0; j < len; ++j)
            {
                float g = 1.0f;
                if (j < fi) g = (float) (0.5 - 0.5 * std::cos (pi * (j + 0.5) / fi));
                const int toEnd = len - 1 - j;
                if (toEnd < fo) g *= (float) (0.5 - 0.5 * std::cos (pi * (toEnd + 0.5) / fo));
                const double pos = start + j * rate;
                if (pos >= srcN) break;   // el sonido terminó: silencio hasta la próxima repetición
                o[0][t0 + j] += g * gl * readAt (in[0], srcN, pos);
                o[1][t0 + j] += g * gr * readAt (in[1], srcN, pos);
            }
        }

    const float peak = out.audio.getMagnitude (0, total);
    const float maxOut = juce::Decibels::decibelsToGain (-0.2f);
    if (peak > maxOut)
    {
        out.gain = maxOut / peak;
        out.audio.applyGain (out.gain);
    }
}
} // namespace stuter
