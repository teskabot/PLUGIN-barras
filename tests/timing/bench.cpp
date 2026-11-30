// Speed bench for the final transcription pass: where the time goes (encoder / decoder)
// and what threads, flash attention, DTW timestamps and a trimmed encoder window cost.
//
//   barras_bench <model.bin> <audio.wav (16 kHz mono)> [phrase seconds, default 3,9]

#include <juce_audio_formats/juce_audio_formats.h>
#include <whisper.h>
#include <cstdio>

namespace
{
    struct Config
    {
        const char* name;
        int threads;
        bool flash, dtw;
        bool trimCtx;
    };

    whisper_context* open (const char* path, bool flash, bool dtw)
    {
        auto cp = whisper_context_default_params();
        cp.use_gpu = false;
        cp.flash_attn = flash && ! dtw;
        cp.dtw_token_timestamps = dtw;
        const auto name = juce::File (path).getFileName().toLowerCase();
        cp.dtw_aheads_preset = name.contains ("turbo") ? WHISPER_AHEADS_LARGE_V3_TURBO
                             : name.contains ("small") ? WHISPER_AHEADS_SMALL
                             : name.contains ("base")  ? WHISPER_AHEADS_BASE
                             : name.contains ("medium") ? WHISPER_AHEADS_MEDIUM
                                                        : WHISPER_AHEADS_LARGE_V3;
        return whisper_init_from_file_with_params (path, cp);
    }
}

int main (int argc, char* argv[])
{
    if (argc < 3)
    {
        std::printf ("uso: barras_bench <model.bin> <audio.wav> [segundos,...]\n");
        return 1;
    }
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (juce::File (argv[2])));
    if (r == nullptr || (int) r->sampleRate != WHISPER_SAMPLE_RATE)
    {
        std::printf ("hace falta un WAV de 16 kHz\n");
        return 1;
    }
    juce::AudioBuffer<float> audio (1, (int) r->lengthInSamples);
    r->read (&audio, 0, audio.getNumSamples(), 0, true, false);

    juce::Array<double> lens { 3.0, 9.0 };
    if (argc > 3)
    {
        lens.clear();
        for (auto& s : juce::StringArray::fromTokens (argv[3], ",", ""))
            lens.add (s.getDoubleValue());
    }

    whisper_log_set ([] (ggml_log_level, const char*, void*) {}, nullptr);
    std::printf ("%s\n", whisper_print_system_info());

    const int phys = juce::SystemStats::getNumPhysicalCpus();
    const Config configs[] = {
        { "actual (5 hilos, flash)", juce::jlimit (2, 8, phys - 1), true, false, false },
        { "hilos = fisicos",         phys, true, false, false },
        { "hilos = logicos",         juce::SystemStats::getNumCpus(), true, false, false },
        { "sin flash",               juce::jlimit (2, 8, phys - 1), false, false, false },
        { "DTW (sin flash)",         juce::jlimit (2, 8, phys - 1), false, true, false },
        { "ventana recortada",       juce::jlimit (2, 8, phys - 1), true, false, true },
        { "DTW + ventana recortada", juce::jlimit (2, 8, phys - 1), false, true, true },
    };

    std::printf ("%-26s %5s %7s %8s %8s %8s  texto\n", "config", "frase", "total", "encoder", "decoder", "x t.real");
    for (auto& c : configs)
    {
        auto* ctx = open (argv[1], c.flash, c.dtw);
        if (ctx == nullptr)
            return 1;
        for (double len : lens)
        {
            const int num = juce::jmin ((int) (len * WHISPER_SAMPLE_RATE), audio.getNumSamples());
            auto p = whisper_full_default_params (WHISPER_SAMPLING_GREEDY);
            p.n_threads = c.threads;
            p.language = "es";
            p.no_context = true;
            p.print_progress = p.print_realtime = p.print_timestamps = false;
            p.suppress_blank = p.suppress_nst = true;
            p.token_timestamps = c.dtw;
            if (c.trimCtx)
                p.audio_ctx = juce::jmin (1500, (int) std::ceil (num / (double) WHISPER_SAMPLE_RATE * 50.0) + 64);

            double best = 1e9;
            whisper_timings tm {};
            juce::String text;
            for (int rep = 0; rep < 2; ++rep)   // first run warms caches; keep the faster one
            {
                whisper_reset_timings (ctx);
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                whisper_full (ctx, p, audio.getReadPointer (0), num);
                const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
                if (ms < best)
                {
                    best = ms;
                    tm = *whisper_get_timings (ctx);
                }
                text = {};
                for (int i = 0; i < whisper_full_n_segments (ctx); ++i)
                    text << juce::String::fromUTF8 (whisper_full_get_segment_text (ctx, i));
            }
            std::printf ("%-26s %4.0fs %6.0fms %7.0fms %7.0fms %7.2fx  %s\n", c.name, len, best, tm.encode_ms,
                         tm.decode_ms + tm.batchd_ms + tm.prompt_ms, best / 1000.0 / len,
                         text.trim().substring (0, 60).toRawUTF8());
            std::fflush (stdout);
        }
        whisper_free (ctx);
    }
    return 0;
}
