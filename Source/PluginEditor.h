#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "BarrasLookAndFeel.h"
#include "LyricsView.h"

//==============================================================================
// Big pill in the header: shows what the plugin is doing and toggles listening.
class ListenButton : public juce::Button
{
public:
    enum class Mode { Listening, WaitingRec, Paused, Loading, NoModel, Error };

    ListenButton() : juce::Button ("listen") {}
    void setMode (Mode m, float pulsePhase);
    Mode getMode() const noexcept { return mode; }

private:
    void paintButton (juce::Graphics&, bool over, bool down) override;
    Mode mode = Mode::Loading;
    float phase = 0.0f;
};

// Settings icon (three sliders).
class SettingsIconButton : public juce::Button
{
public:
    SettingsIconButton() : juce::Button ("settings") { setClickingTogglesState (true); }
private:
    void paintButton (juce::Graphics&, bool over, bool down) override;
};

// Strip under the lyrics: input meter + what is being heard right now.
class LiveStrip : public juce::Component
{
public:
    void update (float level, const juce::String& partialText, const juce::String& hintText, bool active);
private:
    void paint (juce::Graphics&) override;
    float levels[5] {};
    juce::String partial, hint;
    bool isActive = false;
};

// Drag it onto a MIDI track: one note per word, at the beat where it was rapped.
class MidiDragButton : public juce::TextButton
{
public:
    std::function<juce::File()> makeFile;   // empty File: nothing to drag
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    bool dragging = false;
};

//==============================================================================
class ModelRow : public juce::Component
{
public:
    ModelRow (BarrasProcessor&, const ModelManager::Model&);
    void refresh();
private:
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;

    BarrasProcessor& proc;
    ModelManager::Model model;
    juce::TextButton action;
    bool selected = false, downloaded = false, downloading = false;
    float progress = 0.0f;
};

class SettingsContent : public juce::Component
{
public:
    explicit SettingsContent (BarrasProcessor&);
    void refresh();
    void setMessage (const juce::String& m) { message = m; repaint(); }
    std::function<void()> onDone;
    static constexpr int preferredHeight = 640;
private:
    void paint (juce::Graphics&) override;
    void resized() override;

    BarrasProcessor& proc;
    juce::OwnedArray<ModelRow> rows;
    juce::TextButton langEs, langEn { "English" }, langAuto { "Auto" };
    juce::ToggleButton recOnly;
    juce::TextEditor vocab;
    juce::TextButton done;
    juce::String message;
    int yModels = 0, yLang = 0, yVocab = 0, yInfo = 0;
};

//==============================================================================
class BarrasEditor : public juce::AudioProcessorEditor,
                     private juce::Timer
{
public:
    explicit BarrasEditor (BarrasProcessor&);
    ~BarrasEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void appendPiece (const juce::String& piece);
    void setFontSize (float s);
    void showSettings (bool show);
    void updateStats();
    void showExportMenu();
    void saveAs (const juce::String& ext, std::function<bool (const juce::File&)> write);
    void setView (bool bars);
    void editLine (int line);
    void clearLyrics();

    BarrasProcessor& proc;
    BarrasLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };

    ListenButton listenBtn;
    SettingsIconButton settingsBtn;
    juce::TextEditor lyrics;
    LyricsView barsView;
    juce::TextButton viewText { "Texto" }, viewBars { "Barras" };
    LiveStrip live;
    juce::TextButton copyBtn, exportBtn, clearBtn, fontDown { "A-" }, fontUp { "A+" };
    MidiDragButton midiBtn;

    juce::Viewport settingsView;
    SettingsContent settings;

    std::unique_ptr<juce::FileChooser> chooser;
    juce::String stats;
    bool statsDirty = true, fadePending = false;
    double fadeAtMs = 0.0, copyResetMs = 0.0, clearArmedUntilMs = 0.0, midiHintUntilMs = 0.0;
    juce::String midiHint;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BarrasEditor)
};
