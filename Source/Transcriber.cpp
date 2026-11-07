#include "Transcriber.h"
#include "Text.h"
#include <whisper.h>
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <functional>
#include <cstdio>

namespace
{
    constexpr int sr = 16000;                     // whisper's sample rate
    constexpr int frame = 320;                    // 20 ms VAD frame
    constexpr int preRollFrames = 15;             // 0.3 s kept before the voice starts
    constexpr int silenceToCommitFrames = 35;     // 0.7 s pause closes a phrase
    constexpr int tailFrames = 12;                // 0.24 s kept after the last voice frame
    constexpr int maxSegFrames = 14 * 50;         // 14 s: force a cut
    constexpr int minCutFrames = 8 * 50;          // ...at the quietest point after 8 s
    constexpr int noiseWindowFrames = 500;        // 10 s of history for the noise floor
    constexpr double partialEveryMs = 900.0;
    constexpr double inputTimeoutMs = 700.0;      // no audio arriving: close the phrase

    struct FileLoader
    {
        std::unique_ptr<juce::FileInputStream> in;

        static size_t read (void* ctx, void* out, size_t n)
        {
            auto* self = static_cast<FileLoader*> (ctx);
            return (size_t) juce::jmax (0, self->in->read (out, (int) n));
        }
        static bool eof (void* ctx)   { return static_cast<FileLoader*> (ctx)->in->isExhausted(); }
        static void close (void*)     {}
    };

    int pickThreads()
    {
        return juce::jlimit (2, 8, juce::SystemStats::getNumPhysicalCpus() - 1);
    }

    juce::uint32 nowMs() { return juce::Time::getMillisecondCounter(); }

    // BARRAS_DEBUG=1 prints every whisper result to stderr (used by the test harness).
    const bool debugLog = juce::SystemStats::getEnvironmentVariable ("BARRAS_DEBUG", {}).isNotEmpty();
}

Transcriber::Transcriber() : juce::Thread ("Barras transcriber")
{
    fifoData.resize ((size_t) fifo.getTotalSize());
    whisper_log_set ([] (ggml_log_level, const char*, void*) {}, nullptr);
    startThread (juce::Thread::Priority::normal);
}

Transcriber::~Transcriber()
{
    stopThread (15000);
    if (ctx != nullptr)
        whisper_free (ctx);
}

void Transcriber::prepare (double hostSampleRate)
{
    hostRate = hostSampleRate > 0 ? hostSampleRate : 48000.0;
}

//==============================================================================
void Transcriber::pushAudio (const juce::AudioBuffer<float>& buffer, bool active) noexcept
{
    const int numCh = buffer.getNumChannels();
    const int num = buffer.getNumSamples();
    if (! active || numCh == 0 || num == 0)
        return;

    const float gain = 1.0f / (float) numCh;
    int start1, size1, start2, size2;
    fifo.prepareToWrite (num, start1, size1, start2, size2);   // drops the excess if full

    auto write = [&] (int dest, int srcOffset, int count)
    {
        for (int i = 0; i < count; ++i)
        {
            float s = 0.0f;
            for (int c = 0; c < numCh; ++c)
                s += buffer.getReadPointer (c)[srcOffset + i];
            fifoData[(size_t) (dest + i)] = s * gain;
        }
    };

    write (start1, 0, size1);
    write (start2, size1, size2);
    fifo.finishedWrite (size1 + size2);
    lastPushMs = nowMs();
}

//==============================================================================
void Transcriber::loadModel (const juce::File& modelFile)
{
    const juce::ScopedLock sl (configLock);
    requestedModel = modelFile;
    modelRequested = true;
    state = State::Loading;
    notify();
}

void Transcriber::setLanguage (const juce::String& code)
{
    const juce::ScopedLock sl (configLock);
    language = code;
}

void Transcriber::setVocabulary (const juce::String& words)
{
    const juce::ScopedLock sl (configLock);
    vocabulary = words;
}

std::vector<Transcriber::Line> Transcriber::popLines()
{
    const juce::ScopedLock sl (resultLock);
    std::vector<Line> out;
    out.swap (lines);
    return out;
}

juce::String Transcriber::getPartial() const
{
    const juce::ScopedLock sl (resultLock);
    return partial;
}

juce::String Transcriber::getError() const
{
    const juce::ScopedLock sl (resultLock);
    return error;
}

void Transcriber::setPartial (const juce::String& s)
{
    const juce::ScopedLock sl (resultLock);
    partial = s;
}

//==============================================================================
void Transcriber::run()
{
    while (! threadShouldExit())
    {
        if (reloadModelIfRequested())
            continue;

        drainFifo();

        if (committedSomething && nowMs() - lastPushMs.load() > 2000)
            pausedSinceCommit = true;   // listening paused or transport stopped: new block

        if (ctx != nullptr && inSpeech)
        {
            const double now = juce::Time::getMillisecondCounterHiRes();

            if ((double) (nowMs() - lastPushMs.load()) > inputTimeoutMs)
            {
                // Listening was paused / the DAW stopped sending audio: close what we have.
                finalizeSegment ((int) frameEnergy.size() * frame, false);
            }
            else if (now - lastPartialMs > partialEveryMs && (int) seg.size() > sr * 3 / 4)
            {
                setPartial (transcribe (seg.data(), (int) seg.size(), true));
                lastPartialMs = juce::Time::getMillisecondCounterHiRes();
                continue;   // audio piled up meanwhile: drain it right away
            }
        }

        wait (25);
    }
}

bool Transcriber::reloadModelIfRequested()
{
    juce::File file;
    {
        const juce::ScopedLock sl (configLock);
        if (! modelRequested)
            return false;
        file = requestedModel;
        modelRequested = false;
    }

    if (ctx != nullptr)
    {
        whisper_free (ctx);
        ctx = nullptr;
    }

    state = State::Loading;

    FileLoader fl;
    fl.in = std::make_unique<juce::FileInputStream> (file);

    if (fl.in->openedOk())
    {
        whisper_model_loader loader {};
        loader.context = &fl;
        loader.read = &FileLoader::read;
        loader.eof = &FileLoader::eof;
        loader.close = &FileLoader::close;

        auto cparams = whisper_context_default_params();
        cparams.use_gpu = false;
        ctx = whisper_init_with_params (&loader, cparams);
    }

    {
        const juce::ScopedLock sl (resultLock);
        error = ctx != nullptr ? juce::String() : tr ("No pude abrir el modelo. Probá descargarlo de nuevo.");
    }

    state = ctx != nullptr ? State::Ready : State::Error;

    // Start clean: drop audio that arrived while loading.
    fifo.reset();
    seg.clear();
    frameEnergy.clear();
    frameFill = 0;
    frameSum = 0.0;
    inSpeech = false;
    return true;
}

//==============================================================================
void Transcriber::drainFifo()
{
    const double rate = hostRate.load();
    if (rate != preparedRate)
    {
        preparedRate = rate;
        interpolator.reset();
        scratchIn.clear();
        const bool needFilter = rate > sr * 1.05;
        for (auto& f : antiAlias)
        {
            if (needFilter)
                f.setCoefficients (juce::IIRCoefficients::makeLowPass (rate, 7200.0));
            else
                f.makeInactive();
            f.reset();
        }
    }

    for (;;)
    {
        const int ready = fifo.getNumReady();
        if (ready == 0)
            break;

        const int n = juce::jmin (ready, 8192);
        const size_t base = scratchIn.size();
        scratchIn.resize (base + (size_t) n);

        int start1, size1, start2, size2;
        fifo.prepareToRead (n, start1, size1, start2, size2);
        std::copy_n (fifoData.data() + start1, size1, scratchIn.data() + base);
        std::copy_n (fifoData.data() + start2, size2, scratchIn.data() + base + (size_t) size1);
        fifo.finishedRead (size1 + size2);

        if (ctx == nullptr)
        {
            scratchIn.clear();   // nothing to do with it yet
            continue;
        }

        for (auto& f : antiAlias)
            f.processSamples (scratchIn.data() + base, n);

        // Resample to 16 kHz, keeping the leftover input for next time.
        const double ratio = preparedRate / sr;
        const int numOut = (int) std::floor ((double) scratchIn.size() / ratio) - 2;
        if (numOut <= 0)
            continue;

        scratchOut.resize ((size_t) numOut);
        const int used = interpolator.process (ratio, scratchIn.data(), scratchOut.data(), numOut);
        scratchIn.erase (scratchIn.begin(), scratchIn.begin() + juce::jmin (used, (int) scratchIn.size()));

        processVad (scratchOut.data(), numOut);
    }
}

void Transcriber::processVad (const float* data, int num)
{
    for (int i = 0; i < num; ++i)
    {
        seg.push_back (data[i]);
        ++samplesSinceCommit;
        frameSum += (double) data[i] * data[i];

        if (++frameFill < frame)
            continue;

        const float rms = (float) std::sqrt (frameSum / frame);
        frameFill = 0;
        frameSum = 0.0;
        frameEnergy.push_back (rms);

        // Noise floor = 10th percentile of the last 10 s, so it follows room noise but
        // not the voice itself.
        history.push_back (rms);
        if ((int) history.size() > noiseWindowFrames)
            history.erase (history.begin());
        if (frameEnergy.size() % 10 == 0 || history.size() < 50)
        {
            sorted = history;
            auto nth = sorted.begin() + (std::ptrdiff_t) (sorted.size() / 10);
            std::nth_element (sorted.begin(), nth, sorted.end());
            noiseFloor = juce::jmax (0.0002f, *nth);
        }

        const bool voice = rms > juce::jmax (noiseFloor * 4.0f, 0.004f);   // >12 dB over the room, >-48 dBFS
        const int nFrames = (int) frameEnergy.size();

        if (voice)
        {
            if (! inSpeech)
            {
                inSpeech = true;
                lastPartialMs = juce::Time::getMillisecondCounterHiRes();
            }
            lastSpeechIdx = nFrames;
        }

        if (inSpeech)
        {
            if (nFrames - lastSpeechIdx >= silenceToCommitFrames)
                finalizeSegment (juce::jmin (nFrames, lastSpeechIdx + tailFrames) * frame, false);
            else if (nFrames >= maxSegFrames)
            {
                // Long phrase without pauses (very common in freestyle): cut at the quietest
                // moment between 8 s and the end so no word is split in half.
                int best = minCutFrames;
                for (int f = minCutFrames; f < nFrames - 5; ++f)
                    if (frameEnergy[(size_t) f] < frameEnergy[(size_t) best])
                        best = f;
                finalizeSegment (best * frame, true);
            }
        }
        else if (nFrames > preRollFrames * 4)
        {
            // Silence: keep only a short pre-roll so the first syllable is not lost.
            const int drop = nFrames - preRollFrames;
            seg.erase (seg.begin(), seg.begin() + drop * frame);
            frameEnergy.erase (frameEnergy.begin(), frameEnergy.begin() + drop);
            lastSpeechIdx = 0;
        }
    }
}

void Transcriber::finalizeSegment (int endSample, bool forcedCut)
{
    endSample = juce::jlimit (0, (int) frameEnergy.size() * frame, endSample);
    // Audio received between the last committed phrase and the start of this one.
    const int gap = samplesSinceCommit - (int) seg.size();
    const bool wasPaused = pausedSinceCommit;

    setPartial ({});

    juce::String text;
    if (endSample > sr / 4)
    {
        text = transcribe (seg.data(), endSample, false);

        if (text.isNotEmpty())
        {
            const bool newBlock = committedSomething && (gap > sr * 4 || wasPaused);
            const juce::ScopedLock sl (resultLock);
            bool first = true;
            for (auto& l : juce::StringArray::fromLines (text))
            {
                lines.push_back ({ l, first && newBlock });
                first = false;
            }
            committedSomething = true;
            pausedSinceCommit = false;
        }
    }

    const int framesUsed = endSample / frame;
    seg.erase (seg.begin(), seg.begin() + framesUsed * frame);
    frameEnergy.erase (frameEnergy.begin(), frameEnergy.begin() + framesUsed);
    lastSpeechIdx = juce::jmax (0, lastSpeechIdx - framesUsed);
    inSpeech = forcedCut;

    if (text.isNotEmpty())
        samplesSinceCommit = (int) seg.size();   // what is left came after the committed audio

    lastPartialMs = juce::Time::getMillisecondCounterHiRes();
}

//==============================================================================
juce::String Transcriber::transcribe (const float* data, int num, bool isPartial)
{
    if (ctx == nullptr || num <= 0)
        return {};

    // whisper ignores clips shorter than 1 s: pad with silence.
    std::vector<float> padded;
    if (num < sr + sr / 10)
    {
        padded.assign (data, data + num);
        padded.resize ((size_t) (sr + sr / 10), 0.0f);
        data = padded.data();
        num = (int) padded.size();
    }

    std::string lang;
    juce::String intro, glossary, vocab;
    {
        const juce::ScopedLock sl (configLock);
        lang = language.toStdString();
        vocab = vocabulary.trim();
        // whisper copies the spelling of words in its prompt. A glossary (not sentences) teaches
        // Rioplatense rap/trap slang without giving it lines to parrot.
        if (language == "es")
        {
            intro = tr ("Freestyle de rap y trap argentino.");
            glossary = tr ("Vocabulario: che, boludo, vos, sabés, posta, flow, re zarpado, flashear, chabón, "
                           "tarima, pibe, piba, mina, laburo, guita, plata, mango, bardo, chamuyo, ni en pedo, "
                           "rescatate, yuta, cana, rancho, barrio, birra, escabio, faso, pucho, bondi, quilombo, "
                           "joda, tranqui, de una, al palo, piola, copado, groso, manija, bajón, fiaca, morfar, "
                           "gomía, trucho, yeta, gil, garca, cheto, careta, wacho, transa, fierro, chorro, "
                           "drip, money, flex, beat, trap, barras, hood, real.");
        }
        else if (language == "en")
        {
            intro = "Freestyle rap lyrics, with rhymes.";
        }
    }

    auto run = [&] (const juce::String& promptText) -> juce::String
    {
        const auto prompt = promptText.trim().toStdString();

        auto p = whisper_full_default_params (WHISPER_SAMPLING_GREEDY);
        p.n_threads        = pickThreads();
        p.language         = lang.c_str();
        p.translate        = false;
        p.no_context       = true;
        p.print_progress   = false;
        p.print_realtime   = false;
        p.print_special    = false;
        p.print_timestamps = false;
        p.suppress_blank   = true;
        p.suppress_nst     = true;
        p.initial_prompt   = prompt.empty() ? nullptr : prompt.c_str();
        p.abort_callback   = [] (void* ud) { return static_cast<Transcriber*> (ud)->threadShouldExit(); };
        p.abort_callback_user_data = this;

        if (isPartial)
        {
            // Quick look: one segment, no fallbacks, a shorter encoder window and a token cap
            // so a repetition loop can never stall the worker.
            p.single_segment  = true;
            p.no_timestamps   = true;
            p.temperature_inc = 0.0f;
            p.max_tokens      = 96;
            p.audio_ctx       = juce::jmin (1500, (int) std::ceil ((double) num / sr * 50.0) + 64);
        }
        // Finals use the full 30 s encoder window: a trimmed one made whisper skip words and
        // sometimes loop (12 s for a 7 s phrase), so it was not even faster.

        busy = true;
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        const int rc = whisper_full (ctx, p, data, num);
        busy = false;

        if (rc != 0)
            return {};

        juce::StringArray parts;
        const int n = whisper_full_n_segments (ctx);
        for (int i = 0; i < n; ++i)
        {
            if (whisper_full_get_segment_no_speech_prob (ctx, i) > 0.85f)
                continue;
            auto t = cleanText (juce::String::fromUTF8 (whisper_full_get_segment_text (ctx, i)));
            if (t.isNotEmpty())
                parts.add (t);
        }
        if (debugLog)
        {
            std::fprintf (stderr, "  [whisper%s] %.1f s de audio en %.0f ms, prompt %d chars\n", isPartial ? " parcial" : "",
                          num / (double) sr, juce::Time::getMillisecondCounterHiRes() - t0, (int) prompt.size());
            for (int i = 0; i < n; ++i)
                std::fprintf (stderr, "      nsp=%.2f  %s\n", whisper_full_get_segment_no_speech_prob (ctx, i),
                              whisper_full_get_segment_text (ctx, i));
        }
        return parts.joinIntoString (" ");
    };

    if (isPartial)
        return dropRepeats (run (intro + " " + vocab));   // fast preview: short prompt only

    // whisper keeps the END of a long prompt: the user's words go last.
    auto text = run (intro + " " + glossary + " " + vocab);

    if (debugLog)
        std::fprintf (stderr, "  [final] eco=%d\n", (int) looksLikeEcho (text, glossary));
    if (glossary.isNotEmpty() && looksLikeEcho (text, glossary))
        text = run (intro + " " + vocab);   // it recited the glossary or looped: redo without it

    return splitIntoBars (dropRepeats (text));
}

namespace
{
    juce::StringArray wordsOf (const juce::String& s)
    {
        return juce::StringArray::fromTokens (s.toLowerCase().retainCharacters (
                                                  tr ("abcdefghijklmnopqrstuvwxyzáéíóúñü ")), " ", "");
    }

    juce::String ngram (const juce::StringArray& w, int start, int n)
    {
        juce::String g;
        for (int i = start; i < start + n; ++i)
            g << w[i] << ' ';
        return g;
    }
}

bool Transcriber::looksLikeEcho (const juce::String& text, const juce::String& prompt)
{
    // 5 glossary words in a row in glossary order (nobody raps the list), or any 5 words
    // repeated 3+ times (a decoding loop).
    const auto w = wordsOf (text);
    const auto pw = wordsOf (prompt);

    std::set<juce::String> promptGrams;
    for (int i = 0; i + 5 <= pw.size(); ++i)
        promptGrams.insert (ngram (pw, i, 5));
    for (int i = 0; i + 5 <= w.size(); ++i)
        if (promptGrams.count (ngram (w, i, 5)) > 0)
            return true;

    std::map<juce::String, int> counts;
    for (int i = 0; i + 5 <= w.size(); ++i)
        if (++counts[ngram (w, i, 5)] >= 3)
            return true;

    return false;
}

juce::String Transcriber::dropRepeats (const juce::String& text)
{
    // Keep each sentence only once: "a, b. a, b. a, b." -> "a, b."
    juce::StringArray kept;
    std::set<juce::String> seen;
    juce::String cur;
    auto flush = [&]
    {
        const auto key = wordsOf (cur).joinIntoString (" ");
        if (cur.trim().isNotEmpty() && (key.length() < 12 || seen.insert (key).second))
            kept.add (cur.trim());
        cur = {};
    };
    for (auto c : text)
    {
        cur += c;
        if (c == '.' || c == '?' || c == '!')
            flush();
    }
    flush();
    return kept.joinIntoString (" ");
}

juce::String Transcriber::splitIntoBars (const juce::String& text)
{
    // Whisper punctuates the end of each bar (comma / period): one bar per line.
    juce::StringArray pieces;
    juce::String cur;
    for (auto c : text)
    {
        cur += c;
        if (c == ',' || c == '.' || c == ';' || c == ':' || c == '?' || c == '!')
        {
            pieces.add (cur);
            cur = {};
        }
    }
    pieces.add (cur);

    auto wordCount = [] (const juce::String& s) { return juce::StringArray::fromTokens (s, " ", "").size(); };

    juce::StringArray lines;
    for (auto piece : pieces)
    {
        piece = piece.trim().trimCharactersAtEnd (",.;:").trim();
        if (piece.isEmpty())
            continue;

        // Tiny fragments ("sí", "eh, yo") stick to the previous line.
        if (wordCount (piece) < 3 && ! lines.isEmpty())
            lines.getReference (lines.size() - 1) << ", " << piece;
        else
            lines.add (piece);
    }

    // A first fragment that is too short joins the next line.
    if (lines.size() > 1 && wordCount (lines[0]) < 3)
    {
        lines.set (1, lines[0] + ", " + lines[1]);
        lines.remove (0);
    }

    // Very long lines (no punctuation): split at the space nearest the middle.
    juce::StringArray out;
    std::function<void (const juce::String&)> addLine = [&] (const juce::String& l)
    {
        int best = -1;
        if (l.length() > 64)
        {
            const int mid = l.length() / 2;
            for (int i = 1; i < l.length() - 1; ++i)
                if (l[i] == ' ' && (best < 0 || std::abs (i - mid) < std::abs (best - mid)))
                    best = i;
        }
        if (best < 0)
        {
            out.add (l);
            return;
        }
        addLine (l.substring (0, best).trim());
        addLine (l.substring (best).trim());
    };

    for (auto& l : lines)
        addLine (l.substring (0, 1).toUpperCase() + l.substring (1));

    return out.joinIntoString ("\n");
}

juce::String Transcriber::cleanText (const juce::String& raw)
{
    // Remove annotations like [Música], (aplausos), *risas*, ♪.
    juce::String s;
    int depth = 0;
    for (auto c : raw)
    {
        if (c == '[' || c == '(' || c == '{') { ++depth; continue; }
        if (c == ']' || c == ')' || c == '}') { depth = juce::jmax (0, depth - 1); continue; }
        if (c == '*' || c == 0x266A || c == 0x266B) continue;
        if (depth == 0)
            s += c;
    }

    s = s.trim().trimCharactersAtStart ("-").trim();

    // Known whisper hallucinations on silence / music.
    const auto key = s.toLowerCase().retainCharacters (tr ("abcdefghijklmnopqrstuvwxyzáéíóúñü ."));
    if (key.contains ("amara.org") || key.contains (tr ("subtítulos")) || key.contains ("subtitulos"))
        return {};

    static const juce::StringArray junk {
        "gracias por ver", "gracias por ver el video", "gracias por mirar", tr ("suscríbete"),
        tr ("suscríbete al canal"), tr ("música"), tr ("música de fondo"), "thanks for watching",
        "thank you for watching", "thank you", "you", "..."
    };
    if (junk.contains (key.trimCharactersAtEnd (". ").trim()))
        return {};

    if (! s.containsAnyOf (tr ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZáéíóúñÁÉÍÓÚÑüÜ0123456789")))
        return {};

    return s;
}
