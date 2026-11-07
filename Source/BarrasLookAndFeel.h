#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace Palette
{
    const juce::Colour bg        { 0xff0e0f13 };
    const juce::Colour panel     { 0xff15171d };
    const juce::Colour panel2    { 0xff1c1f27 };
    const juce::Colour line      { 0xff272a34 };
    const juce::Colour text      { 0xfff2f3f5 };
    const juce::Colour muted     { 0xff8b909c };
    const juce::Colour faint     { 0xff565b67 };
    const juce::Colour accent    { 0xff6ef0b5 };   // mint
    const juce::Colour accentInk { 0xff08251a };
    const juce::Colour rec       { 0xffff5f5f };
    const juce::Colour warn      { 0xffffc860 };
}

inline juce::Font uiFont (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

// Buttons: set the "primary" property for the filled mint style, "danger" for red text.
// Toggle-able TextButtons render as segmented choices when on.
class BarrasLookAndFeel : public juce::LookAndFeel_V4
{
public:
    BarrasLookAndFeel();

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;

    void fillTextEditorBackground (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int w, int h, juce::TextEditor&) override;

    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                        int thumbStart, int thumbSize, bool over, bool down) override;
    int getDefaultScrollbarWidth() override { return 10; }
};
