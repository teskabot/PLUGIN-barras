#include "PluginEditor.h"
#include "Text.h"
#include <cmath>

using namespace juce;

namespace
{
    constexpr int headerH = 64;
    constexpr int footerH = 56;
    constexpr int liveH = 78;
    constexpr int pad = 20;

    double nowMs() { return Time::getMillisecondCounterHiRes(); }

    // Keep the end of a long text so it fits in `maxLines` lines of `width`.
    String fitTail (const String& text, const Font& font, float width, int maxLines)
    {
        auto words = StringArray::fromTokens (text, " ", "");
        auto widthOf = [&] (const String& s) { return GlyphArrangement::getStringWidth (font, s); };
        const float budget = width * (float) maxLines * 0.92f;
        bool cut = false;
        while (words.size() > 1 && widthOf (words.joinIntoString (" ")) > budget)
        {
            words.remove (0);
            cut = true;
        }
        return (cut ? String (CharPointer_UTF8 ("\xe2\x80\xa6 ")) : String()) + words.joinIntoString (" ");
    }

    void drawDot (Graphics& g, Point<float> c, float radius, Colour col)
    {
        g.setColour (col);
        g.fillEllipse (Rectangle<float> (radius * 2, radius * 2).withCentre (c));
    }
}

//==============================================================================
void ListenButton::setMode (Mode m, float pulsePhase)
{
    if (m != mode || (m == Mode::Listening && std::abs (pulsePhase - phase) > 0.01f) || m == Mode::Loading)
    {
        mode = m;
        phase = pulsePhase;
        repaint();
    }
}

void ListenButton::paintButton (Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    const float corner = r.getHeight() * 0.5f;
    const float pulse = 0.5f + 0.5f * std::sin (phase * MathConstants<float>::twoPi);

    String label;
    Colour textCol = Palette::text;

    switch (mode)
    {
        case Mode::Listening:
            g.setColour (Palette::accent.withAlpha (down ? 0.85f : over ? 0.95f : 1.0f));
            g.fillRoundedRectangle (r, corner);
            textCol = Palette::accentInk;
            label = "Escuchando";
            break;
        case Mode::WaitingRec:
            g.setColour (Palette::accent.withAlpha (0.10f));
            g.fillRoundedRectangle (r, corner);
            g.setColour (Palette::accent.withAlpha (0.6f));
            g.drawRoundedRectangle (r, corner, 1.0f);
            textCol = Palette::accent;
            label = "Esperando REC";
            break;
        default:
            g.setColour (over ? Palette::panel2.brighter (0.08f) : Palette::panel2);
            g.fillRoundedRectangle (r, corner);
            g.setColour (Palette::line);
            g.drawRoundedRectangle (r, corner, 1.0f);
            label = mode == Mode::Paused  ? String ("En pausa")
                  : mode == Mode::Loading ? tr ("Cargando modelo…")
                  : mode == Mode::NoModel ? tr ("Elegí un modelo")
                                          : String ("Error de modelo");
            textCol = mode == Mode::Paused ? Palette::muted : Palette::text;
            break;
    }

    // Icon on the left.
    const Point<float> ic (r.getX() + 20.0f, r.getCentreY());
    switch (mode)
    {
        case Mode::Listening:
            drawDot (g, ic, 7.0f, Palette::accentInk.withAlpha (0.18f * pulse));
            drawDot (g, ic, 4.0f, Palette::accentInk);
            break;
        case Mode::WaitingRec:
            g.setColour (Palette::rec);
            g.drawEllipse (Rectangle<float> (9.0f, 9.0f).withCentre (ic), 1.6f);
            break;
        case Mode::Paused:
            g.setColour (Palette::muted);
            g.fillRoundedRectangle (ic.x - 4.5f, ic.y - 5.5f, 3.0f, 11.0f, 1.0f);
            g.fillRoundedRectangle (ic.x + 1.5f, ic.y - 5.5f, 3.0f, 11.0f, 1.0f);
            break;
        case Mode::Loading:
        case Mode::NoModel:
            drawDot (g, ic, 4.0f, Palette::warn.withAlpha (mode == Mode::Loading ? 0.4f + 0.6f * pulse : 1.0f));
            break;
        case Mode::Error:
            drawDot (g, ic, 4.0f, Palette::rec);
            break;
    }

    g.setColour (textCol);
    g.setFont (uiFont (14.0f, true));
    g.drawFittedText (label, r.toNearestInt().withTrimmedLeft (34).withTrimmedRight (12), Justification::centredLeft, 1);
}

//==============================================================================
void SettingsIconButton::paintButton (Graphics& g, bool over, bool)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = getToggleState();
    g.setColour (on ? Palette::accent.withAlpha (0.12f) : over ? Palette::panel2.brighter (0.08f) : Palette::panel2);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (on ? Palette::accent.withAlpha (0.7f) : Palette::line);
    g.drawRoundedRectangle (r, 10.0f, 1.0f);

    const auto col = on ? Palette::accent : Palette::text;
    auto c = r.getCentre();
    const float w = 16.0f;
    const float knobs[] = { 0.3f, 0.7f, 0.45f };
    for (int i = 0; i < 3; ++i)
    {
        const float y = c.y + (float) (i - 1) * 5.5f;
        g.setColour (col.withAlpha (0.55f));
        g.fillRoundedRectangle (c.x - w * 0.5f, y - 0.75f, w, 1.5f, 0.75f);
        drawDot (g, { c.x - w * 0.5f + w * knobs[i], y }, 2.6f, col);
    }
}

//==============================================================================
void LiveStrip::update (float level, const String& partialText, const String& hintText, bool active)
{
    // Shift the meter history; draw the newest bar in the middle so it looks like a voice wave.
    for (int i = 4; i > 0; --i)
        levels[i] = levels[i - 1];
    const float db = Decibels::gainToDecibels (level, -60.0f);
    levels[0] = active ? jlimit (0.0f, 1.0f, jmap (db, -54.0f, -6.0f, 0.0f, 1.0f)) : 0.0f;

    if (partialText != partial || hintText != hint || active != isActive || level > 0.0005f)
    {
        partial = partialText;
        hint = hintText;
        isActive = active;
        repaint();
    }
}

void LiveStrip::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (Palette::panel);
    g.fillRoundedRectangle (r, 12.0f);
    g.setColour (Palette::line);
    g.drawRoundedRectangle (r, 12.0f, 1.0f);

    auto inner = r.reduced (16.0f, 10.0f);
    auto meter = inner.removeFromLeft (34.0f);
    inner.removeFromLeft (12.0f);

    const int order[] = { 4, 2, 0, 1, 3 };
    const float bw = 4.0f, gap = 3.5f;
    for (int i = 0; i < 5; ++i)
    {
        const float v = levels[order[i]];
        const float h = 4.0f + v * (meter.getHeight() * 0.8f - 4.0f);
        Rectangle<float> bar (meter.getX() + (float) i * (bw + gap), meter.getCentreY() - h * 0.5f, bw, h);
        g.setColour (isActive ? Palette::accent.withAlpha (0.35f + 0.65f * v) : Palette::faint);
        g.fillRoundedRectangle (bar, bw * 0.5f);
    }

    if (partial.isNotEmpty())
    {
        const auto f = uiFont (16.0f).italicised();
        g.setFont (f);
        g.setColour (Palette::muted);
        g.drawFittedText (fitTail (partial, f, inner.getWidth(), 2), inner.toNearestInt(),
                          Justification::centredLeft, 2, 1.0f);
    }
    else
    {
        g.setFont (uiFont (14.0f));
        g.setColour (Palette::faint);
        g.drawFittedText (hint, inner.toNearestInt(), Justification::centredLeft, 2);
    }
}

//==============================================================================
ModelRow::ModelRow (BarrasProcessor& p, const ModelManager::Model& m) : proc (p), model (m)
{
    addChildComponent (action);
    action.onClick = [this]
    {
        if (downloading) proc.models.cancelDownload();
        else             proc.downloadModel (model.id);
        refresh();
    };
    setMouseCursor (MouseCursor::PointingHandCursor);
    refresh();
}

void ModelRow::refresh()
{
    const bool sel = proc.getModelId() == model.id;
    const bool dl = ModelManager::isDownloaded (model);
    const bool ing = proc.models.isDownloading() && proc.models.downloadingId() == model.id;
    const float pr = proc.models.getProgress();

    if (sel != selected || dl != downloaded || ing != downloading || (ing && std::abs (pr - progress) > 0.002f))
    {
        selected = sel; downloaded = dl; downloading = ing; progress = pr;
        action.setVisible (! downloaded);
        action.setButtonText (downloading ? String ("Cancelar") : String ("Descargar"));
        action.getProperties().set ("primary", ! downloading && selected);
        repaint();
    }
}

void ModelRow::resized()
{
    action.setBounds (getLocalBounds().removeFromRight (104).withSizeKeepingCentre (96, 32).translated (-12, 0));
}

void ModelRow::mouseUp (const MouseEvent& e)
{
    if (! e.mouseWasClicked())
        return;
    if (downloaded) proc.selectModel (model.id);
    else if (! downloading) proc.downloadModel (model.id);
    refresh();
}

void ModelRow::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (selected ? Palette::accent.withAlpha (0.07f) : isMouseOver() ? Palette::panel2.brighter (0.04f) : Palette::panel2);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (selected ? Palette::accent.withAlpha (0.6f) : Palette::line);
    g.drawRoundedRectangle (r, 10.0f, 1.0f);

    // Radio
    const Point<float> c (r.getX() + 22.0f, r.getCentreY());
    g.setColour (selected ? Palette::accent : Palette::faint);
    g.drawEllipse (Rectangle<float> (16.0f, 16.0f).withCentre (c), 1.5f);
    if (selected)
        drawDot (g, c, 4.5f, Palette::accent);

    auto text = getLocalBounds().withTrimmedLeft (42).withTrimmedRight (downloaded ? 16 : 120).reduced (0, 10);
    auto top = text.removeFromTop (text.getHeight() / 2);

    g.setColour (Palette::text);
    g.setFont (uiFont (15.0f, true));
    g.drawText (model.label, top, Justification::bottomLeft);

    g.setColour (Palette::muted);
    g.setFont (uiFont (13.0f));
    if (downloading)
    {
        auto bar = text.withHeight (5).withY (text.getY() + 8).toFloat();
        g.setColour (Palette::line);
        g.fillRoundedRectangle (bar, 2.5f);
        g.setColour (Palette::accent);
        g.fillRoundedRectangle (bar.withWidth (jmax (5.0f, bar.getWidth() * progress)), 2.5f);
        g.setColour (Palette::muted);
        g.drawText (String (roundToInt (progress * 100.0f)) + "%", top, Justification::bottomRight);
    }
    else
    {
        g.drawText (model.hint + String (CharPointer_UTF8 (" \xc2\xb7 ")) + String (model.sizeMb) + " MB",
                    text, Justification::topLeft);
        if (downloaded)
        {
            g.setColour (selected ? Palette::accent : Palette::faint);
            g.drawText (selected ? String ("En uso") : String ("Descargado"), top, Justification::bottomRight);
        }
    }
}

//==============================================================================
SettingsContent::SettingsContent (BarrasProcessor& p) : proc (p)
{
    for (auto& m : ModelManager::all())
        addAndMakeVisible (rows.add (new ModelRow (proc, m)));

    int i = 0;
    for (auto* b : { &langEs, &langEn, &langAuto })
    {
        static const char* codes[] = { "es", "en", "auto" };
        const String code = codes[i++];
        b->setClickingTogglesState (true);
        b->setRadioGroupId (1001);
        b->setToggleState (proc.getLanguage() == code, dontSendNotification);
        b->onClick = [this, b, code] { if (b->getToggleState()) proc.setLanguage (code); };
        addAndMakeVisible (*b);
    }
    langEs.setButtonText (tr ("Español"));

    recOnly.setButtonText (tr ("Transcribir solo cuando el DAW está grabando"));
    recOnly.setToggleState (proc.isRecOnly(), dontSendNotification);
    recOnly.onClick = [this] { proc.setRecOnly (recOnly.getToggleState()); };
    addAndMakeVisible (recOnly);

    vocab.getProperties().set ("boxed", true);
    vocab.setFont (uiFont (14.0f));
    vocab.setIndents (12, 0);
    vocab.setJustification (Justification::centredLeft);
    vocab.setTextToShowWhenEmpty (tr ("Ej: Teska, maqueta, flow, barrio…"), Palette::faint);
    vocab.setText (proc.getVocabulary(), false);
    vocab.onTextChange = [this] { proc.setVocabulary (vocab.getText()); };
    vocab.onReturnKey = [this] { vocab.giveAwayKeyboardFocus(); };
    addAndMakeVisible (vocab);

    done.setButtonText ("Listo");
    done.getProperties().set ("primary", true);
    done.onClick = [this] { if (onDone) onDone(); };
    addAndMakeVisible (done);
}

void SettingsContent::refresh()
{
    for (auto* r : rows)
        r->refresh();
    recOnly.setToggleState (proc.isRecOnly(), dontSendNotification);
}

void SettingsContent::resized()
{
    auto r = getLocalBounds().reduced (pad, 0);
    r.removeFromTop (20);

    r.removeFromTop (28);  // "Modelo de voz"
    yModels = r.getY() - 28;
    for (auto* row : rows)
    {
        row->setBounds (r.removeFromTop (62));
        r.removeFromTop (8);
    }

    r.removeFromTop (14);
    yLang = r.getY();
    r.removeFromTop (28);
    auto langRow = r.removeFromTop (36);
    const int w = jmin (120, (langRow.getWidth() - 16) / 3);
    for (auto* b : { &langEs, &langEn, &langAuto })
    {
        b->setBounds (langRow.removeFromLeft (w));
        langRow.removeFromLeft (8);
    }

    r.removeFromTop (20);
    recOnly.setBounds (r.removeFromTop (40));

    r.removeFromTop (16);
    yVocab = r.getY();
    r.removeFromTop (46);
    vocab.setBounds (r.removeFromTop (38));

    r.removeFromTop (16);
    yInfo = r.getY();
    r.removeFromTop (36);
    done.setBounds (r.removeFromTop (40).removeFromLeft (120));
}

void SettingsContent::paint (Graphics& g)
{
    g.fillAll (Palette::bg);
    const int w = getWidth() - pad * 2;

    auto section = [&] (int y, const String& title, const String& sub)
    {
        g.setColour (Palette::text);
        g.setFont (uiFont (13.0f, true));
        g.drawText (title.toUpperCase(), pad, y, w, 20, Justification::centredLeft);
        if (sub.isNotEmpty())
        {
            g.setColour (Palette::muted);
            g.setFont (uiFont (13.0f));
            g.drawText (sub, pad, y + 20, w, 20, Justification::centredLeft);
        }
    };

    section (yModels, "Modelo de voz", {});
    section (yLang, "Idioma", {});
    section (yVocab, "Vocabulario", tr ("Palabras o nombres que usás seguido, separados por coma."));

    g.setFont (uiFont (13.0f));
    if (message.isNotEmpty())
    {
        g.setColour (Palette::rec);
        g.drawFittedText (message, pad, yInfo, w, 32, Justification::centredLeft, 2);
    }
    else
    {
        g.setColour (Palette::faint);
        g.drawFittedText (tr ("Todo corre en tu PC: tu voz no se sube a ningún lado. El modelo se descarga una sola vez."),
                          pad, yInfo, w, 32, Justification::centredLeft, 2);
    }
}

//==============================================================================
void MidiDragButton::mouseDrag (const MouseEvent& e)
{
    TextButton::mouseDrag (e);
    if (dragging || e.getDistanceFromDragStart() < 6 || ! makeFile)
        return;
    const auto f = makeFile();
    if (! f.existsAsFile())
        return;
    dragging = true;
    DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this, [this] { dragging = false; });
}

void MidiDragButton::mouseUp (const MouseEvent& e)
{
    TextButton::mouseUp (e);
    dragging = false;
}

//==============================================================================
BarrasEditor::BarrasEditor (BarrasProcessor& p)
    : AudioProcessorEditor (p), proc (p), barsView (p), settings (p)
{
    setLookAndFeel (&lnf);

    listenBtn.onClick = [this]
    {
        const auto m = listenBtn.getMode();
        if (m == ListenButton::Mode::NoModel || m == ListenButton::Mode::Error)
            showSettings (true);
        else
            proc.setListening (! proc.isListening());
    };
    listenBtn.setMouseCursor (MouseCursor::PointingHandCursor);
    addAndMakeVisible (listenBtn);

    settingsBtn.setTooltip ("Ajustes");
    settingsBtn.onClick = [this] { showSettings (settingsBtn.getToggleState()); };
    addAndMakeVisible (settingsBtn);

    lyrics.setMultiLine (true, true);
    lyrics.setReturnKeyStartsNewLine (true);
    lyrics.setScrollbarsShown (true);
    lyrics.setPopupMenuEnabled (true);
    lyrics.setIndents (6, 14);
    lyrics.setLineSpacing (1.3f);
    lyrics.setFont (uiFont (proc.getFontSize()));
    lyrics.setTextToShowWhenEmpty (tr ("Tirá unas barras…\nLo que digas aparece acá, y lo podés editar cuando quieras."),
                                   Palette::faint);
    lyrics.setText (proc.getLyrics(), false);
    lyrics.onTextChange = [this] { proc.setLyrics (lyrics.getText()); statsDirty = true; };
    addChildComponent (lyrics);

    barsView.setFontSize (proc.getFontSize());
    barsView.onEditLine = [this] (int line) { editLine (line); };
    addChildComponent (barsView);

    for (auto* b : { &viewText, &viewBars })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (1);
        addAndMakeVisible (*b);
    }
    viewText.setTooltip ("La letra como texto, para editarla");
    viewBars.setTooltip (tr ("Compás de cada línea, rimas en colores y sílabas (doble clic en una línea para editarla)"));
    viewText.onClick = [this] { if (viewText.getToggleState()) setView (false); };
    viewBars.onClick = [this] { if (viewBars.getToggleState()) setView (true); };

    proc.onTextAppended = [this] (const String& piece) { appendPiece (piece); };

    addAndMakeVisible (live);

    copyBtn.setButtonText ("Copiar");
    copyBtn.onClick = [this]
    {
        SystemClipboard::copyTextToClipboard (lyrics.getText());
        copyBtn.setButtonText (tr ("¡Copiado!"));
        copyResetMs = nowMs() + 1500.0;
    };
    exportBtn.setButtonText (tr ("Exportar…"));
    exportBtn.setTooltip ("Letra (.txt), letra sincronizada (.lrc), subtítulos (.srt) o MIDI");
    exportBtn.onClick = [this] { showExportMenu(); };

    midiBtn.setButtonText ("MIDI");
    midiBtn.setTooltip (tr ("Arrastralo a una pista MIDI: una nota por palabra, donde la rapeaste"));
    midiBtn.makeFile = [this]
    {
        const auto doc = proc.getDoc();
        if (! doc.hasTimedWords())
            return File();
        int bar = 1;
        const auto mf = doc.toMidi (bar);
        auto f = File::getSpecialLocation (File::tempDirectory).getChildFile ("Barras").getChildFile (
            tr ("barras desde compás ") + String (bar) + ".mid");
        f.getParentDirectory().createDirectory();
        f.deleteFile();
        FileOutputStream out (f);
        if (! out.openedOk() || ! mf.writeTo (out))
            return File();
        out.flush();
        return f;
    };
    midiBtn.onClick = [this]
    {
        midiHint = proc.getDoc().hasTimedWords()
                       ? tr ("Arrastrá el botón MIDI a una pista del DAW. El clip arranca en el compás de la primera palabra.")
                       : tr ("Todavía no hay tiempos: rapeá con el transporte del DAW andando.");
        midiHintUntilMs = nowMs() + 4000.0;
    };
    clearBtn.setButtonText ("Limpiar");
    clearBtn.onClick = [this] { clearLyrics(); };
    fontDown.onClick = [this] { setFontSize (proc.getFontSize() - 2.0f); };
    fontUp.onClick = [this] { setFontSize (proc.getFontSize() + 2.0f); };
    fontDown.setTooltip ("Letra más chica");
    fontUp.setTooltip ("Letra más grande");
    for (auto* b : { &copyBtn, &exportBtn, &clearBtn, &fontDown, &fontUp, static_cast<TextButton*> (&midiBtn) })
        addAndMakeVisible (*b);

    settings.onDone = [this] { showSettings (false); };
    settingsView.setViewedComponent (&settings, false);
    settingsView.setScrollBarsShown (true, false);
    addChildComponent (settingsView);

    // setResizeLimits resizes (and resized() stores the size): read the saved one first.
    const int savedW = proc.editorWidth, savedH = proc.editorHeight;
    setResizable (true, true);
    setResizeLimits (560, 480, 1600, 1800);
    setSize (jmax (560, savedW), jmax (480, savedH));
    setView (proc.showBars);

    // First run: nothing downloaded yet -> go straight to choosing a model.
    bool any = false;
    for (auto& m : ModelManager::all())
        any = any || ModelManager::isDownloaded (m);
    if (! any)
        showSettings (true);

    startTimerHz (30);
}

BarrasEditor::~BarrasEditor()
{
    proc.onTextAppended = nullptr;
    setLookAndFeel (nullptr);
}

void BarrasEditor::paint (Graphics& g)
{
    g.fillAll (Palette::bg);

    // Wordmark: "barras." with a mint dot.
    auto head = getLocalBounds().removeFromTop (headerH).reduced (pad, 0);
    const auto f = uiFont (26.0f, true);
    g.setFont (f);
    g.setColour (Palette::text);
    const String word ("barras");
    g.drawText (word, head, Justification::centredLeft);
    const float ww = GlyphArrangement::getStringWidth (f, word);
    drawDot (g, { (float) head.getX() + ww + 5.0f, (float) head.getCentreY() + 7.0f }, 3.5f, Palette::accent);

    // Small credit next to the wordmark, on the same baseline.
    g.setFont (uiFont (12.0f));
    g.setColour (Palette::faint);
    g.drawText ("by teskadev", head.withTrimmedLeft ((int) ww + 16).withTrimmedTop (6), Justification::centredLeft, false);

    g.setColour (Palette::line);
    g.fillRect (0, headerH - 1, getWidth(), 1);
    g.fillRect (0, getHeight() - footerH, getWidth(), 1);

    if (! settingsView.isVisible())
    {
        g.setColour (Palette::muted);
        g.setFont (uiFont (13.0f));
        auto foot = getLocalBounds().removeFromBottom (footerH).reduced (pad, 0);
        g.drawText (stats, foot.withRight (fontDown.getX() - 8), Justification::centredLeft, true);
    }
}

void BarrasEditor::resized()
{
    proc.editorWidth = getWidth();
    proc.editorHeight = getHeight();

    auto r = getLocalBounds();

    auto header = r.removeFromTop (headerH).reduced (pad, 14);
    settingsBtn.setBounds (header.removeFromRight (36));
    header.removeFromRight (10);
    listenBtn.setBounds (header.removeFromRight (172));
    header.removeFromRight (12);
    viewBars.setBounds (header.removeFromRight (66).reduced (0, 3));
    viewText.setBounds (header.removeFromRight (62).reduced (0, 3));

    auto footer = r.removeFromBottom (footerH).reduced (pad, 11);
    clearBtn.setBounds (footer.removeFromRight (78));
    footer.removeFromRight (6);
    exportBtn.setBounds (footer.removeFromRight (92));
    footer.removeFromRight (6);
    copyBtn.setBounds (footer.removeFromRight (74));
    footer.removeFromRight (6);
    midiBtn.setBounds (footer.removeFromRight (62));
    footer.removeFromRight (14);
    fontUp.setBounds (footer.removeFromRight (36));
    footer.removeFromRight (4);
    fontDown.setBounds (footer.removeFromRight (36));

    live.setBounds (r.removeFromBottom (liveH).reduced (pad, 8));
    lyrics.setBounds (r.reduced (pad - 6, 6));
    barsView.setBounds (r.reduced (pad - 12, 6));

    settingsView.setBounds (getLocalBounds().withTrimmedTop (headerH));
    settings.setSize (settingsView.getWidth() - (settingsView.getHeight() < SettingsContent::preferredHeight ? 10 : 0),
                      jmax (SettingsContent::preferredHeight, settingsView.getHeight()));
}

//==============================================================================
void BarrasEditor::timerCallback()
{
    const double now = nowMs();
    const auto st = proc.transcriber.getState();
    const bool modelReady = st == Transcriber::State::Ready;

    using Mode = ListenButton::Mode;
    Mode mode;
    if (st == Transcriber::State::Loading)                  mode = Mode::Loading;
    else if (st == Transcriber::State::Error)               mode = Mode::Error;
    else if (! modelReady)                                  mode = Mode::NoModel;
    else if (! proc.isListening())                          mode = Mode::Paused;
    else if (proc.isRecOnly() && ! proc.isHostRecording())  mode = Mode::WaitingRec;
    else                                                    mode = Mode::Listening;

    listenBtn.setMode (mode, (float) std::fmod (now / 1400.0, 1.0));

    const bool active = mode == ListenButton::Mode::Listening;
    String hint;
    switch (mode)
    {
        case ListenButton::Mode::Listening:
            hint = proc.transcriber.isBusy() ? tr ("Escribiendo…") : tr ("Escuchando… lo que digas aparece arriba.");
            break;
        case ListenButton::Mode::WaitingRec: hint = tr ("Se activa cuando el DAW empieza a grabar."); break;
        case ListenButton::Mode::Paused:     hint = tr ("En pausa. Tocá «En pausa» para seguir."); break;
        case ListenButton::Mode::Loading:    hint = tr ("Cargando el modelo de voz…"); break;
        case ListenButton::Mode::NoModel:
            hint = proc.models.isDownloading()
                       ? tr ("Descargando el modelo… ") + String (roundToInt (proc.models.getProgress() * 100.0f)) + "%"
                       : tr ("Abrí los ajustes y descargá un modelo de voz para empezar.");
            break;
        case ListenButton::Mode::Error:      hint = proc.transcriber.getError(); break;
    }
    // A heavy model on this PC: say so instead of letting the lyrics lag silently.
    const float lastFinal = proc.transcriber.getLastFinalSeconds();
    if (mode == ListenButton::Mode::Listening && ! proc.transcriber.isBusy() && lastFinal > 4.0f)
        hint = tr ("Este modelo tarda ") + String (roundToInt (lastFinal)) + tr (" s por frase en tu PC. Para ver la letra en vivo, usá Equilibrado.");
    if (midiHintUntilMs > now)
        hint = midiHint;
    live.update (active ? proc.getInputLevel() : 0.0f, active ? proc.transcriber.getPartial() : String(), hint, active);

    if (settingsView.isVisible())
        settings.refresh();

    const auto err = proc.takeDownloadError();
    if (err.isNotEmpty())
        settings.setMessage (err);

    if (fadePending && now > fadeAtMs)
    {
        fadePending = false;
        lyrics.applyColourToAllText (Palette::text, true);
    }

    if (copyResetMs > 0.0 && now > copyResetMs)
    {
        copyResetMs = 0.0;
        copyBtn.setButtonText ("Copiar");
    }

    if (clearArmedUntilMs > 0.0 && now > clearArmedUntilMs)
    {
        clearArmedUntilMs = 0.0;
        clearBtn.setButtonText ("Limpiar");
        clearBtn.getProperties().remove ("danger");
        clearBtn.repaint();
    }

    if (statsDirty)
        updateStats();

    if (barsView.isVisible())
        barsView.refresh();
}

void BarrasEditor::appendPiece (const String& piece)
{
    const int total = lyrics.getTotalNumChars();
    const int caret = lyrics.getCaretPosition();
    const auto sel = lyrics.getHighlightedRegion();
    const bool follow = ! lyrics.hasKeyboardFocus (true) || (caret >= total && sel.isEmpty());

    // New lines show up in mint for a moment, then settle to white.
    lyrics.setColour (TextEditor::textColourId, Palette::accent);
    lyrics.moveCaretToEnd();
    lyrics.insertTextAtCaret (piece);
    lyrics.setColour (TextEditor::textColourId, Palette::text);

    if (! follow)
    {
        if (! sel.isEmpty()) lyrics.setHighlightedRegion (sel);
        else                 lyrics.setCaretPosition (caret);
    }

    fadePending = true;
    fadeAtMs = nowMs() + 2500.0;
    statsDirty = true;
}

void BarrasEditor::setFontSize (float s)
{
    proc.setFontSize (s);
    lyrics.applyFontToAllText (uiFont (proc.getFontSize()), true);
    barsView.setFontSize (proc.getFontSize());
}

void BarrasEditor::showSettings (bool show)
{
    settingsView.setVisible (show);
    settingsBtn.setToggleState (show, dontSendNotification);
    for (auto* c : std::initializer_list<Component*> { &live, &copyBtn, &exportBtn, &clearBtn, &fontDown, &fontUp,
                                                       &midiBtn, &viewText, &viewBars })
        c->setVisible (! show);
    lyrics.setVisible (! show && ! proc.showBars);
    barsView.setVisible (! show && proc.showBars);
    if (show)
    {
        settings.setMessage ({});
        settings.refresh();
        settingsView.setViewPosition (0, 0);
    }
    repaint();
}

void BarrasEditor::updateStats()
{
    statsDirty = false;
    const auto text = lyrics.getText();
    const int words = StringArray::fromTokens (text, " \n\r\t", "").size();
    int lines = 0;
    for (auto& l : StringArray::fromLines (text))
        if (l.trim().isNotEmpty())
            ++lines;

    const auto s = words == 0 ? String()
                              : String (words) + (words == 1 ? " palabra" : " palabras")
                                + String (CharPointer_UTF8 ("  \xc2\xb7  ")) + String (lines) + (lines == 1 ? tr (" línea") : tr (" líneas"));
    if (s != stats)
    {
        stats = s;
        repaint (0, getHeight() - footerH, getWidth(), footerH);
    }
}

void BarrasEditor::setView (bool bars)
{
    proc.showBars = bars;
    viewBars.setToggleState (bars, dontSendNotification);
    viewText.setToggleState (! bars, dontSendNotification);
    if (! settingsView.isVisible())
    {
        lyrics.setVisible (! bars);
        barsView.setVisible (bars);
        if (bars)
            barsView.refresh();
    }
}

void BarrasEditor::editLine (int line)
{
    setView (false);
    const auto text = lyrics.getText();
    int pos = 0;
    for (int i = 0; i < line && pos >= 0; ++i)
    {
        pos = text.indexOfChar (pos, '\n');
        if (pos >= 0)
            ++pos;
    }
    lyrics.grabKeyboardFocus();
    lyrics.setCaretPosition (jmax (0, pos));
}

void BarrasEditor::showExportMenu()
{
    const auto doc = proc.getDoc();
    bool timed = false;
    for (auto& l : doc.getLines())
        timed = timed || l.time.sec >= 0.0;
    const bool words = doc.hasTimedWords();

    PopupMenu m;
    m.addItem (1, "Letra (.txt)");
    m.addItem (2, "Letra sincronizada (.lrc)", timed);
    m.addItem (3, tr ("Subtítulos (.srt)"), timed);
    m.addItem (4, "MIDI: una nota por palabra (.mid)", words);
    if (! timed)
    {
        m.addSeparator();
        m.addItem (-1, tr ("Para .lrc, .srt y MIDI, rapeá con el transporte andando"), false);
    }

    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&exportBtn), [this, doc] (int r)
    {
        if (r == 1) saveAs ("txt", [doc] (const File& f) { return f.replaceWithText (doc.getText()); });
        if (r == 2) saveAs ("lrc", [doc] (const File& f) { return f.replaceWithText (doc.toLrc()); });
        if (r == 3) saveAs ("srt", [doc] (const File& f) { return f.replaceWithText (doc.toSrt()); });
        if (r == 4)
            saveAs ("mid", [doc] (const File& f)
            {
                int bar = 1;
                const auto mf = doc.toMidi (bar);
                f.deleteFile();
                FileOutputStream out (f);
                return out.openedOk() && mf.writeTo (out);
            });
    });
}

void BarrasEditor::saveAs (const String& ext, std::function<bool (const File&)> write)
{
    const auto name = "barras " + Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M") + "." + ext;
    chooser = std::make_unique<FileChooser> ("Exportar",
                                             File::getSpecialLocation (File::userDocumentsDirectory).getChildFile (name),
                                             "*." + ext);
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles
                              | FileBrowserComponent::warnAboutOverwriting,
                          [ext, write] (const FileChooser& fc)
                          {
                              auto f = fc.getResult();
                              if (f == File())
                                  return;
                              if (! f.hasFileExtension (ext))
                                  f = f.withFileExtension (ext);
                              write (f);
                          });
}

void BarrasEditor::clearLyrics()
{
    if (clearArmedUntilMs == 0.0)
    {
        clearArmedUntilMs = nowMs() + 3000.0;
        clearBtn.setButtonText (tr ("¿Seguro?"));
        clearBtn.getProperties().set ("danger", true);
        clearBtn.repaint();
        return;
    }

    clearArmedUntilMs = 0.0;
    clearBtn.setButtonText ("Limpiar");
    clearBtn.getProperties().remove ("danger");

    // Undoable with Ctrl+Z.
    lyrics.selectAll();
    lyrics.insertTextAtCaret ({});
    lyrics.grabKeyboardFocus();
}
