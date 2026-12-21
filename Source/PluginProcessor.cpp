#include "PluginProcessor.h"
#include "PluginEditor.h"

using Param = juce::ParameterID;

StuterProcessor::StuterProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STUTER", createLayout())
{
    formats.registerBasicFormats();
    startTimerHz (15);
}

StuterProcessor::~StuterProcessor()
{
    stopTimer();
}

juce::AudioProcessorValueTreeState::ParameterLayout StuterProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<juce::AudioParameterChoice> (Param { "grid", 1 }, "Grid", stuter::gridNames(), 4));
    l.add (std::make_unique<juce::AudioParameterChoice> (Param { "length", 1 }, "Length (bars)", stuter::lengthNames(), 2));
    l.add (std::make_unique<juce::AudioParameterChoice> (Param { "ramp", 1 }, "Ramp", stuter::rampNames(), 0));
    l.add (std::make_unique<juce::AudioParameterChoice> (Param { "key", 1 }, "Key", stuter::keyNames(), 0));
    l.add (std::make_unique<juce::AudioParameterFloat> (Param { "fade_in", 1 }, "Fade In",
        juce::NormalisableRange<float> (0.0f, 20.0f, 0.1f), 1.0f, juce::AudioParameterFloatAttributes().withLabel ("ms")));
    l.add (std::make_unique<juce::AudioParameterFloat> (Param { "fade_out", 1 }, "Fade Out",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 30.0f, juce::AudioParameterFloatAttributes().withLabel ("%")));
    l.add (std::make_unique<juce::AudioParameterFloat> (Param { "stereo", 1 }, "Stereo",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, juce::AudioParameterFloatAttributes().withLabel ("%")));
    l.add (std::make_unique<juce::AudioParameterFloat> (Param { "pitch", 1 }, "Pitch Ramp",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, juce::AudioParameterFloatAttributes().withLabel ("st")));
    l.add (std::make_unique<juce::AudioParameterBool> (Param { "sync", 1 }, "Sync BPM", true));
    l.add (std::make_unique<juce::AudioParameterFloat> (Param { "bpm", 1 }, "BPM",
        juce::NormalisableRange<float> (60.0f, 200.0f, 0.1f), 128.0f));
    l.add (std::make_unique<juce::AudioParameterInt> (Param { "hit", 1 }, "Hit", 0, 127, 0));
    return l;
}

bool StuterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void StuterProcessor::prepareToPlay (double sampleRate, int)
{
    deviceRate.store (sampleRate);
    playState.store (kStop);
}

void StuterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm())
                hostBpm.store (*bpm);

    // la entrada pasa sin tocar; la audición se suma encima
    const int state = playState.load();
    if (state == kStop) return;
    auto buf = std::atomic_load (state == kOriginal ? &previewOriginal : &previewResult);
    if (buf == nullptr || buf->getNumSamples() == 0) { playState.store (kStop); return; }

    const juce::int64 pos = playPos.load();
    const int n = (int) std::min<juce::int64> (buffer.getNumSamples(), buf->getNumSamples() - pos);
    if (n > 0)
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            buffer.addFrom (ch, 0, *buf, std::min (ch, buf->getNumChannels() - 1), (int) pos, n);
    playPos.store (pos + std::max (0, n));
    if (pos + n >= buf->getNumSamples())
    {
        int expected = state;   // terminó (salvo que justo se haya pedido otra cosa)
        playState.compare_exchange_strong (expected, kStop);
    }
}

//==============================================================================
juce::String StuterProcessor::param (const char* id) const
{
    return juce::String (apvts.getRawParameterValue (id)->load(), 3);
}

bool StuterProcessor::bpmFromHost() const
{
    return apvts.getRawParameterValue ("sync")->load() > 0.5f && hostBpm.load() > 1.0;
}

double StuterProcessor::effectiveBpm() const
{
    return bpmFromHost() ? hostBpm.load() : (double) apvts.getRawParameterValue ("bpm")->load();
}

juce::String StuterProcessor::renderKey() const
{
    juce::String k;
    for (auto* id : { "grid", "length", "ramp", "key", "fade_in", "fade_out", "stereo", "pitch", "hit" })
        k << param (id) << '|';
    k << juce::String (effectiveBpm(), 2) << '|' << renderRate << '|' << sourceSerial;
    return k;
}

void StuterProcessor::resampleSource()
{
    const double target = deviceRate.load() > 0.0 ? deviceRate.load() : 48000.0;
    renderRate = target;
    if (sourceFileAudio.getNumSamples() == 0) { source.setSize (2, 0); onsets.clear(); return; }
    const double ratio = sourceFileRate / target;
    const int outN = (int) std::ceil (sourceFileAudio.getNumSamples() / ratio);
    source.setSize (2, outN);
    source.clear();
    for (int ch = 0; ch < 2; ++ch)
    {
        const float* in = sourceFileAudio.getReadPointer (std::min (ch, sourceFileAudio.getNumChannels() - 1));
        if (std::abs (ratio - 1.0) < 1.0e-9)
            source.copyFrom (ch, 0, in, std::min (outN, sourceFileAudio.getNumSamples()));
        else
        {
            juce::LagrangeInterpolator interp;
            interp.process (ratio, in, source.getWritePointer (ch), outN, sourceFileAudio.getNumSamples(), 0);
        }
    }
    onsets = stuter::detectOnsets (source, renderRate);
    ++sourceSerial;
}

bool StuterProcessor::loadFile (const juce::File& f, juce::String& error)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (f));
    if (reader == nullptr)
    {
        error = "No pude abrir " + f.getFileName() + " (WAV, AIFF, MP3, FLAC u OGG).";
        return false;
    }
    const auto maxLen = (juce::int64) (reader->sampleRate * 30.0);   // con 30 s alcanza para cualquier golpe
    const int n = (int) std::min (reader->lengthInSamples, maxLen);
    if (n <= 0) { error = f.getFileName() + " no tiene audio."; return false; }
    sourceFileAudio.setSize ((int) juce::jlimit (1u, 2u, reader->numChannels), n);
    reader->read (&sourceFileAudio, 0, n, 0, true, sourceFileAudio.getNumChannels() > 1);
    sourceFileRate = reader->sampleRate;
    sourceFile = f;
    if (auto* p = apvts.getParameter ("hit")) p->setValueNotifyingHost (0.0f);
    resampleSource();
    play (kStop);
    refresh();
    return true;
}

void StuterProcessor::refresh()
{
    retired.erase (std::remove_if (retired.begin(), retired.end(), [] (auto& b) { return b.use_count() == 1; }), retired.end());

    const double dev = deviceRate.load();
    if (dev > 0.0 && std::abs (dev - renderRate) > 0.5 && sourceFileAudio.getNumSamples() > 0)
        resampleSource();

    const auto key = renderKey();
    if (key == lastKey) return;
    lastKey = key;

    stuter::Settings s;
    s.grid = (int) apvts.getRawParameterValue ("grid")->load();
    s.length = (int) apvts.getRawParameterValue ("length")->load();
    s.ramp = (int) apvts.getRawParameterValue ("ramp")->load();
    s.fadeInMs = apvts.getRawParameterValue ("fade_in")->load();
    s.fadeOutPct = apvts.getRawParameterValue ("fade_out")->load();
    s.stereoPct = apvts.getRawParameterValue ("stereo")->load();
    s.pitchSt = apvts.getRawParameterValue ("pitch")->load();
    s.hit = (int) apvts.getRawParameterValue ("hit")->load();
    s.key = (int) apvts.getRawParameterValue ("key")->load();
    s.bpm = effectiveBpm();
    stuter::render (source, onsets, renderRate, s, rendered);
    ++renderSerial;

    // nuevas copias para escuchar (el hilo de audio nunca libera memoria)
    auto res = std::make_shared<juce::AudioBuffer<float>> (rendered.audio);
    auto org = std::make_shared<juce::AudioBuffer<float>> (2, std::max (1, std::min (source.getNumSamples(), (int) (renderRate * 30.0))));
    org->clear();
    for (int ch = 0; ch < 2 && source.getNumSamples() > 0; ++ch)
        org->copyFrom (ch, 0, source, ch, 0, org->getNumSamples());
    if (previewResult != nullptr) retired.push_back (previewResult);
    if (previewOriginal != nullptr) retired.push_back (previewOriginal);
    std::atomic_store (&previewResult, res);
    std::atomic_store (&previewOriginal, org);
    if (playState.load() == kResult) { playPos.store (0); playLen.store (res->getNumSamples()); }   // vuelve a sonar el fill nuevo
}

void StuterProcessor::play (int which)
{
    if (which == kStop || ! hasSource()) { playState.store (kStop); return; }
    auto b = std::atomic_load (which == kOriginal ? &previewOriginal : &previewResult);
    playState.store (kStop);
    playPos.store (0);
    playLen.store (b != nullptr ? std::max (1, b->getNumSamples()) : 1);
    playState.store (which);
}

double StuterProcessor::playProgress() const
{
    if (playState.load() == kStop) return -1.0;
    return juce::jlimit (0.0, 1.0, (double) playPos.load() / (double) std::max<juce::int64> (1, playLen.load()));
}

void StuterProcessor::stepHit (int delta)
{
    if (rendered.numHits <= 0) return;
    const int next = (rendered.hitUsed + delta + rendered.numHits) % rendered.numHits;   // da la vuelta
    if (auto* p = apvts.getParameter ("hit")) p->setValueNotifyingHost (p->convertTo0to1 ((float) next));
}

juce::String StuterProcessor::describeRender() const
{
    const int len = (int) apvts.getRawParameterValue ("length")->load();
    const int ramp = (int) apvts.getRawParameterValue ("ramp")->load();
    juce::String s = stuter::gridNames()[(int) apvts.getRawParameterValue ("grid")->load()];
    if (ramp > 0) s << " " << stuter::rampNames()[ramp];
    const int key = (int) apvts.getRawParameterValue ("key")->load();
    if (key > 0) s << " KEY " << stuter::keyNames()[key];
    s << juce::String::fromUTF8 (" \xc2\xb7 ") << stuter::lengthNames()[len] << (len <= 2 ? juce::String::fromUTF8 (" comp\xc3\xa1s") : juce::String::fromUTF8 (" compases")) << juce::String::fromUTF8 (" \xc2\xb7 ") << juce::String (effectiveBpm(), 1) << " BPM";
    return s;
}

juce::File StuterProcessor::writeRenderToFile()
{
    refresh();
    if (! hasSource()) return {};
    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("STUTER.byMatoo");
    dir.createDirectory();
    auto grid = stuter::gridNames()[(int) apvts.getRawParameterValue ("grid")->load()].replace ("/", "-");
    auto name = juce::File::createLegalFileName (getSourceName() + "_STUTER_" + grid + "_" + juce::String (juce::roundToInt (effectiveBpm())) + "bpm");
    auto f = dir.getNonexistentChildFile (name, ".wav", false);

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::FileOutputStream> os (f.createOutputStream());
    if (os == nullptr) return {};
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), renderRate, 2, 24, {}, 0));
    if (w == nullptr) return {};
    os.release();   // ahora es del writer
    w->writeFromAudioSampleBuffer (rendered.audio, 0, rendered.audio.getNumSamples());
    w.reset();
    return f;
}

//==============================================================================
void StuterProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("file", sourceFile.getFullPathName(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void StuterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml);
    const juce::File f (state.getProperty ("file").toString());
    const auto hit = state.getChildWithProperty ("id", "hit").getProperty ("value");
    apvts.replaceState (state);
    if (f.existsAsFile())
    {
        juce::String err;
        if (loadFile (f, err) && ! hit.isVoid())   // loadFile vuelve al primer golpe: se restaura el guardado
            if (auto* p = apvts.getParameter ("hit")) p->setValueNotifyingHost (p->convertTo0to1 ((float) hit));
        refresh();
    }
}

juce::AudioProcessorEditor* StuterProcessor::createEditor()
{
    return new StuterEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new StuterProcessor();
}
