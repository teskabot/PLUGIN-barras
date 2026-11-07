#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <vector>

struct whisper_context;

// Live speech-to-text.
//
// The audio thread pushes mono samples into a lock-free FIFO. A background thread resamples
// them to 16 kHz, cuts phrases with a simple energy voice detector and runs whisper.cpp:
//  - while you are rapping, every ~1 s it transcribes the phrase so far (a fast "partial"),
//  - when you pause (or the phrase gets too long) it transcribes it properly and commits
//    the result as lines of lyrics.
class Transcriber : private juce::Thread
{
public:
    enum class State { NoModel, Loading, Ready, Error };

    struct Line
    {
        juce::String text;
        bool startsNewBlock;   // long pause before it: leave an empty line
    };

    Transcriber();
    ~Transcriber() override;

    // Any thread except the audio thread, before processing starts.
    void prepare (double hostSampleRate);

    // Audio thread. Pass active = false while not listening.
    void pushAudio (const juce::AudioBuffer<float>& buffer, bool active) noexcept;

    // Message thread.
    void loadModel (const juce::File& modelFile);
    void setLanguage (const juce::String& code);      // "es", "en" or "auto"
    void setVocabulary (const juce::String& words);   // hint words, comma separated

    // Message thread: results.
    std::vector<Line> popLines();
    juce::String getPartial() const;
    State getState() const noexcept           { return state.load(); }
    bool isBusy() const noexcept              { return busy.load(); }
    juce::String getError() const;

private:
    void run() override;

    void drainFifo();
    void processVad (const float* data, int num);
    void finalizeSegment (int endSample, bool forcedCut);
    juce::String transcribe (const float* data, int num, bool partial);
    bool reloadModelIfRequested();
    void setPartial (const juce::String& s);
    static juce::String cleanText (const juce::String& raw);
    static juce::String splitIntoBars (const juce::String& text);
    static juce::String dropRepeats (const juce::String& text);
    static bool looksLikeEcho (const juce::String& text, const juce::String& prompt);

    // --- shared with the audio thread
    juce::AbstractFifo fifo { 1 << 21 };          // ~43 s at 48 kHz
    std::vector<float> fifoData;
    std::atomic<double> hostRate { 48000.0 };
    std::atomic<juce::uint32> lastPushMs { 0 };

    // --- worker thread only
    whisper_context* ctx = nullptr;
    juce::LagrangeInterpolator interpolator;
    juce::IIRFilter antiAlias[2];
    double preparedRate = 0.0;
    std::vector<float> scratchIn, scratchOut;

    std::vector<float> seg;          // 16 kHz audio of the current phrase (+ pre-roll)
    bool inSpeech = false;
    int lastSpeechIdx = 0;           // index in seg of the last frame with voice
    float noiseFloor = 0.001f;
    int frameFill = 0;
    double frameSum = 0.0;
    std::vector<float> frameEnergy;  // per 20 ms frame of seg (for picking cut points)
    std::vector<float> history, sorted;  // recent frame energies (noise floor)
    double lastPartialMs = 0.0;
    int samplesSinceCommit = 0;
    bool committedSomething = false;
    bool pausedSinceCommit = false;

    // --- message thread -> worker
    juce::CriticalSection configLock;
    juce::File requestedModel;
    bool modelRequested = false;
    juce::String language { "es" }, vocabulary;

    // --- worker -> message thread
    juce::CriticalSection resultLock;
    std::vector<Line> lines;
    juce::String partial, error;
    std::atomic<State> state { State::NoModel };
    std::atomic<bool> busy { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Transcriber)
};
