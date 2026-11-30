#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Lyrics.h"

class BarrasProcessor;

// "Barras" view: the lyrics with the bar where each line starts (left), rhymes coloured by
// family (line endings in bold, internal rhymes in the same colour) and the syllables of
// each line (right). Read-only: double-click a line to edit it in the text view.
class LyricsView : public juce::Component
{
public:
    explicit LyricsView (BarrasProcessor&);

    void refresh();                 // message thread, from the editor's timer: rebuilds on changes
    void setFontSize (float size);
    std::function<void (int line)> onEditLine;

    static juce::Colour familyColour (int family);

private:
    struct Row
    {
        int line = 0, y = 0, h = 0;
        bool blank = false;
        juce::TextLayout layout;
        juce::String bar, syllables;
        bool barRepeated = false;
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

    static constexpr int gutterL = 52, gutterR = 40;
};
