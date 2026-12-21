#include "PluginEditor.h"

using namespace stuterui;

static juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

static float textWidth (const juce::Font& f, const juce::String& s)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (f, s, 0.0f, 0.0f);
    return ga.getBoundingBox (0, -1, true).getWidth();
}

namespace stuterui
{
juce::Font mono (float h, bool bold)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h, bold ? juce::Font::bold : juce::Font::plain));
}

juce::Font sans (float h, bool bold)
{
    return juce::Font (juce::FontOptions ("Segoe UI", h, bold ? juce::Font::bold : juce::Font::plain));
}

//==============================================================================
Look::Look()
{
    setColour (juce::Slider::textBoxTextColourId, col::yellow);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, col::yellow.withAlpha (0.3f));
    setColour (juce::Label::textColourId, col::yellow);
    setColour (juce::TextEditor::textColourId, col::yellow);
    setColour (juce::TextEditor::backgroundColourId, col::panel);
    setColour (juce::TextEditor::highlightColourId, col::yellow.withAlpha (0.3f));
    setColour (juce::CaretComponent::caretColourId, col::yellow);
    setColour (juce::BubbleComponent::backgroundColourId, col::panel);
    setColour (juce::BubbleComponent::outlineColourId, col::line);
    setColour (juce::TooltipWindow::textColourId, col::yellow);
}

void Look::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState() && b.getClickingTogglesState();
    const bool playing = b.getToggleState() && (bool) b.getProperties()["play"];
    if (on || playing)
    {
        // encendido: amarillo con brillo
        g.setColour (col::yellow.withAlpha (0.25f));
        g.fillRoundedRectangle (r.expanded (2.0f), 6.0f);
        g.setGradientFill (juce::ColourGradient (col::yellowHi, r.getX(), r.getY(), col::yellow, r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 4.0f);
    }
    else
    {
        auto c = col::btn;
        if (over) c = c.brighter (0.25f);
        if (down) c = c.brighter (0.4f);
        g.setGradientFill (juce::ColourGradient (c.brighter (0.08f), r.getX(), r.getY(), c.darker (0.2f), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (col::line);
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
    }
    if (! b.isEnabled())
    {
        g.setColour (col::bg.withAlpha (0.55f));
        g.fillRoundedRectangle (r, 4.0f);
    }
}

void Look::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const bool lit = b.getToggleState() && (b.getClickingTogglesState() || (bool) b.getProperties()["play"]);
    const auto ink = lit ? juce::Colour (0xff141414) : (b.isEnabled() ? col::text : col::dim);
    auto r = b.getLocalBounds().toFloat();

    // flechas dibujadas (golpe anterior / siguiente)
    const int tri = (int) b.getProperties()["tri"];
    if (tri != 0)
    {
        juce::Path p;
        const float cx = r.getCentreX(), cy = r.getCentreY(), s = 5.0f;
        if (tri < 0) p.addTriangle (cx + s * 0.6f, cy - s, cx + s * 0.6f, cy + s, cx - s * 0.8f, cy);
        else         p.addTriangle (cx - s * 0.6f, cy - s, cx - s * 0.6f, cy + s, cx + s * 0.8f, cy);
        g.setColour (ink);
        g.fillPath (p);
        return;
    }

    g.setFont (mono (12.0f, true));
    if ((bool) b.getProperties()["play"])
    {
        // ícono de play (o stop mientras suena) + texto
        const float s = 5.0f, x = r.getX() + 14.0f, cy = r.getCentreY();
        g.setColour (lit ? ink : col::yellow);
        if (b.getToggleState()) g.fillRect (x - s * 0.8f, cy - s * 0.8f, s * 1.6f, s * 1.6f);
        else
        {
            juce::Path p;
            p.addTriangle (x - s * 0.7f, cy - s, x - s * 0.7f, cy + s, x + s, cy);
            g.fillPath (p);
        }
        g.setColour (ink);
        g.drawText (b.getButtonText(), r.withTrimmedLeft (26.0f), juce::Justification::centredLeft);
        return;
    }
    g.setColour (ink);
    g.drawText (b.getButtonText(), r, juce::Justification::centred);
}

void Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    const float d = std::min (r.getWidth(), r.getHeight());
    r = r.withSizeKeepingCentre (d, d);
    const auto c = r.getCentre();
    const float rad = d * 0.5f;

    // arco de fondo y de valor (desde el centro si el rango es bipolar)
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float aZero = bipolar ? a0 + (a1 - a0) * (float) ((0.0 - s.getMinimum()) / (s.getMaximum() - s.getMinimum())) : a0;
    const float aVal = a0 + pos * (a1 - a0);
    juce::Path bgArc, valArc;
    bgArc.addCentredArc (c.x, c.y, rad - 2.0f, rad - 2.0f, 0.0f, a0, a1, true);
    g.setColour (col::line);
    g.strokePath (bgArc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    valArc.addCentredArc (c.x, c.y, rad - 2.0f, rad - 2.0f, 0.0f, std::min (aZero, aVal), std::max (aZero, aVal), true);
    g.setColour (col::yellow.withAlpha (0.25f));
    g.strokePath (valArc, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (col::yellow);
    g.strokePath (valArc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // perilla metálica
    const float kr = rad - 8.0f;
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillEllipse (c.x - kr, c.y - kr + 2.0f, kr * 2.0f, kr * 2.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4c52), c.x, c.y - kr, juce::Colour (0xff15161a), c.x, c.y + kr, false));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
    g.setColour (juce::Colour (0xff5a5c62));
    g.drawEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f, 1.0f);
    const float ki = kr * 0.72f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2c2d32), c.x, c.y + ki, juce::Colour (0xff3b3d43), c.x, c.y - ki, false));
    g.fillEllipse (c.x - ki, c.y - ki, ki * 2.0f, ki * 2.0f);

    // indicador
    juce::Path ptr;
    ptr.addRoundedRectangle (-1.5f, -kr + 3.0f, 3.0f, kr * 0.45f, 1.5f);
    g.setColour (col::yellow);
    g.fillPath (ptr, juce::AffineTransform::rotation (aVal).translated (c.x, c.y));
}

void Look::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float, float, float,
                             juce::Slider::SliderStyle, juce::Slider&)
{
    // BPM manual: caja de lectura (el número lo dibuja el texto del slider encima)
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (0.5f);
    g.setColour (col::panel);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (col::line);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
}

//==============================================================================
void WaveView::rebuild (const juce::AudioBuffer<float>& a, int numCols, std::vector<float>& out) const
{
    out.assign ((size_t) std::max (0, numCols), 0.0f);
    const int n = a.getNumSamples();
    if (n <= 1 || numCols <= 0) return;
    for (int c = 0; c < numCols; ++c)
    {
        const int s0 = (int) ((juce::int64) n * c / numCols);
        const int s1 = std::max (s0 + 1, (int) ((juce::int64) n * (c + 1) / numCols));
        float m = 0.0f;
        for (int ch = 0; ch < a.getNumChannels(); ++ch)
            m = std::max (m, a.getMagnitude (ch, s0, std::min (n, s1) - s0));
        out[(size_t) c] = m;
    }
}

void WaveView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (col::panel);
    g.fillRoundedRectangle (r, 6.0f);

    // vidrio: brillo suave arriba
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.035f), 0.0f, r.getY(), juce::Colours::transparentWhite, 0.0f, r.getY() + r.getHeight() * 0.45f, false));
    g.fillRoundedRectangle (r, 6.0f);

    const auto& rd = proc.getRender();
    const bool has = proc.hasSource();
    const bool showOrig = proc.playing() == StuterProcessor::kOriginal;
    auto plot = r.reduced (16.0f, 30.0f);

    // grilla de fondo
    g.setColour (col::line.withAlpha (0.45f));
    for (int i = 1; i < 16; ++i)
        g.fillRect (plot.getX() + plot.getWidth() * i / 16.0f, plot.getY(), 1.0f, plot.getHeight());
    g.setColour (col::line.withAlpha (0.8f));
    g.fillRect (plot.getX(), plot.getCentreY(), plot.getWidth(), 1.0f);

    if (! has)
    {
        g.setColour (dropHighlight ? col::yellow : col::dim.withAlpha (0.6f));
        juce::Path dash;
        dash.addRoundedRectangle (r.reduced (14.0f), 6.0f);
        juce::Path dashed;
        const float len[] { 6.0f, 5.0f };
        juce::PathStrokeType (1.2f).createDashedStroke (dashed, dash, len, 2);
        g.fillPath (dashed);
        g.setColour (dropHighlight ? col::yellow : col::text);
        g.setFont (sans (22.0f, true));
        g.drawText (u8 ("SOLT\xc3\x81 UN SONIDO AC\xc3\x81"), r.withTrimmedBottom (30.0f), juce::Justification::centred);
        g.setColour (col::dim);
        g.setFont (mono (12.0f));
        g.drawText (u8 ("kick, snare, vocal, loop\xe2\x80\xa6  \xc2\xb7  o toc\xc3\xa1 CARGAR"), r.withTrimmedTop (40.0f), juce::Justification::centred);
        return;
    }

    const int barW = 3, gap = 2;
    const int numCols = std::max (1, (int) plot.getWidth() / (barW + gap));
    if (cachedSerial != proc.getRenderSerial() || cachedWidth != numCols)
    {
        rebuild (rd.audio, numCols, cols);
        rebuild (proc.getSource(), numCols, origCols);
        cachedSerial = proc.getRenderSerial();
        cachedWidth = numCols;
    }
    const auto& data = showOrig ? origCols : cols;
    float peak = 1.0e-4f;
    for (auto v : data) peak = std::max (peak, v);
    const float scale = 0.95f / peak;

    // marcas de cada repetición
    if (! showOrig && rd.audio.getNumSamples() > 1)
    {
        g.setColour (col::yellow.withAlpha (0.16f));
        for (auto s : rd.starts)
            g.fillRect (plot.getX() + plot.getWidth() * (float) s / rd.audio.getNumSamples(), r.getY() + 10.0f, 1.0f, r.getHeight() - 20.0f);
    }

    const auto top = showOrig ? col::text.withAlpha (0.75f) : col::yellowHi;
    const auto bot = showOrig ? col::dim : col::yellow;
    for (int c = 0; c < (int) data.size(); ++c)
    {
        const float hgt = std::max (1.5f, data[(size_t) c] * scale * plot.getHeight() * 0.5f);
        const float x = plot.getX() + c * (barW + gap);
        juce::Rectangle<float> bar (x, plot.getCentreY() - hgt, (float) barW, hgt * 2.0f);
        g.setColour (bot.withAlpha (0.13f));
        g.fillRect (bar.expanded (1.5f, 2.0f));   // brillo
        g.setGradientFill (juce::ColourGradient (top, x, bar.getY(), bot, x, plot.getCentreY(), false));
        g.fillRect (bar.withHeight (hgt));
        g.setGradientFill (juce::ColourGradient (bot, x, plot.getCentreY(), top, x, bar.getBottom(), false));
        g.fillRect (bar.withTrimmedTop (hgt));
    }

    // reproducción
    const double prog = proc.playProgress();
    if (prog >= 0.0)
    {
        const float px = plot.getX() + (float) prog * plot.getWidth();
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.fillRect (px - 2.0f, r.getY() + 8.0f, 5.0f, r.getHeight() - 16.0f);
        g.setColour (juce::Colours::white);
        g.fillRect (px, r.getY() + 8.0f, 1.0f, r.getHeight() - 16.0f);
    }

    // rótulos
    g.setFont (mono (11.0f, true));
    g.setColour (col::dim);
    g.drawText (showOrig ? u8 ("ORIGINAL \xc2\xb7 ") + proc.getSourceName() : u8 ("RESULTADO \xc2\xb7 ") + proc.describeRender(),
                r.reduced (16.0f, 8.0f).removeFromTop (14.0f), juce::Justification::centredLeft);
    auto pill = r.reduced (14.0f, 8.0f).removeFromBottom (18.0f).removeFromRight (250.0f);
    g.setColour (col::yellow.withAlpha (isMouseOver() ? 0.22f : 0.1f));
    g.fillRoundedRectangle (pill, 9.0f);
    g.setColour (col::yellow);
    g.drawText (u8 ("ARRASTR\xc3\x81 EL FILL A ABLETON  \xe2\x86\x92"), pill, juce::Justification::centred);
    if (dropHighlight)
    {
        g.setColour (col::yellow);
        g.drawRoundedRectangle (r.reduced (1.0f), 6.0f, 2.0f);
    }
}

void WaveView::mouseMove (const juce::MouseEvent&)
{
    setMouseCursor (proc.hasSource() ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    repaint();
}

void WaveView::mouseDown (const juce::MouseEvent&) { dragging = false; }

void WaveView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || ! proc.hasSource() || e.getDistanceFromDragStart() < 6) return;
    dragging = true;
    const auto f = proc.writeRenderToFile();
    if (! f.existsAsFile())
    {
        if (onStatus) onStatus (u8 ("No pude escribir el WAV en Documentos\\STUTER.byMatoo"));
        return;
    }
    if (onStatus) onStatus (u8 ("Arrastrando ") + f.getFileName());
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

void WaveView::mouseUp (const juce::MouseEvent&)
{
    if (! dragging && proc.hasSource())   // clic: escuchar el fill (otro clic lo frena)
        proc.play (proc.playing() == StuterProcessor::kResult ? StuterProcessor::kStop : StuterProcessor::kResult);
    dragging = false;
}
} // namespace stuterui

//==============================================================================
StuterEditor::StuterEditor (StuterProcessor& p)
    : AudioProcessorEditor (p), proc (p), wave (p)
{
    setLookAndFeel (&look);

    addAndMakeVisible (wave);
    wave.onStatus = [this] (const juce::String& s) { setStatus (s); };

    for (auto* b : { &loadBtn, &exportBtn })
        addAndMakeVisible (b);
    loadBtn.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> (u8 ("Eleg\xc3\xad un sonido"), juce::File(), "*.wav;*.aif;*.aiff;*.mp3;*.flac;*.ogg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) load (fc.getResult()); });
    };
    exportBtn.onClick = [this]
    {
        const auto f = proc.writeRenderToFile();
        if (f.existsAsFile()) { setStatus ("Exportado: " + f.getFileName()); f.revealToUser(); }
        else setStatus (u8 ("Primero carg\xc3\xa1 un sonido."));
    };

    for (int i = 0; i < stuter::gridNames().size(); ++i)
    {
        auto* b = gridBtns.add (new juce::TextButton (stuter::gridNames()[i]));
        b->setClickingTogglesState (true);
        b->setRadioGroupId (101);
        b->onClick = [this, i] { setChoice ("grid", i); };
        addAndMakeVisible (b);
    }
    for (int i = 0; i < stuter::rampNames().size(); ++i)
    {
        auto* b = rampBtns.add (new juce::TextButton (stuter::rampNames()[i]));
        b->setClickingTogglesState (true);
        b->setRadioGroupId (102);
        b->onClick = [this, i] { setChoice ("ramp", i); };
        addAndMakeVisible (b);
    }
    rampBtns[0]->setTooltip ("Sin rampa");
    for (int i = 1; i < rampBtns.size(); ++i)
        rampBtns[i]->setTooltip (u8 ("La grilla se duplica por etapas (por ejemplo 1/8 \xe2\x86\x92 1/16 \xe2\x86\x92 1/32)"));

    addAndMakeVisible (lenMinus);
    addAndMakeVisible (lenPlus);
    lenMinus.onClick = [this] { setChoice ("length", choice ("length") - 1); };
    lenPlus.onClick = [this] { setChoice ("length", choice ("length") + 1); };

    syncBtn.setClickingTogglesState (true);
    syncBtn.setTooltip ("Toma el tempo de Ableton");
    addAndMakeVisible (syncBtn);
    syncA = std::make_unique<BA> (proc.apvts, "sync", syncBtn);

    bpm.setSliderStyle (juce::Slider::LinearBarVertical);
    bpm.setTextBoxIsEditable (true);
    bpm.setTooltip (u8 ("Arrastr\xc3\xa1 o hac\xc3\xa9 doble clic para escribir el tempo"));
    addChildComponent (bpm);
    bpmA = std::make_unique<SA> (proc.apvts, "bpm", bpm);
    bpm.setNumDecimalPlacesToDisplay (1);
    bpm.setColour (juce::Slider::textBoxTextColourId, col::yellow);
    bpm.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);

    hitPrev.getProperties().set ("tri", -1);
    hitNext.getProperties().set ("tri", 1);
    hitPrev.setTooltip ("Golpe anterior del sonido");
    hitNext.setTooltip ("Golpe siguiente del sonido");
    hitPrev.onClick = [this] { proc.stepHit (-1); };
    hitNext.onClick = [this] { proc.stepHit (1); };
    addAndMakeVisible (hitPrev);
    addAndMakeVisible (hitNext);

    // KEY: OFF, C, C# ... B (da la vuelta)
    keyPrev.getProperties().set ("tri", -1);
    keyNext.getProperties().set ("tri", 1);
    for (auto* b : { &keyPrev, &keyNext })
    {
        b->setTooltip (u8 ("KEY: afina el zumbido de las repeticiones r\xc3\xa1pidas (rampa o grilla corta) a esta nota"));
        addAndMakeVisible (b);
    }
    keyPrev.onClick = [this] { const int n = stuter::keyNames().size(); setChoice ("key", (choice ("key") + n - 1) % n); };
    keyNext.onClick = [this] { const int n = stuter::keyNames().size(); setChoice ("key", (choice ("key") + 1) % n); };

    for (auto* b : { &playOrig, &playRes })
    {
        b->getProperties().set ("play", true);
        addAndMakeVisible (b);
    }
    playOrig.onClick = [this] { proc.play (proc.playing() == StuterProcessor::kOriginal ? StuterProcessor::kStop : StuterProcessor::kOriginal); };
    playRes.onClick = [this] { proc.play (proc.playing() == StuterProcessor::kResult ? StuterProcessor::kStop : StuterProcessor::kResult); };

    auto knob = [this] (juce::Slider& s, const char* id, std::unique_ptr<SA>& a, const juce::String& tip)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setPopupDisplayEnabled (true, true, this);
        s.setTooltip (tip);
        addAndMakeVisible (s);
        a = std::make_unique<SA> (proc.apvts, id, s);
    };
    knob (fadeIn, "fade_in", fadeInA, u8 ("Entrada de cada repetici\xc3\xb3n (sin clicks)"));
    knob (fadeOut, "fade_out", fadeOutA, u8 ("Cola de cada repetici\xc3\xb3n: poco = gate seco, mucho = eco suave"));
    knob (stereo, "stereo", stereoA, u8 ("Paneo alternado izquierda / derecha en cada repetici\xc3\xb3n"));
    knob (pitch, "pitch", pitchA, u8 ("Rampa de tono: sube (o baja) a lo largo del fill"));
    fadeIn.setDoubleClickReturnValue (true, 1.0);
    fadeOut.setDoubleClickReturnValue (true, 30.0);
    stereo.setDoubleClickReturnValue (true, 0.0);
    pitch.setDoubleClickReturnValue (true, 0.0);

    if (! proc.hasSource())
        status = u8 ("Solt\xc3\xa1 un sonido o toc\xc3\xa1 CARGAR");
    else
        status = proc.getSourceFile().getFileName();
    setSize (980, 640);
    timerCallback();
    startTimerHz (30);
}

StuterEditor::~StuterEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

int StuterEditor::choice (const char* id) const
{
    return (int) proc.apvts.getRawParameterValue (id)->load();
}

void StuterEditor::setChoice (const char* id, int index)
{
    if (auto* p = proc.apvts.getParameter (id))
    {
        const auto& range = proc.apvts.getParameterRange (id);
        const float v = juce::jlimit (range.start, range.end, (float) index);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (v));
        p->endChangeGesture();
    }
    proc.refresh();
    repaint();
}

void StuterEditor::load (const juce::File& f)
{
    juce::String err;
    if (proc.loadFile (f, err))
    {
        setStatus (f.getFileName() + u8 ("  \xc2\xb7  ") + juce::String (proc.getRender().numHits)
                   + (proc.getRender().numHits == 1 ? " golpe" : " golpes"));
        proc.play (StuterProcessor::kResult);   // lo que soltás ya es un fill: suena enseguida
    }
    else
        setStatus (err);
    repaint();
}

bool StuterEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;mp3;flac;ogg"))
            return true;
    return false;
}

void StuterEditor::fileDragEnter (const juce::StringArray&, int, int) { wave.dropHighlight = true; wave.repaint(); }
void StuterEditor::fileDragExit (const juce::StringArray&) { wave.dropHighlight = false; wave.repaint(); }

void StuterEditor::filesDropped (const juce::StringArray& files, int, int)
{
    wave.dropHighlight = false;
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;mp3;flac;ogg"))
        {
            load (juce::File (f));
            return;
        }
}

void StuterEditor::timerCallback()
{
    const int g = choice ("grid"), r = choice ("ramp");
    for (int i = 0; i < gridBtns.size(); ++i) gridBtns[i]->setToggleState (i == g, juce::dontSendNotification);
    for (int i = 0; i < rampBtns.size(); ++i) rampBtns[i]->setToggleState (i == r, juce::dontSendNotification);
    lenMinus.setEnabled (choice ("length") > 0);
    lenPlus.setEnabled (choice ("length") < stuter::lengthNames().size() - 1);
    bpm.setVisible (! proc.bpmFromHost());
    const bool has = proc.hasSource();
    for (auto* b : { &hitPrev, &hitNext, &playOrig, &playRes, &exportBtn })
        b->setEnabled (has);
    playOrig.setToggleState (proc.playing() == StuterProcessor::kOriginal, juce::dontSendNotification);
    playRes.setToggleState (proc.playing() == StuterProcessor::kResult, juce::dontSendNotification);
    repaint (sliceBox.getUnion (lenBox).getUnion (bpmBox).getUnion (hitBox).expanded (4));
    repaint (keyBox.withY (keyBox.getY() - 18).withHeight (keyBox.getHeight() + 22).expanded (40, 0));
    wave.repaint();
}

//==============================================================================
static void screw (juce::Graphics& g, float cx, float cy)
{
    const float r = 6.0f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff55575d), cx, cy - r, juce::Colour (0xff1b1c20), cx, cy + r, false));
    g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f, 1.0f);
    g.drawLine (cx - r * 0.6f, cy + r * 0.3f, cx + r * 0.6f, cy - r * 0.3f, 1.6f);
}

static void caption (juce::Graphics& g, const juce::String& s, int x, int y, int w = 200)
{
    g.setColour (col::dim);
    g.setFont (mono (10.5f, true));
    g.drawText (s, x, y, w, 14, juce::Justification::centredLeft);
}

static void readout (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& s, bool lit = true)
{
    g.setColour (col::panel);
    g.fillRoundedRectangle (r.toFloat(), 4.0f);
    g.setColour (col::line);
    g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 4.0f, 1.0f);
    g.setColour (lit ? col::yellow : col::dim);
    g.setFont (mono (15.0f, true));
    g.drawText (s, r, juce::Justification::centred);
}

void StuterEditor::paint (juce::Graphics& g)
{
    const auto W = (float) getWidth(), H = (float) getHeight();
    g.fillAll (col::bg);

    // cuerpo del aparato
    auto body = juce::Rectangle<float> (14.0f, 14.0f, W - 28.0f, H - 28.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillRoundedRectangle (body.translated (0.0f, 4.0f), 14.0f);
    g.setGradientFill (juce::ColourGradient (col::bodyTop, 0.0f, body.getY(), col::bodyBot, 0.0f, body.getBottom(), false));
    g.fillRoundedRectangle (body, 14.0f);
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.drawRoundedRectangle (body.reduced (1.0f), 13.0f, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawRoundedRectangle (body, 14.0f, 1.0f);
    const juce::Point<float> screws[] { { 30.0f, 30.0f }, { W - 30.0f, 30.0f }, { 30.0f, H - 30.0f }, { W - 30.0f, H - 30.0f } };
    for (auto p : screws)
        screw (g, p.x, p.y);

    // logo: ícono de repeticiones + STUTER.byMatoo
    {
        const float x = 48.0f, y = 34.0f;
        const float hs[] { 22.0f, 17.0f, 13.0f, 10.0f, 7.0f };
        for (int i = 0; i < 5; ++i)
        {
            g.setColour (col::yellow.withAlpha (1.0f - i * 0.15f));
            g.fillRoundedRectangle (x + i * 6.0f, y + 11.0f - hs[i] * 0.5f, 3.5f, hs[i], 1.5f);
        }
        g.setFont (sans (26.0f, true));
        const float tx = x + 40.0f;
        g.setColour (col::text);
        g.drawText ("STU", (int) tx, (int) y - 2, 60, 28, juce::Justification::centredLeft);
        const float wStu = textWidth (g.getCurrentFont(), "STU");
        g.setColour (col::yellow.withAlpha (0.25f));
        g.drawText ("TER", (int) (tx + wStu) + 1, (int) y - 1, 70, 28, juce::Justification::centredLeft);
        g.setColour (col::yellow);
        g.drawText ("TER", (int) (tx + wStu), (int) y - 2, 70, 28, juce::Justification::centredLeft);
        const float wAll = textWidth (g.getCurrentFont(), "STUTER");
        g.setColour (col::dim);
        g.setFont (sans (14.0f, false));
        g.drawText (".byMatoo", (int) (tx + wAll + 3), (int) y + 6, 80, 18, juce::Justification::centredLeft);
    }

    // rótulos y lecturas
    caption (g, "GRILLA", 44, 388);
    caption (g, "CORTE", sliceBox.getX(), 388);
    caption (g, "LARGO", lenMinus.getX(), 388);
    caption (g, proc.bpmFromHost() ? "BPM (ABLETON)" : "BPM", bpmBox.getX(), 388, 120);
    caption (g, "RAMPA", 44, 460);
    caption (g, "GOLPE", hitPrev.getX(), 460);
    caption (g, u8 ("ESCUCHAR"), playOrig.getX(), 460);

    const auto& rd = proc.getRender();
    const double sliceMs = stuter::gridBeats (choice ("grid")) * 60000.0 / std::max (1.0, proc.effectiveBpm());
    readout (g, sliceBox, (sliceMs < 100.0 ? juce::String (sliceMs, 1) : juce::String (juce::roundToInt (sliceMs))) + " ms");
    const int len = choice ("length");
    readout (g, lenBox, stuter::lengthNames()[len]);
    if (proc.bpmFromHost())
        readout (g, bpmBox, juce::String (proc.effectiveBpm(), 1));
    readout (g, hitBox, proc.hasSource() ? juce::String (rd.hitUsed + 1) + " / " + juce::String (rd.numHits) : "-", proc.hasSource());

    const int key = choice ("key");
    readout (g, keyBox, stuter::keyNames()[key], key > 0);
    juce::String keyCap ("KEY");
    if (key > 0 && proc.hasSource())
        keyCap << (rd.buzzHz > 0.0 ? u8 (" \xc2\xb7 ") + juce::String (juce::roundToInt (rd.buzzHz)) + " Hz" : juce::String (u8 (" \xc2\xb7 sin zumbido")));
    caption (g, keyCap, keyPrev.getX(), 460, 150);

    // perillas: nombre y valor
    auto knobCaption = [&] (juce::Slider& s, const juce::String& name, const juce::String& value)
    {
        auto b = s.getBounds();
        g.setColour (col::dim);
        g.setFont (mono (10.5f, true));
        g.drawText (name, b.getX() - 10, b.getBottom() - 2, b.getWidth() + 20, 13, juce::Justification::centred);
        g.setColour (col::yellow);
        g.drawText (value, b.getX() - 10, b.getBottom() + 11, b.getWidth() + 20, 13, juce::Justification::centred);
    };
    knobCaption (fadeIn, "FADE IN", juce::String (fadeIn.getValue(), 1) + " ms");
    knobCaption (fadeOut, "FADE OUT", juce::String ((int) fadeOut.getValue()) + " %");
    knobCaption (stereo, u8 ("EST\xc3\x89REO"), juce::String ((int) stereo.getValue()) + " %");
    knobCaption (pitch, "TONO", (pitch.getValue() > 0.05 ? "+" : "") + juce::String (pitch.getValue(), 1) + " st");

    // placa inferior
    auto plate = juce::Rectangle<float> (40.0f, H - 82.0f, 330.0f, 46.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (plate, 6.0f);
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawRoundedRectangle (plate, 6.0f, 1.0f);
    g.setColour (col::yellow.withAlpha (0.3f));
    g.fillEllipse (plate.getX() + 9.0f, plate.getCentreY() - 7.0f, 14.0f, 14.0f);
    g.setColour (col::yellow);
    g.fillEllipse (plate.getX() + 12.0f, plate.getCentreY() - 4.0f, 8.0f, 8.0f);
    g.setFont (sans (19.0f, true));
    g.setColour (col::text);
    g.drawText ("STU", (int) plate.getX() + 32, (int) plate.getY() + 3, 50, 24, juce::Justification::centredLeft);
    const float wp = textWidth (g.getCurrentFont(), "STU");
    g.setColour (col::yellow);
    g.drawText ("TER", (int) (plate.getX() + 32 + wp), (int) plate.getY() + 3, 60, 24, juce::Justification::centredLeft);
    g.setColour (col::dim);
    g.setFont (mono (9.5f, true));
    g.drawText ("MOTOR DE STUTTER A TEMPO", (int) plate.getX() + 32, (int) plate.getY() + 26, 290, 14, juce::Justification::centredLeft);

    g.setFont (mono (10.5f, true));
    g.setColour (col::dim);
    g.drawText (u8 ("VST3 \xc2\xb7 WINDOWS \xc2\xb7 v") + JucePlugin_VersionString, (int) W - 340, (int) H - 64, 296, 14, juce::Justification::centredRight);
    g.drawText ("S/N SB-STT-" + juce::String (JucePlugin_VersionString).removeCharacters ("."), (int) W - 340, (int) H - 50, 296, 14, juce::Justification::centredRight);

    g.setColour (col::text.withAlpha (0.8f));
    g.setFont (mono (11.5f));
    g.drawText (status, statusArea, juce::Justification::centredLeft);
}

void StuterEditor::resized()
{
    const int W = getWidth();
    exportBtn.setBounds (W - 44 - 110, 34, 110, 30);
    loadBtn.setBounds (exportBtn.getX() - 118, 34, 110, 30);
    wave.setBounds (44, 80, W - 88, 290);

    // fila 1: grilla · corte · largo · bpm
    int x = 44;
    const int y1 = 404, h = 32;
    for (auto* b : gridBtns) { b->setBounds (x, y1, 44, h); x += 48; }
    sliceBox = { x + 14, y1, 92, h };
    x = sliceBox.getRight() + 16;
    lenMinus.setBounds (x, y1, 28, h);
    lenBox = { x + 32, y1, 54, h };
    lenPlus.setBounds (lenBox.getRight() + 4, y1, 28, h);
    bpmBox = { lenPlus.getRight() + 16, y1, 84, h };
    bpm.setBounds (bpmBox);
    syncBtn.setBounds (bpmBox.getRight() + 6, y1, 58, h);

    // fila 2: rampa · golpe · escuchar
    x = 44;
    const int y2 = 476;
    for (auto* b : rampBtns) { b->setBounds (x, y2, 44, h); x += 48; }
    hitPrev.setBounds (x + 14, y2, 30, h);
    hitBox = { hitPrev.getRight() + 4, y2, 70, h };
    hitNext.setBounds (hitBox.getRight() + 4, y2, 30, h);
    playOrig.setBounds (hitNext.getRight() + 14, y2, 108, h);
    playRes.setBounds (playOrig.getRight() + 6, y2, 120, h);
    keyPrev.setBounds (playRes.getRight() + 18, y2, 28, h);
    keyBox = { keyPrev.getRight() + 4, y2, 50, h };
    keyNext.setBounds (keyBox.getRight() + 4, y2, 28, h);

    // perillas 2 x 2 a la derecha
    const int kx = W - 44 - 2 * 66 - 8, ks = 60;
    fadeIn.setBounds (kx, 386, ks, ks);
    fadeOut.setBounds (kx + 74, 386, ks, ks);
    stereo.setBounds (kx, 478, ks, ks);
    pitch.setBounds (kx + 74, 478, ks, ks);

    statusArea = { 392, getHeight() - 82, W - 392 - 330, 46 };
}
