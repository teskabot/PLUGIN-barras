#include "LyricsView.h"
#include "PluginProcessor.h"
#include "BarrasLookAndFeel.h"
#include "Rhymes.h"
#include "Text.h"

using namespace juce;
namespace tc = teska::color;

namespace
{
    constexpr int maxDropLines = 4;        // a long phrase: only its last lines fall
    constexpr double dropMs = 220.0;       // one word (panel-ms of the identity)
    constexpr double maxCascadeMs = 2000.0;
    constexpr float dropDistance = 48.0f;
}

LyricsView::LyricsView (BarrasProcessor& p) : proc (p)
{
    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);
}

// Colours of the identity that read on the screen and are not a signal. The second set of four
// families is underlined, and the letter at the end of the line tells every family apart.
Colour LyricsView::familyColour (int family)
{
    static const Colour c[] = { teska::product::limpiaguarda, teska::product::mix, teska::product::doctorju, teska::product::retina };
    return c[(size_t) family % std::size (c)];
}

bool LyricsView::familyUnderlined (int family) { return (family / 4) % 2 == 1; }

// Metric notation: A, B, C... Z, A1, B1...
String LyricsView::familyLetter (int family)
{
    const auto letter = String::charToString ((juce_wchar) ('A' + family % 26));
    return family < 26 ? letter : letter + String (family / 26);
}

void LyricsView::setEmptyState (const String& title, const String& text)
{
    if (title == emptyTitle && text == emptyText)
        return;
    emptyTitle = title;
    emptyText = text;
    repaint();
}

void LyricsView::dropLast (int numLines)
{
    dropLines = jlimit (0, maxDropLines, numLines);
    dropStartMs = Time::getMillisecondCounterHiRes();
    dropEndMs = dropStartMs + dropMs;   // rebuild() knows the words and moves it
    builtVersion = -1;
    refresh();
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

    if (dropLines > 0)
    {
        if (Time::getMillisecondCounterHiRes() >= dropEndMs)
        {
            dropLines = 0;
            for (auto& r : rows)
                r.falling.clear();
        }
        content.repaint();
    }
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
    const auto font = teska::lyricFont (fontSize);
    const auto bold = teska::lyricFont (fontSize, true);

    // Gesture: which lines fall, and how long between words (a sixteenth of the project tempo).
    int firstDropLine = (int) lines.size(), dropWords = 0, wordIndex = 0;
    double stepMs = 0.0;
    if (dropLines > 0)
    {
        double bpm = 0.0;
        for (int i = (int) lines.size(), n = 0; --i >= 0 && n < dropLines;)
        {
            const auto& l = lines[(size_t) i];
            if (l.text.trim().isEmpty())
                continue;
            firstDropLine = i;
            dropWords += StringArray::fromTokens (l.text, " \t", "").size();
            if (l.time.bpm > 0.0)
                bpm = l.time.bpm;
            ++n;
        }
        stepMs = jmin (60000.0 / (bpm > 0.0 ? bpm : 90.0) / 4.0, maxCascadeMs / jmax (1, dropWords));
        dropEndMs = dropStartMs + stepMs * jmax (0, dropWords - 1) + dropMs;
    }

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
            struct Piece { int start, end; Font font; Colour colour; };
            std::vector<Piece> pieces;
            int pos = 0;
            while (m < marks.size() && marks[m].line < i) ++m;
            for (; m < marks.size() && marks[m].line == i; ++m)
            {
                const auto& mk = marks[m];
                if (mk.wordStart > pos)
                    pieces.push_back ({ pos, mk.wordStart, font, teska::product::barras });
                auto f = mk.lineEnd ? bold : font;
                f.setUnderline (familyUnderlined (mk.family));
                pieces.push_back ({ mk.wordStart, mk.wordEnd, f, familyColour (mk.family) });
                if (mk.lineEnd)
                {
                    r.rhyme = familyLetter (mk.family);
                    r.rhymeColour = familyColour (mk.family);
                }
                pos = mk.wordEnd;
            }
            if (pos < text.length())
                pieces.push_back ({ pos, text.length(), font, teska::product::barras });

            // Characters from..to of the line, the rest transparent: same layout, one word at a time.
            auto attributed = [&] (int from, int to)
            {
                AttributedString as;
                as.setWordWrap (AttributedString::byWord);
                as.setLineSpacing (fontSize * 0.15f);
                for (auto& p : pieces)
                {
                    const int a = jlimit (p.start, p.end, from), b = jlimit (p.start, p.end, to);
                    auto hidden = p.font;
                    hidden.setUnderline (false);
                    if (a > p.start) as.append (text.substring (p.start, a), hidden, Colours::transparentBlack);
                    if (b > a)       as.append (text.substring (a, b), p.font, p.colour);
                    if (p.end > b)   as.append (text.substring (b, p.end), hidden, Colours::transparentBlack);
                }
                return as;
            };

            r.layout.createLayout (attributed (0, text.length()), textW);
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

            if (i >= firstDropLine)
            {
                auto isSpace = [&text] (int c) { return CharacterFunctions::isWhitespace (text[c]); };
                for (int start = 0, end = 0; start < text.length(); start = end)
                {
                    while (start < text.length() && isSpace (start)) ++start;
                    end = start;
                    while (end < text.length() && ! isSpace (end)) ++end;
                    if (end > start)
                    {
                        Falling f;
                        f.layout.createLayout (attributed (start, end), textW);
                        f.startMs = dropStartMs + stepMs * (double) wordIndex++;
                        r.falling.push_back (std::move (f));
                    }
                }
            }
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

    auto area = getLocalBounds().withSizeKeepingCentre (jmin (420, getWidth() - 48), 112);
    g.setColour (teska::product::barras);
    g.setFont (teska::display (24.0f).withExtraKerningFactor (-0.02f));
    g.drawFittedText (teska::upper (emptyTitle), area.removeFromTop (36), Justification::centred, 1);
    g.setColour (tc::tx2);
    g.setFont (teska::ui (14.0f));
    g.drawFittedText (emptyText, area.withTrimmedTop (4), Justification::centredTop, 4, 1.0f);
}

void LyricsView::Content::paint (Graphics& g)
{
    auto& o = owner;
    const auto clip = g.getClipBounds();
    const float labelSize = jlimit (11.0f, 16.0f, o.fontSize * 0.55f);
    const double now = Time::getMillisecondCounterHiRes();

    for (auto& r : o.rows)
    {
        if (r.y > clip.getBottom() || r.y + r.h < clip.getY())
            continue;

        if (r.blank)
        {
            g.setColour (tc::line);
            g.fillRect ((float) gutterL, (float) r.y + (float) r.h * 0.5f, (float) getWidth() - gutterL - gutterR, 1.0f);
            continue;
        }

        const float baseY = (float) r.y + o.fontSize * 0.1f;
        if (r.bar.isNotEmpty())
        {
            g.setFont (teska::mono (labelSize, ! r.barRepeated));
            g.setColour (r.barRepeated ? tc::tx3 : teska::product::barras);
            g.drawText (r.bar, Rectangle<float> (4.0f, baseY, (float) gutterL - 14.0f, o.fontSize * 1.2f),
                        Justification::centredRight, false);
        }

        const Rectangle<float> textArea ((float) gutterL, baseY, r.layout.getWidth(), r.layout.getHeight());
        if (r.falling.empty())
        {
            r.layout.draw (g, textArea);
        }
        else
        {
            for (auto& f : r.falling)
            {
                const float t = (float) ((now - f.startMs) / dropMs);
                if (t > 0.0f)
                    f.layout.draw (g, textArea.translated (0.0f, -dropDistance * (1.0f - teska::ease (t))));
            }
        }

        auto right = Rectangle<float> ((float) getWidth() - gutterR + 6.0f, baseY, (float) gutterR - 8.0f, o.fontSize * 1.2f);
        g.setFont (teska::mono (labelSize));
        g.setColour (tc::tx3);
        g.drawText (r.syllables, right.removeFromLeft (labelSize * 1.5f), Justification::centredRight, false);
        if (r.rhyme.isNotEmpty())
        {
            g.setFont (teska::mono (labelSize, true));
            g.setColour (r.rhymeColour);
            g.drawText (r.rhyme, right.withTrimmedLeft (6.0f), Justification::centredLeft, false);
        }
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
