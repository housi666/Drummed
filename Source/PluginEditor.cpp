// Drummed v0.0.3.4 · Build 28 · 2026-11-28 · Pre-Alpha
#include "PluginEditor.h"
#include "Settings.h"
#include "UpdateWindow.h"
#include "InfoWindows.h"
#include "Umlaut.h"
#include "Version.h"

using namespace Drummed;

namespace
{
    const juce::String noFunction() { return de ("Noch ohne Funktion (Pre-Alpha)"); }

    // Ein Schritt fuer Rueckgaengig / Wiederholen: ganze Notenliste vorher und nachher
    class NotesAction : public juce::UndoableAction
    {
    public:
        NotesAction (std::function<void (const std::vector<Note>&)> applyFn, std::vector<Note> b, std::vector<Note> a)
            : apply (std::move (applyFn)), before (std::move (b)), after (std::move (a)) {}

        bool perform() override { apply (after); return true; }
        bool undo() override    { apply (before); return true; }
        int getSizeInUnits() override { return (int) (before.size() + after.size()) + 1; }

    private:
        std::function<void (const std::vector<Note>&)> apply;
        std::vector<Note> before, after;
    };
}

DrummedEditor::DrummedEditor (DrummedProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&carbonLnf);
    weaveTile = makeWeaveTile();

    // Kopfzeile: Ansicht, Profil, Ziel-Mapping, Info
    bLanes    = &makeButton ("Lanes", colAnsicht);
    bKompakt  = &makeButton ("Kompakt", colAnsicht);
    bBelegte  = &makeButton ("Belegte zeigen", colAnsicht);
    bProfil   = &makeButton ("Blast", colAnsicht);
    bZiel     = &makeButton ("EZD3", colZiel);
    bTipps    = &makeButton ("?", colInfo);
    bMenu     = &makeButton ("", colInfo);
    bMenu->setIcon ([] (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        const float h = juce::jmax (1.2f, r.getHeight() * 0.14f);
        const float w = juce::jmin (r.getWidth(), r.getHeight() * 1.6f);
        for (int i = 0; i < 3; ++i)
            g.fillRoundedRectangle (r.getCentreX() - w * 0.5f, r.getY() + r.getHeight() * (0.15f + 0.35f * (float) i) - h * 0.5f, w, h, h * 0.5f);
    });

    // Lanes / Kompakt schliessen sich gegenseitig aus
    for (auto* b : { bLanes, bKompakt })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (1);
    }
    bLanes->setToggleState (true, juce::dontSendNotification);
    bBelegte->setClickingTogglesState (true);

    // Song-Track
    bPlus = &makeButton ("+", accent);

    // Humanizer
    bLock = &makeButton ("", colHuman);
    bLock->setClickingTogglesState (true);
    bLock->setToggleState (true, juce::dontSendNotification);
    bLock->setIcon ([this] (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        // Schloss (wie RoutedMidi): offen = Buegel angehoben
        const bool locked = bLock != nullptr && bLock->getToggleState();
        const float s = juce::jmin (r.getWidth(), r.getHeight());
        const float cx = r.getCentreX();
        const auto body = juce::Rectangle<float> (s * 0.8f, s * 0.55f).withCentre ({ cx, r.getCentreY() + s * 0.2f });
        const float rad = body.getWidth() * 0.3f;
        const float archY = body.getY() - s * 0.15f - (locked ? 0.0f : s * 0.15f);
        juce::Path shackle;
        shackle.startNewSubPath (cx - rad, body.getY());
        shackle.lineTo (cx - rad, archY);
        shackle.addCentredArc (cx, archY, rad, rad, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, false);
        shackle.lineTo (cx + rad, locked ? body.getY() : archY + s * 0.1f);
        g.setColour (c);
        g.strokePath (shackle, juce::PathStrokeType (s * 0.12f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.fillRoundedRectangle (body, s * 0.1f);
    });
    bAlle       = &makeButton ("Alle", colHuman);
    bAuswahl    = &makeButton ("Auswahl", colHuman);
    bSongTeil   = &makeButton ("Song-Teil", colHuman);
    bAngleichen = &makeButton ("Angleichen", colHuman);
    bAB         = &makeButton ("A / B", colHuman);

    // Metal-Pinsel
    for (auto* name : { "Blast", "Hammer", "Gravity", "16tel", "32tel", "Galopp", "Triolen", "Breakdown", "Akzente" })
        pinsel.add (&makeButton (name, colPinsel));

    // Ausgabe
    bZiehen    = &makeButton (de ("MIDI ziehen"), colAusgabe);
    bSchreiben = &makeButton ("Ins Projekt schreiben", colAusgabe);
    bChangelog = &makeButton ("Changelog", colInfo);

    // Grundfunktionen (Regelwerk): Menue, Tipps, Changelog
    bTipps->setTooltip ("Tipps");
    bTipps->onClick = [] { openTipsWindow(); };
    bMenu->setTooltip (de ("Men\xc3\xbc: Update, Tipps, Changelog, Support, Rechtstexte"));
    bMenu->onClick = [this] { showMenu(); };
    bChangelog->setTooltip ("Changelog");
    bChangelog->onClick = [] { openChangelogWindow(); };

    // Update-Hinweis unten links: nur sichtbar, wenn die automatische Pruefung eine neuere Version gefunden hat
    bUpdate = &makeButton ("Update", colAusgabe);
    bUpdate->setTooltip (de ("Neue Version herunterladen (erst nach Klick, mit Pr\xc3\xbc" "fsumme)"));
    bUpdate->setVisible (false);
    bUpdate->onClick = [this] { openDownloadWindow (pendingUpdate); };
    updateChecker.onResult = [safe = juce::Component::SafePointer<DrummedEditor> (this)] (UpdateInfo info)
    {
        if (safe == nullptr || ! info.newer)
            return;
        safe->pendingUpdate = info;
        safe->bUpdate->setButtonText ("Update " + info.latest);
        safe->bUpdate->setVisible (true);
    };

    // Grid-Editor: Raster, Rueckgaengig / Wiederholen, Grid und Velocity-Lane
    bRaster = &makeButton (rasters()[(size_t) gridState.raster].label, colAnsicht);
    bRaster->setTooltip (de ("Raster w\xc3\xa4hlen: 1/1 bis 1/64 und Triolen 1/4T bis 1/64T"));
    bRaster->onClick = [this] { showRasterChoice(); };
    bUndo = &makeButton (de ("Zur\xc3\xbc" "ck"), colInfo);
    bUndo->setTooltip (de ("R\xc3\xbc" "ckg\xc3\xa4ngig (Strg+Z)"));
    bUndo->onClick = [this] { undoManager.undo(); updateUndoButtons(); };
    bRedo = &makeButton ("Wieder", colInfo);
    bRedo->setTooltip ("Wiederholen (Strg+Y)");
    bRedo->onClick = [this] { undoManager.redo(); updateUndoButtons(); };

    gridState.notes = processor.pattern.get();
    seenPatternVersion = processor.pattern.getVersion();
    gridState.onNotesChanged = [this] { publishNotes(); repaint(); };
    gridState.onCommit = [this] (std::vector<Note> before) { commitNotes (std::move (before)); };
    gridState.onViewChanged = [this] { repaint(); };
    addAndMakeVisible (gridComp);
    addAndMakeVisible (veloComp);
    setWantsKeyboardFocus (true);
    updateUndoButtons();

    // Frei skalierbar nach Regelwerk: Mausrad zoomt Breite und Hoehe zusammen, Ecke ziehen frei
    constrainer.setSizeLimits (420, 320, 4096, 1600);
    setConstrainer (&constrainer);
    setResizable (true, true);
    const auto size = savedWindowSize();
    setSize (size.x, size.y);

    startTimerHz (30);

    if (autoUpdateEnabled())
        updateChecker.start();
}

// Knopf-Tafel im Carbon-Stil oeffnen (ersetzt eine offene)
void DrummedEditor::showPopup (const juce::String& title, std::vector<ButtonPopup::Item> items, int columns,
                               float buttonW, float buttonH, juce::Rectangle<float> anchor)
{
    popup = std::make_unique<ButtonPopup> (title, std::move (items), columns, buttonW, buttonH, anchor,
                                           designWidth(), baseH, uiScale(), [this] { return currentSweep(); });
    popup->onDismiss = [safe = juce::Component::SafePointer<DrummedEditor> (this)]
    {
        if (safe != nullptr)
            safe->popup.reset();
    };
    addAndMakeVisible (*popup);
    popup->setBounds (getLocalBounds());
    popup->toFront (true);
    popup->grabKeyboardFocus();
}

// Menue (Knopf oben rechts): Knoepfe nach Aufgabe eingefaerbt
void DrummedEditor::showMenu()
{
    std::vector<ButtonPopup::Item> items {
        { "Update",                  colAusgabe, [] { openUpdateWindow(); },    false, "Programm" },
        { "Changelog",               colInfo,    [] { openChangelogWindow(); }, false, "Programm" },
        { "Tipps",                   colInfo,    [] { openTipsWindow(); },      false, "Hilfe" },
        { "Support & Social Media",  colPinsel,  [] { openSupportWindow(); },   false, "Hilfe" },
        { "Rechtstexte",             colZiel,    [] { openLegalWindow (0); },   false, "Hilfe" },
    };
    showPopup ("Drummed " + juce::String (DRUMMED_VERSION), std::move (items), 1, 220.0f, 34.0f, menuAnchor);
}

// Raster-Auswahl: gerade Werte und Triolen, aktuelle Wahl umrandet
void DrummedEditor::showRasterChoice()
{
    std::vector<ButtonPopup::Item> items;
    for (int i = 0; i < (int) rasters().size(); ++i)
        items.push_back ({ rasters()[(size_t) i].label, colAnsicht, [this, i]
                           {
                               gridState.raster = i;
                               bRaster->setButtonText (rasters()[(size_t) i].label);
                               repaint();
                           },
                           i == gridState.raster, rasters()[(size_t) i].triplet ? "Triolen" : "Gerade" });
    showPopup ("Raster", std::move (items), 4, 64.0f, 30.0f, rasterAnchor);
}

DrummedEditor::~DrummedEditor()
{
    stopTimer();
    setSavedWindowSize (getWidth(), getHeight());
    setLookAndFeel (nullptr);
}

// ---------- Grid-Editor ----------

void DrummedEditor::publishNotes()
{
    processor.pattern.set (gridState.notes);
    seenPatternVersion = processor.pattern.getVersion();
}

void DrummedEditor::commitNotes (std::vector<Note> before)
{
    undoManager.beginNewTransaction();
    undoManager.perform (new NotesAction ([this] (const std::vector<Note>& n) { applyNotes (n); }, std::move (before), gridState.notes));
    updateUndoButtons();
}

void DrummedEditor::applyNotes (const std::vector<Note>& notes)
{
    if (gridState.notes == notes)
        return;
    gridState.notes = notes;
    publishNotes();
    repaint();
}

void DrummedEditor::updateUndoButtons()
{
    bUndo->setEnabled (undoManager.canUndo());
    bRedo->setEnabled (undoManager.canRedo());
}

bool DrummedEditor::keyPressed (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();
    if (mods.isCommandDown() && key.getKeyCode() == 'Z' && ! mods.isShiftDown())
    {
        undoManager.undo();
        updateUndoButtons();
        return true;
    }
    if (mods.isCommandDown() && (key.getKeyCode() == 'Y' || (key.getKeyCode() == 'Z' && mods.isShiftDown())))
    {
        undoManager.redo();
        updateUndoButtons();
        return true;
    }
    return false;
}

// Klick auf einen Lane-Namen waehlt die Lane fuer die Velocity-Lane
void DrummedEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto d = e.position / uiScale();
    if (A.lanes.contains (d))
    {
        const int lane = laneAtY (d.y - A.lanes.getY());
        if (lane >= 0)
        {
            gridState.selectedLane = lane;
            repaint();
        }
    }
}

void DrummedEditor::timerCallback()
{
    // Noten neu laden, wenn der Host den Zustand gesetzt hat (Projekt geladen)
    if (processor.pattern.getVersion() != seenPatternVersion)
    {
        gridState.notes = processor.pattern.get();
        seenPatternVersion = processor.pattern.getVersion();
        undoManager.clearUndoHistory();
        updateUndoButtons();
    }

    // Anzeige MIDI Out: leuchtet kurz nach jeder ausgegebenen Note
    const auto out = processor.transport.notesOut.load();
    if (out != lastNotesOut)
    {
        lastNotesOut = out;
        midiOutLitUntil = juce::Time::getMillisecondCounter() + 150;
    }

    // Taktart und Abspielposition vom Host; beim Abspielen blaettert das Grid taktweise mit
    auto& t = processor.transport;
    gridState.sigNum = juce::jmax (1, t.sigNum.load());
    gridState.sigDen = juce::jmax (1, t.sigDen.load());
    const bool hostTime = t.known.load() && processor.wrapperType != juce::AudioProcessor::wrapperType_Standalone;
    gridState.playheadPpq = hostTime ? juce::jmax (0.0, t.ppq.load()) : -1.0;
    if (hostTime && t.playing.load())
    {
        const double ph = gridState.playheadPpq, view = gridState.viewPpq();
        if (ph < gridState.startPpq || ph >= gridState.startPpq + view)
            gridState.startPpq = std::floor (ph / gridState.ppqPerBar()) * gridState.ppqPerBar();
    }

    repaint();
}

juce::Rectangle<int> DrummedEditor::scaledInt (juce::Rectangle<float> r) const
{
    const float s = uiScale();
    const int x = juce::roundToInt (r.getX() * s), y = juce::roundToInt (r.getY() * s);
    return { x, y, juce::roundToInt (r.getRight() * s) - x, juce::roundToInt (r.getBottom() * s) - y };
}

Drummed::DisplayButton& DrummedEditor::makeButton (const juce::String& text, juce::Colour glow)
{
    auto* b = buttons.add (new DisplayButton (text, glow));
    b->setTooltip (noFunction());
    addAndMakeVisible (b);
    return *b;
}

// Knopf an eine Flaeche in Entwurfskoordinaten setzen. Die Komponente ist etwas groesser (Rahmen des Glases),
// gezeichnet wird in Entwurfskoordinaten, damit Knoepfe und Displays genau gleich aussehen und das Glanzband durchlaeuft.
void DrummedEditor::place (DisplayButton& b, juce::Rectangle<float> r)
{
    const float s = uiScale();
    const auto outer = r.expanded (3.0f);
    const int x = (int) std::floor (outer.getX() * s), y = (int) std::floor (outer.getY() * s);
    const int w = (int) std::ceil (outer.getRight() * s) - x, h = (int) std::ceil (outer.getBottom() * s) - y;
    b.setBounds (x, y, w, h);
    b.setDesignMap (s, r, { (float) x / s, (float) y / s }, [this] { return currentSweep(); });
}

void DrummedEditor::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    if (wheel.deltaY == 0.0f)
        return;

    const float f = wheel.deltaY > 0.0f ? 1.1f : 1.0f / 1.1f;
    setSize (juce::jlimit (420, 4096, juce::roundToInt ((float) getWidth() * f)),
             juce::jlimit (320, 1600, juce::roundToInt ((float) getHeight() * f)));
}

void DrummedEditor::resized()
{
    const float W = designWidth();

    // Spalten: Lanes links (190), Grid flexibel, rechte Spalte Humanizer/Pinsel (236)
    A.rightW = 236.0f;
    A.rightX = W - 16.0f - A.rightW;
    const float gx = 214.0f, gw = A.rightX - 14.0f - gx;

    // Kopfzeile. Bei schmalem Fenster entfaellt der Titel, damit der Transport Platz hat.
    A.showTitle = W >= 1000.0f;
    A.title = { 24.0f, 16.0f, 172.0f, 40.0f };
    A.viewX = W - 518.0f;
    const float tx = A.showTitle ? 210.0f : 24.0f;
    A.transport = { tx, 16.0f, juce::jmax (150.0f, A.viewX - 16.0f - tx), 40.0f };

    const float vx = A.viewX;
    place (*bLanes,   { vx,          26.0f, 64.0f, 30.0f });
    place (*bKompakt, { vx + 68.0f,  26.0f, 70.0f, 30.0f });
    place (*bBelegte, { vx + 142.0f, 26.0f, 98.0f, 30.0f });
    place (*bProfil,  { vx + 246.0f, 26.0f, 112.0f, 30.0f });
    place (*bZiel,    { vx + 366.0f, 26.0f, 92.0f, 30.0f });
    place (*bTipps,   { W - 54.0f,   16.0f, 34.0f, 18.0f });
    place (*bMenu,    { W - 54.0f,   38.0f, 34.0f, 18.0f });
    menuAnchor = { W - 54.0f, 38.0f, 34.0f, 18.0f };

    // Eine offene Knopf-Tafel passt nicht mehr zur neuen Groesse: schliessen
    popup.reset();

    // Song-Track, rechts davon Raster und +
    A.song = { gx, 66.0f, gw - 38.0f - 72.0f, 30.0f };
    rasterAnchor = { gx + gw - 30.0f - 8.0f - 64.0f, 66.0f, 64.0f, 30.0f };
    place (*bRaster, rasterAnchor);
    place (*bPlus, { gx + gw - 30.0f, 66.0f, 30.0f, 30.0f });

    // Lanes, Grid, Velocity
    A.lanes = { 16.0f, 108.0f, 190.0f, 382.0f };
    A.grid  = { gx, 108.0f, gw, 382.0f };
    A.velo  = { gx, 498.0f, gw, 64.0f };
    gridState.scale = uiScale();
    gridComp.setBounds (scaledInt (A.grid));
    veloComp.setBounds (scaledInt (A.velo));
    place (*bUndo, { 22.0f, 538.0f, 84.0f, 22.0f });
    place (*bRedo, { 112.0f, 538.0f, 84.0f, 22.0f });

    // Humanizer
    const float rx = A.rightX, rw = A.rightW;
    A.styleBox = { rx, 128.0f, rw, 64.0f };
    place (*bLock, { rx + rw - 38.0f, 136.0f, 30.0f, 30.0f });
    place (*bAlle,     { rx,          216.0f, 74.0f, 26.0f });
    place (*bAuswahl,  { rx + 80.0f,  216.0f, 74.0f, 26.0f });
    place (*bSongTeil, { rx + 160.0f, 216.0f, 76.0f, 26.0f });
    A.outlier = { rx, 252.0f, 150.0f, 36.0f };
    place (*bAngleichen, { rx + 156.0f, 252.0f, 80.0f, 36.0f });
    A.knob = { rx + 10.0f, 300.0f, 46.0f, 46.0f };
    place (*bAB, { rx + 160.0f, 306.0f, 76.0f, 34.0f });

    // Metal-Pinsel (3 x 3)
    for (int i = 0; i < pinsel.size(); ++i)
        place (*pinsel[i], { rx + (float) (i % 3) * 80.0f, 382.0f + (float) (i / 3) * 32.0f, 76.0f, 28.0f });
    pinsel[0]->setMarked (true);

    // Ausgabe
    const float oy = 584.0f;
    if (gw >= 690.0f)
    {
        place (*bZiehen,    { gx, oy, 220.0f, 40.0f });
        place (*bSchreiben, { gx + 228.0f, oy, 200.0f, 40.0f });
        A.status = { gx + 436.0f, oy, gw - 436.0f, 40.0f };
    }
    else
    {
        const float bw = (gw - 8.0f) * 0.5f;
        place (*bZiehen,    { gx, oy, bw, 40.0f });
        place (*bSchreiben, { gx + bw + 8.0f, oy, bw, 40.0f });
        A.status = {};
    }
    A.phase = { rx, oy, 110.0f, 40.0f };
    place (*bChangelog, { rx + 118.0f, oy, 118.0f, 40.0f });

    // Update-Hinweis in der Fusszeile, rechts neben dem Zoom-Hinweis
    place (*bUpdate, { 430.0f, 638.0f, 150.0f, 22.0f });
}

void DrummedEditor::label (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text) const
{
    g.setColour (dimCol);
    g.setFont (interFont (10.0f, true));
    g.drawText (text.toUpperCase(), r, juce::Justification::centredLeft, true);
}

void DrummedEditor::paint (juce::Graphics& g)
{
    // Carbon-Basis: Gehaeuse-Verlauf, darauf Kohlefaser
    juce::ColourGradient body (juce::Colour (0xff35383e), 0.0f, 0.0f,
                               juce::Colour (0xff1a1c1f), 0.0f, (float) getHeight(), false);
    g.setGradientFill (body);
    g.fillAll();

    g.addTransform (juce::AffineTransform::scale (uiScale()));
    drawCarbonPanel (g, weaveTile, juce::Rectangle<float> (0.0f, 0.0f, designWidth(), baseH).reduced (8.0f), 10.0f);

    if (A.showTitle)
        drawTitle (g);
    drawTransport (g);

    // Beschriftungen der Kopfzeile
    label (g, { A.viewX, 11.0f, 120.0f, 13.0f }, "Ansicht");
    label (g, { A.viewX + 246.0f, 11.0f, 110.0f, 13.0f }, "Profil");
    label (g, { A.viewX + 366.0f, 11.0f, 110.0f, 13.0f }, "Ziel-Mapping");

    drawSongTrack (g);
    drawLanesAndGrid (g);
    drawVelocity (g);
    drawHumanizer (g);
    drawOutput (g);
    drawFooter (g);
}

// Umriss eines Pfads (nach id) aus einer eingebetteten SVG-Datei lesen
static juce::Path loadSvgPath (const char* data, int size, const juce::String& id)
{
    auto xml = juce::parseXML (juce::String::fromUTF8 (data, size));
    if (xml == nullptr)
        return {};

    std::function<juce::XmlElement* (juce::XmlElement&)> find = [&] (juce::XmlElement& e) -> juce::XmlElement*
    {
        if (e.hasTagName ("path") && e.getStringAttribute ("id") == id)
            return &e;
        for (auto* c : e.getChildIterator())
            if (auto* f = find (*c))
                return f;
        return nullptr;
    };

    if (auto* p = find (*xml))
        return juce::Drawable::parseSVGPath (p->getStringAttribute ("d"));
    return {};
}

// Titel oben links: Schriftzug aus "Schriftzug und Icon.svg" (Pfad text1) als Glas mit Verlauf in den Gruppenfarben
// und dem gemeinsamen Glanzband (wie der Titel von RoutedMidi). Notbehelf ohne SVG: Text in Russo One.
void DrummedEditor::drawTitle (juce::Graphics& g)
{
    if (logoPath.isEmpty())
    {
        logoPath = loadSvgPath (BinaryData::Schriftzug_und_Icon_svg, BinaryData::Schriftzug_und_Icon_svgSize, "text1");
        if (logoPath.isEmpty())
        {
            juce::GlyphArrangement ga;
            ga.addFittedText (displayFont (25.0f), "DRUMMED", 0.0f, 0.0f, 200.0f, 40.0f, juce::Justification::centredLeft, 1);
            ga.createPath (logoPath);
        }
    }

    juce::Path path (logoPath);
    path.applyTransform (juce::RectanglePlacement (juce::RectanglePlacement::xLeft | juce::RectanglePlacement::yMid)
                             .getTransformToFit (logoPath.getBounds(), A.title.reduced (0.0f, 9.0f)));
    const auto tb = path.getBounds();

    juce::ColourGradient grad (accent.brighter (0.1f), tb.getX(), 0.0f, grpBecken.brighter (0.3f), tb.getRight(), 0.0f, false);
    grad.addColour (0.35, grpSnare);
    grad.addColour (0.68, grpFuss);
    {
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (path);
        drawGlass (g, tb, 0.0f, accent);
        g.setGradientFill (grad);
        g.setOpacity (0.9f);
        g.fillPath (path);
        drawGloss (g, tb, 0.0f, currentSweep());
    }
    g.setGradientFill (grad);
    g.setOpacity (0.7f);
    g.strokePath (path, juce::PathStrokeType (0.6f));
    g.setOpacity (1.0f);
}

// Transport: folgt Reaper (Position, Tempo, Taktart, Zustand)
void DrummedEditor::drawTransport (juce::Graphics& g)
{
    const auto r = A.transport;
    auto& t = processor.transport;
    drawGlass (g, r, 8.0f, colTransport);

    const bool known = t.known.load();
    const bool playing = t.playing.load(), recording = t.recording.load();
    const bool standalone = processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone;
    label (g, { r.getX() + 10.0f, r.getY() + 3.0f, r.getWidth() - 20.0f, 13.0f },
           "Transport " + middot() + (standalone ? " Standalone (ohne Host)" : " folgt dem Host"));

    juce::String posText ("-"), bpmText ("-"), sigText ("-");
    if (known)
    {
        const int num = t.sigNum.load(), den = t.sigDen.load();
        const double beatLen = 4.0 / (double) den;
        const double barStart = t.barStartPpq.load(), ppq = t.ppq.load();
        const double inBar = juce::jmax (0.0, ppq - barStart);
        const int bar = (int) std::floor (barStart / ((double) num * beatLen) + 1e-6) + 1;
        const int beat = (int) std::floor (inBar / beatLen) + 1;
        const int six = (int) std::floor (std::fmod (inBar, beatLen) / 0.25) + 1;
        posText = juce::String (bar) + " . " + juce::String (beat) + " . " + juce::String (six);
        if (t.bpm.load() > 0.0)
            bpmText = juce::String (t.bpm.load(), 1);
        sigText = juce::String (num) + "/" + juce::String (den);
    }

    auto row = juce::Rectangle<float> (r.getX() + 10.0f, r.getY() + 16.0f, r.getWidth() - 20.0f, 22.0f);
    g.setColour (textCol);
    g.setFont (displayFont (17.0f));
    g.drawText (posText, row.removeFromLeft (110.0f), juce::Justification::centredLeft, false);

    g.setFont (displayFont (15.0f));
    g.drawText (bpmText, row.removeFromLeft (62.0f), juce::Justification::centredRight, false);
    g.setColour (dimCol);
    g.setFont (interFont (10.0f));
    g.drawText ("BPM", row.removeFromLeft (34.0f).withTrimmedLeft (5.0f), juce::Justification::centredLeft, false);
    if (row.getWidth() > 50.0f)
        g.drawText (sigText, row.removeFromLeft (40.0f), juce::Justification::centredLeft, false);

    if (row.getWidth() > 40.0f)
    {
        g.setFont (displayFont (12.0f));
        g.setColour (recording ? juce::Colour (0xffff4a4a) : playing ? textCol : dimCol);
        g.drawText (recording ? "REC" : playing ? "PLAY" : "STOP", row, juce::Justification::centredRight, false);
    }

    drawGloss (g, r, 8.0f, currentSweep());
}

void DrummedEditor::drawSongTrack (juce::Graphics& g)
{
    drawSection (g, { 22.0f, 74.0f, 180.0f, 13.0f }, "Song-Track", accent);
    drawScreen (g, A.song, 6.0f);
    g.setColour (mutedCol);
    g.setFont (interFont (11.0f));
    g.drawText (de ("Noch keine Song-Teile. Mit + einen Teil anlegen (folgt in Alpha)."), A.song.reduced (10.0f, 0.0f),
                juce::Justification::centredLeft, true);
}

void DrummedEditor::drawLanesAndGrid (juce::Graphics& g)
{
    drawScreen (g, A.lanes, 8.0f);
    drawScreen (g, A.grid, 8.0f);

    // Das Grid selbst zeichnet GridComponent (GridEditor.h). Hier: Lane-Liste nach Gruppen.
    const auto& L = A.lanes;
    for (int gi = 0; gi < (int) groupDefs().size(); ++gi)
        drawSection (g, { L.getX(), L.getY() + groupHeaderY (gi) + 2.0f, L.getWidth(), groupHeaderH - 4.0f },
                     de (groupDefs()[(size_t) gi].name), juce::Colour (groupDefs()[(size_t) gi].colour));

    for (int i = 0; i < numLanes(); ++i)
    {
        const auto& lane = laneDefs()[(size_t) i];
        const auto row = juce::Rectangle<float> (L.getX(), L.getY() + laneRowY (i), L.getWidth(), laneRowH);
        const bool selected = i == gridState.selectedLane;
        if (selected)
        {
            g.setColour (laneColour (i).withAlpha (0.10f));
            g.fillRoundedRectangle (row.reduced (2.0f, 1.0f), 4.0f);
        }
        g.setColour (selected ? laneColour (i) : dimCol);
        g.fillEllipse (row.getX() + 5.0f, row.getCentreY() - 4.5f, 9.0f, 9.0f);
        g.setColour (selected ? accent : textCol);
        g.setFont (interFont (11.5f, selected));
        g.drawText (lane.name, row.withTrimmedLeft (20.0f), juce::Justification::centredLeft, true);
        g.setColour (mutedCol);
        g.setFont (interFont (9.5f));
        g.drawText (juce::String (lane.note), row.withTrimmedRight (8.0f), juce::Justification::centredRight, false);
    }
}

void DrummedEditor::drawVelocity (juce::Graphics& g)
{
    const int lane = juce::jlimit (0, numLanes() - 1, gridState.selectedLane);
    drawSection (g, { 22.0f, A.velo.getY() + 4.0f, 180.0f, 13.0f },
                 "Velocity " + middot() + " " + juce::String (laneDefs()[(size_t) lane].name), laneColour (lane));
    g.setColour (dimCol);
    g.setFont (interFont (10.0f));
    g.drawText (de ("H\xc3\xb6he ziehen = Velocity"), juce::Rectangle<float> (22.0f, A.velo.getY() + 20.0f, 180.0f, 14.0f),
                juce::Justification::centredLeft, true);
    drawScreen (g, A.velo, 8.0f);
}

void DrummedEditor::drawHumanizer (juce::Graphics& g)
{
    const float rx = A.rightX, rw = A.rightW;
    drawSection (g, { rx, 110.0f, rw, 13.0f }, "Humanizer", colHuman);

    // Velocity Style (Standard global in %APPDATA%\Drummed, folgt in Alpha)
    const auto& s = A.styleBox;
    drawGlass (g, s, 8.0f, colHuman);
    label (g, { s.getX() + 10.0f, s.getY() + 5.0f, 160.0f, 13.0f }, "Velocity Style");
    g.setColour (accent);
    g.setFont (displayFont (18.0f));
    g.drawText ("BLAST BEAT " + middot() + " HARD", juce::Rectangle<float> (s.getX() + 10.0f, s.getY() + 20.0f, s.getWidth() - 56.0f, 24.0f),
                juce::Justification::centredLeft, true);
    g.setColour (dimCol);
    g.setFont (interFont (10.0f));
    g.drawText (noFunction(), juce::Rectangle<float> (s.getX() + 10.0f, s.getY() + 44.0f, s.getWidth() - 20.0f, 14.0f),
                juce::Justification::centredLeft, true);
    drawGloss (g, s, 8.0f, currentSweep());

    label (g, { rx, 200.0f, rw, 13.0f }, "Anwenden auf");

    // Ausreisser
    const auto& o = A.outlier;
    drawGlass (g, o, 8.0f, colHuman);
    label (g, { o.getX() + 10.0f, o.getY() + 3.0f, o.getWidth() - 20.0f, 13.0f }, "Ausreisser");
    g.setColour (textCol);
    g.setFont (displayFont (13.0f));
    g.drawText ("-", juce::Rectangle<float> (o.getX() + 10.0f, o.getY() + 16.0f, o.getWidth() - 20.0f, 17.0f), juce::Justification::centredLeft, false);
    drawGloss (g, o, 8.0f, currentSweep());

    // Regler Lebendig (Ring mit farbigem Bogen, Wert darunter/daneben)
    const auto& k = A.knob;
    const float a0 = juce::MathConstants<float>::pi * 1.25f, a1 = juce::MathConstants<float>::pi * 2.75f;
    const float value = 0.35f;
    juce::Path ring, arc;
    ring.addCentredArc (k.getCentreX(), k.getCentreY(), k.getWidth() * 0.44f, k.getHeight() * 0.44f, 0.0f, a0, a1, true);
    arc.addCentredArc (k.getCentreX(), k.getCentreY(), k.getWidth() * 0.44f, k.getHeight() * 0.44f, 0.0f, a0, a0 + (a1 - a0) * value, true);
    g.setColour (juce::Colour (0xff2a2c33));
    g.strokePath (ring, juce::PathStrokeType (4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (colHuman.brighter (0.3f));
    g.strokePath (arc, juce::PathStrokeType (4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::ColourGradient cap (juce::Colour (0xff3a3d44), k.getCentreX() - 6.0f, k.getCentreY() - 8.0f,
                              juce::Colour (0xff15161a), k.getCentreX() + 10.0f, k.getCentreY() + 12.0f, true);
    g.setGradientFill (cap);
    g.fillEllipse (k.reduced (9.0f));
    label (g, { k.getRight() + 8.0f, k.getY() + 4.0f, 90.0f, 13.0f }, "Lebendig");
    g.setColour (textCol);
    g.setFont (displayFont (15.0f));
    g.drawText ("35 %", juce::Rectangle<float> (k.getRight() + 8.0f, k.getY() + 18.0f, 90.0f, 20.0f), juce::Justification::centredLeft, false);

    drawSection (g, { rx, 364.0f, rw, 13.0f }, "Metal-Pinsel", colPinsel);
    g.setColour (dimCol);
    g.setFont (interFont (10.0f));
    g.drawFittedText (de ("Bereich im Grid aufziehen, Muster wird eingesetzt, danach frei editierbar"),
                      juce::Rectangle<int> ((int) rx, 482, (int) rw, 28), juce::Justification::topLeft, 2);
}

void DrummedEditor::drawOutput (juce::Graphics& g)
{
    drawSection (g, { 22.0f, 593.0f, 180.0f, 13.0f }, "Ausgabe", colAusgabe);

    // Status mit Symbolen: Play, Pause, Rec, MIDI Out (leuchten je nach Zustand des Hosts)
    if (! A.status.isEmpty())
    {
        const auto& s = A.status;
        auto& t = processor.transport;
        const bool hostTime = t.known.load() && processor.wrapperType != juce::AudioProcessor::wrapperType_Standalone;
        const bool playing = hostTime && t.playing.load();
        const bool rec = hostTime && t.recording.load();
        const bool blinkOn = (juce::Time::getMillisecondCounter() % 1000) < 600;
        const bool midiLit = juce::Time::getMillisecondCounter() < midiOutLitUntil;

        drawGlass (g, s, 8.0f, rec ? juce::Colour (0xffff4a4a) : colTransport);
        label (g, { s.getX() + 10.0f, s.getY() + 3.0f, s.getWidth() - 20.0f, 13.0f }, "Status");

        struct Ind { const char* name; bool on; juce::Colour col; int kind; };
        const Ind inds[] = { { "Play",     playing,                 juce::Colour (0xff3dff7a), 0 },
                             { "Pause",    hostTime && ! playing,   accent,                    1 },
                             { "Rec",      rec && blinkOn,          juce::Colour (0xffff4a4a), 2 },
                             { "MIDI Out", midiLit,                 juce::Colour (0xff4dd4ff), 3 } };

        const float cellW = (s.getWidth() - 16.0f) / 4.0f;
        for (int i = 0; i < 4; ++i)
        {
            const auto& ind = inds[i];
            const auto cell = juce::Rectangle<float> (s.getX() + 8.0f + cellW * (float) i, s.getY() + 17.0f, cellW, 20.0f);
            const auto ic = juce::Rectangle<float> (cell.getX() + 2.0f, cell.getCentreY() - 6.0f, 12.0f, 12.0f);
            const auto col = ind.on ? ind.col : juce::Colour (0xff4a4d55);

            if (ind.on)                                            // Leuchten
            {
                g.setColour (ind.col.withAlpha (0.25f));
                g.fillEllipse (ic.expanded (4.0f));
            }
            g.setColour (col);
            juce::Path p;
            switch (ind.kind)
            {
                case 0:  p.addTriangle (ic.getX() + 1.0f, ic.getY(), ic.getX() + 1.0f, ic.getBottom(), ic.getRight(), ic.getCentreY()); g.fillPath (p); break;
                case 1:  g.fillRoundedRectangle (ic.getX() + 1.0f, ic.getY(), 3.5f, ic.getHeight(), 1.0f);
                         g.fillRoundedRectangle (ic.getRight() - 4.5f, ic.getY(), 3.5f, ic.getHeight(), 1.0f); break;
                case 2:  g.fillEllipse (ic.reduced (0.5f)); break;
                default:                                           // MIDI-Buchse (5-Pol): Ring mit Punkten
                    g.drawEllipse (ic.reduced (0.6f), 1.4f);
                    for (int k = 0; k < 5; ++k)
                    {
                        const float a = juce::MathConstants<float>::pi * (0.75f + 0.375f * (float) k);
                        const float rr = ic.getWidth() * 0.27f;
                        g.fillEllipse (ic.getCentreX() + std::cos (a) * rr - 1.0f, ic.getCentreY() + std::sin (a) * rr - 1.0f, 2.0f, 2.0f);
                    }
                    break;
            }

            g.setColour (ind.on ? textCol : mutedCol);
            g.setFont (interFont (10.0f, ind.on));
            g.drawText (ind.name, cell.withTrimmedLeft (19.0f), juce::Justification::centredLeft, false);
        }
        drawGloss (g, s, 8.0f, currentSweep());
    }

    // Phasen-Abzeichen
    const auto& p = A.phase;
    drawGlass (g, p, 8.0f, colPinsel);
    g.setColour (grpSnare);
    g.setFont (displayFont (14.0f));
    g.drawText ("PRE-ALPHA", p, juce::Justification::centred, false);
    drawGloss (g, p, 8.0f, currentSweep());
}

void DrummedEditor::drawFooter (juce::Graphics& g)
{
    const float W = designWidth();
    g.setColour (mutedCol);
    g.setFont (interFont (10.0f));
    g.drawText (de ("Mausrad = Zoom \xc2\xb7 im Grid: scrollen, mit Strg zoomen \xc2\xb7 Ecke ziehen = Gr\xc3\xb6sse frei"),
                juce::Rectangle<float> (22.0f, 641.0f, 400.0f, 16.0f),
                juce::Justification::centredLeft, true);

    g.setColour (silkCol);
    g.drawText ("Drummed  " + middot() + "  v" + juce::String (DRUMMED_VERSION) + "  " + middot() + "  Build " + DRUMMED_BUILD
                    + "  " + middot() + "  Made by Housi  " + middot() + "  Coded with Claude",
                juce::Rectangle<float> (W - 500.0f, 641.0f, 476.0f, 16.0f), juce::Justification::centredRight, true);
}
