// Encoder-window bench: transcribes every phrase of a test WAV with different audio_ctx
// sizes (how much of whisper's 30 s window the encoder computes) and prints the text and
// the time of each, to weigh speed against accuracy (scored by ctxscore.py).
//
//   barras_ctxbench <model.bin> <test.wav 16k> <phrases.seg.tsv> <out.tsv> [modes]
//   modes (comma separated): full, fit64, fit256, fit512, min750, min1000

#include <juce_audio_formats/juce_audio_formats.h>
#include <whisper.h>
#include <cstdio>
#include <fstream>

int main (int argc, char* argv[])
{
    if (argc < 5)
    {
        std::printf ("uso: barras_ctxbench <model.bin> <test.wav> <phrases.seg.tsv> <out.tsv> [modos]\n");
        return 1;
    }
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (juce::File (argv[2])));
    if (r == nullptr || (int) r->sampleRate != WHISPER_SAMPLE_RATE)
        return 1;
    juce::AudioBuffer<float> audio (1, (int) r->lengthInSamples);
    r->read (&audio, 0, audio.getNumSamples(), 0, true, false);

    juce::StringArray segs;
    juce::File (argv[3]).readLines (segs);
    segs.removeEmptyStrings();
    const auto modes = juce::StringArray::fromTokens (argc > 5 ? argv[5] : "full,fit64,fit256,fit512,min750,min1000", ",", "");

    whisper_log_set ([] (ggml_log_level, const char*, void*) {}, nullptr);
    auto cp = whisper_context_default_params();
    cp.use_gpu = false;
    auto* ctx = whisper_init_from_file_with_params (argv[1], cp);
    if (ctx == nullptr)
        return 1;

    std::ofstream out (argv[4], std::ios::binary);
    out << "mode\tseg\tms\ttext\n";
    for (auto& mode : modes)
    {
        double total = 0;
        for (int s = 0; s < segs.size(); ++s)
        {
            auto cols = juce::StringArray::fromTokens (segs[s], "\t", "");
            const int a = (int) (cols[0].getDoubleValue() * WHISPER_SAMPLE_RATE);
            const int num = juce::jmin ((int) (cols[1].getDoubleValue() * WHISPER_SAMPLE_RATE), audio.getNumSamples()) - a;
            const int frames = (int) std::ceil (num / (double) WHISPER_SAMPLE_RATE * 50.0);

            auto p = whisper_full_default_params (WHISPER_SAMPLING_GREEDY);
            p.n_threads = juce::jlimit (2, 8, juce::SystemStats::getNumPhysicalCpus() - 1);
            p.language = "es";
            p.no_context = true;
            p.print_progress = p.print_realtime = p.print_timestamps = false;
            p.suppress_blank = p.suppress_nst = true;
            if (mode == "fit64")        p.audio_ctx = frames + 64;
            else if (mode == "fit256")  p.audio_ctx = frames + 256;
            else if (mode == "fit512")  p.audio_ctx = frames + 512;
            else if (mode == "min750")  p.audio_ctx = juce::jmax (750, frames + 64);
            else if (mode == "min1000") p.audio_ctx = juce::jmax (1000, frames + 64);
            p.audio_ctx = juce::jmin (p.audio_ctx, 1500);

            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            whisper_full (ctx, p, audio.getReadPointer (0) + a, num);
            const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
            total += ms;

            juce::String text;
            for (int i = 0; i < whisper_full_n_segments (ctx); ++i)
                text << juce::String::fromUTF8 (whisper_full_get_segment_text (ctx, i));
            out << mode << '\t' << s << '\t' << juce::roundToInt (ms) << '\t' << text.trim().replaceCharacters ("\t\n", "  ").toStdString() << '\n';
        }
        std::printf ("%-8s %6.0f ms en %d frases\n", mode.toRawUTF8(), total, segs.size());
        std::fflush (stdout);
    }
    whisper_free (ctx);
    return 0;
}
