#include "PluginEditor.h"
#include "Text.h"
#include <cmath>

using namespace juce;
namespace tc = teska::color;

namespace
{
    constexpr int plateH = teska::size::plate;
    constexpr int barH = 48;        // toolbars above and below the screen
    constexpr int footH = teska::size::foot;
    constexpr int liveH = 112;
    constexpr int pad = 16;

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
    r.removeFromBottom (1.0f);   // room for the 1 px travel
    if (down)
        r.translate (0.0f, 1.0f);

    const float corner = (float) teska::size::radius;
    const float pulse = teska::reduceMotion() ? 1.0f : 0.5f + 0.5f * std::sin (phase * MathConstants<float>::twoPi);

    String label;
    Colour textCol = tc::tx;

    if (mode == Mode::Listening)
    {
        g.setColour (tc::green);
        g.fillRoundedRectangle (r, corner);
        if (over)
        {
            g.setColour (Colours::white.withAlpha (0.22f));
            g.fillRoundedRectangle (r, corner);
        }
        textCol = tc::base;
    }
    else
    {
        g.setColour (over ? tc::line : tc::elevated);
        g.fillRoundedRectangle (r, corner);
        g.setColour (mode == Mode::Error ? tc::red : over ? tc::tx3 : tc::lineHi);
        g.drawRoundedRectangle (r, corner, 1.0f);
    }

    switch (mode)
    {
        case Mode::Listening:  label = "Escuchando"; break;
        case Mode::WaitingRec: label = "Esperando REC"; break;
        case Mode::Paused:     label = "En pausa"; textCol = tc::tx2; break;
        case Mode::Loading:    label = tr ("Cargando modelo"); break;
        case Mode::NoModel:    label = tr ("Elegí un modelo"); break;
        case Mode::Error:      label = "Error de modelo"; break;
    }

    // Icon on the left.
    const Point<float> ic (r.getX() + 18.0f, r.getCentreY());
    switch (mode)
    {
        case Mode::Listening:
            drawDot (g, ic, 7.0f, tc::base.withAlpha (0.18f * pulse));
            drawDot (g, ic, 4.0f, tc::base);
            break;
        case Mode::WaitingRec:
            g.setColour (tc::red);
            g.drawEllipse (Rectangle<float> (9.0f, 9.0f).withCentre (ic), 1.6f);
            break;
        case Mode::Paused:
            g.setColour (tc::tx2);
            g.fillRect (ic.x - 4.5f, ic.y - 5.5f, 3.0f, 11.0f);
            g.fillRect (ic.x + 1.5f, ic.y - 5.5f, 3.0f, 11.0f);
            break;
        case Mode::Loading:
        case Mode::NoModel:
            teska::drawLed (g, ic, tc::amber.withAlpha (mode == Mode::Loading ? 0.4f + 0.6f * pulse : 1.0f));
            break;
        case Mode::Error:
            teska::drawLed (g, ic, tc::red);
            break;
    }

    g.setColour (textCol);
    g.setFont (teska::mono (11.0f, true).withExtraKerningFactor (0.06f));
    g.drawText (teska::upper (label), r.toNearestInt().withTrimmedLeft (32).withTrimmedRight (6), Justification::centredLeft, true);
}

//==============================================================================
void SettingsIconButton::paintButton (Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    r.removeFromBottom (1.0f);
    const bool on = getToggleState();
    if (down)
        r.translate (0.0f, 1.0f);
    g.setColour (on || over ? tc::line : tc::elevated);
    g.fillRoundedRectangle (r, (float) teska::size::radius);
    g.setColour (on ? tc::tx : over ? tc::tx3 : tc::lineHi);
    g.drawRoundedRectangle (r, (float) teska::size::radius, 1.0f);

    const auto col = tc::tx;
    auto c = r.getCentre();
    const float w = 16.0f;
    const float knobs[] = { 0.3f, 0.7f, 0.45f };
    for (int i = 0; i < 3; ++i)
    {
        const float y = c.y + (float) (i - 1) * 5.5f;
        g.setColour (col.withAlpha (0.55f));
        g.fillRect (c.x - w * 0.5f, y - 0.75f, w, 1.5f);
        drawDot (g, { c.x - w * 0.5f + w * knobs[i], y }, 2.6f, col);
    }
}

//==============================================================================
void LiveStrip::update (float level, const Info& next)
{
    const float target = next.active ? Decibels::gainToDecibels (level, -60.0f) : -60.0f;
    const float nextDb = jmax (target, db - 1.5f);   // falls 45 dB/s
    const bool animated = next.isPartial || next.progress == Info::unknownProgress;

    if (nextDb != db || animated || next.label != info.label || next.stats != info.stats || next.text != info.text
        || next.jp != info.jp || next.tone != info.tone || next.isPartial != info.isPartial || next.isError != info.isError
        || next.active != info.active || next.progress != info.progress)
    {
        db = nextDb;
        info = next;
        repaint();
    }
    ++tick;
}

void LiveStrip::paint (Graphics& g)
{
    auto r = getLocalBounds();
    g.setColour (tc::line);
    g.fillRect (r.removeFromTop (1));
    r = r.reduced (16, 0).withTrimmedTop (10).withTrimmedBottom (14);

    // Second voice: the same state, always next to its Spanish label.
    auto top = r.removeFromTop (28);
    teska::drawJapanese (g, info.jp, top.removeFromRight (72), 24.0f, tc::tx, Justification::centredRight);
    teska::drawLed (g, { (float) top.getX() + 5.0f, (float) top.getCentreY() }, info.tone);
    top.removeFromLeft (18);
    teska::drawLabel (g, info.label, top.removeFromLeft (jmin (top.getWidth(), teska::labelWidth (info.label, true))),
                      info.isError ? tc::red : tc::tx, Justification::centredLeft, true);
    top.removeFromLeft (16);
    teska::drawLabel (g, info.stats, top, tc::tx3);

    // Progress with a real number in the label, or the input meter.
    auto bar = r.removeFromBottom (6).toFloat();
    if (info.progress >= 0.0f)
    {
        teska::drawSegments (g, bar, 32, roundToInt (jlimit (0.0f, 1.0f, info.progress) * 32.0f), tc::amber);
    }
    else if (info.progress == Info::unknownProgress)
    {
        // Nothing to measure: a block of segments moves along the bar (still with reduced motion).
        teska::drawSegments (g, bar, 32, 0, tc::amber);
        const float t = teska::reduceMotion() ? 0.5f : 0.5f + 0.5f * std::sin ((float) tick * 0.07f);
        const float gap = (float) teska::size::segGap, w = (bar.getWidth() - gap * 31.0f) / 32.0f;
        g.setColour (tc::amber);
        for (int i = 0; i < 6; ++i)
            g.fillRect (bar.getX() + (float) (roundToInt (t * 26.0f) + i) * (w + gap), bar.getY(), w, bar.getHeight());
    }
    else
    {
        teska::drawMeter (g, bar, db);
    }

    // What is being heard, or what to do next.
    auto text = r.withTrimmedTop (2).withTrimmedBottom (8);
    const auto f = teska::ui (14.0f);
    g.setFont (f);
    if (info.isPartial)
    {
        const bool cursorOn = teska::reduceMotion() || (tick / 16) % 2 == 0;   // ~530 ms at 30 Hz
        const auto shown = fitTail (info.text, f, (float) text.getWidth() - 16.0f, 2);

        AttributedString as;
        as.setJustification (Justification::centredLeft);
        as.append (shown, f, tc::tx);
        as.append (String::charToString (0x2588), teska::mono (13.0f), cursorOn ? tc::green : Colours::transparentBlack);
        as.draw (g, text.toFloat());
    }
    else
    {
        g.setColour (info.isError ? tc::tx : tc::tx2);
        g.drawFittedText (info.text, text, Justification::centredLeft, 2, 1.0f);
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
    action.setBounds (getLocalBounds().removeFromRight (104).withSizeKeepingCentre (96, teska::size::control).translated (-12, 0));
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
    teska::drawModule (g, getLocalBounds().toFloat(), isMouseOver() ? tc::elevated : tc::surface, selected ? tc::tx2 : tc::line);

    // Radio: the LED inside means "in use".
    const Point<float> c (22.0f, (float) getHeight() * 0.5f);
    g.setColour (selected ? tc::tx : tc::tx3);
    g.drawEllipse (Rectangle<float> (16.0f, 16.0f).withCentre (c), 1.0f);
    if (selected)
        drawDot (g, c, 3.0f, downloaded ? tc::green : tc::amber);

    auto text = getLocalBounds().withTrimmedLeft (44).withTrimmedRight (downloaded ? 16 : 120).reduced (0, 10);
    const auto hint = model.hint + String (CharPointer_UTF8 (" \xc2\xb7 ")) + String (model.sizeMb) + " MB";
    const auto hintFont = teska::ui (12.0f);
    if (GlyphArrangement::getStringWidth (hintFont, hint) < (float) text.getWidth())
        text.removeFromTop (7);   // one line: centre it
    auto top = text.removeFromTop (20);

    if (downloaded)
        teska::drawLabel (g, selected ? "En uso" : "Descargado", top, selected ? tc::green : tc::tx3, Justification::centredRight, selected);
    else if (downloading)
        teska::drawLabel (g, "Descargando " + String (roundToInt (progress * 100.0f)) + "%", top, tc::tx, Justification::centredRight);

    g.setColour (tc::tx);
    g.setFont (teska::ui (15.0f, true));
    g.drawText (model.label, top, Justification::centredLeft);

    if (downloading)
    {
        teska::drawSegments (g, text.withHeight (6).withY (text.getY() + 8).toFloat(), 32, roundToInt (progress * 32.0f), tc::amber);
        return;
    }

    g.setColour (tc::tx2);
    g.setFont (hintFont);
    g.drawFittedText (hint, text, Justification::topLeft, 2, 1.0f);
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
    vocab.setFont (teska::ui (14.0f));
    vocab.setIndents (12, 0);
    vocab.setJustification (Justification::centredLeft);
    vocab.setTextToShowWhenEmpty (tr ("Ej: Teska, maqueta, flow, barrio…"), tc::tx3);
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
    r.removeFromTop (12);

    r.removeFromTop (28);  // "Modelo de voz"
    yModels = r.getY() - 28;
    for (auto* row : rows)
    {
        row->setBounds (r.removeFromTop (70));
        r.removeFromTop (8);
    }

    r.removeFromTop (14);
    yLang = r.getY();
    r.removeFromTop (28);
    auto langRow = r.removeFromTop (teska::size::control);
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
    vocab.setBounds (r.removeFromTop (36));

    r.removeFromTop (16);
    yInfo = r.getY();
    r.removeFromTop (36);
    done.setBounds (r.removeFromTop (36).removeFromLeft (120));
}

void SettingsContent::paint (Graphics& g)
{
    g.fillAll (tc::base);
    const int w = getWidth() - pad * 2;

    auto section = [&] (int y, const String& title, const String& sub)
    {
        teska::drawLabel (g, title, { pad, y, w, 20 }, tc::tx, Justification::centredLeft, true);
        if (sub.isNotEmpty())
        {
            g.setColour (tc::tx2);
            g.setFont (teska::ui (13.0f));
            g.drawText (sub, pad, y + 20, w, 20, Justification::centredLeft);
        }
    };

    section (yModels, "Modelo de voz", {});
    section (yLang, "Idioma", {});
    section (yVocab, "Vocabulario", tr ("Palabras o nombres que usás seguido, separados por coma."));

    g.setFont (teska::ui (13.0f));
    if (message.isNotEmpty())
    {
        g.setColour (tc::red);
        g.drawFittedText ("Error: " + message, pad, yInfo, w, 32, Justification::centredLeft, 2);
    }
    else
    {
        g.setColour (tc::tx3);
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
    lyrics.setFont (teska::lyricFont (proc.getFontSize()));
    lyrics.setColour (TextEditor::textColourId, teska::product::barras);
    lyrics.setTextToShowWhenEmpty (tr ("Tirá unas barras… o escribí la letra acá."),
                                   tc::tx3);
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
    viewBars.setTooltip (tr ("Compás de cada línea, rimas en colores, sílabas y letra de rima (doble clic en una línea para editarla)"));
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
    g.fillAll (tc::base);

    auto r = getLocalBounds();
    teska::drawPlate (g, r.removeFromTop (plateH), "barras.", teska::jp::barras,
                      tr ("PLUG // 02 · v") + JucePlugin_VersionString + tr (" · ") + teska::upper (plateState), plateRed ? tc::red : tc::amber);
    teska::drawFoot (g, r.removeFromBottom (footH));

    if (! settingsView.isVisible())
    {
        // The screen: the only place where the product's own colour lives.
        g.setColour (tc::lineHi);
        g.fillRoundedRectangle (screenArea.toFloat(), 2.0f);
        g.setColour (tc::inset);
        g.fillRect (screenArea.reduced (1));
    }
}

void BarrasEditor::resized()
{
    proc.editorWidth = getWidth();
    proc.editorHeight = getHeight();

    auto r = getLocalBounds();
    r.removeFromTop (plateH);
    r.removeFromBottom (footH);

    auto header = r.removeFromTop (barH).reduced (pad, (barH - teska::size::control) / 2);
    settingsBtn.setBounds (header.removeFromRight (teska::size::control + 4));
    header.removeFromRight (8);
    listenBtn.setBounds (header.removeFromRight (172));
    viewText.setBounds (header.removeFromLeft (76));
    header.removeFromLeft (4);
    viewBars.setBounds (header.removeFromLeft (76));

    settingsView.setBounds (r);
    settings.setSize (settingsView.getWidth() - (settingsView.getHeight() < SettingsContent::preferredHeight ? 10 : 0),
                      jmax (SettingsContent::preferredHeight, settingsView.getHeight()));

    auto footer = r.removeFromBottom (barH).reduced (pad, (barH - teska::size::control) / 2);
    fontDown.setBounds (footer.removeFromLeft (40));
    footer.removeFromLeft (4);
    fontUp.setBounds (footer.removeFromLeft (40));
    clearBtn.setBounds (footer.removeFromRight (84));
    footer.removeFromRight (8);
    exportBtn.setBounds (footer.removeFromRight (96));
    footer.removeFromRight (8);
    copyBtn.setBounds (footer.removeFromRight (88));
    footer.removeFromRight (8);
    midiBtn.setBounds (footer.removeFromRight (64));

    screenArea = r.reduced (pad, 0);
    auto screen = screenArea.reduced (1);
    live.setBounds (screen.removeFromBottom (liveH));
    lyrics.setBounds (screen.reduced (8, 2));
    barsView.setBounds (screen.reduced (2, 2));
}

//==============================================================================
EditorStatus BarrasEditor::readStatus() const
{
    using Mode = ListenButton::Mode;
    EditorStatus s;

    const auto st = proc.transcriber.getState();
    if (st == Transcriber::State::Loading)                  s.mode = Mode::Loading;
    else if (st == Transcriber::State::Error)               s.mode = Mode::Error;
    else if (st != Transcriber::State::Ready)               s.mode = Mode::NoModel;
    else if (! proc.isListening())                          s.mode = Mode::Paused;
    else if (proc.isRecOnly() && ! proc.isHostRecording())  s.mode = Mode::WaitingRec;
    else                                                    s.mode = Mode::Listening;

    s.busy = proc.transcriber.isBusy();
    s.downloading = proc.models.isDownloading();
    s.progress = proc.models.getProgress();
    s.hostRecording = proc.isHostRecording();
    s.lastFinalSeconds = proc.transcriber.getLastFinalSeconds();
    if (s.mode == Mode::Listening)
    {
        s.level = proc.getInputLevel();
        s.partial = proc.transcriber.getPartial();
    }
    if (s.mode == Mode::Error)
        s.error = proc.transcriber.getError();
    return s;
}

// The state on the screen: label, second voice, hint.
LiveStrip::Info BarrasEditor::describe (const EditorStatus& s, double now) const
{
    using Mode = ListenButton::Mode;
    LiveStrip::Info i;
    i.stats = stats;
    i.active = s.mode == Mode::Listening;

    switch (s.mode)
    {
        case Mode::Listening:
            if (s.busy || s.partial.isNotEmpty())
            {
                i.label = "Analizando"; i.jp = teska::jp::analisis; i.tone = tc::amber;
                i.text = tr ("Escribiendo…");
            }
            else
            {
                const bool written = stats.isNotEmpty();
                i.label = written ? "Listo" : "En espera";
                i.jp = written ? teska::jp::listo : teska::jp::espera;
                i.tone = tc::green;
                i.text = tr ("Escuchando… lo que digas aparece arriba.");

                // A heavy model on this PC: say so instead of letting the lyrics lag silently.
                if (s.lastFinalSeconds > 4.0f)
                {
                    i.label = "Aviso"; i.jp = teska::jp::aviso; i.tone = tc::amber;
                    i.text = tr ("Este modelo tarda ") + String (roundToInt (s.lastFinalSeconds))
                             + tr (" s por frase en tu PC. Para ver la letra en vivo, usá Equilibrado.");
                }
            }
            if (s.hostRecording)
            {
                i.label = "Grabando"; i.jp = teska::jp::grabacion; i.tone = tc::red;
            }
            if (s.partial.isNotEmpty())
            {
                i.text = s.partial;
                i.isPartial = true;
            }
            break;
        case Mode::WaitingRec:
            i.label = "En espera"; i.tone = tc::tx3;
            i.text = tr ("Se activa cuando el DAW empieza a grabar.");
            break;
        case Mode::Paused:
            i.label = "En pausa"; i.tone = tc::tx3;
            i.text = tr ("No estoy escuchando. Tocá «En pausa» para seguir.");
            break;
        case Mode::Loading:
            i.label = "En espera"; i.tone = tc::amber;
            i.text = tr ("Cargando el modelo de voz…");
            i.progress = LiveStrip::Info::unknownProgress;
            break;
        case Mode::NoModel:
            i.tone = tc::amber;
            if (s.downloading)
            {
                i.label = "Descargando " + String (roundToInt (s.progress * 100.0f)) + "%";
                i.jp = teska::jp::obtener;
                i.text = tr ("Descargando el modelo… Se hace una sola vez.");
                i.progress = s.progress;
            }
            else
            {
                i.label = "En espera";
                i.text = tr ("Abrí los ajustes y descargá un modelo de voz para empezar.");
            }
            break;
        case Mode::Error:
            i.label = "Error"; i.jp = teska::jp::error; i.tone = tc::red; i.isError = true;
            i.text = s.error + tr (" O tocá «Error de modelo» y elegí otro.");
            break;
    }

    if (midiHintUntilMs > now && ! i.isPartial)
        i.text = midiHint;
    return i;
}

void BarrasEditor::timerCallback()
{
    const double now = nowMs();
    using Mode = ListenButton::Mode;

    auto status = readStatus();
    if (demoStatus)
        demoStatus (status);

    listenBtn.setMode (status.mode, (float) std::fmod (now / 1400.0, 1.0));

    const auto info = describe (status, now);
    live.update (status.level, info);

    // Plate: the LED is red while the DAW records what is being transcribed, or on error.
    const bool recording = status.mode == Mode::Listening && status.hostRecording;
    const bool failed = status.mode == Mode::Error;
    const String plate = recording ? "Rec" : failed ? "Error" : "Beta";
    if (plate != plateState)
    {
        plateState = plate;
        plateRed = recording || failed;
        repaint (0, 0, getWidth(), plateH);
    }

    // Empty screen: the title says what is going on; the strip below, what to do.
    if (failed)
        barsView.setEmptyState (tr ("No abrió el modelo"), {});
    else if (status.mode == Mode::Loading)
        barsView.setEmptyState (tr ("Cargando el modelo"), tr ("Cuando termine, tirá unas barras."));
    else if (status.mode == Mode::NoModel && status.downloading)
        barsView.setEmptyState (tr ("Bajando el modelo"), tr ("Cuando termine, tirá unas barras."));
    else if (status.mode == Mode::NoModel)
        barsView.setEmptyState (tr ("Elegí un modelo"), {});
    else
        barsView.setEmptyState (tr ("Tirá unas barras"),
                                tr ("Acá caen con el compás donde arrancan, las sílabas y las rimas en colores. "
                                    "Para ver los compases, rapeá con el transporte del DAW andando."));

    if (settingsView.isVisible())
        settings.refresh();

    const auto err = proc.takeDownloadError();
    if (err.isNotEmpty())
        settings.setMessage (err);

    if (fadePending && now > fadeAtMs)
    {
        fadePending = false;
        lyrics.applyColourToAllText (teska::product::barras, true);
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

    // Text view: new lines show up in white for a moment, then settle to bone.
    lyrics.setColour (TextEditor::textColourId, tc::tx);
    lyrics.moveCaretToEnd();
    lyrics.insertTextAtCaret (piece);
    lyrics.setColour (TextEditor::textColourId, teska::product::barras);

    if (! follow)
    {
        if (! sel.isEmpty()) lyrics.setHighlightedRegion (sel);
        else                 lyrics.setCaretPosition (caret);
    }

    fadePending = true;
    fadeAtMs = nowMs() + 2500.0;
    statsDirty = true;

    // Barras view: the words fall into place. With reduced motion they just appear.
    if (barsView.isVisible() && ! teska::reduceMotion())
    {
        int newLines = 0;
        for (auto& l : StringArray::fromLines (piece))
            if (l.trim().isNotEmpty())
                ++newLines;
        barsView.dropLast (newLines);
    }
}

void BarrasEditor::setFontSize (float s)
{
    proc.setFontSize (s);
    lyrics.applyFontToAllText (teska::lyricFont (proc.getFontSize()), true);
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
    stats = s;   // shown in the strip on the next tick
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
