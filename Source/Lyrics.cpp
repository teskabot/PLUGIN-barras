#include "Lyrics.h"

namespace lyricsutil
{
juce::String normWord (const juce::String& w)
{
    juce::String out;
    for (auto c : w.toLowerCase())
    {
        switch (c)
        {
            case U'á': c = 'a'; break;
            case U'é': c = 'e'; break;
            case U'í': c = 'i'; break;
            case U'ó': c = 'o'; break;
            case U'ú': case U'ü': c = 'u'; break;
            default: break;
        }
        if (juce::CharacterFunctions::isLetterOrDigit (c))
            out += juce::String::charToString (c);
    }
    return out;
}

juce::StringArray wordsOf (const juce::String& line)
{
    juce::StringArray out;
    for (auto& t : juce::StringArray::fromTokens (line, " \t", ""))
        if (normWord (t).isNotEmpty())
            out.add (t);
    return out;
}

std::vector<std::pair<int, int>> lcs (const juce::StringArray& a, const juce::StringArray& b)
{
    const int n = a.size(), m = b.size();
    std::vector<std::vector<int>> L ((size_t) n + 1, std::vector<int> ((size_t) m + 1, 0));
    for (int i = n - 1; i >= 0; --i)
        for (int j = m - 1; j >= 0; --j)
            L[(size_t) i][(size_t) j] = a[i] == b[j] ? L[(size_t) i + 1][(size_t) j + 1] + 1
                                                     : juce::jmax (L[(size_t) i + 1][(size_t) j], L[(size_t) i][(size_t) j + 1]);
    std::vector<std::pair<int, int>> out;
    for (int i = 0, j = 0; i < n && j < m;)
    {
        if (a[i] == b[j])                                          { out.push_back ({ i, j }); ++i; ++j; }
        else if (L[(size_t) i + 1][(size_t) j] >= L[(size_t) i][(size_t) j + 1]) ++i;
        else                                                       ++j;
    }
    return out;
}
}

namespace
{
    juce::StringArray splitLines (const juce::String& text)
    {
        juce::StringArray out;
        int start = 0;
        const auto t = text.replace ("\r\n", "\n");
        for (int i = 0; i <= t.length(); ++i)
            if (i == t.length() || t[i] == '\n')
            {
                out.add (t.substring (start, i));
                start = i + 1;
            }
        return out;
    }

    // Keeps the times of the words that are still there after the line was edited.
    std::vector<TimedWord> realignWords (const std::vector<TimedWord>& old, const juce::String& newText)
    {
        juce::StringArray a, b;
        for (auto& w : old)
            a.add (lyricsutil::normWord (w.text));
        const auto nw = lyricsutil::wordsOf (newText);
        for (auto& w : nw)
            b.add (lyricsutil::normWord (w));

        std::vector<TimedWord> out;
        for (auto [i, j] : lyricsutil::lcs (a, b))
            out.push_back ({ nw[j], old[(size_t) i].time });
        return out;
    }

    juce::String lrcStamp (double sec)
    {
        const int cs = juce::roundToInt (juce::jmax (0.0, sec) * 100.0);
        return "[" + juce::String (cs / 6000).paddedLeft ('0', 2) + ":" + juce::String ((cs / 100) % 60).paddedLeft ('0', 2)
               + "." + juce::String (cs % 100).paddedLeft ('0', 2) + "]";
    }

    juce::String srtStamp (double sec)
    {
        const int ms = juce::roundToInt (juce::jmax (0.0, sec) * 1000.0);
        return juce::String (ms / 3600000).paddedLeft ('0', 2) + ":" + juce::String ((ms / 60000) % 60).paddedLeft ('0', 2) + ":"
               + juce::String ((ms / 1000) % 60).paddedLeft ('0', 2) + "," + juce::String (ms % 1000).paddedLeft ('0', 3);
    }

    void timeToXml (juce::XmlElement& e, const HostTime& t)
    {
        if (t.ppq >= 0.0) e.setAttribute ("ppq", t.ppq);
        if (t.sec >= 0.0) e.setAttribute ("sec", t.sec);
        if (t.bpm > 0.0)
        {
            e.setAttribute ("bpm", t.bpm);
            e.setAttribute ("ts", juce::String (t.tsNum) + "/" + juce::String (t.tsDen));
        }
    }

    HostTime timeFromXml (const juce::XmlElement& e, const HostTime& fallback = {})
    {
        HostTime t;
        t.ppq = e.getDoubleAttribute ("ppq", -1.0);
        t.sec = e.getDoubleAttribute ("sec", -1.0);
        t.bpm = e.getDoubleAttribute ("bpm", fallback.bpm);
        const auto ts = e.getStringAttribute ("ts");
        t.tsNum = ts.isNotEmpty() ? ts.upToFirstOccurrenceOf ("/", false, false).getIntValue() : fallback.tsNum;
        t.tsDen = ts.isNotEmpty() ? ts.fromFirstOccurrenceOf ("/", false, false).getIntValue() : fallback.tsDen;
        if (t.tsNum <= 0) t.tsNum = 4;
        if (t.tsDen <= 0) t.tsDen = 4;
        return t;
    }
}

//==============================================================================
juce::String LyricsDoc::getText() const
{
    juce::StringArray s;
    for (auto& l : lines)
        s.add (l.text);
    return s.joinIntoString ("\n");
}

bool LyricsDoc::isEmpty() const
{
    for (auto& l : lines)
        if (l.text.trim().isNotEmpty())
            return false;
    return true;
}

void LyricsDoc::setText (const juce::String& text)
{
    const auto nl = splitLines (text);
    if (nl.size() == (int) lines.size())
    {
        bool same = true;
        for (int i = 0; i < nl.size() && same; ++i)
            same = nl[i] == lines[(size_t) i].text;
        if (same)
            return;
    }

    juce::StringArray ol;
    for (auto& l : lines)
        ol.add (l.text);

    std::vector<LyricLine> out;
    out.reserve ((size_t) nl.size());

    // Lines left equal keep everything. Between two equal lines, edited lines are paired in
    // order with the old ones and keep their start time and the words that survived.
    auto pairRun = [&] (int o0, int o1, int n0, int n1)
    {
        for (int k = 0; k < n1 - n0; ++k)
        {
            LyricLine l;
            l.text = nl[n0 + k];
            if (o0 + k < o1 && l.text.trim().isNotEmpty())
            {
                const auto& old = lines[(size_t) (o0 + k)];
                l.time = old.time;
                l.words = realignWords (old.words, l.text);
            }
            out.push_back (std::move (l));
        }
    };

    int oi = 0, ni = 0;
    for (auto [i, j] : lyricsutil::lcs (ol, nl))
    {
        pairRun (oi, i, ni, j);
        out.push_back (lines[(size_t) i]);
        oi = i + 1;
        ni = j + 1;
    }
    pairRun (oi, ol.size(), ni, nl.size());
    lines = std::move (out);
}

juce::String LyricsDoc::append (const LyricLine& line, bool newBlock)
{
    const auto text = getText();
    juce::String piece;
    if (text.trimEnd().isEmpty())
    {
        lines = { line };
        return line.text;
    }

    if (newBlock)
        piece = (text.endsWith ("\n\n") ? "" : text.endsWith ("\n") ? "\n" : "\n\n") + line.text;
    else
        piece = (text.endsWith ("\n") ? "" : "\n") + line.text;

    const auto nl = splitLines (text + piece);
    std::vector<LyricLine> out;
    for (int i = 0; i < nl.size() - 1; ++i)
    {
        if (i < (int) lines.size() && lines[(size_t) i].text == nl[i])
            out.push_back (lines[(size_t) i]);
        else
            out.push_back ({ nl[i], {}, {} });
    }
    out.push_back (line);
    lines = std::move (out);
    return piece;
}

void LyricsDoc::toXml (juce::XmlElement& parent) const
{
    auto* t = parent.createNewChildElement ("TIMING");
    for (auto& l : lines)
    {
        auto* e = t->createNewChildElement ("L");
        e->setAttribute ("t", l.text);
        timeToXml (*e, l.time);
        for (auto& w : l.words)
        {
            auto* we = e->createNewChildElement ("W");
            we->setAttribute ("t", w.text);
            if (w.time.ppq >= 0.0) we->setAttribute ("ppq", w.time.ppq);
            if (w.time.sec >= 0.0) we->setAttribute ("sec", w.time.sec);
        }
    }
}

void LyricsDoc::fromXml (const juce::XmlElement* timing, const juce::String& text)
{
    lines.clear();
    if (timing != nullptr)
    {
        for (auto* e : timing->getChildWithTagNameIterator ("L"))
        {
            LyricLine l;
            l.text = e->getStringAttribute ("t");
            l.time = timeFromXml (*e);
            for (auto* we : e->getChildWithTagNameIterator ("W"))
            {
                TimedWord w;
                w.text = we->getStringAttribute ("t");
                w.time = l.time;   // tempo and meter of the line
                w.time.ppq = we->getDoubleAttribute ("ppq", -1.0);
                w.time.sec = we->getDoubleAttribute ("sec", -1.0);
                l.words.push_back (w);
            }
            lines.push_back (std::move (l));
        }
    }
    setText (text);   // the saved text wins; timing follows it
}

//==============================================================================
juce::String LyricsDoc::toLrc() const
{
    juce::StringArray out;
    for (auto& l : lines)
        out.add (l.text.trim().isEmpty() ? juce::String() : (l.time.sec >= 0.0 ? lrcStamp (l.time.sec) : juce::String()) + l.text);
    return out.joinIntoString ("\n") + "\n";
}

juce::String LyricsDoc::toSrt() const
{
    std::vector<const LyricLine*> timed;
    for (auto& l : lines)
        if (l.text.trim().isNotEmpty() && l.time.sec >= 0.0)
            timed.push_back (&l);

    juce::String out;
    for (size_t i = 0; i < timed.size(); ++i)
    {
        const auto& l = *timed[i];
        double end = l.time.sec + 4.0;
        if (! l.words.empty() && l.words.back().time.sec > l.time.sec)
            end = l.words.back().time.sec + 0.8;
        if (i + 1 < timed.size())
            end = juce::jmin (end, timed[i + 1]->time.sec - 0.05);
        end = juce::jmax (end, l.time.sec + 0.5);
        out << juce::String ((int) i + 1) << "\n" << srtStamp (l.time.sec) << " --> " << srtStamp (end) << "\n" << l.text << "\n\n";
    }
    return out;
}

bool LyricsDoc::hasTimedWords() const
{
    for (auto& l : lines)
        for (auto& w : l.words)
            if (w.time.valid())
                return true;
    return false;
}

juce::MidiFile LyricsDoc::toMidi (int& firstBar) const
{
    std::vector<const TimedWord*> ws;
    for (auto& l : lines)
        for (auto& w : l.words)
            if (w.time.valid())
                ws.push_back (&w);
    std::stable_sort (ws.begin(), ws.end(), [] (auto* a, auto* b) { return a->time.ppq < b->time.ppq; });

    constexpr int tpq = 960;
    juce::MidiMessageSequence seq;
    firstBar = 1;
    if (! ws.empty())
    {
        const auto& t0 = ws.front()->time;
        firstBar = t0.bar();
        const double origin = (firstBar - 1) * t0.quartersPerBar();

        seq.addEvent (juce::MidiMessage::textMetaEvent (3, "barras"), 0);
        seq.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / t0.bpm)), 0);
        seq.addEvent (juce::MidiMessage::timeSignatureMetaEvent (t0.tsNum, t0.tsDen), 0);

        for (size_t i = 0; i < ws.size(); ++i)
        {
            const double start = (ws[i]->time.ppq - origin) * tpq;
            double len = tpq;   // at most a beat
            if (i + 1 < ws.size())
                len = juce::jmin (len, (ws[i + 1]->time.ppq - origin) * tpq - start - tpq / 32.0);
            len = juce::jmax (len, tpq / 8.0);
            seq.addEvent (juce::MidiMessage::textMetaEvent (5, ws[i]->text), start);
            seq.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), start);
            seq.addEvent (juce::MidiMessage::noteOff (1, 60), start + len);
        }
        seq.updateMatchedPairs();
    }

    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (tpq);
    mf.addTrack (seq);
    return mf;
}
