#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Themes.h"

// The X-PAD touch strip: press to start the effect, slide to change the beat value.
class XPadStrip : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit XPadStrip (SceneStationProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    std::function<const Theme&()> theme;

private:
    void setPos (const juce::MouseEvent&);
    SceneStationProcessor& proc;
    bool touching = false;
};

// RELEASE FX lever: pull it right; it springs back when you let go.
class ReleaseLever : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ReleaseLever (SceneStationProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    std::function<const Theme&()> theme;

private:
    juce::Rectangle<float> slot() const;
    SceneStationProcessor& proc;
    float grabOffset = 0;
};

class SceneStationContent : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 1200, H = 700;
    explicit SceneStationContent (SceneStationProcessor&);
    ~SceneStationContent() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<void (float)> onScaleChange;
    void refresh() { timerCallback(); }   // pull the panel state now (used by the screenshot tool)

private:
    void timerCallback() override;

    struct Knob
    {
        juce::Slider slider;
        juce::String label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
    };
    Knob& addKnob (const juce::String& id, const juce::String& label, bool bipolar = false, bool big = false);
    juce::TextButton& addButton (const juce::String& text, juce::Colour led, bool pad = false);
    void attachToggle (juce::TextButton&, const juce::String& paramId);
    void applyTheme (const juce::String& name);
    void drawKnobLabel (juce::Graphics&, const Knob&, const juce::String& text);
    void drawMeter (juce::Graphics&, juce::Rectangle<float>, float peak);
    void drawBpm (juce::Graphics&, juce::Rectangle<float>);
    void drawOverdub (juce::Graphics&, juce::Rectangle<float>);
    void showBankMenu();

    SceneStationProcessor& proc;
    StationLookAndFeel lnf;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<juce::TextButton>> buttons;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonAttachments;

    juce::ComboBox presetBox, themeBox, sizeBox, midiBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> midiAttach;

    Knob *input = nullptr, *output = nullptr, *sceneKnob = nullptr, *sub1 = nullptr, *sub2 = nullptr,
         *low = nullptr, *mid = nullptr, *hi = nullptr, *pitch = nullptr, *xLevel = nullptr;
    std::array<juce::TextButton*, ss::kNumScenes> sceneButtons {};
    std::array<juce::TextButton*, 4> isoButtons {};
    std::array<juce::TextButton*, ss::kNumDrums + 1> padButtons {};
    std::array<juce::TextButton*, 3> releaseButtons {};
    juce::TextButton *connection = nullptr, *autoTap = nullptr, *tap = nullptr, *nudgeDown = nullptr, *nudgeUp = nullptr,
                     *quantize = nullptr, *host = nullptr, *srcInput = nullptr, *srcXPad = nullptr,
                     *hold = nullptr, *overdub = nullptr, *del = nullptr, *bank = nullptr;
    XPadStrip strip;
    ReleaseLever lever;
    bool deleteArmed = false;

    juce::Rectangle<int> header, inSec, bpmSec, srcSec, outSec, sceneSec, releaseSec, isoSec, xpadSec;
    juce::Rectangle<int> inMeter, outMeter, bpmDisplay, odGrid, sampleInfo;
    std::unique_ptr<juce::FileChooser> chooser;
    std::array<int, ss::kNumDrums> lastHits {};
    std::array<int, ss::kNumDrums> flashFrames {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SceneStationContent)
};

class SceneStationEditor : public juce::AudioProcessorEditor
{
public:
    explicit SceneStationEditor (SceneStationProcessor&);
    void resized() override;
    SceneStationContent& getContent() { return content; }

private:
    SceneStationProcessor& proc;
    SceneStationContent content;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SceneStationEditor)
};
