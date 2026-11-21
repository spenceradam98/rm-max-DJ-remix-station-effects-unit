// UI themes. Each theme changes how the panel is drawn, not only its colours:
// panel finish (gloss / brushed metal / flat / neon), knob style and button lighting.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

struct Theme
{
    enum Finish { Gloss, Brushed, Flat, Neon };
    enum KnobStyle { CapRing, Skirted, FlatDot, LedRing };

    juce::String name;
    juce::Colour bg, panel, panel2, edge, text, dim, accent, knob, knobCap, display, displayText;
    Finish finish = Gloss;
    KnobStyle knobStyle = CapRing;
    bool lightRing = true;   // the big SCENE FX knob gets a lit ring
};

const std::vector<Theme>& allThemes();
const Theme& themeByName (const juce::String& name);

// Colours of the effect buttons (each SCENE FX button lights in its own colour, as on the unit).
juce::Colour sceneColour (int sceneIndex);    // 1..10
juce::Colour sectionColour (int section);     // 0 scene, 1 isolate, 2 x-pad, 3 release, 4 bpm

class StationLookAndFeel : public juce::LookAndFeel_V4
{
public:
    StationLookAndFeel();
    void setTheme (const Theme& t);
    const Theme& theme() const { return *th; }

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;

    // Panel section background, drawn by the editor in the theme's finish.
    void drawSection (juce::Graphics&, juce::Rectangle<float>, const juce::String& title, juce::Colour tint);

private:
    const Theme* th = nullptr;
};
