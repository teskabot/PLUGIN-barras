#include "BarrasLookAndFeel.h"

using namespace juce;

BarrasLookAndFeel::BarrasLookAndFeel()
{
    setColour (ResizableWindow::backgroundColourId, Palette::bg);
    setColour (TextEditor::backgroundColourId, Colours::transparentBlack);
    setColour (TextEditor::textColourId, Palette::text);
    setColour (TextEditor::highlightColourId, Palette::accent.withAlpha (0.25f));
    setColour (TextEditor::highlightedTextColourId, Palette::text);
    setColour (TextEditor::outlineColourId, Colours::transparentBlack);
    setColour (TextEditor::focusedOutlineColourId, Colours::transparentBlack);
    setColour (CaretComponent::caretColourId, Palette::accent);
    setColour (TextButton::buttonColourId, Palette::panel2);
    setColour (TextButton::textColourOffId, Palette::text);
    setColour (TextButton::textColourOnId, Palette::accent);
    setColour (ScrollBar::thumbColourId, Palette::line);
    setColour (PopupMenu::backgroundColourId, Palette::panel2);
    setColour (PopupMenu::textColourId, Palette::text);
    setColour (PopupMenu::highlightedBackgroundColourId, Palette::accent.withAlpha (0.2f));
    setColour (PopupMenu::highlightedTextColourId, Palette::text);
    setColour (TooltipWindow::backgroundColourId, Palette::panel2);
    setColour (TooltipWindow::textColourId, Palette::text);
    setColour (TooltipWindow::outlineColourId, Palette::line);
}

void BarrasLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&,
                                              bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const float corner = jmin (10.0f, r.getHeight() * 0.5f);
    const bool primary = b.getProperties()["primary"];

    if (primary)
    {
        auto c = Palette::accent;
        if (! b.isEnabled()) c = c.withAlpha (0.35f);
        else if (down)       c = c.darker (0.15f);
        else if (highlighted) c = c.brighter (0.1f);
        g.setColour (c);
        g.fillRoundedRectangle (r, corner);
        return;
    }

    if (b.getToggleState())
    {
        g.setColour (Palette::accent.withAlpha (0.12f));
        g.fillRoundedRectangle (r, corner);
        g.setColour (Palette::accent.withAlpha (0.7f));
        g.drawRoundedRectangle (r, corner, 1.0f);
        return;
    }

    g.setColour (down ? Palette::line : highlighted ? Palette::panel2.brighter (0.08f) : Palette::panel2);
    g.fillRoundedRectangle (r, corner);
    g.setColour (Palette::line);
    g.drawRoundedRectangle (r, corner, 1.0f);
}

void BarrasLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    Colour c = Palette::text;
    if (b.getProperties()["primary"])     c = Palette::accentInk;
    else if (b.getProperties()["danger"]) c = Palette::rec;
    else if (b.getToggleState())          c = Palette::accent;
    if (! b.isEnabled())                  c = c.withAlpha (0.4f);

    g.setColour (c);
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (8, 0), Justification::centred, 1);
}

Font BarrasLookAndFeel::getTextButtonFont (TextButton& b, int h)
{
    return uiFont (jmin (14.0f, h * 0.45f), (bool) b.getProperties()["primary"]);
}

void BarrasLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool highlighted, bool)
{
    // iOS-style switch on the right, label on the left.
    auto r = b.getLocalBounds().toFloat();
    auto sw = r.removeFromRight (40.0f).withSizeKeepingCentre (40.0f, 22.0f);
    const bool on = b.getToggleState();

    g.setColour (on ? Palette::accent : Palette::line.brighter (highlighted ? 0.15f : 0.0f));
    g.fillRoundedRectangle (sw, 11.0f);

    auto knob = Rectangle<float> (18.0f, 18.0f).withCentre ({ on ? sw.getRight() - 11.0f : sw.getX() + 11.0f,
                                                             sw.getCentreY() });
    g.setColour (on ? Palette::accentInk : Palette::text);
    g.fillEllipse (knob);

    g.setColour (Palette::text);
    g.setFont (uiFont (14.0f));
    g.drawFittedText (b.getButtonText(), r.toNearestInt().withTrimmedRight (10), Justification::centredLeft, 2);
}

void BarrasLookAndFeel::fillTextEditorBackground (Graphics& g, int w, int h, TextEditor& ed)
{
    if (ed.getProperties()["boxed"])
    {
        g.setColour (Palette::panel2);
        g.fillRoundedRectangle (Rectangle<float> (0, 0, (float) w, (float) h), 8.0f);
    }
}

void BarrasLookAndFeel::drawTextEditorOutline (Graphics& g, int w, int h, TextEditor& ed)
{
    if (ed.getProperties()["boxed"])
    {
        g.setColour (ed.hasKeyboardFocus (true) ? Palette::accent.withAlpha (0.7f) : Palette::line);
        g.drawRoundedRectangle (Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f), 8.0f, 1.0f);
    }
}

void BarrasLookAndFeel::drawScrollbar (Graphics& g, ScrollBar&, int x, int y, int w, int h, bool vertical,
                                       int thumbStart, int thumbSize, bool over, bool down)
{
    Rectangle<float> thumb = vertical
        ? Rectangle<float> ((float) x, (float) thumbStart, (float) w, (float) thumbSize)
        : Rectangle<float> ((float) thumbStart, (float) y, (float) thumbSize, (float) h);

    thumb = vertical ? thumb.reduced (3.0f, 2.0f) : thumb.reduced (2.0f, 3.0f);
    g.setColour ((over || down) ? Palette::faint : Palette::line);
    g.fillRoundedRectangle (thumb, jmin (thumb.getWidth(), thumb.getHeight()) * 0.5f);
}
