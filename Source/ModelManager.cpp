#include "ModelManager.h"
#include "Text.h"

namespace
{
    const juce::String hfBase = "https://huggingface.co/ggerganov/whisper.cpp/resolve/main/";
}

const juce::Array<ModelManager::Model>& ModelManager::all()
{
    static const juce::Array<Model> models {
        Model { "rapido",      tr ("Rápido"),  tr ("Liviano, ideal para PCs justas"),    "ggml-base.bin",                148 },
        Model { "equilibrado", "Equilibrado",  tr ("Recomendado: buena precisión, en vivo"),     "ggml-small.bin",               488 },
        Model { "preciso",     "Preciso",      tr ("Mejor texto, pero sin placa de video tarda varios segundos por frase"), "ggml-large-v3-turbo-q5_0.bin", 574 },
    };
    return models;
}

const ModelManager::Model& ModelManager::byId (const juce::String& id)
{
    for (auto& m : all())
        if (m.id == id)
            return m;

    for (auto& m : all())
        if (m.id == defaultId())
            return m;

    return all().getReference (0);
}

juce::File ModelManager::modelsDir()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("Barras").getChildFile ("models");
}

bool ModelManager::isDownloaded (const Model& m)
{
    auto f = fileFor (m);
    return f.existsAsFile() && f.getSize() > (juce::int64) m.sizeMb * 1000 * 1000 / 2;
}

ModelManager::~ModelManager()
{
    cancelDownload();
}

void ModelManager::startDownload (const Model& m)
{
    cancelDownload();

    modelsDir().createDirectory();
    finalFile = fileFor (m);
    partFile  = finalFile.withFileExtension ("part");
    partFile.deleteFile();

    downloadingModelId = m.id;
    progressValue = 0.0f;
    finishedFlag = false;
    successFlag = false;

    task = juce::URL (hfBase + m.fileName)
               .downloadToFile (partFile, juce::URL::DownloadTaskOptions().withListener (this));

    if (task == nullptr)
    {
        finishedFlag = true;
        successFlag = false;
    }
}

void ModelManager::cancelDownload()
{
    task.reset();   // the destructor stops the transfer
    if (partFile != juce::File())
        partFile.deleteFile();
    downloadingModelId = {};
    finishedFlag = false;
}

bool ModelManager::pollFinished (juce::String& errorOut)
{
    if (task == nullptr || ! finishedFlag.load())
        return false;

    const bool ok = successFlag.load() && ! task->hadError()
                    && task->statusCode() >= 200 && task->statusCode() < 300;
    task.reset();

    if (ok && partFile.getSize() > 1000 * 1000)
    {
        finalFile.deleteFile();
        if (partFile.moveFileTo (finalFile))
        {
            downloadingModelId = {};
            return true;
        }
    }

    partFile.deleteFile();
    downloadingModelId = {};
    errorOut = tr ("No se pudo descargar el modelo. Revisá tu conexión e intentá de nuevo.");
    return false;
}

void ModelManager::progress (juce::URL::DownloadTask*, juce::int64 done, juce::int64 total)
{
    if (total > 0)
        progressValue = (float) ((double) done / (double) total);
}

void ModelManager::finished (juce::URL::DownloadTask*, bool success)
{
    successFlag = success;
    finishedFlag = true;
}
