#include "BarrasLookAndFeel.h"
#include "Text.h"

#include <BinaryData.h>

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#elif JUCE_MAC
 #include <CoreFoundation/CoreFoundation.h>
#endif

namespace tc = teska::color;

namespace teska
{
namespace
{
    // Deleted at shutdown, so the typefaces die before JUCE does.
    struct Faces final : public juce::DeletedAtShutdown
    {
        ~Faces() override;
        juce::Typeface::Ptr display, ui, uiBold, mono, monoBold;
    };

    Faces* facesInstance = nullptr;
    Faces::~Faces() { facesInstance = nullptr; }

    Faces& faces()
    {
        if (facesInstance == nullptr)
            facesInstance = new Faces();
        return *facesInstance;
    }

    juce::FontOptions embedded (const char* data, int bytes, juce::Typeface::Ptr& cache)
    {
        if (cache == nullptr)
            cache = juce::Typeface::createSystemTypefaceFor (data, (size_t) bytes);
        return juce::FontOptions (cache);
    }

    juce::FontOptions geist (bool bold)
    {
        return bold ? embedded (BinaryData::GeistSemiBold_ttf, BinaryData::GeistSemiBold_ttfSize, faces().uiBold)
                    : embedded (BinaryData::GeistRegular_ttf, BinaryData::GeistRegular_ttfSize, faces().ui);
    }

    juce::Font labelFont (bool bold)
    {
        return mono ((float) size::label, bold).withExtraKerningFactor (0.06f);
    }

    constexpr float corner = (float) size::radius;
}

juce::Font display (float px)
{
    return juce::Font (embedded (BinaryData::ArchivoExtraBold_ttf, BinaryData::ArchivoExtraBold_ttfSize, faces().display).withPointHeight (px));
}

juce::Font ui (float px, bool bold) { return juce::Font (geist (bold).withPointHeight (px)); }

juce::Font mono (float px, bool bold)
{
    return juce::Font ((bold ? embedded (BinaryData::JetBrainsMonoBold_ttf, BinaryData::JetBrainsMonoBold_ttfSize, faces().monoBold)
                             : embedded (BinaryData::JetBrainsMonoMedium_ttf, BinaryData::JetBrainsMonoMedium_ttfSize, faces().mono))
                           .withPointHeight (px));
}

juce::Font lyricFont (float height, bool bold)
{
    const juce::Font f (geist (bold).withHeight (height));
    return f.getHeightInPoints() < (float) size::label ? ui ((float) size::label, bold) : f;
}

juce::Font japanese (float px)
{
    // System faces: both come with every Windows 10/11 and macOS.
   #if JUCE_MAC
    return juce::Font (juce::FontOptions ("Hiragino Sans", "W6", 12.0f).withPointHeight (px));
   #else
    return juce::Font (juce::FontOptions ("Yu Gothic", "Bold", 12.0f).withPointHeight (px));
   #endif
}

void drawJapanese (juce::Graphics& g, const char* utf8, juce::Rectangle<int> area, float px, juce::Colour colour, juce::Justification just)
{
    g.setColour (colour);
    g.setFont (japanese (px));
    g.drawText (tr (utf8), area, just, false);
}

juce::String upper (const juce::String& s)
{
    return s.toUpperCase().replaceCharacters (tr ("áéíóúüñ"), tr ("ÁÉÍÓÚÜÑ"));
}

bool reduceMotion()
{
   #if JUCE_WINDOWS
    BOOL animations = TRUE;
    SystemParametersInfoW (SPI_GETCLIENTAREAANIMATION, 0, &animations, 0);
    return ! animations;
   #elif JUCE_MAC
    Boolean exists = false;
    return CFPreferencesGetAppBooleanValue (CFSTR ("reduceMotion"), CFSTR ("com.apple.universalaccess"), &exists) && exists;
   #else
    return false;
   #endif
}

float ease (float t)
{
    if (t <= 0.0f) return 0.0f;
    if (t >= 1.0f) return 1.0f;

    // Find the curve parameter whose x is t (x grows with u, so bisection is enough).
    auto bezier = [] (float a, float b, float u) { const float v = 1.0f - u; return 3.0f * v * v * u * a + 3.0f * v * u * u * b + u * u * u; };
    float lo = 0.0f, hi = 1.0f;
    for (int i = 0; i < 16; ++i)
    {
        const float mid = 0.5f * (lo + hi);
        (bezier (0.16f, 0.3f, mid) < t ? lo : hi) = mid;
    }
    return bezier (1.0f, 1.0f, 0.5f * (lo + hi));
}

//==============================================================================
void drawLabel (juce::Graphics& g, const juce::String& text, juce::Rectangle<int> area, juce::Colour colour, juce::Justification just, bool bold)
{
    g.setColour (colour);
    g.setFont (labelFont (bold));
    g.drawText (upper (text), area, just, true);
}

int labelWidth (const juce::String& text, bool bold)
{
    return juce::GlyphArrangement::getStringWidthInt (labelFont (bold), upper (text)) + 2;
}

void drawLed (juce::Graphics& g, juce::Point<float> c, juce::Colour colour)
{
    const float d = (float) size::led;
    g.setColour (colour.withAlpha (0.22f));
    g.fillEllipse (juce::Rectangle<float> (d * 2.4f, d * 2.4f).withCentre (c));
    g.setColour (colour);
    g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (c));
}

void drawModule (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, juce::Colour border)
{
    const auto a = r.reduced (0.5f);
    g.setColour (fill);
    g.fillRoundedRectangle (a, corner);
    g.setColour (border);
    g.drawRoundedRectangle (a, corner, 1.0f);
    if (border == tc::line)
    {
        g.setColour (tc::lineHi);
        g.fillRect (a.getX() + corner, a.getY() - 0.5f, a.getWidth() - 2.0f * corner, 1.0f);
    }
}

void drawSegments (juce::Graphics& g, juce::Rectangle<float> r, int count, int lit, juce::Colour colour)
{
    const float gap = (float) size::segGap;
    const float w = (r.getWidth() - gap * (float) (count - 1)) / (float) count;
    for (int i = 0; i < count; ++i)
    {
        g.setColour (i < lit ? colour : tc::line);
        g.fillRect (r.getX() + (float) i * (w + gap), r.getY(), w, r.getHeight());
    }
}

void drawMeter (juce::Graphics& g, juce::Rectangle<float> r, float db)
{
    constexpr int segments = 16;
    const int lit = juce::roundToInt ((juce::jlimit (-48.0f, 0.0f, db) + 48.0f) / 3.0f);
    const float gap = (float) size::segGap;
    const float w = (r.getWidth() - gap * (float) (segments - 1)) / (float) segments;
    for (int i = 0; i < segments; ++i)
    {
        g.setColour (i >= lit ? tc::line : i >= 15 ? tc::red : i >= 12 ? tc::amber : tc::green);
        g.fillRect (r.getX() + (float) i * (w + gap), r.getY(), w, r.getHeight());
    }
}

void drawPlate (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& name, const char* nameJp,
                const juce::String& registration, juce::Colour led)
{
    g.setColour (tc::surface);
    g.fillRect (area);
    g.setColour (tc::line);
    g.fillRect (area.removeFromBottom (1));

    const auto r = area.reduced (16, 0);
    drawLed (g, { (float) r.getRight() - 4.0f, (float) r.getCentreY() }, led);
    g.setColour (tc::tx3);
    g.setFont (labelFont (false));   // not uppercased: "v0.1.0"
    g.drawText (registration, r.withTrimmedRight (18), juce::Justification::centredRight, true);

    g.setColour (tc::tx);
    const auto nameFont = display (17.0f).withExtraKerningFactor (-0.02f);
    g.setFont (nameFont);
    g.drawText (upper (name), r, juce::Justification::centredLeft, false);
    drawJapanese (g, nameJp, r.withTrimmedLeft (juce::GlyphArrangement::getStringWidthInt (nameFont, upper (name)) + 12), 14.0f, tc::tx3);
}

void drawFoot (juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour (tc::surface);
    g.fillRect (area);
    g.setColour (tc::line);
    g.fillRect (area.removeFromTop (1));
    drawLabel (g, tr ("TESKADEV // Valentín Alsina"), area.reduced (16, 0));
    drawJapanese (g, "テスカ", area.reduced (16, 0).withTrimmedRight (8), 12.0f, tc::tx3, juce::Justification::centredRight);
}
}

//==============================================================================
using namespace juce;

BarrasLookAndFeel::BarrasLookAndFeel()
{
    const auto clear = Colours::transparentBlack;

    setColour (ResizableWindow::backgroundColourId, tc::base);
    setColour (TextEditor::backgroundColourId, clear);
    setColour (TextEditor::textColourId, tc::tx);
    setColour (TextEditor::highlightColourId, tc::cobalt);
    setColour (TextEditor::highlightedTextColourId, Colours::white);
    setColour (TextEditor::outlineColourId, clear);
    setColour (TextEditor::focusedOutlineColourId, clear);
    setColour (CaretComponent::caretColourId, tc::green);
    setColour (TextButton::buttonColourId, tc::elevated);
    setColour (TextButton::textColourOffId, tc::tx);
    setColour (TextButton::textColourOnId, tc::tx);
    setColour (ScrollBar::thumbColourId, tc::lineHi);
    setColour (PopupMenu::backgroundColourId, tc::elevated);
    setColour (PopupMenu::textColourId, tc::tx);
    setColour (PopupMenu::highlightedBackgroundColourId, tc::cobalt);
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (TooltipWindow::backgroundColourId, tc::elevated);
    setColour (TooltipWindow::textColourId, tc::tx);
    setColour (TooltipWindow::outlineColourId, tc::lineHi);
}

void BarrasLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&,
                                              bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    r.removeFromBottom (1.0f);   // room for the 1 px travel
    if (down)
        r.translate (0.0f, 1.0f);

    if (! b.isEnabled())
    {
        g.setColour (tc::line);
        g.drawRoundedRectangle (r, teska::corner, 1.0f);
        return;
    }

    if (b.getProperties()["primary"])
    {
        g.setColour (tc::green);
        g.fillRoundedRectangle (r, teska::corner);
        if (highlighted)
        {
            g.setColour (Colours::white.withAlpha (0.22f));
            g.fillRoundedRectangle (r, teska::corner);
        }
        return;
    }

    const bool on = b.getToggleState();
    g.setColour (on || highlighted ? tc::line : tc::elevated);
    g.fillRoundedRectangle (r, teska::corner);
    g.setColour (b.getProperties()["danger"] ? tc::red : on ? tc::tx : highlighted ? tc::tx3 : tc::lineHi);
    g.drawRoundedRectangle (r, teska::corner, 1.0f);
}

void BarrasLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool down)
{
    Colour c = b.getClickingTogglesState() && ! b.getToggleState() ? tc::tx2 : tc::tx;
    if (b.getProperties()["primary"])     c = tc::base;
    else if (b.getProperties()["danger"]) c = tc::red;
    if (! b.isEnabled())                  c = tc::tx3.withAlpha (0.6f);

    g.setColour (c);
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.drawText (teska::upper (b.getButtonText()), b.getLocalBounds().reduced (4, 0).translated (0, down ? 1 : 0), Justification::centred, true);
}

Font BarrasLookAndFeel::getTextButtonFont (TextButton&, int)
{
    return teska::mono (11.0f, true).withExtraKerningFactor (0.06f);
}

void BarrasLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool highlighted, bool)
{
    const juce::Rectangle<float> r (0.5f, ((float) b.getHeight() - 15.0f) * 0.5f, 15.0f, 15.0f);

    g.setColour (tc::inset);
    g.fillRoundedRectangle (r, 2.0f);
    g.setColour (highlighted ? tc::tx3 : tc::lineHi);
    g.drawRoundedRectangle (r, 2.0f, 1.0f);
    if (b.getToggleState())
    {
        g.setColour (tc::green);
        g.fillRect (r.reduced (4.0f));
    }

    g.setColour (b.getToggleState() ? tc::tx : tc::tx2);
    g.setFont (teska::ui (14.0f));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().withTrimmedLeft (26), Justification::centredLeft, 2, 1.0f);
}

void BarrasLookAndFeel::fillTextEditorBackground (Graphics& g, int w, int h, TextEditor& ed)
{
    if (ed.getProperties()["boxed"])
    {
        g.setColour (tc::inset);
        g.fillRoundedRectangle (juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f), teska::corner);
    }
}

void BarrasLookAndFeel::drawTextEditorOutline (Graphics& g, int w, int h, TextEditor& ed)
{
    if (ed.getProperties()["boxed"])
    {
        g.setColour (ed.hasKeyboardFocus (true) ? tc::green : tc::lineHi);
        g.drawRoundedRectangle (juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f), teska::corner, 1.0f);
    }
}

void BarrasLookAndFeel::drawPopupMenuBackground (Graphics& g, int w, int h)
{
    g.fillAll (tc::elevated);
    g.setColour (tc::lineHi);
    g.drawRect (0, 0, w, h);
}

void BarrasLookAndFeel::drawScrollbar (Graphics& g, ScrollBar&, int x, int y, int w, int h, bool vertical,
                                       int thumbStart, int thumbSize, bool over, bool down)
{
    juce::Rectangle<float> thumb = vertical
        ? juce::Rectangle<float> ((float) x, (float) thumbStart, (float) w, (float) thumbSize)
        : juce::Rectangle<float> ((float) thumbStart, (float) y, (float) thumbSize, (float) h);

    thumb = vertical ? thumb.reduced (3.0f, 2.0f) : thumb.reduced (2.0f, 3.0f);
    g.setColour ((over || down) ? tc::tx3 : tc::lineHi);
    g.fillRoundedRectangle (thumb, 2.0f);
}

void BarrasLookAndFeel::drawCornerResizer (Graphics& g, int w, int h, bool over, bool dragging)
{
    g.setColour (over || dragging ? tc::tx : tc::tx3);
    for (float i : { 0.35f, 0.65f })
        g.drawLine ((float) w * i, (float) h - 3.0f, (float) w - 3.0f, (float) h * i, 1.0f);
}

namespace
{
    TextLayout tooltipLayout (const String& text)
    {
        AttributedString s;
        s.setJustification (Justification::centredLeft);
        s.append (text, teska::ui (13.0f), tc::tx);
        TextLayout l;
        l.createLayoutWithBalancedLineLengths (s, 320.0f);
        return l;
    }
}

juce::Rectangle<int> BarrasLookAndFeel::getTooltipBounds (const String& tip, juce::Point<int> pos, juce::Rectangle<int> parentArea)
{
    const auto l = tooltipLayout (tip);
    const int w = (int) std::ceil (l.getWidth()) + 20, h = (int) std::ceil (l.getHeight()) + 14;
    return juce::Rectangle<int> (pos.x > parentArea.getCentreX() ? pos.x - (w + 12) : pos.x + 24,
                           pos.y > parentArea.getCentreY() ? pos.y - (h + 6) : pos.y + 6, w, h)
        .constrainedWithin (parentArea);
}

void BarrasLookAndFeel::drawTooltip (Graphics& g, const String& text, int w, int h)
{
    g.fillAll (tc::elevated);
    g.setColour (tc::lineHi);
    g.drawRect (0, 0, w, h);
    tooltipLayout (text).draw (g, juce::Rectangle<int> (w, h).reduced (10, 7).toFloat());
}
