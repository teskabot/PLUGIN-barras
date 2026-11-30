#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "TeskaTokens.h"

// TESKADEV product identity. Colours and sizes come from TeskaTokens.h, which is generated:
// never hard-code a colour here.
//   green = active, amber = beta / busy / warning, red = recording / error / delete,
//   cobalt = system selection (fill only), product::barras (bone) = only inside the screen.
namespace teska
{
// Embedded fonts, so the plugin looks the same on every machine. Sizes are in px (em).
juce::Font display (float px);                    // Archivo 800: names, titles
juce::Font ui (float px, bool semiBold = false);  // Geist: anything you read
juce::Font mono (float px, bool bold = false);    // JetBrains Mono: data, labels, buttons

// The lyrics. `height` is the size saved in the session (ascent + descent, as always).
juce::Font lyricFont (float height, bool semiBold = false);

// Second voice: Japanese words from jp:: in TeskaTokens.h. Always next to the Spanish text.
juce::Font japanese (float px);
void drawJapanese (juce::Graphics&, const char* utf8, juce::Rectangle<int>, float px, juce::Colour,
                   juce::Justification = juce::Justification::centredLeft);

// Uppercase that also handles Spanish accents (String::toUpperCase leaves them in lowercase on Windows).
juce::String upper (const juce::String&);

// The OS "reduce motion" setting.
bool reduceMotion();

// The identity's easing, cubic-bezier (.16, 1, .3, 1): starts at once, stops dead.
float ease (float t);

// 11 px mono uppercase label.
void drawLabel (juce::Graphics&, const juce::String&, juce::Rectangle<int>, juce::Colour = color::tx3,
                juce::Justification = juce::Justification::centredLeft, bool bold = false);
int labelWidth (const juce::String&, bool bold = false);
void drawLed (juce::Graphics&, juce::Point<float> centre, juce::Colour);
// Panel with the lit top edge.
void drawModule (juce::Graphics&, juce::Rectangle<float>, juce::Colour fill, juce::Colour border = color::line);
void drawSegments (juce::Graphics&, juce::Rectangle<float>, int count, int lit, juce::Colour);
// Level meter, 3 dB per segment: green up to -12, amber up to -3, red above.
void drawMeter (juce::Graphics&, juce::Rectangle<float>, float db);

// Name on the left, registration + LED on the right. One per window, at the top.
void drawPlate (juce::Graphics&, juce::Rectangle<int>, const juce::String& name, const char* nameJp,
                const juce::String& registration, juce::Colour led);
// TESKADEV signature. One per window, at the bottom.
void drawFoot (juce::Graphics&, juce::Rectangle<int>);
}

// Buttons: set the "primary" property for the filled style, "danger" for red.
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

    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    juce::Font getPopupMenuFont() override { return teska::mono (12.0f); }

    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                        int thumbStart, int thumbSize, bool over, bool down) override;
    int getDefaultScrollbarWidth() override { return 10; }

    void drawCornerResizer (juce::Graphics&, int w, int h, bool over, bool dragging) override;

    juce::Rectangle<int> getTooltipBounds (const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;
    void drawTooltip (juce::Graphics&, const juce::String&, int w, int h) override;
};
