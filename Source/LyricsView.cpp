#include "LyricsView.h"
#include "PluginProcessor.h"
#include "BarrasLookAndFeel.h"
#include "Rhymes.h"
#include "Text.h"

using namespace juce;

LyricsView::LyricsView (BarrasProcessor& p) : proc (p)
{
    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);
}

Colour LyricsView::familyColour (int family)
{
    static const Colour c[] = { Colour (0xffffb35c), Colour (0xff6fb6ff), Colour (0xffff7aa8), Colour (0xffc79bff),
                                Colour (0xfff5e663), Colour (0xff5fe0e6), Colour (0xffff8f6b), Colour (0xff9be36f) };
    return c[(size_t) family % std::size (c)];
}

void LyricsView::setFontSize (float size)
{
    fontSize = size;
    builtVersion = -1;
    refresh();
}

void LyricsView::resized()
{
    viewport.setBounds (getLocalBounds());
    refresh();
}

void LyricsView::refresh()
{
    const int w = viewport.getWidth() - viewport.getScrollBarThickness();
    if (proc.getDocVersion() != builtVersion || w != builtWidth)
        rebuild();
}

void LyricsView::rebuild()
{
    const bool atBottom = viewport.getViewPositionY() + viewport.getHeight() >= content.getHeight() - 8;
    const bool grew = proc.getDocVersion() != builtVersion;

    builtVersion = proc.getDocVersion();
    builtWidth = viewport.getWidth() - viewport.getScrollBarThickness();

    const auto doc = proc.getDoc();
    const auto& lines = doc.getLines();
    StringArray texts;
    for (auto& l : lines)
        texts.add (l.text);

    // Spanish rules only: English text gets bars and syllables but no rhyme colours.
    std::vector<rhymes::Mark> marks;
    if (proc.getLanguage() != "en")
        marks = rhymes::findRhymes (texts);

    const float textW = (float) jmax (40, builtWidth - gutterL - gutterR);
    const auto font = uiFont (fontSize);
    const auto bold = uiFont (fontSize, true);

    rows.clear();
    empty = doc.isEmpty();
    int y = 8, prevBar = 0;
    size_t m = 0;
    for (int i = 0; i < (int) lines.size(); ++i)
    {
        Row r;
        r.line = i;
        r.y = y;
        const auto& text = lines[(size_t) i].text;
        if (text.trim().isEmpty())
        {
            r.blank = true;
            r.h = roundToInt (fontSize * 0.9f);
            prevBar = 0;
        }
        else
        {
            AttributedString as;
            as.setWordWrap (AttributedString::byWord);
            as.setLineSpacing (fontSize * 0.15f);
            int pos = 0;
            while (m < marks.size() && marks[m].line < i) ++m;
            for (; m < marks.size() && marks[m].line == i; ++m)
            {
                const auto& mk = marks[m];
                if (mk.wordStart > pos)
                    as.append (text.substring (pos, mk.wordStart), font, Palette::text);
                as.append (text.substring (mk.wordStart, mk.wordEnd), mk.lineEnd ? bold : font, familyColour (mk.family));
                pos = mk.wordEnd;
            }
            if (pos < text.length())
                as.append (text.substring (pos), font, Palette::text);

            r.layout.createLayout (as, textW);
            r.h = jmax (roundToInt (r.layout.getHeight()), roundToInt (fontSize * 1.25f)) + roundToInt (fontSize * 0.35f);

            const auto& t = lines[(size_t) i].time;
            if (t.valid())
            {
                const int bar = t.bar();
                r.bar = String (bar);
                r.barRepeated = bar == prevBar;
                prevBar = bar;
            }
            r.syllables = String (rhymes::countSyllables (text));
        }
        y += r.h;
        rows.push_back (std::move (r));
    }

    content.setSize (builtWidth, jmax (viewport.getHeight(), y + 24));
    if (grew && atBottom)
        viewport.setViewPosition (0, jmax (0, content.getHeight() - viewport.getHeight()));
    content.repaint();
    repaint();
}

void LyricsView::paint (Graphics& g)
{
    if (! empty)
        return;
    g.setColour (Palette::faint);
    g.setFont (uiFont (15.0f));
    g.drawFittedText (tr ("Acá ves tus barras con el compás donde arrancan y las rimas en colores.\n"
                          "Para que aparezcan los compases, rapeá con el transporte del DAW andando."),
                      getLocalBounds().reduced (24, 0).withTrimmedTop (16).withHeight (60), Justification::topLeft, 3);
}

void LyricsView::Content::paint (Graphics& g)
{
    auto& o = owner;
    const auto clip = g.getClipBounds();
    const float labelSize = jmax (11.0f, o.fontSize * 0.55f);

    for (auto& r : o.rows)
    {
        if (r.y > clip.getBottom() || r.y + r.h < clip.getY())
            continue;

        if (r.blank)
        {
            g.setColour (Palette::line);
            g.fillRect ((float) gutterL, (float) r.y + (float) r.h * 0.5f, (float) getWidth() - gutterL - gutterR, 1.0f);
            continue;
        }

        const float baseY = (float) r.y + o.fontSize * 0.1f;
        if (r.bar.isNotEmpty())
        {
            g.setFont (uiFont (labelSize, ! r.barRepeated));
            g.setColour (r.barRepeated ? Palette::faint : Palette::accent.withAlpha (0.85f));
            g.drawText (r.bar, Rectangle<float> (4.0f, baseY, (float) gutterL - 14.0f, o.fontSize * 1.2f),
                        Justification::centredRight, false);
        }

        r.layout.draw (g, Rectangle<float> ((float) gutterL, baseY, r.layout.getWidth(), r.layout.getHeight()));

        g.setFont (uiFont (labelSize));
        g.setColour (Palette::faint);
        g.drawText (r.syllables, Rectangle<float> ((float) getWidth() - gutterR + 6.0f, baseY, (float) gutterR - 10.0f, o.fontSize * 1.2f),
                    Justification::centredLeft, false);
    }
}

void LyricsView::Content::mouseDoubleClick (const MouseEvent& e)
{
    for (auto& r : owner.rows)
        if (e.y >= r.y && e.y < r.y + r.h)
        {
            if (owner.onEditLine)
                owner.onEditLine (r.line);
            return;
        }
}
