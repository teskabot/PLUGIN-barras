#include "PluginProcessor.h"
#include "PluginEditor.h"

BarrasProcessor::BarrasProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    startTimerHz (10);
}

BarrasProcessor::~BarrasProcessor()
{
    stopTimer();
}

bool BarrasProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void BarrasProcessor::prepareToPlay (double sampleRate, int)
{
    transcriber.prepare (sampleRate);
}

void BarrasProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());

    bool recording = false;
    HostTime t;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            recording = pos->getIsRecording();
            // Only a rolling transport gives the words a place in the song.
            if (pos->getIsPlaying() && pos->getPpqPosition() && pos->getBpm() && *pos->getBpm() > 0.0)
            {
                t.ppq = *pos->getPpqPosition();
                t.bpm = *pos->getBpm();
                t.sec = pos->getTimeInSeconds().orFallback (-1.0);
                if (auto ts = pos->getTimeSignature())
                {
                    t.tsNum = juce::jmax (1, ts->numerator);
                    t.tsDen = juce::jmax (1, ts->denominator);
                }
            }
        }
    hostRecording = recording;

    float peak = 0.0f;
    for (int c = 0; c < getTotalNumInputChannels(); ++c)
        peak = juce::jmax (peak, buffer.getMagnitude (c, 0, buffer.getNumSamples()));
    inputLevel = juce::jmax (peak, inputLevel.load() * 0.9f);

    const bool active = listening.load()
                        && (! recOnly.load() || recording)
                        && transcriber.getState() == Transcriber::State::Ready;

    transcriber.pushAudio (buffer, active, t);
    // Audio passes through untouched.
}

//==============================================================================
void BarrasProcessor::timerCallback()
{
    if (modelLoadPending)
    {
        modelLoadPending = false;
        selectModel (modelId);
    }

    juce::String err;
    const auto finishedId = models.downloadingId();
    if (models.pollFinished (err))
    {
        if (finishedId == modelId)
            selectModel (modelId);
    }
    else if (err.isNotEmpty())
    {
        downloadError = err;
    }

    for (auto& line : transcriber.popLines())
        appendLine (line);
}

void BarrasProcessor::appendLine (const Transcriber::Line& line)
{
    juce::String piece;
    {
        const juce::ScopedLock sl (lyricsLock);
        piece = doc.append (line.line, line.startsNewBlock);
    }
    ++docVersion;

    if (onTextAppended)
        onTextAppended (piece);
}

juce::String BarrasProcessor::getLyrics() const
{
    const juce::ScopedLock sl (lyricsLock);
    return doc.getText();
}

void BarrasProcessor::setLyrics (const juce::String& text)
{
    {
        const juce::ScopedLock sl (lyricsLock);
        doc.setText (text);
    }
    ++docVersion;
}

LyricsDoc BarrasProcessor::getDoc() const
{
    const juce::ScopedLock sl (lyricsLock);
    return doc;
}

void BarrasProcessor::setLanguage (const juce::String& code)
{
    language = code;
    transcriber.setLanguage (code);
}

void BarrasProcessor::setVocabulary (const juce::String& words)
{
    vocabulary = words;
    transcriber.setVocabulary (words);
}

void BarrasProcessor::selectModel (const juce::String& id)
{
    const auto& m = ModelManager::byId (id);
    modelId = m.id;
    if (ModelManager::isDownloaded (m))
        transcriber.loadModel (ModelManager::fileFor (m));
}

void BarrasProcessor::downloadModel (const juce::String& id)
{
    const auto& m = ModelManager::byId (id);
    modelId = m.id;
    models.startDownload (m);
}

//==============================================================================
void BarrasProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::XmlElement xml ("BARRAS");
    xml.setAttribute ("listening", listening.load());
    xml.setAttribute ("recOnly", recOnly.load());
    xml.setAttribute ("language", language);
    xml.setAttribute ("vocabulary", vocabulary);
    xml.setAttribute ("model", modelId);
    xml.setAttribute ("fontSize", (double) fontSize);
    xml.setAttribute ("editorW", editorWidth);
    xml.setAttribute ("editorH", editorHeight);
    xml.setAttribute ("view", showBars ? "barras" : "texto");
    {
        const juce::ScopedLock sl (lyricsLock);
        xml.createNewChildElement ("LYRICS")->addTextElement (doc.getText());
        doc.toXml (xml);   // bar/beat of every line and word
    }
    copyXmlToBinary (xml, destData);
}

void BarrasProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName ("BARRAS"))
        return;

    listening = xml->getBoolAttribute ("listening", true);
    recOnly = xml->getBoolAttribute ("recOnly", false);
    setLanguage (xml->getStringAttribute ("language", "es"));
    setVocabulary (xml->getStringAttribute ("vocabulary"));
    setFontSize ((float) xml->getDoubleAttribute ("fontSize", 20.0));
    editorWidth = xml->getIntAttribute ("editorW", editorWidth);
    editorHeight = xml->getIntAttribute ("editorH", editorHeight);
    showBars = xml->getStringAttribute ("view", "barras") != "texto";

    if (auto* l = xml->getChildByName ("LYRICS"))
    {
        {
            const juce::ScopedLock sl (lyricsLock);
            doc.fromXml (xml->getChildByName ("TIMING"), l->getAllSubText());
        }
        ++docVersion;
    }

    const auto newModel = ModelManager::byId (xml->getStringAttribute ("model")).id;
    if (newModel != modelId || modelLoadPending)
    {
        modelId = newModel;
        modelLoadPending = true;
    }
}

//==============================================================================
juce::AudioProcessorEditor* BarrasProcessor::createEditor()
{
    return new BarrasEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BarrasProcessor();
}
