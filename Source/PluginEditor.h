#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"

namespace stuterui
{
namespace col
{
    const juce::Colour yellow   { 0xffffc61a };
    const juce::Colour yellowHi { 0xffffe27a };
    const juce::Colour bg       { 0xff0c0d0f };
    const juce::Colour bodyTop  { 0xff26272c };
    const juce::Colour bodyBot  { 0xff151619 };
    const juce::Colour panel    { 0xff0a0b0d };
    const juce::Colour line     { 0xff2f3137 };
    const juce::Colour btn      { 0xff1b1c20 };
    const juce::Colour text     { 0xffeaeaee };
    const juce::Colour dim      { 0xff80838c };
}

juce::Font mono (float h, bool bold = false);
juce::Font sans (float h, bool bold = true);

class Look : public juce::LookAndFeel_V4
{
public:
    Look();
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    juce::Font getLabelFont (juce::Label&) override { return mono (15.0f, true); }
    juce::Font getSliderPopupFont (juce::Slider&) override { return mono (12.0f, true); }
};

// Pantalla: la onda del fill en barras, las repeticiones marcadas, y se arrastra a Ableton.
class WaveView : public juce::Component
{
public:
    explicit WaveView (StuterProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    bool dropHighlight = false;
    std::function<void (const juce::String&)> onStatus;

private:
    void rebuild (const juce::AudioBuffer<float>& a, int numCols, std::vector<float>& out) const;
    StuterProcessor& proc;
    std::vector<float> cols, origCols;
    int cachedSerial = -1, cachedWidth = -1;
    bool dragging = false;
};
} // namespace stuterui

class StuterEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit StuterEditor (StuterProcessor&);
    ~StuterEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

    void loadForTest (const juce::File& f) { load (f); }

private:
    void timerCallback() override;
    void load (const juce::File& f);
    void setChoice (const char* id, int index);
    int  choice (const char* id) const;
    void setStatus (const juce::String& s) { status = s; repaint (statusArea); }

    StuterProcessor& proc;
    stuterui::Look look;
    stuterui::WaveView wave;

    juce::TextButton loadBtn { "CARGAR" }, exportBtn { "EXPORTAR" };
    juce::OwnedArray<juce::TextButton> gridBtns, rampBtns;
    juce::TextButton lenMinus { "-" }, lenPlus { "+" }, syncBtn { "SYNC" };
    juce::TextButton keyPrev, keyNext;
    juce::TextButton hitPrev, hitNext, playOrig { "ORIGINAL" }, playRes { "RESULTADO" };
    juce::Slider bpm, fadeIn, fadeOut, stereo, pitch;

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<SA> bpmA, fadeInA, fadeOutA, stereoA, pitchA;
    std::unique_ptr<BA> syncA;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::TooltipWindow tips { this, 600 };

    juce::Rectangle<int> sliceBox, lenBox, bpmBox, hitBox, keyBox, statusArea;
    juce::String status;
    bool fileOver = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StuterEditor)
};
