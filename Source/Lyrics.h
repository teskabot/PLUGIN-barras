#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

// Where something happened on the DAW timeline. Unknown when the transport was stopped.
struct HostTime
{
    double ppq = -1.0;      // quarter notes from the start of the song
    double sec = -1.0;      // seconds from the start of the song
    double bpm = 0.0;
    int tsNum = 4, tsDen = 4;

    bool valid() const noexcept { return ppq >= 0.0 && bpm > 0.0; }
    double quartersPerBar() const noexcept { return 4.0 * tsNum / juce::jmax (1, tsDen); }
    int bar() const noexcept { return valid() ? (int) std::floor (ppq / quartersPerBar() + 1e-6) + 1 : 0; }   // 1-based
};

struct TimedWord
{
    juce::String text;
    HostTime time;
};

struct LyricLine
{
    juce::String text;
    HostTime time;                  // start of the line
    std::vector<TimedWord> words;   // whisper's words with their onset (may be fewer than in text after edits)
};

// The lyrics: plain text (what the user sees and edits) plus the timing of each line and word.
// Not thread safe: the processor guards it.
class LyricsDoc
{
public:
    juce::String getText() const;
    const std::vector<LyricLine>& getLines() const noexcept { return lines; }
    bool isEmpty() const;

    // Replaces the text after an edit; unchanged and edited lines keep their timing.
    void setText (const juce::String& text);

    // Adds a transcribed line at the end; returns the text that was appended (with newlines).
    juce::String append (const LyricLine& line, bool newBlock);

    void toXml (juce::XmlElement& parent) const;
    void fromXml (const juce::XmlElement* timing, const juce::String& text);

    //==============================================================================
    // Exports. Lines / words without time are skipped (LRC keeps them as untimed lines).
    juce::String toLrc() const;
    juce::String toSrt() const;
    bool hasTimedWords() const;
    // One note per word (C3), starting at the bar of the first word; lyric meta events carry
    // the words. `firstBar` receives that bar (1-based) so the user knows where to drop it.
    juce::MidiFile toMidi (int& firstBar) const;

private:
    std::vector<LyricLine> lines;
};

namespace lyricsutil
{
    juce::String normWord (const juce::String& w);   // lowercase, no accents/punctuation
    juce::StringArray wordsOf (const juce::String& line);
    // Longest common subsequence of two token lists: pairs (i, j) of matching indices.
    std::vector<std::pair<int, int>> lcs (const juce::StringArray& a, const juce::StringArray& b);
}
