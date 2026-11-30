// Word-timestamp probe: runs whisper on every phrase of a test WAV (as the transcriber would
// cut it) and prints the onset of each word, with whisper's two timestamp methods:
//   tok  token_timestamps (timestamp-token probabilities)
//   dtw  DTW over the cross-attention of the alignment heads (experimental in whisper.cpp)
//
//   barras_tsprobe <test.wav (16 kHz mono)> <phrases.seg.tsv> <model.bin> <out.tsv>

#include <juce_audio_formats/juce_audio_formats.h>
#include <whisper.h>
#include <cstdio>
#include <fstream>
#include <iostream>

namespace
{
    whisper_context* open (const juce::String& modelPath, bool dtw)
    {
        auto cp = whisper_context_default_params();
        cp.use_gpu = false;
        if (dtw)
        {
            cp.flash_attn = false;
            cp.dtw_token_timestamps = true;
            const auto name = juce::File (modelPath).getFileName().toLowerCase();
            cp.dtw_aheads_preset = name.contains ("turbo") ? WHISPER_AHEADS_LARGE_V3_TURBO
                                 : name.contains ("small") ? WHISPER_AHEADS_SMALL
                                 : name.contains ("base")  ? WHISPER_AHEADS_BASE
                                                           : WHISPER_AHEADS_LARGE_V3;
        }
        return whisper_init_from_file_with_params (modelPath.toRawUTF8(), cp);
    }
}

int main (int argc, char* argv[])
{
    if (argc < 5)
    {
        std::cout << "uso: barras_tsprobe <test.wav> <phrases.seg.tsv> <model.bin> <out.tsv>\n";
        return 1;
    }

    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (juce::File (argv[1])));
    if (reader == nullptr || (int) reader->sampleRate != WHISPER_SAMPLE_RATE)
    {
        std::cout << "hace falta un WAV de 16 kHz\n";
        return 1;
    }
    juce::AudioBuffer<float> audio (1, (int) reader->lengthInSamples);
    reader->read (&audio, 0, audio.getNumSamples(), 0, true, false);

    juce::StringArray segLines;
    juce::File (argv[2]).readLines (segLines);

    whisper_log_set ([] (ggml_log_level, const char*, void*) {}, nullptr);

    std::ofstream out (argv[4], std::ios::binary);
    out << "method\tseg\tword\tonset\tend\tp\n";

    for (bool dtw : { false, true })
    {
        auto* ctx = open (argv[3], dtw);
        if (ctx == nullptr)
        {
            std::cout << "no pude abrir el modelo\n";
            return 1;
        }
        const char* method = dtw ? "dtw" : "tok";
        double totalMs = 0.0, totalAudio = 0.0;

        for (int s = 0; s < segLines.size(); ++s)
        {
            auto cols = juce::StringArray::fromTokens (segLines[s], "\t", "");
            if (cols.size() < 2)
                continue;
            const double a = cols[0].getDoubleValue(), b = cols[1].getDoubleValue();
            const int start = (int) (a * WHISPER_SAMPLE_RATE);
            const int num = juce::jmin ((int) (b * WHISPER_SAMPLE_RATE), audio.getNumSamples()) - start;

            // Same settings as the transcriber's final pass, plus token timestamps.
            auto p = whisper_full_default_params (WHISPER_SAMPLING_GREEDY);
            p.n_threads        = juce::jlimit (1, 8, juce::SystemStats::getNumPhysicalCpus());
            p.language         = "es";
            p.no_context       = true;
            p.print_progress   = false;
            p.print_realtime   = false;
            p.print_timestamps = false;
            p.suppress_blank   = true;
            p.suppress_nst     = true;
            p.token_timestamps = true;

            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            if (whisper_full (ctx, p, audio.getReadPointer (0) + start, num) != 0)
                continue;
            totalMs += juce::Time::getMillisecondCounterHiRes() - t0;
            totalAudio += num / (double) WHISPER_SAMPLE_RATE;

            const auto eot = whisper_token_eot (ctx);
            for (int i = 0; i < whisper_full_n_segments (ctx); ++i)
            {
                juce::String word;
                double on = 0, end = 0, pmin = 1;
                auto flush = [&]
                {
                    if (word.trim().isNotEmpty())
                        out << method << '\t' << s << '\t' << word.trim().toStdString() << '\t'
                            << juce::String (a + on, 3).toStdString() << '\t'
                            << juce::String (a + end, 3).toStdString() << '\t'
                            << juce::String (pmin, 3).toStdString() << '\n';
                    word = {};
                    pmin = 1;
                };

                for (int k = 0; k < whisper_full_n_tokens (ctx, i); ++k)
                {
                    const auto td = whisper_full_get_token_data (ctx, i, k);
                    if (td.id >= eot)
                        continue;
                    const auto txt = juce::String::fromUTF8 (whisper_token_to_str (ctx, td.id));
                    const double tOn = (dtw ? td.t_dtw : td.t0) / 100.0;
                    if (txt.startsWithChar (' ') || word.isEmpty())
                    {
                        flush();
                        on = tOn;
                    }
                    word += txt;
                    end = td.t1 / 100.0;
                    pmin = juce::jmin (pmin, (double) td.p);
                }
                flush();
            }
        }
        std::printf ("%s: %.1f s de audio en %.0f ms (%.2fx tiempo real)\n", method, totalAudio, totalMs,
                     totalMs / 1000.0 / juce::jmax (0.001, totalAudio));
        whisper_free (ctx);
    }
    return 0;
}
