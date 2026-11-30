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

// Bottom of the screen: state of the plugin (Spanish + second voice), what is being heard right
// now, and the input meter or the progress.
class LiveStrip : public juce::Component
{
public:
    struct Info
    {
        juce::String label, stats, text;
        const char* jp = teska::jp::espera;
        juce::Colour tone = teska::color::tx;
        bool isPartial = false, isError = false, active = false;
        float progress = noProgress;        // 0..1, or one of these
        static constexpr float noProgress = -1.0f, unknownProgress = -2.0f;
    };
    void update (float level, const Info&);
private:
    void paint (juce::Graphics&) override;
    Info info;
    float db = -60.0f;
    int tick = 0;
};

// What the window shows, read from the processor every tick.
struct EditorStatus
{
    ListenButton::Mode mode = ListenButton::Mode::Loading;
    bool busy = false, downloading = false, hostRecording = false;
    float level = 0.0f, progress = 0.0f, lastFinalSeconds = 0.0f;
    juce::String partial, error;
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
    static constexpr int preferredHeight = 676;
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

    // Used by tests/ui_snapshot.cpp to show every state without a DAW, a model or a microphone.
    std::function<void (EditorStatus&)> demoStatus;
    void demoDrop (int lines) { barsView.dropLast (lines); }
    void demoSettings (bool show) { showSettings (show); }

private:
    void timerCallback() override;
    EditorStatus readStatus() const;
    LiveStrip::Info describe (const EditorStatus&, double now) const;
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
    juce::Rectangle<int> screenArea;
    juce::String plateState { "Beta" };
    bool plateRed = false;
    bool statsDirty = true, fadePending = false;
    double fadeAtMs = 0.0, copyResetMs = 0.0, clearArmedUntilMs = 0.0, midiHintUntilMs = 0.0;
    juce::String midiHint;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BarrasEditor)
};
