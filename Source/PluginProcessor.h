#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>

#include "Transcriber.h"
#include "ModelManager.h"

// Audio passthrough: the plugin never changes the signal. It listens to the track it is on
// and writes what you say. The lyrics are saved inside the DAW project.
class BarrasProcessor : public juce::AudioProcessor,
                        private juce::Timer
{
public:
    BarrasProcessor();
    ~BarrasProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    // Message thread API used by the editor.
    juce::String getLyrics() const;
    void setLyrics (const juce::String& text);
    LyricsDoc getDoc() const;                       // copy: text + timing
    int getDocVersion() const noexcept         { return docVersion.load(); }   // changes on every edit
    std::function<void (const juce::String& appended)> onTextAppended;   // set by the editor

    bool isListening() const noexcept          { return listening.load(); }
    void setListening (bool b) noexcept        { listening = b; }
    bool isRecOnly() const noexcept            { return recOnly.load(); }
    void setRecOnly (bool b) noexcept          { recOnly = b; }
    bool isHostRecording() const noexcept      { return hostRecording.load(); }
    float getInputLevel() const noexcept       { return inputLevel.load(); }

    juce::String getLanguage() const           { return language; }
    void setLanguage (const juce::String& code);
    juce::String getVocabulary() const         { return vocabulary; }
    void setVocabulary (const juce::String& words);

    juce::String getModelId() const            { return modelId; }
    void selectModel (const juce::String& id);  // loads it if downloaded
    void downloadModel (const juce::String& id);
    juce::String takeDownloadError()           { auto e = downloadError; downloadError = {}; return e; }

    float getFontSize() const noexcept         { return fontSize; }
    void setFontSize (float s)                 { fontSize = juce::jlimit (12.0f, 44.0f, s); }

    int editorWidth = 600, editorHeight = 720;
    bool showBars = true;   // editor view: "Barras" (true) or "Texto"

    Transcriber transcriber;
    ModelManager models;

private:
    void timerCallback() override;
    void appendLine (const Transcriber::Line& line);

    juce::CriticalSection lyricsLock;
    LyricsDoc doc;
    std::atomic<int> docVersion { 0 };

    std::atomic<bool> listening { true }, recOnly { false }, hostRecording { false };
    std::atomic<float> inputLevel { 0.0f };

    juce::String language { "es" }, vocabulary, modelId { ModelManager::defaultId() };
    juce::String downloadError;
    float fontSize = 20.0f;
    bool modelLoadPending = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BarrasProcessor)
};
