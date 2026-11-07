// Feeds a WAV file through the Transcriber in real time, the way a DAW would, and prints
// partials and committed lines with timestamps. Used to check latency and phrase cutting.
//
//   barras_harness <audio.wav> <model.bin> [es|en|auto]

#include <juce_audio_formats/juce_audio_formats.h>
#include "Transcriber.h"
#include <iostream>

int main (int argc, char* argv[])
{
    if (argc < 3)
    {
        std::cout << "uso: barras_harness <audio.wav> <model.bin> [es|en|auto]\n";
        return 1;
    }

    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (juce::File (argv[1])));
    if (reader == nullptr)
    {
        std::cout << "no pude leer el audio\n";
        return 1;
    }

    Transcriber t;
    t.prepare (reader->sampleRate);
    if (argc > 3)
        t.setLanguage (argv[3]);

    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    auto stamp = [&] { return juce::String ((juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0, 2).paddedLeft (' ', 6); };

    t.loadModel (juce::File (argv[2]));
    while (t.getState() == Transcriber::State::Loading || t.getState() == Transcriber::State::NoModel)
        juce::Thread::sleep (20);
    if (t.getState() != Transcriber::State::Ready)
    {
        std::cout << "error cargando el modelo\n";
        return 1;
    }
    std::cout << "[" << stamp() << "] modelo cargado\n";

    const int block = 512;
    juce::AudioBuffer<float> buf ((int) reader->numChannels, block);
    const double blockMs = 1000.0 * block / reader->sampleRate;
    const auto audioStart = juce::Time::getMillisecondCounterHiRes();
    juce::String lastPartial;

    auto poll = [&]
    {
        for (auto& l : t.popLines())
            std::cout << "[" << stamp() << "] " << (l.startsNewBlock ? "\n          " : "") << "LINEA: " << l.text << "\n";
        auto p = t.getPartial();
        if (p != lastPartial && p.isNotEmpty())
            std::cout << "[" << stamp() << "]   parcial: " << p << "\n";
        lastPartial = p;
    };

    for (juce::int64 pos = 0; pos < reader->lengthInSamples; pos += block)
    {
        buf.clear();
        reader->read (&buf, 0, block, pos, true, true);
        t.pushAudio (buf, true);
        poll();

        const double due = audioStart + (double) (pos / block + 1) * blockMs;
        while (juce::Time::getMillisecondCounterHiRes() < due)
            juce::Thread::sleep (1);
    }

    std::cout << "[" << stamp() << "] fin del audio\n";

    // Silence after the take, like a real session.
    buf.clear();
    for (int i = 0; i < (int) (3.0 * reader->sampleRate / block); ++i)
    {
        t.pushAudio (buf, true);
        poll();
        juce::Thread::sleep ((int) blockMs);
    }
    for (int i = 0; i < 300; ++i) { poll(); juce::Thread::sleep (10); }
    return 0;
}
