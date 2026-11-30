#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Lyrics.h"

class BarrasProcessor;

// "Barras" view: the lyrics with the bar where each line starts (left), rhymes coloured by
// family (line endings in bold, internal rhymes in the same colour) and the syllables and
// rhyme letter of each line (right). Read-only: double-click a line to edit it in the text view.
//
// Product gesture: the words of a new line fall into place one by one, in sixteenths of the
// project tempo, and stay.
class LyricsView : public juce::Component
{
public:
    explicit LyricsView (BarrasProcessor&);

    void refresh();                 // message thread, from the editor's timer: rebuilds on changes
    void setFontSize (float size);
    void setEmptyState (const juce::String& title, const juce::String& text);
    std::function<void (int line)> onEditLine;

    // The last `numLines` lines are new: let their words fall (call it when they are added).
    void dropLast (int numLines);
    bool isDropping() const noexcept { return dropLines > 0; }

    static juce::Colour familyColour (int family);
    static bool familyUnderlined (int family);
    static juce::String familyLetter (int family);

private:
    struct Falling
    {
        juce::TextLayout layout;    // the whole line, with every other word transparent
        double startMs = 0.0;
    };

    struct Row
    {
        int line = 0, y = 0, h = 0;
        bool blank = false;
        juce::TextLayout layout;
        juce::String bar, syllables, rhyme;
        juce::Colour rhymeColour;
        bool barRepeated = false;
        std::vector<Falling> falling;
    };

    class Content : public juce::Component
    {
    public:
        explicit Content (LyricsView& v) : owner (v) {}
        void paint (juce::Graphics&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
    private:
        LyricsView& owner;
    };

    void resized() override;
    void paint (juce::Graphics&) override;
    void rebuild();

    BarrasProcessor& proc;
    juce::Viewport viewport;
    Content content { *this };
    std::vector<Row> rows;
    int builtVersion = -1, builtWidth = 0;
    float fontSize = 20.0f;
    bool empty = true;
    juce::String emptyTitle, emptyText;

    int dropLines = 0;
    double dropStartMs = 0.0, dropEndMs = 0.0;

    static constexpr int gutterL = 52, gutterR = 60;
};
