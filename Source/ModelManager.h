#pragma once

#include <juce_core/juce_core.h>
#include <atomic>
#include <memory>

// Whisper model files: where they live on disk and how to download them.
// Models are shared by every instance of the plugin (AppData/Barras/models).
// All public methods are called on the message thread.
class ModelManager : private juce::URL::DownloadTaskListener
{
public:
    struct Model
    {
        juce::String id;        // stored in the plugin state
        juce::String label;     // shown in the UI
        juce::String hint;      // one-line description
        juce::String fileName;
        int sizeMb;
    };

    static const juce::Array<Model>& all();
    static const Model& byId (const juce::String& id);  // falls back to the default model
    static juce::String defaultId() { return "equilibrado"; }

    static juce::File modelsDir();
    static juce::File fileFor (const Model& m) { return modelsDir().getChildFile (m.fileName); }
    static bool isDownloaded (const Model& m);

    ModelManager() = default;
    ~ModelManager() override;

    void startDownload (const Model& m);
    void cancelDownload();

    bool isDownloading() const noexcept           { return task != nullptr && ! finishedFlag.load(); }
    juce::String downloadingId() const            { return downloadingModelId; }
    float getProgress() const noexcept            { return progressValue.load(); }

    // Call regularly from a timer. Returns true once when a download completes successfully.
    bool pollFinished (juce::String& errorOut);

private:
    void progress (juce::URL::DownloadTask*, juce::int64 done, juce::int64 total) override;
    void finished (juce::URL::DownloadTask*, bool success) override;

    std::unique_ptr<juce::URL::DownloadTask> task;
    juce::String downloadingModelId;
    juce::File partFile, finalFile;
    std::atomic<float> progressValue { 0.0f };
    std::atomic<bool> finishedFlag { false }, successFlag { false };
};
