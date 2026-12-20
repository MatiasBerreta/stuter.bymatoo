#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "StutterEngine.h"

// STUTER.byMatoo: cargás un sonido, elegís la grilla y te devuelve un fill a tempo para arrastrar a Ableton.
// El audio que entra al canal pasa sin tocar; el plugin solo suena cuando escuchás el ORIGINAL o el RESULTADO.
class StuterProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    StuterProcessor();
    ~StuterProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // ---- hilo de mensajes
    bool loadFile (const juce::File& f, juce::String& error);
    bool hasSource() const { return source.getNumSamples() > 0; }
    juce::String getSourceName() const { return sourceFile.getFileNameWithoutExtension(); }
    juce::File getSourceFile() const { return sourceFile; }
    void refresh();                                 // vuelve a renderizar si cambió algo (lo llama el timer)
    const stuter::Render& getRender() const { return rendered; }
    const juce::AudioBuffer<float>& getSource() const { return source; }
    int getRenderSerial() const { return renderSerial; }
    double effectiveBpm() const;
    bool bpmFromHost() const;
    double getSampleRateForRender() const { return renderRate; }
    juce::File writeRenderToFile();                 // WAV en Documentos\STUTER.byMatoo (para arrastrar o exportar)
    juce::String describeRender() const;            // "1/16 · 1 compás · 128 BPM"
    void stepHit (int delta);

    enum Play { kStop = 0, kOriginal = 1, kResult = 2 };
    void play (int which);
    int  playing() const { return playState.load(); }
    double playProgress() const;                    // 0..1 de lo que se está escuchando

    void stopTimerForTest() { stopTimer(); }        // tests: se llama a refresh() a mano

private:
    void timerCallback() override { refresh(); }
    void resampleSource();
    juce::String renderKey() const;
    juce::String param (const char* id) const;

    juce::AudioFormatManager formats;
    juce::File sourceFile;
    juce::AudioBuffer<float> sourceFileAudio;       // como viene del archivo
    double sourceFileRate = 48000.0;
    juce::AudioBuffer<float> source;                // a la frecuencia del proyecto
    std::vector<int> onsets;
    double renderRate = 48000.0;
    int sourceSerial = 0;

    stuter::Render rendered;
    juce::String lastKey;
    int renderSerial = 0;

    // audición: el hilo de audio lee una copia compartida; las viejas se liberan acá, nunca en el audio
    std::shared_ptr<juce::AudioBuffer<float>> previewOriginal, previewResult;
    std::vector<std::shared_ptr<juce::AudioBuffer<float>>> retired;
    std::atomic<int> playState { kStop };
    std::atomic<juce::int64> playPos { 0 };
    std::atomic<juce::int64> playLen { 1 };

    std::atomic<double> hostBpm { 0.0 };
    std::atomic<double> deviceRate { 0.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StuterProcessor)
};
