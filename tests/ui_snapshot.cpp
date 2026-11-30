// Opens the real editor offscreen with example lyrics (with bar timing) and saves PNGs of every
// state at 100% and 200%, plus the .lrc / .srt / .mid exports, to check them without a DAW.
// Opens no audio device, loads no model and saves no settings.
//
//   barras_uisnap <outDir>

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginEditor.h"
#include "Text.h"

namespace
{
    LyricLine line (const char* text, double bar, double beat, std::initializer_list<double> wordBeats)
    {
        LyricLine l;
        l.text = tr (text);
        auto mk = [] (double quarters)
        {
            HostTime t;
            t.ppq = quarters;
            t.bpm = 92.0;
            t.sec = quarters * 60.0 / 92.0;
            return t;
        };
        l.time = mk ((bar - 1) * 4 + (beat - 1));
        auto words = juce::StringArray::fromTokens (l.text, " ", "");
        int i = 0;
        for (double b : wordBeats)
            if (i < words.size())
                l.words.push_back ({ words[i++], mk ((bar - 1) * 4 + (b - 1)) });
        return l;
    }
}

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File out (argc > 1 ? argv[1] : "build/uisnap");
    out.createDirectory();

    LyricsDoc doc;
    doc.append (line ("Llego tarde al beat pero nunca a la cita", 17, 1, { 1, 1.5, 1.75, 2, 2.5, 2.75, 3.25, 3.5, 3.75 }), false);
    doc.append (line ("con la letra en la mano y la mente bendita", 18, 1, { 1, 1.25, 1.5, 2, 2.25, 2.5, 3, 3.25, 3.5, 4 }), false);
    doc.append (line ("si me ves en la esquina tirando unas rimas", 19, 1, { 1, 1.25, 1.5, 2, 2.25, 2.5, 3.5, 4 }), false);
    doc.append (line ("es que el barrio me enseñó a subir las tarimas", 20, 1, { 1, 1.25, 1.5, 2, 2.75, 3, 3.5, 3.75, 4 }), false);
    doc.append (line ("Mira cómo siempre te presento", 33, 1, { 1, 1.5, 2, 3 }), true);
    doc.append (line ("me dicen la verdad, yo nunca me ausento", 34, 1, { 1, 1.5, 2, 2.5, 3, 3.25, 3.5, 4 }), false);
    doc.append (line ("a veces no tengo lo que importa", 35, 1, { 1, 1.25, 2, 2.5, 3, 3.25, 3.5 }), false);
    doc.append (line ("pero mira cómo importo cuando importo todo el día el documento", 36, 1, { 1, 1.5, 2, 2.5, 3, 3.5 }), false);

    juce::XmlElement xml ("BARRAS");
    xml.setAttribute ("model", "rapido");   // not downloaded: nothing gets loaded
    xml.setAttribute ("fontSize", 20.0);
    xml.setAttribute ("editorW", 640);
    xml.setAttribute ("editorH", 760);
    xml.createNewChildElement ("LYRICS")->addTextElement (doc.getText());
    doc.toXml (xml);
    juce::MemoryBlock state;
    juce::AudioProcessor::copyXmlToBinary (xml, state);

    std::unique_ptr<juce::AudioProcessor> proc (createPluginFilter());
    proc->setStateInformation (state.getData(), (int) state.getSize());

    using Mode = ListenButton::Mode;
    struct Shot
    {
        const char* name;
        EditorStatus status;
        bool lyrics = true, bars = true, settings = false;
        int dropMs = -1;            // >= 0: capture this long after the last two lines start to fall
        int w = 640, h = 760;
    };
    auto status = [] (Mode m) { EditorStatus e; e.mode = m; return e; };

    auto heard = status (Mode::Listening);
    heard.level = 0.4f;
    heard.partial = tr ("y cuando bajo del bondi en Valentín Alsina el viento");
    auto rec = heard;
    rec.hostRecording = true;
    rec.level = 0.9f;
    auto slow = status (Mode::Listening);
    slow.lastFinalSeconds = 7.0f;
    auto down = status (Mode::NoModel);
    down.downloading = true;
    down.progress = 0.42f;
    auto err = status (Mode::Error);
    err.error = tr ("No pude abrir el modelo. Probá descargarlo de nuevo.");
    const auto idle = status (Mode::Listening);

    std::vector<Shot> shots {
        { "vacio", idle, false },
        { "sin-modelo", status (Mode::NoModel), false },
        { "cargando", status (Mode::Loading), false },
        { "descargando", down, false },
        { "escribiendo", heard },
        { "grabando", rec },
        { "listo", idle },
        { "aviso", slow },
        { "pausa", status (Mode::Paused) },
        { "espera-rec", status (Mode::WaitingRec) },
        { "error", err },
        { "error-vacio", err, false },
        { "gesto", idle, true, true, false, 1150 },
        { "texto", idle, true, false },
        { "texto-vacio", idle, false, false },
        { "ajustes", idle, true, true, true },
        { "minimo", heard, true, true, false, -1, 560, 480 },
        { "minimo-ajustes", idle, true, true, true, -1, 560, 480 },
    };

    auto& barras = dynamic_cast<BarrasProcessor&> (*proc);
    for (auto& shot : shots)
    {
        std::unique_ptr<juce::AudioProcessor> vacio;
        auto* p = proc.get();
        if (! shot.lyrics)
        {
            juce::XmlElement e ("BARRAS");
            e.setAttribute ("model", "rapido");
            juce::MemoryBlock m;
            juce::AudioProcessor::copyXmlToBinary (e, m);
            vacio.reset (createPluginFilter());
            vacio->setStateInformation (m.getData(), (int) m.getSize());
            p = vacio.get();
        }
        auto& bp = dynamic_cast<BarrasProcessor&> (*p);
        bp.showBars = shot.bars;
        bp.editorWidth = shot.w;
        bp.editorHeight = shot.h;

        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditorIfNeeded());
        auto& be = dynamic_cast<BarrasEditor&> (*ed);
        be.demoStatus = [&shot] (EditorStatus& e) { e = shot.status; };
        ed->setVisible (true);
        be.demoSettings (shot.settings);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (400);   // timers: refresh, live strip
        if (shot.dropMs >= 0)
        {
            be.demoDrop (2);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (shot.dropMs);
        }
        for (int scale : { 1, 2 })
        {
            const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, (float) scale);
            juce::FileOutputStream os (out.getChildFile (juce::String (shot.name) + (scale == 1 ? "-100.png" : "-200.png")));
            os.setPosition (0);
            os.truncate();
            juce::PNGImageFormat().writeImageToStream (img, os);
        }
        p->editorBeingDeleted (ed.get());
        ed = nullptr;
    }

    const auto d = barras.getDoc();
    out.getChildFile ("letra.lrc").replaceWithText (d.toLrc());
    out.getChildFile ("letra.srt").replaceWithText (d.toSrt());
    int bar = 0;
    auto mf = d.toMidi (bar);
    {
        auto f = out.getChildFile ("letra.mid");
        f.deleteFile();
        juce::FileOutputStream os (f);
        mf.writeTo (os);
    }
    std::printf ("MIDI desde el compas %d, %d eventos\n", bar, mf.getTrack (0)->getNumEvents());
    std::printf ("listo: %s\n", out.getFullPathName().toRawUTF8());
    return 0;
}
