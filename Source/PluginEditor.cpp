// Drummed v0.0.15.0 · Build 97 · 2027-01-01 · Pre-Alpha
#include "PluginEditor.h"
#include "Settings.h"
#include "UpdateWindow.h"
#include "InfoWindows.h"
#include "Umlaut.h"
#include "Version.h"

#if JucePlugin_Build_Standalone
 juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
 #include <juce_audio_utils/juce_audio_utils.h>
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

using namespace Drummed;

namespace
{
    const juce::String noFunction() { return de ("Noch ohne Funktion (Pre-Alpha)"); }

    // Einstellungsdatei der Standalone-App (nullptr im Plugin), siehe sharedSettings in Settings.h
    juce::PropertiesFile* standaloneSettings()
    {
       #if JucePlugin_Build_Standalone
        if (auto* holder = juce::StandalonePluginHolder::getInstance())
            if (auto* f = dynamic_cast<juce::PropertiesFile*> (holder->settings.get()))
                if (f->getFile() == settingsOptions().getDefaultFile())
                    return f;
       #endif
        return nullptr;
    }

    const bool sharedSettingsReady = [] { sharedSettings() = &standaloneSettings; return true; }();

    // Ein Schritt fuer Rueckgaengig / Wiederholen: ganzer Zustand vorher und nachher (in den beiden Funktionen gespeichert)
    class StepAction : public juce::UndoableAction
    {
    public:
        StepAction (std::function<void()> redoFn, std::function<void()> undoFn, int size)
            : redo (std::move (redoFn)), undoStep (std::move (undoFn)), units (size) {}

        bool perform() override { redo(); return true; }
        bool undo() override    { undoStep(); return true; }
        int getSizeInUnits() override { return units; }

    private:
        std::function<void()> redo, undoStep;
        int units;
    };
}

DrummedEditor::DrummedEditor (DrummedProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&carbonLnf);
    dialogOwner() = this;
    addMouseListener (&ownerMark, true);
    weaveTile = makeWeaveTile();

    // Kopfzeile: Ziel-Mapping, Info. Jeder Knopf hat eine Info beim Darueberfahren.
    // Ansicht Lanes / Kompakt entfernt (Housi 06.12.2026): Kompakt wird nicht gebaut, Lanes allein waere ohne Wahl
    // "Belegte zeigen" entfernt (Housi 06.12.2026, F29): dasselbe macht "Nur belegte" im Fenster Instrumente
    // Knopf und Fenster Instrumente entfernt (Housi 13.12.2026): Lanes blendet "Aus" im eigenen Mapping aus (Fenster Mappings)
    bZiel     = &makeButton ("EZD3", colZiel, {}, true);
    bZiel->onClick = [this] { showTargetChoice(); };
    updateTargetButton();
    bTipps    = &makeButton ("?", colInfo, "Tipps zur Bedienung", true);
    bMenu     = &makeButton ("", colInfo, de ("Men\xc3\xbc: Update, Changelog, Tipps, Support, Rechtstexte"), true);
    bMenu->setIcon ([] (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        const float h = juce::jmax (1.2f, r.getHeight() * 0.14f);
        const float w = juce::jmin (r.getWidth(), r.getHeight() * 1.6f);
        for (int i = 0; i < 3; ++i)
            g.fillRoundedRectangle (r.getCentreX() - w * 0.5f, r.getY() + r.getHeight() * (0.15f + 0.35f * (float) i) - h * 0.5f, w, h, h * 0.5f);
    });

    // Alle Gruppen auf- oder zuklappen (Wunsch Housi 06.12.2026): Symbol zeigt, was ein Klick macht
    bFold = &makeButton ({}, colAnsicht, {}, true);
    bFold->setRound (true);
    bFold->setIcon ([this] (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        // zwei Winkel: nach unten = alle oeffnen, nach oben = alle schliessen
        const bool open = anyGroupCollapsed();
        r = r.withSizeKeepingCentre (juce::jmin (r.getWidth(), r.getHeight()), juce::jmin (r.getWidth(), r.getHeight()));
        const float w = r.getWidth() * 0.62f, h = r.getHeight() * 0.2f, cx = r.getCentreX();
        juce::Path p;
        for (int i = 0; i < 2; ++i)
        {
            const float y = r.getY() + r.getHeight() * (0.3f + 0.3f * (float) i);
            p.startNewSubPath (cx - w * 0.5f, open ? y : y + h);
            p.lineTo (cx, open ? y + h : y);
            p.lineTo (cx + w * 0.5f, open ? y : y + h);
        }
        g.setColour (c);
        g.strokePath (p, juce::PathStrokeType (juce::jmax (1.4f, r.getWidth() * 0.11f), juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
    });
    bFold->onClick = [this] { foldAllGroups (! anyGroupCollapsed()); };
    updateFoldButton();

    // Song-Track
    bPlus = &makeButton ("+", accent, de ("Song-Teil anlegen"));

    // Humanizer
    bLock = &makeButton ("", colHuman, de ("Velocity Style sperren, damit er nicht versehentlich wechselt"));
    bLock->setClickingTogglesState (true);
    bLock->setToggleState (true, juce::dontSendNotification);
    bLock->setIcon ([this] (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        drawLockIcon (g, r, c, bLock != nullptr && bLock->getToggleState());
    });
    // Humanizer: Knopf zeigt den Velocity Style, Klick oeffnet die Tafel mit Style, Anwenden, Ausreisser, Lebendig, A/B
    // (Standard-Style global in %APPDATA%\Drummed)
    styleIndex = velocityStyle();
    lively = humanLively();                                         // global (Build 79)
    bStyle = &makeButton ({}, colHuman, {}, true);
    bStyle->onClick = [this] { humanResult.clear(); showHumanizer(); };
    updateStyleButton();

    // Patterns: Knopf "Pattern" oeffnet alle verfuegbaren, darunter Liste der Projekt-Patterns und Vorschau (Build 74)
    bPattern = &makeButton ("Pattern", colPinsel, {}, true);
    bPattern->onClick = [this] { openPatterns(); };                  // Browser im Fenster Patterns (Build 83, statt Knopf-Tafel)
    bSavePattern = &makeButton ("Auswahl speichern", colPinsel,
                                de ("Gew\xc3\xa4hlte Noten im Grid als Pattern speichern (ganze Takte ab dem Takt der ersten Note). "
                                    "Velocity wird mitgespeichert. Werkzeug W\xc3\xa4hlen: Noten anklicken oder mit Rahmen markieren."), true);
    bSavePattern->onClick = [this] { savePatternFromSelection(); };
    updatePatternButton();

    // Ausgabe
    bZiehen    = &makeButton (de ("MIDI ziehen"), colAusgabe,
                              de ("Knopf festhalten und auf eine Spur in Reaper ziehen: dort entsteht ein MIDI-Item mit den Noten "
                                  "(gew\xc3\xa4hlte Noten, sonst alle) im Ziel-Mapping dieser Spur, Kanal 10. Die Datei bleibt in Dokumente\\Drummed\\MIDI."), true);
    midiDrag.onStart = [this] { startMidiDrag(); };
    bZiehen->addMouseListener (&midiDrag, false);
    // "Ins Projekt schreiben" entfernt (Housi 06.12.2026: MIDI ziehen reicht)
    // Phasen-Abzeichen als Knopf: Klick oeffnet den Changelog (spart Platz in der rechten Spalte)
    bPhase = &makeButton ("Pre-Alpha", colPinsel, de ("Phase Pre-Alpha: Funktionen k\xc3\xb6nnen sich \xc3\xa4ndern oder fehlen noch. "
                                                       "Klick zeigt den Changelog."), true);

    // Grundfunktionen (Regelwerk): Menue, Tipps, Changelog
    bTipps->onClick = [] { openTipsWindow(); };
    bMenu->onClick = [this] { showMenu(); };
    bPhase->onClick = [] { openChangelogWindow(); };

    // Housi-Logo unten rechts als Knopf (wie RoutedMidi, Farbe Wein wie das Phasen-Abzeichen), Klick = Support & Social Media
    // Ausgeblendete Inkscape-Ebenen (display:none) entfernen: JUCE zeichnet sie sonst mit, das Logo wird winzig
    if (auto xml = juce::XmlDocument::parse (juce::String::fromUTF8 (BinaryData::Housi_Logo_svg, BinaryData::Housi_Logo_svgSize)))
    {
        std::function<void (juce::XmlElement&)> strip = [&strip] (juce::XmlElement& e)
        {
            for (auto* c = e.getFirstChildElement(); c != nullptr;)
            {
                auto* next = c->getNextElement();
                if (c->getStringAttribute ("style").removeCharacters (" ").contains ("display:none")
                    || c->getStringAttribute ("display") == "none")
                    e.removeChildElement (c, true);
                else
                    strip (*c);
                c = next;
            }
        };
        strip (*xml);
        housiLogo = juce::Drawable::createFromSVG (*xml);
    }
    if (housiLogo != nullptr)                                       // Logo ist dunkel gezeichnet: auf Carbon hell darstellen
    {
        housiLogo->replaceColour (juce::Colour (0xff000000), juce::Colour (0xffeeeeee));
        housiLogo->replaceColour (juce::Colour (0xff1a1a1a), juce::Colour (0xffeeeeee));
    }
    bHousi = &makeButton ("", colPinsel, de ("Housi: Klick \xc3\xb6" "ffnet Support & Social Media (Instagram und TikTok @housi_666)."), true);
    bHousi->setIcon ([this] (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour)
    {
        if (housiLogo != nullptr)
            housiLogo->drawWithin (g, r.reduced (r.getHeight() * 0.06f, r.getHeight() * 0.08f), juce::RectanglePlacement::centred | juce::RectanglePlacement::onlyReduceInSize, 1.0f);
    });
    bHousi->onClick = [] { openSupportWindow(); };

    // Update-Hinweis unten links: nur sichtbar, wenn die automatische Pruefung eine neuere Version gefunden hat
    bUpdate = &makeButton ("Update", colAusgabe, de ("Neue Version herunterladen (erst nach Klick, mit Pr\xc3\xbc" "fsumme)"), true);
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

    // Grid-Editor: Werkzeug (runde Symbol-Knoepfe), Bildlauf, Raster, Rueckgaengig / Wiederholen
    bEdit   = &makeButton ({}, colAnsicht, de ("Werkzeug Bearbeiten (Stift): Klick setzt oder l\xc3\xb6scht Noten, Ziehen malt"), true);
    bSelect = &makeButton ({}, colAnsicht, de ("Werkzeug W\xc3\xa4hlen (Pfeil): Noten anklicken (Strg = dazu/weg) oder mit Rahmen markieren"), true);
    bEdit->setIcon ([] (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        // Stift, schraeg
        r = r.withSizeKeepingCentre (juce::jmin (r.getWidth(), r.getHeight()), juce::jmin (r.getWidth(), r.getHeight()));
        juce::Path p;
        p.startNewSubPath (0.12f, 0.88f);
        p.lineTo (0.20f, 0.62f);
        p.lineTo (0.68f, 0.14f);
        p.lineTo (0.86f, 0.32f);
        p.lineTo (0.38f, 0.80f);
        p.closeSubPath();
        g.setColour (c);
        g.fillPath (p, juce::AffineTransform::scale (r.getWidth(), r.getHeight()).translated (r.getX(), r.getY()));
    });
    bSelect->setIcon ([] (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        // Mauspfeil
        r = r.withSizeKeepingCentre (juce::jmin (r.getWidth(), r.getHeight()), juce::jmin (r.getWidth(), r.getHeight()));
        juce::Path p;
        p.startNewSubPath (0.26f, 0.06f);
        p.lineTo (0.26f, 0.84f);
        p.lineTo (0.44f, 0.66f);
        p.lineTo (0.58f, 0.94f);
        p.lineTo (0.70f, 0.88f);
        p.lineTo (0.56f, 0.61f);
        p.lineTo (0.80f, 0.61f);
        p.closeSubPath();
        g.setColour (c);
        g.fillPath (p, juce::AffineTransform::scale (r.getWidth(), r.getHeight()).translated (r.getX(), r.getY()));
    });
    for (auto* b : { bEdit, bSelect })
    {
        b->setRound (true);
        b->setClickingTogglesState (true);
        b->setRadioGroupId (2);
    }
    bEdit->setToggleState (true, juce::dontSendNotification);
    bEdit->onClick   = [this] { setTool (GridState::Tool::edit); };
    bSelect->onClick = [this] { setTool (GridState::Tool::select); };

    // Bildlauf beim Abspielen: Symbol zeigt die aktuelle Einstellung, Klick oeffnet die Auswahl
    follow = followMode();
    bFollow = &makeButton ({}, colInfo, {}, true);
    bFollow->setRound (true);
    bFollow->setIcon ([this] (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        // Rahmen = sichtbarer Bereich, Strich = Abspielposition
        r = r.withSizeKeepingCentre (juce::jmin (r.getWidth(), r.getHeight()), juce::jmin (r.getWidth(), r.getHeight()) * 0.8f);
        g.setColour (c);
        g.drawRoundedRectangle (r, 1.5f, 1.3f);
        const float lx = follow == 0 ? r.getCentreX() : r.getX() + r.getWidth() * 0.72f;
        g.fillRect (lx - 0.8f, r.getY() - 2.0f, 1.6f, r.getHeight() + 4.0f);
        if (follow == 1)                                            // Bild fuer Bild: Pfeil nach rechts
        {
            juce::Path a;
            const float ay = r.getCentreY(), ax = r.getX() + r.getWidth() * 0.18f;
            a.addTriangle (ax, ay - 3.0f, ax, ay + 3.0f, ax + 5.0f, ay);
            g.fillPath (a);
        }
        if (follow == 2)                                            // aus: durchgestrichen
            g.drawLine (r.getX() - 1.0f, r.getBottom() + 1.0f, r.getRight() + 1.0f, r.getY() - 1.0f, 1.6f);
    });
    bFollow->onClick = [this] { showFollowChoice(); };
    setFollow (follow);

    bRaster = &makeButton (rasters()[(size_t) gridState.raster].label, colAnsicht,
                           de ("Raster w\xc3\xa4hlen: 1/1 bis 1/64 und Triolen 1/4T bis 1/64T"), true);
    bRaster->onClick = [this] { showRasterChoice(); };
    bUndo = &makeButton (de ("Zur\xc3\xbc" "ck"), colInfo, de ("R\xc3\xbc" "ckg\xc3\xa4ngig (Strg+Z)"), true);
    bUndo->onClick = [this] { undoManager.undo(); updateUndoButtons(); };
    bRedo = &makeButton ("Wieder", colInfo, "Wiederholen (Strg+Y)", true);
    bRedo->onClick = [this] { undoManager.redo(); updateUndoButtons(); };

    // Status als runde Symbole mit Info beim Darueberfahren
    auto hostTime = [this]
    {
        return processor.transport.known.load() && processor.wrapperType != juce::AudioProcessor::wrapperType_Standalone;
    };
    // Host an/aus: aus = Drummed spielt beim Abspielen keine Noten aus (Vorhoeren geht weiter)
    auto* hostLamp = lamps.add (new StatusLamp (StatusLamp::host, juce::Colour (0xffd2d8e4),
                               [this] { return processor.hostOn.load(); },
                               de ("Host an/aus: an (leuchtet) = Drummed spielt mit Reaper mit. "
                                   "Aus = Drummed gibt beim Abspielen keine Noten aus. Im Projekt gespeichert.")));
    hostLamp->onClick = [this, hostLamp] { processor.hostOn.store (! processor.hostOn.load()); hostLamp->repaint(); };

    const bool inReaper = processor.reaperHost.available();
    auto* playLamp = lamps.add (new StatusLamp (StatusLamp::play, juce::Colour (0xff3dff7a),
                               [this, hostTime] { return hostTime() && processor.transport.playing.load(); },
                               inReaper ? de ("Play: Klick startet Reaper (wie der Play-Knopf in Reaper). Leuchtet gr\xc3\xbcn, solange Reaper abspielt")
                                        : de ("Play: leuchtet gr\xc3\xbcn, solange der Host abspielt (Klick steuert nur Reaper)")));
    playLamp->onClick = [this] { processor.reaperHost.play(); };
    playLamp->clickable = [this] { return processor.reaperHost.available(); };
    auto* pauseLamp = lamps.add (new StatusLamp (StatusLamp::pause, accent,
                               [this, hostTime] { return hostTime() && ! processor.transport.playing.load(); },
                               inReaper ? de ("Pause: Klick h\xc3\xa4lt Reaper an, nochmals Klick spielt weiter (wie der Pause-Knopf in Reaper). "
                                              "Leuchtet, wenn Reaper steht")
                                        : de ("Pause: leuchtet, wenn der Host steht (Klick steuert nur Reaper)")));
    pauseLamp->onClick = [this] { processor.reaperHost.pause(); };
    pauseLamp->clickable = [this] { return processor.reaperHost.available(); };
    // Loop (Wunsch Housi 06.12.2026, Build 64): in Reaper Klick = Loop an/aus (wie Reapers Repeat-Knopf), sonst nur Anzeige
    auto* loopLamp = lamps.add (new StatusLamp (StatusLamp::loop, juce::Colour (0xffb98cff),
                               [this, hostTime]
                               {
                                   if (processor.reaperHost.repeatAvailable())
                                       return processor.reaperHost.repeat() == 1;
                                   return hostTime() && processor.transport.looping.load();
                               },
                               processor.reaperHost.repeatAvailable()
                                   ? de ("Loop: Klick schaltet Reapers Loop an/aus. Leuchtet, wenn er an ist. Gespielt wird die Zeitauswahl "
                                         "(in der Taktleiste aufziehen), solange sie in Reaper mit den Loop-Punkten verkn\xc3\xbcpft ist")
                                   : de ("Loop: leuchtet, wenn der Host im Loop spielt (Klick steuert nur Reaper)")));
    loopLamp->onClick = [this, loopLamp] { processor.reaperHost.toggleRepeat(); loopLamp->repaint(); };
    loopLamp->clickable = [this] { return processor.reaperHost.repeatAvailable(); };
    lamps.add (new StatusLamp (StatusLamp::rec, juce::Colour (0xffff4a4a),
                               [this, hostTime] { return hostTime() && processor.transport.recording.load()
                                                         && (juce::Time::getMillisecondCounter() % 1000) < 600; },
                               de ("Rec: blinkt rot w\xc3\xa4hrend der Aufnahme (Record: output MIDI nimmt die Noten von Drummed auf)")));
    lamps.add (new StatusLamp (StatusLamp::midiOut, juce::Colour (0xff4dd4ff),
                               [this] { return juce::Time::getMillisecondCounter() < midiOutLitUntil; },
                               de ("MIDI Out: leuchtet kurz bei jeder Note, die Drummed ausgibt (Kanal 10)")));
    for (auto* l : lamps)
    {
        l->sweepFn = [this] { return currentSweep(); };
        l->scaleFn = [this] { return uiScale(); };
        addAndMakeVisible (l);
    }

    // Eingabefeld zum Umbenennen (Doppelklick auf Lane oder Gruppenkopf)
    nameEditor.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0b0e18));
    nameEditor.setColour (juce::TextEditor::textColourId, textCol);
    nameEditor.setColour (juce::TextEditor::outlineColourId, accent);
    nameEditor.setColour (juce::TextEditor::focusedOutlineColourId, accent);
    nameEditor.setColour (juce::TextEditor::highlightColourId, accent.withAlpha (0.35f));
    nameEditor.setSelectAllWhenFocused (true);
    nameEditor.setInputRestrictions (24);
    nameEditor.onReturnKey = [this] { finishRename (true); };
    nameEditor.onEscapeKey = [this] { finishRename (false); };
    nameEditor.onFocusLost = [this] { finishRename (true); };
    addChildComponent (nameEditor);

    gridState.notes = processor.pattern.get();
    gridState.layout = &processor.layout;
    seenPatternVersion = processor.pattern.getVersion();
    seenLayoutVersion = processor.layoutVersion.load();
    gridState.onNotesChanged = [this]
    {
        const double t0 = Diag::now();
        publishNotes();
        repaintEditArea();
        if (Diag::enabled())
            Diag::log ("Klick: Noten weitergegeben " + Diag::ms (Diag::now() - t0) + ", " + juce::String ((int) gridState.notes.size()) + " Noten");
    };
    gridState.onCommit = [this] (std::vector<Note> before)
    {
        const double t0 = Diag::now();
        commitNotes (std::move (before), partsFollow.empty() ? nullptr : &partsAtMove);
        partsFollow.clear();
        if (Diag::enabled())
            Diag::log ("Klick: Schritt fuer Rueckgaengig " + Diag::ms (Diag::now() - t0));
    };
    // Noten verschieben: Songteile, deren Noten alle markiert sind, wandern mit (Wunsch Housi 25.12.2026, Build 84)
    gridState.onMoveBegin = [this]
    {
        constexpr double eps = 1e-6;
        partsAtMove = parts;
        partsFollow.clear();
        for (size_t k = 0; k < partsAtMove.size(); ++k)
        {
            const auto& p = partsAtMove[k];
            int inside = 0;
            bool all = true;
            for (const auto& n : gridState.notes)
                if (n.ppq >= p.start - eps && n.ppq < p.end() - eps)
                {
                    ++inside;
                    all = all && gridState.isSelected (n);
                }
            if (inside > 0 && all)
                partsFollow.push_back (k);
        }
    };
    gridState.onMoveDelta = [this] (double dt)
    {
        if (partsFollow.empty())
            return;
        std::vector<SongPart> moved, out;
        for (auto k : partsFollow)
        {
            auto q = partsAtMove[k];
            q.start = juce::jmax (0.0, q.start + dt);
            moved.push_back (q);
        }
        for (size_t k = 0; k < partsAtMove.size(); ++k)               // stehende Teile, die das Ziel ueberdecken, fallen weg (wie Noten)
        {
            if (std::find (partsFollow.begin(), partsFollow.end(), k) != partsFollow.end())
                continue;
            const auto& p = partsAtMove[k];
            bool hit = false;
            for (const auto& q : moved)
                hit = hit || (p.start < q.end() - 1e-6 && q.start < p.end() - 1e-6);
            if (! hit)
                out.push_back (p);
        }
        for (const auto& q : moved)
            out.push_back (q);
        selParts.clear();
        parts = std::move (out);
        publishParts();
    };
    gridState.onViewChanged = [this]
    {
        if (patternDrag.active)                                    // beim Ziehen gescrollt: Zielstelle nachfuehren
            updatePatternDrag (false);
        repaintEditArea();
    };
    gridState.newVelocity = [this] (int lane, double ppq) { return humanVelocity (lane, ppq, -1); };   // Humanizer (Build 79)
    gridState.onGridPress = [this]
    {
        if (! selParts.empty())
        {
            clearPartSelection();
            repaintDesign (A.songLane.expanded (2.0f));
        }
    };
    parts = processor.song.get();
    seenSongVersion = processor.song.getVersion();
    addAndMakeVisible (gridComp);
    addAndMakeVisible (veloComp);
    setWantsKeyboardFocus (true);
    updateUndoButtons();

    // Breite der Lane-Liste (Grenze zum Grid verschiebbar, global gespeichert)
    lanesW = lanesWidth();

    // Groesse: Ecke ziehen. Fenster-Zoom mit dem Mausrad entfernt (Housi 01.01.2027, Build 97, Abweichung vom Regelwerk)
    constrainer.setSizeLimits (420, 320, 4096, 1600);
    setConstrainer (&constrainer);
    setResizable (true, true);
    auto size = savedWindowSize();
    juce::Point<int> room;                                         // groesster Bildschirm; genau geprueft wird in checkHostWindow
    for (const auto& disp : juce::Desktop::getInstance().getDisplays().displays)
        room = { juce::jmax (room.x, disp.userArea.getWidth()), juce::jmax (room.y, disp.userArea.getHeight() - 60) };
    if (room.x > 420 && room.y > 320)
        size = { juce::jmin (size.x, room.x), juce::jmin (size.y, room.y) };
    setSize (size.x, size.y);

    startTimerHz (30);

    if (autoUpdateEnabled())
        updateChecker.start();
}

DrummedEditor::~DrummedEditor()
{
    stopTimer();
    PanelWindow::closeAllOf (this);                                // eigene Fenster zuerst, sie rufen noch hierher zurueck
    removeMouseListener (&ownerMark);
    if (bZiehen != nullptr)
        bZiehen->removeMouseListener (&midiDrag);
    processor.stopPatternPreview();
    if (normalSize.x > 0)                                          // maximierte Groesse nicht merken (Build 96)
        setSavedWindowSize (normalSize.x, normalSize.y);
    else if (! hostMaximised)
        setSavedWindowSize (getWidth(), getHeight());
    setLookAndFeel (nullptr);
}

// Platz auf dem Bildschirm pruefen (Timer, 6x pro Sekunde): siehe PluginEditor.h
void DrummedEditor::checkHostWindow()
{
    auto* peer = getPeer();
    if (peer == nullptr || getWidth() <= 0)
        return;
    const auto info = hostWindowInfo (peer->getNativeHandle());
    auto& top = peer->getComponent();
    if (! info.valid || top.getWidth() <= 0)
        return;
    const double f = (double) info.view.w() / (double) top.getWidth();             // echte Pixel je Pixel des Editors
    const auto mine = top.getLocalArea (this, getLocalBounds());
    hostMaximised = info.maximised;

    int hidden = 0;
    if (info.maximised)
    {
        const double bottom = info.view.y + mine.getBottom() * f;
        hidden = juce::jlimit (0, juce::jmax (0, getHeight() - 320), (int) std::ceil ((bottom - info.work.bottom) / f));
    }
    else
    {
        if (! sizeChecked && ++hostWindowTick >= 3)                // einmal nach dem Oeffnen, wenn das Fenster steht
        {
            const double frameW = juce::jmax (0.0, info.root.w() - mine.getWidth() * f), frameH = juce::jmax (0.0, info.root.h() - mine.getHeight() * f);
            const juce::Point<int> maxSize { juce::jlimit (420, 4096, (int) ((info.work.w() - frameW) / f)),       // mehr passt nicht auf den Bildschirm
                                             juce::jlimit (320, 1600, (int) ((info.work.h() - frameH) / f)) };
            sizeChecked = true;
            if (getWidth() > maxSize.x || getHeight() > maxSize.y)
                setSize (juce::jmin (getWidth(), maxSize.x), juce::jmin (getHeight(), maxSize.y));
        }
        normalSize = { getWidth(), getHeight() };
    }
    if (hidden != hiddenBottom)
    {
        hiddenBottom = hidden;
        resized();
        repaint();
    }
}

// ---------- Knopf-Tafeln ----------

// Knopf-Tafel im Carbon-Stil oeffnen (ersetzt eine offene)
void DrummedEditor::showPopup (const juce::String& title, std::vector<ButtonPopup::Item> items, int columns,
                               float buttonW, float buttonH, juce::Rectangle<float> anchor, const juce::String& status)
{
    popup = std::make_unique<ButtonPopup> (title, std::move (items), columns, buttonW, buttonH, anchor,
                                           designWidth(), baseH, uiScale(), [this] { return currentSweep(); }, status);
    // Nur genau diese Tafel entfernen (eine inzwischen neu geoeffnete bleibt)
    popup->onDismiss = [safe = juce::Component::SafePointer<DrummedEditor> (this), raw = popup.get()]
    {
        if (safe != nullptr && safe->popup.get() == raw)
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
    const bool ask = askReplace();
    std::vector<ButtonPopup::Item> items {
        { "Update",                  colAusgabe, [] { openUpdateWindow(); },    false, "Programm", true, false, de ("Nach einer neuen Version suchen und sie installieren") },
        { "Changelog",               colInfo,    [] { openChangelogWindow(); }, false, "Programm", true, false, de ("Was sich in den Versionen ge\xc3\xa4ndert hat") },
        { "Mappings",                colZiel,    [this] { openMappings(); },    false, "Programm", true, false, de ("Eigene Mappings erstellen, bearbeiten, importieren und exportieren") },
        { "Tipps",                   colInfo,    [] { openTipsWindow(); },      false, "Hilfe", true, false, "Kurze Anleitungen zu allen Funktionen" },
        { "Support & Social Media",  colPinsel,  [] { openSupportWindow(); },   false, "Hilfe", true, false, "Kontakt zu Housi auf Instagram und TikTok" },
        { "Rechtstexte",             colZiel,    [] { openLegalWindow (0); },   false, "Hilfe", true, false, "Nutzungsbedingungen, Datenschutz und Lizenzen" },
        { infosEnabled() ? "Infos: ein" : "Infos: aus", colAnsicht,          // zeigt den Zustand, Klick schaltet um (P69)
          [] { setInfosEnabled (! infosEnabled()); },                       infosEnabled(), "Bedienung", true, false,
          de ("Infofenster wie dieses beim Dar\xc3\xbc" "berschweben zeigen. Gilt f\xc3\xbcr alle Projekte.") },
        { ask ? "Vor Ersetzen fragen: ein" : "Vor Ersetzen fragen: aus", colAnsicht, [ask] { setAskReplace (! ask); }, ask, "Bedienung", true, false,
          de ("Nachfragen, bevor ein eingesetztes Pattern bestehende Noten ersetzt. Gilt f\xc3\xbcr alle Projekte.") },
        { "Direct2D",                colInfo,    [this] { setGraphics (0); },   graphicsMode() == 0, "Grafik (bei Ruckeln umstellen)", true, false,
          de ("Zeichnet mit der Grafikkarte (Standard)") },
        { "Software",                colInfo,    [this] { setGraphics (1); },   graphicsMode() == 1, "Grafik (bei Ruckeln umstellen)", true, false,
          de ("Zeichnet mit dem Prozessor. Ausprobieren, wenn die Anzeige ruckelt.") },
        { Diag::enabled() ? "Messprotokoll: an" : "Messprotokoll: aus", colPinsel,   // zeigt den Zustand, Klick schaltet um
          [] { Diag::setEnabled (! Diag::enabled()); },                     Diag::enabled(), "Fehlersuche", true, false,
          de ("Schreibt Messwerte zur Anzeige in Dokumente\\Drummed\\Diagnose.txt. Nur zur Fehlersuche n\xc3\xb6tig.") },
        { "Protokoll-Ordner",        colPinsel,  [] { auto d = Diag::folder(); d.createDirectory(); d.startAsProcess(); }, false, "Fehlersuche", true, false,
          de ("\xc3\x96" "ffnet den Ordner mit dem Messprotokoll") },
    };
    showPopup ("Drummed " + juce::String (DRUMMED_VERSION), std::move (items), 2, 196.0f, 34.0f, menuAnchor);   // zwei Spalten seit Build 97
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
                           i == gridState.raster, rasters()[(size_t) i].triplet ? "Triolen" : "Gerade", true, false,
                           juce::String ("Raster ") + rasters()[(size_t) i].label + de (": Abstand, in dem Noten gesetzt werden") });
    showPopup ("Raster", std::move (items), 4, 64.0f, 30.0f, rasterAnchor);
}

// Velocity Style waehlen: Art (Normal, Half Time, Double Time, Blast Beat) mal Staerke (Soft, Regular, Hard), wie EZD3
static const char* styleKinds[]  = { "Normal", "Half Time", "Double Time", "Blast Beat" };
static const char* styleLevels[] = { "Soft", "Regular", "Hard" };

void DrummedEditor::updateStyleButton()
{
    static const char* shortKinds[] = { "Normal", "Half", "Double", "Blast" };
    const juce::String name = juce::String (styleKinds[styleIndex / 3]) + " " + middot() + " " + styleLevels[styleIndex % 3];
    bStyle->setButtonText (juce::String (shortKinds[styleIndex / 3]) + " " + middot() + " " + styleLevels[styleIndex % 3]);
    bStyle->setTooltip (de ("Humanizer: Velocity Style ") + name + ", Lebendig " + juce::String (lively)
                        + de (" %. Neue Noten bekommen ihre Velocity aus dem Style. Klick \xc3\xb6" "ffnet Style, Anwenden "
                              "(Alle, Auswahl, Pattern) und Lebendig. Das Timing bleibt unver\xc3\xa4ndert."));
}

// Humanizer (Build 79, Werte aus EZD3 gemessen, siehe Humanizer.h): Velocity nach Style, Lage im Takt (Taktkarte) und Lebendig
int DrummedEditor::humanVelocity (int lane, double ppq, int orig) const
{
    const auto& bm = gridState.barMap;
    return Humanizer::velocity (styleIndex, lane, ppq, bm.barStart (ppq + 1e-6), bm.beatLen (ppq), bm.segAt (ppq).num, orig, lively);
}

// Style anwenden wie in EZD3: ueberschreibt die Velocity der betroffenen Noten (Timing bleibt), Rueckgaengig moeglich
void DrummedEditor::applyHumanizer (int scope, bool confirmed)
{
    constexpr double eps = 1e-6;
    auto inScope = [&] (const Note& n)
    {
        if (scope == 1)
            return gridState.isSelected (n);
        if (scope == 2)
        {
            for (int i : selParts)
                if (i >= 0 && i < (int) parts.size() && n.ppq >= parts[(size_t) i].start - eps && n.ppq < parts[(size_t) i].end() - eps)
                    return true;
            return false;
        }
        return true;
    };
    int count = 0;
    for (const auto& n : gridState.notes)
        count += inScope (n) ? 1 : 0;
    if (count == 0)
    {
        const juce::String msg = scope == 1 ? de ("Keine Noten gew\xc3\xa4hlt. Werkzeug W\xc3\xa4hlen (Pfeil): Noten anklicken oder mit Rahmen markieren.")
                               : scope == 2 ? de ("Kein Pattern in der Song-Spur gew\xc3\xa4hlt oder darin keine Noten. Pattern in der Song-Spur anklicken (Strg/Shift f\xc3\xbcr mehrere).")
                                            : juce::String ("Im Grid sind noch keine Noten.");
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::InfoIcon)
                                          .withTitle ("Humanizer").withMessage (msg).withButton ("OK").withAssociatedComponent (this), nullptr);
        return;
    }
    if (! confirmed)                                              // Nachfrage (Wunsch Housi 30.12.2026, Build 87)
    {
        const juce::String where = scope == 1 ? "Auswahl" : scope == 2 ? "Pattern" : "Alle";
        const juce::String notes = juce::String (count) + (count == 1 ? " Note" : " Noten");
        const juce::String what = scope == 1 ? de ("Wirklich auf die Auswahl anwenden (") + notes + ")?"
                                : scope == 2 ? de ("Wirklich auf die gew\xc3\xa4hlten Patterns der Song-Spur anwenden (") + notes + ")?"
                                             : de ("Wirklich auf alle Noten im Projekt anwenden (") + notes + ")?";
        const juce::String style = juce::String (styleKinds[styleIndex / 3]) + " " + middot() + " " + styleLevels[styleIndex % 3];
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
                                          .withTitle ("Humanizer: " + where)
                                          .withMessage (what + "\n\nStyle: " + style + ", Lebendig " + juce::String (lively)
                                                        + de (" %\nDie Velocity dieser Noten wird \xc3\xbc" "berschrieben. Strg+Z macht es r\xc3\xbc" "ckg\xc3\xa4ngig."))
                                          .withButton ("Anwenden").withButton ("Abbrechen").withAssociatedComponent (this),
                                      [safe = juce::Component::SafePointer<DrummedEditor> (this), scope] (int result)
        {
            if (safe == nullptr)
                return;
            if (result == 1)
                safe->applyHumanizer (scope, true);
            else
                safe->reopenHumanizer ({});
        });
        return;
    }
    const auto before = takeSnapshot();
    int changedCount = 0;
    double sumOld = 0.0, sumNew = 0.0;
    for (auto& n : gridState.notes)
        if (inScope (n))
        {
            const int v = humanVelocity (n.lane, n.ppq, n.velocity);
            changedCount += v != n.velocity ? 1 : 0;
            sumOld += n.velocity;
            sumNew += v;
            n.velocity = v;
        }
    publishNotes();
    commitSnapshot (before);
    repaintEditArea();
    // Rueckmeldung in der Tafel (Build 86): bei schon lauten Noten ist die Aenderung im Velocity-Feld kaum zu sehen
    reopenHumanizer (juce::String (changedCount) + " von " + juce::String (count) + de (" ge\xc3\xa4ndert, \xc3\x98 ")
                     + juce::String (juce::roundToInt (sumOld / count)) + de (" \xe2\x86\x92 ") + juce::String (juce::roundToInt (sumNew / count)));
}

// Tafel nach einem Klick wieder zeigen (asynchron: der geklickte Knopf gehoert noch zur alten Tafel)
void DrummedEditor::reopenHumanizer (const juce::String& result)
{
    humanResult = result;
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<DrummedEditor> (this)] { if (safe != nullptr) safe->showHumanizer(); });
}

// Humanizer-Tafel: Velocity Style (gesperrt, solange das Schloss zu ist), Anwenden auf, Lebendig; Ausreisser und A/B folgen
void DrummedEditor::showHumanizer()
{
    const bool locked = bLock->getToggleState();
    std::vector<ButtonPopup::Item> items;
    // Anwenden: klein, oben rechts neben dem Titel, je eigene Farbe (Wunsch Housi 30.12.2026, Build 87)
    items.push_back ({ "Alle", colPinsel, [this] { applyHumanizer (0); }, false, {}, true, true, "Style auf alle Noten anwenden (mit Nachfrage)" });
    items.push_back ({ "Auswahl", colAnsicht, [this] { applyHumanizer (1); }, false, {}, true, true, "Style auf die markierten Noten anwenden" });
    items.push_back ({ "Pattern", colAusgabe, [this] { applyHumanizer (2); }, false, {}, true, true, de ("Style auf die gew\xc3\xa4hlten Bl\xc3\xb6" "cke der Song-Spur anwenden") });
    for (int i = 0; i < 12; ++i)
        items.push_back ({ styleLevels[i % 3], colHuman, [this, i]
                           {
                               styleIndex = i;
                               setVelocityStyle (i);
                               updateStyleButton();
                               repaint();
                               reopenHumanizer ({});                 // Tafel bleibt offen: gleich anwenden (Build 86)
                           },
                           i == styleIndex, juce::String (styleKinds[i / 3]) + (locked ? de (" (gesperrt)") : juce::String()), ! locked, false,
                           locked ? de ("Gesperrt: Das Schloss neben dem Knopf gibt den Style frei.")
                                  : juce::String ("Velocity Style ") + styleKinds[i / 3] + ", " + styleLevels[i % 3] + de (": gilt f\xc3\xbcr neue Noten und beim Anwenden") });

    items.push_back ({ "Angleichen", colHuman, [] {}, false, "Ausreisser (folgt)", false, false, "Noch ohne Funktion" });
    for (int v : { 0, 15, 35, 60 })
        items.push_back ({ juce::String (v) + " %", colHuman, [this, v] { lively = v; setHumanLively (v); updateStyleButton(); repaint(); reopenHumanizer ({}); },
                           v == lively, "Lebendig", true, false, de ("Wie stark die Velocity um den Style herum schwankt") });
    items.push_back ({ "A / B", colHuman, [] {}, false, "Vergleich (folgt)", false, false, "Noch ohne Funktion" });

    showPopup ("Humanizer", std::move (items), 3, 84.0f, 28.0f, A.styleBox,
               humanResult.isNotEmpty() ? humanResult : de ("Style w\xc3\xa4hlen, dann oben rechts anwenden"));
}

// ---------- Patterns (ersetzen den Metal-Pinsel, Wunsch Housi 05.12.2026) ----------

// Patterns dieses Projekts: zuerst die gespeicherte Liste, dann in der Song-Spur benutzte; geloeschte fallen weg
std::vector<juce::String> DrummedEditor::projectPatternKeys() const
{
    auto& lib = PatternLibrary::get();
    std::vector<juce::String> out;
    auto add = [&] (const juce::String& k)
    {
        const int i = k.isNotEmpty() ? lib.indexForKey (k) : -1;
        if (i >= 0 && ! lib.at (i).hidden && std::find (out.begin(), out.end(), k) == out.end())
            out.push_back (k);
    };
    for (const auto& k : processor.projectPatterns)
        add (k);
    for (const auto& p : parts)
        add (p.patternKey);
    return out;
}

void DrummedEditor::addProjectPattern (const juce::String& key)
{
    if (key.isNotEmpty() && ! processor.projectPatterns.contains (key))
    {
        processor.projectPatterns.add (key);
        repaintDesign (A.patternList.getUnion (A.patternPreview).expanded (4.0f));
    }
}

void DrummedEditor::removeProjectPattern (const juce::String& key)
{
    processor.projectPatterns.removeString (key);
    if (patternKey == key)
        choosePattern ({});
    repaintDesign (A.patternList.getUnion (A.patternPreview).expanded (4.0f));
}

int DrummedEditor::patternRowAt (juce::Point<float> d) const
{
    if (! A.patternList.contains (d))
        return -1;
    const int row = (int) std::floor ((d.y - A.patternList.getY() + patternListScroll) / patternRowH);
    return row >= 0 && row < (int) projectPatternKeys().size() ? row : -1;
}

// Liste rechts: Klick waehlt (nochmals Klick = keins), Ziehen setzt ein (Build 96), Symbol links spielt vor,
// Rechtsklick: aus dem Projekt entfernen, verwalten.
// Klick-Rueckmeldung nach Regelwerk P21 (Build 78): beim Druecken Rand und Text in Akzentfarbe, Text 1 px tiefer,
// ausgeloest wird beim Loslassen ueber derselben Zeile
void DrummedEditor::patternListMouseDown (const juce::MouseEvent& e, juce::Point<float> d)
{
    pressedPatternRow = patternRowAt (d);
    pressedPatternPopup = e.mods.isPopupMenu();
    pressedPatternOver = pressedPatternRow >= 0;
    pressedPatternPlay = pressedPatternOver && ! pressedPatternPopup && d.x < A.patternList.getX() + 2.0f + patternPlayW;
    repaintDesign (A.patternList.expanded (2.0f));
}

void DrummedEditor::patternListMouseDrag (const juce::MouseEvent& e, juce::Point<float> d)
{
    if (! patternDrag.active && ! pressedPatternPopup && e.getDistanceFromDragStart() > 6)
    {
        const auto keys = projectPatternKeys();
        if (pressedPatternRow >= 0 && pressedPatternRow < (int) keys.size())
        {
            grabKeyboardFocus();                                  // Esc bricht ab
            choosePattern (keys[(size_t) pressedPatternRow]);
            beginPatternDrag (keys[(size_t) pressedPatternRow]);
        }
    }
    if (patternDrag.active)
    {
        patternDrag.last = d;
        updatePatternDrag (e.mods.isShiftDown());
        return;
    }
    const bool over = pressedPatternRow >= 0 && patternRowAt (d) == pressedPatternRow;
    if (over != pressedPatternOver)
    {
        pressedPatternOver = over;
        repaintDesign (A.patternList.expanded (2.0f));
    }
}

void DrummedEditor::patternListMouseUp()
{
    const int row = pressedPatternRow;
    const bool act = pressedPatternOver, asMenu = pressedPatternPopup, play = pressedPatternPlay;
    pressedPatternRow = -1;
    pressedPatternOver = pressedPatternPlay = false;
    if (patternDrag.active)
    {
        endPatternDrag (true);
        return;
    }
    repaintDesign (A.patternList.expanded (2.0f));
    const auto keys = projectPatternKeys();
    if (! act || row < 0 || row >= (int) keys.size())
        return;
    const auto key = keys[(size_t) row];
    if (asMenu)
    {
        bool used = false;
        for (const auto& p : parts)
            used = used || p.patternKey == key;
        std::vector<ButtonPopup::Item> items;
        items.push_back ({ used ? de ("Aus Projekt entfernen (in der Song-Spur benutzt)") : de ("Aus Projekt entfernen"), colPinsel,
                           [this, key] { removeProjectPattern (key); }, false, {}, ! used, false,
                           used ? de ("Geht erst, wenn kein Block der Song-Spur das Pattern mehr benutzt.")
                                : de ("Nimmt das Pattern aus dieser Liste. Das Pattern selbst bleibt erhalten.") });
        items.push_back ({ de ("Patterns verwalten \xe2\x80\xa6"), colPinsel, [this] { openPatterns(); }, false, {}, true, false,
                           de ("\xc3\x96" "ffnet das Fenster Patterns") });
        auto& lib = PatternLibrary::get();
        const int i = lib.indexForKey (key);
        showPopup (i >= 0 ? lib.at (i).name : juce::String ("Pattern"), std::move (items), 1, 220.0f, 28.0f,
                   { A.patternList.getX(), A.patternList.getY() + (float) row * patternRowH - patternListScroll, A.patternList.getWidth(), patternRowH });
        return;
    }
    if (play)
    {
        togglePatternPreview (key);
        return;
    }
    choosePattern (key == patternKey ? juce::String() : key);
}

// ---------- Pattern ziehen (Build 96) ----------

void DrummedEditor::beginPatternDrag (const juce::String& key)
{
    auto& lib = PatternLibrary::get();
    const int i = lib.indexForKey (key);
    if (i < 0)
        return;
    patternDrag = {};
    patternDrag.active = true;
    patternDrag.key = key;
    patternDrag.notes = lib.at (i).toNotes();
    patternDrag.length = juce::jmax (0.25, lib.at (i).lengthPpq);
    pressedPatternOver = false;
    gridState.marqueeActive = true;                               // Ansicht folgt beim Ziehen nicht der Abspielposition
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

// Zielstelle unter der Maus: Grid = nur die Lanes des Patterns, Song-Spur = ganzer Bereich. free = Raster statt Takt
// Umschalt wird zusaetzlich direkt an der Tastatur gefragt: Im Host kommen Tasten nicht immer als Ereignis an (Build 97)
void DrummedEditor::updatePatternDrag (bool shift)
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (shift || juce::ModifierKeys::getCurrentModifiersRealtime().isShiftDown())
        patternDrag.freeUntil = now + 250.0;
    const bool free = now < patternDrag.freeUntil;
    const auto d = patternDrag.last;
    auto& gh = gridState.ghost;
    const bool onGrid = A.grid.contains (d), onSong = A.songLane.contains (d) || A.ruler.contains (d);
    const bool wasActive = gh.active;
    const double oldStart = gh.start;
    const bool oldAll = gh.allLanes;
    gh.active = onGrid || onSong;
    patternDrag.toSong = onSong;
    if (gh.active)
    {
        const double ppq = juce::jmax (0.0, lanePpqAt (d.x));
        gh.start = free ? gridState.cellAt (ppq) : gridState.barMap.barStart (ppq);
        gh.end = gh.start + patternDrag.length;
        gh.allLanes = onSong;
        gh.notes.clear();
        gh.lanes.clear();
        for (const auto& n : patternDrag.notes)
        {
            gh.notes.push_back ({ n.lane, gh.start + n.ppq, n.velocity });
            gh.lanes.insert (n.lane);
        }
        // Im Grid entsteht ein Block nur, wo noch keiner ist. In einem bestehenden gehoeren die Noten zu diesem
        patternDrag.makesPart = onSong || std::none_of (parts.begin(), parts.end(), [&gh] (const SongPart& p)
                                                        { return p.start < gh.end - 1e-6 && gh.start < p.end() - 1e-6; });
    }
    if (gh.active != wasActive || gh.allLanes != oldAll || std::abs (gh.start - oldStart) > 1e-9)
    {
        gridComp.repaint();
        repaintDesign (A.songLane.expanded (2.0f));
    }
}

void DrummedEditor::endPatternDrag (bool drop)
{
    const bool hit = gridState.ghost.active, toSong = patternDrag.toSong;
    const double at = gridState.ghost.start;
    const auto key = patternDrag.key;
    const int count = (int) std::count_if (gridState.notes.begin(), gridState.notes.end(), [this] (const Note& n) { return gridState.ghost.replaces (n); });
    patternDrag = {};
    gridState.ghost = {};
    gridState.marqueeActive = false;
    setMouseCursor (juce::MouseCursor::NormalCursor);
    repaintEditArea();
    repaintDesign (A.songLane.getUnion (A.patternList).expanded (4.0f));
    if (! drop || ! hit)
        return;
    choosePattern (key);                                          // aus dem Fenster Patterns: kommt erst jetzt ins Projekt
    if (! toSong)
    {
        confirmReplace (count, "Die anderen Instrumente bleiben, wie sie sind.", [this, key, at] { dropOnGrid (key, at); });
        return;
    }
    // Song-Spur: am Anfang eines anderen Patterns losgelassen = ganzen Block ersetzen, sonst einsetzen
    std::optional<SongPart> old;
    for (const auto& p : parts)
        if (std::abs (p.start - at) < 1e-6 && p.patternKey != key)
            old = p;
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<DrummedEditor> (this), old, at]
    {
        if (safe != nullptr)
            safe->placePattern (at, old);
    });
}

// Maus aus dem Fenster Patterns: zaehlt nur, wenn dort wirklich das Hauptfenster zu sehen ist (nicht hinter einem anderen)
void DrummedEditor::dragFromWindow (juce::Point<int> screen, bool shift)
{
    if (! patternDrag.active)
        return;
    const auto* under = juce::Desktop::getInstance().findComponentAt (screen);
    patternDrag.last = under != nullptr && (under == this || isParentOf (under)) ? getLocalPoint (nullptr, screen).toFloat() / uiScale()
                                                                                 : juce::Point<float> (-1.0e5f, -1.0e5f);
    updatePatternDrag (shift);
}

void DrummedEditor::confirmReplace (int count, const juce::String& what, std::function<void()> go)
{
    if (count <= 0 || ! askReplace())
    {
        go();
        return;
    }
    auto opts = juce::MessageBoxOptions()
                    .withIconType (juce::MessageBoxIconType::QuestionIcon)
                    .withTitle (de ("Noten \xc3\xbc" "berschreiben"))
                    .withMessage ((count == 1 ? juce::String ("1 bestehende Note wird") : juce::String (count) + " bestehende Noten werden")
                                  + " durch das Pattern ersetzt.\n" + what
                                  + de ("\n\n\xe2\x80\x9eNie wieder fragen\xe2\x80\x9c l\xc3\xa4sst sich im Men\xc3\xbc zur\xc3\xbc" "cknehmen."))
                    .withButton (de ("\xc3\x9c" "berschreiben"))
                    .withButton (de ("\xc3\x9c" "berschreiben und nie wieder fragen"))
                    .withButton ("Abbrechen")
                    .withAssociatedComponent (this);
    juce::AlertWindow::showAsync (opts, [safe = juce::Component::SafePointer<DrummedEditor> (this), go = std::move (go)] (int result)
    {
        if (safe == nullptr || result == 0)
            return;                                                   // 0 = Abbrechen oder Esc
        if (result == 2)
            setAskReplace (false);
        go();
    });
}

// Im Grid losgelassen: ersetzt nur die Noten in den Lanes des Patterns, alles andere bleibt. Ein Schritt fuer Rueckgaengig.
void DrummedEditor::dropOnGrid (const juce::String& key, double at)
{
    auto& lib = PatternLibrary::get();
    const int i = lib.indexForKey (key);
    if (i < 0)
        return;
    const auto& pat = lib.at (i);
    const auto before = takeSnapshot();
    constexpr double eps = 1e-6;
    SongPart p;
    p.start = juce::jmax (0.0, at);
    p.patternLen = p.length = juce::jmax (0.25, pat.lengthPpq);
    p.name = pat.name;
    p.patternKey = key;
    const auto fresh = pat.toNotes (p.start);
    std::set<int> used;
    for (const auto& n : fresh)
        used.insert (n.lane);
    auto& all = gridState.notes;
    all.erase (std::remove_if (all.begin(), all.end(), [&] (const Note& n)
               { return used.count (n.lane) > 0 && n.ppq >= p.start - eps && n.ppq < p.end() - eps; }), all.end());
    gridState.selection.clear();
    for (const auto& n : fresh)
        if (n.ppq < p.end() - eps)
        {
            all.push_back (n);
            gridState.selection.insert (GridState::key (n));
        }
    sortNotes (all);
    clearPartSelection();
    const bool free = std::none_of (parts.begin(), parts.end(), [&p, eps] (const SongPart& q)
                                    { return q.start < p.end() - eps && p.start < q.end() - eps; });
    if (free)
        parts.push_back (p);
    publishNotes();
    if (free)
        publishParts();
    addProjectPattern (key);
    commitSnapshot (before);
    repaintEditArea();
}

void DrummedEditor::modifierKeysChanged (const juce::ModifierKeys& m)
{
    if (patternDrag.active)
        updatePatternDrag (m.isShiftDown());
    juce::AudioProcessorEditor::modifierKeysChanged (m);
}

// ---------- Pattern-Vorschau mit Ton (Build 96) ----------

void DrummedEditor::togglePatternPreview (const juce::String& key)
{
    auto& lib = PatternLibrary::get();
    const int i = lib.indexForKey (key);
    if (i < 0 || processor.patternPreviewKey() == key)
        processor.stopPatternPreview();
    else
        processor.startPatternPreview (key, lib.at (i).toNotes(), lib.at (i).lengthPpq);
    repaintDesign (A.patternList.expanded (2.0f));
}

void DrummedEditor::refreshPatternPreview()
{
    const auto key = processor.patternPreviewKey();
    if (key.isEmpty())
        return;
    auto& lib = PatternLibrary::get();
    const int i = lib.indexForKey (key);
    if (i < 0 || lib.at (i).hidden)
        processor.stopPatternPreview();
    else
        processor.updatePatternPreview (lib.at (i).toNotes(), lib.at (i).lengthPpq);
}

// Liste der Projekt-Patterns: gewaehltes mit Akzent, Laenge in Takten rechts
void DrummedEditor::drawPatternList (juce::Graphics& g)
{
    const auto R = A.patternList;
    if (R.getHeight() < 10.0f)
        return;
    drawScreen (g, R, 5.0f);
    juce::Graphics::ScopedSaveState st (g);
    g.reduceClipRegion (R.toNearestInt());
    auto& lib = PatternLibrary::get();
    const auto keys = projectPatternKeys();
    if (keys.empty())
    {
        g.setColour (mutedCol);
        g.setFont (interFont (9.5f));
        g.drawFittedText (de ("Noch keine Patterns im Projekt. Knopf \xe2\x80\x9ePattern\xe2\x80\x9c holt welche dazu."),
                          R.reduced (6.0f, 4.0f).toNearestInt(), juce::Justification::topLeft, 4);
        return;
    }
    patternListScroll = juce::jlimit (0.0f, juce::jmax (0.0f, (float) keys.size() * patternRowH - R.getHeight()), patternListScroll);
    const auto playingKey = processor.patternPreviewKey();
    const bool hostPlays = processor.transport.playing.load();
    for (int r = 0; r < (int) keys.size(); ++r)
    {
        const int i = lib.indexForKey (keys[(size_t) r]);
        if (i < 0)
            continue;
        const auto& p = lib.at (i);
        const auto row = juce::Rectangle<float> (R.getX() + 2.0f, R.getY() + (float) r * patternRowH - patternListScroll + 1.0f,
                                                 R.getWidth() - 4.0f, patternRowH - 2.0f);
        if (row.getBottom() < R.getY() || row.getY() > R.getBottom())
            continue;
        const bool sel = keys[(size_t) r] == patternKey, hov = keys[(size_t) r] == hoverPatternKey;
        if (sel || hov)
        {
            g.setColour ((sel ? accent : juce::Colours::white).withAlpha (sel ? 0.22f : 0.07f));
            g.fillRoundedRectangle (row, 3.0f);
        }
        const bool down = r == pressedPatternRow && pressedPatternOver;   // Klick-Rueckmeldung P21 (Build 78)
        if (sel || down)
        {
            g.setColour (accent);
            g.drawRoundedRectangle (row, 3.0f, down ? 1.6f : 1.2f);
        }
        const auto tr = down ? row.translated (0.0f, 1.0f) : row;
        // Vorschau: Dreieck = abspielen, Quadrat = stoppen (Build 96). Gedaempft, solange der Host spielt
        {
            const auto ic = juce::Rectangle<float> (tr.getX(), tr.getY(), patternPlayW, tr.getHeight()).withSizeKeepingCentre (8.0f, 9.0f);
            const bool on = keys[(size_t) r] == playingKey;
            g.setColour (on || down ? accent : colTransport.brighter (0.4f).withAlpha (hostPlays ? 0.3f : 0.95f));
            if (on)
                g.fillRoundedRectangle (ic.withSizeKeepingCentre (8.0f, 8.0f), 1.0f);
            else
            {
                juce::Path t;
                t.addTriangle (ic.getX(), ic.getY(), ic.getX(), ic.getBottom(), ic.getRight(), ic.getCentreY());
                g.fillPath (t);
            }
        }
        g.setColour (down ? accent : sel ? textCol : textCol.withAlpha (0.85f));
        g.setFont (interFont (10.5f, sel));
        g.drawText (p.name, tr.withTrimmedLeft (patternPlayW).withTrimmedRight (22.0f), juce::Justification::centredLeft, true);
        g.setColour (down ? accent : dimCol);
        g.setFont (interFont (9.0f));
        g.drawText (juce::String (p.bars()) + "T", tr.reduced (5.0f, 0.0f), juce::Justification::centredRight, false);
    }
}

// Vorschau (nur ansehen, Wunsch Housi 13.12.2026): Noten des Patterns unter der Maus, sonst des gewaehlten, als Mini-Grid.
// Eine Zeile je Lane mit Noten (Reihenfolge wie links), Taktstriche, Punkte in der Gruppenfarbe, Helligkeit = Velocity
void DrummedEditor::drawPatternPreview (juce::Graphics& g)
{
    const auto R = A.patternPreview;
    if (R.getHeight() < 10.0f)
        return;
    drawScreen (g, R, 5.0f);
    auto& lib = PatternLibrary::get();
    const auto key = hoverPatternKey.isNotEmpty() ? hoverPatternKey : patternKey;
    const int i = key.isNotEmpty() ? lib.indexForKey (key) : -1;
    const auto inner = R.reduced (5.0f, 4.0f);
    if (i < 0)
    {
        g.setColour (mutedCol);
        g.setFont (interFont (9.5f));
        g.drawFittedText ("Pattern in der Liste anklicken oder darauf zeigen", inner.toNearestInt(), juce::Justification::centred, 3);
        return;
    }
    const auto& p = lib.at (i);
    const auto notes = p.toNotes();
    std::vector<int> lanes;
    for (int l : processor.layout.laneOrder)
        for (const auto& n : notes)
            if (n.lane == l)
            {
                lanes.push_back (l);
                break;
            }
    juce::Graphics::ScopedSaveState st (g);
    g.reduceClipRegion (R.toNearestInt());
    g.setColour (textCol);
    g.setFont (interFont (9.5f, true));
    g.drawText (p.name, inner.withHeight (11.0f), juce::Justification::centredLeft, true);
    const auto area = inner.withTrimmedTop (13.0f);
    const double len = juce::jmax (0.25, p.lengthPpq), bar = p.ppqPerBar();
    for (double b = 0.0; b < len + 1e-6; b += bar)
    {
        g.setColour (juce::Colours::white.withAlpha (b < 1e-6 || b > len - 1e-6 ? 0.25f : 0.14f));
        g.fillRect (area.getX() + (float) (b / len) * area.getWidth(), area.getY(), 1.0f, area.getHeight());
    }
    if (lanes.empty())
        return;
    const float rowH = juce::jmin (8.0f, area.getHeight() / (float) lanes.size());
    const float dotW = juce::jmax (1.5f, juce::jmin (4.0f, area.getWidth() * (float) (0.25 / len)));
    for (const auto& n : notes)
    {
        const auto it = std::find (lanes.begin(), lanes.end(), n.lane);
        const float y = area.getY() + (float) (it - lanes.begin()) * rowH;
        const float x = area.getX() + (float) (n.ppq / len) * area.getWidth();
        g.setColour (laneColour (n.lane).withAlpha (0.35f + 0.65f * (float) n.velocity / 127.0f));
        g.fillRect (x, y + rowH * 0.15f, dotW, juce::jmax (1.0f, rowH * 0.7f));
    }
}

// Pattern waehlen: zeigt die Vorschau und markiert die Zeile (leer = keins). Das Werkzeug im Grid bleibt (Build 96)
void DrummedEditor::choosePattern (const juce::String& key)
{
    patternKey = key;
    addProjectPattern (key);                                             // gewaehlt = im Projekt (Liste rechts, Build 74)
    updatePatternButton();
}

void DrummedEditor::updatePatternButton()
{
    bPattern->setButtonText ("Pattern");
    bPattern->setTooltip (de ("\xc3\x96" "ffnet den Pattern-Browser: Ordner, Suche, Ansicht und Bearbeiten. Doppelklick oder \xe2\x80\x9eIns Projekt\xe2\x80\x9c "
                              "holt Patterns in die Liste darunter (auch mehrere mit Strg/Shift-Klick). Von dort ins Grid ziehen."));
    repaintDesign (A.patternList.getUnion (A.patternPreview).expanded (4.0f));
}

// Gewaehlte Noten als Pattern: ab dem Takt der ersten bis zum Ende des Takts der letzten Note, Velocity bleibt
void DrummedEditor::savePatternFromSelection()
{
    std::vector<Note> sel;
    for (const auto& n : gridState.notes)
        if (gridState.isSelected (n))
            sel.push_back (n);
    if (sel.empty())
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::InfoIcon)
                                          .withTitle ("Pattern speichern")
                                          .withMessage (de ("Zuerst Noten w\xc3\xa4hlen: Werkzeug W\xc3\xa4hlen (Pfeil), Noten anklicken "
                                                            "oder mit Rahmen markieren, Strg+A w\xc3\xa4hlt alles."))
                                          .withButton ("OK").withAssociatedComponent (this), nullptr);
        return;
    }

    DrumPattern p;
    double first = sel.front().ppq, last = sel.front().ppq;
    for (const auto& n : sel)
    {
        first = juce::jmin (first, n.ppq);
        last = juce::jmax (last, n.ppq);
    }
    // Ganze Takte nach der Taktkarte (Build 76: Taktartwechsel), Taktart vom ersten Takt
    const auto& bm = gridState.barMap;
    const auto& seg = bm.segAt (bm.barStart (first));
    p.sigNum = seg.num;
    p.sigDen = seg.den;
    const double start = bm.barStart (first);
    const double end = bm.barEnd (last);
    p.lengthPpq = juce::jmax (seg.len, end - start);
    p.setNotes (sel, start);
    const int bars = p.bars();

    auto* w = new juce::AlertWindow ("Pattern speichern",
                                     juce::String ((int) sel.size()) + " Noten, " + juce::String (bars) + (bars == 1 ? " Takt" : " Takte")
                                         + de (". Name f\xc3\xbcr das Pattern:"),
                                     juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", PatternLibrary::get().uniqueName ("Pattern"));
    w->addButton ("Speichern", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Abbrechen", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create (
        [safe = juce::Component::SafePointer<DrummedEditor> (this), w, p] (int result) mutable
        {
            const auto name = w->getTextEditorContents ("name").trim();
            if (safe == nullptr || result != 1)
                return;
            p.name = name.isNotEmpty() ? PatternLibrary::get().uniqueName (name) : juce::String();
            const int i = PatternLibrary::get().add (std::move (p));
            safe->choosePattern (PatternLibrary::get().at (i).key);
        }), true);
}

// Fenster Patterns; Rueckrufe ueber SafePointer, weil das Fenster offen bleiben kann, wenn das Plugin-Fenster schliesst
void DrummedEditor::openPatterns()
{
    juce::Component::SafePointer<DrummedEditor> safe (this);
    auto* proc = &processor;
    PatternPanel::Callbacks cb;
    cb.currentKey = [safe] { return safe != nullptr ? safe->patternKey : juce::String(); };
    cb.use = [safe] (const juce::String& key) { if (safe != nullptr) safe->choosePattern (key); };
    cb.projectKeys = [safe] { juce::StringArray a; if (safe != nullptr) for (auto& k : safe->projectPatternKeys()) a.add (k); return a; };
    cb.previewLane = [safe, proc] (int lane)
    {
        if (safe == nullptr)
            return;
        const int note = proc->noteForLane (lane);
        if (note >= 0)
            proc->previewNote (note);
    };
    cb.togglePreview = [safe] (const juce::String& key) { if (safe != nullptr) safe->togglePatternPreview (key); };
    cb.previewKey = [safe, proc] { return safe != nullptr ? proc->patternPreviewKey() : juce::String(); };
    cb.previewPos = [safe, proc] { return safe != nullptr ? proc->patternPreviewPos() : -1.0; };
    cb.dragBegin = [safe] (const juce::String& key) { if (safe != nullptr) safe->beginPatternDrag (key); };
    cb.dragMove  = [safe] (juce::Point<int> screen, bool shift) { if (safe != nullptr) safe->dragFromWindow (screen, shift); };
    cb.dragEnd   = [safe] (bool drop) { if (safe != nullptr && safe->patternDrag.active) safe->endPatternDrag (drop); };
    cb.groupName = [safe, proc] (int group)
    {
        return safe != nullptr ? proc->groupName (group) : juce::String::fromUTF8 (groupDefs()[(size_t) group].name);
    };
    cb.laneNote = [safe, proc] (int lane) { return safe != nullptr ? proc->noteForLane (lane) : -1; };
    cb.laneName = [safe, proc] (int lane)
    {
        return safe != nullptr ? proc->laneName (lane) : juce::String::fromUTF8 (laneDefs()[(size_t) lane].name);
    };
    cb.shownLanes = [safe, proc] { return safe != nullptr ? proc->layout.shown : std::vector<bool>(); };
    cb.laneOrder  = [safe, proc] { return safe != nullptr ? proc->layout.laneOrder : std::vector<int>(); };
    cb.groupOrder = [safe, proc] { return safe != nullptr ? proc->layout.order : std::vector<int>(); };
    cb.signature = [safe] { return safe != nullptr ? std::pair<int, int> { safe->gridState.sigNum, safe->gridState.sigDen }
                                                   : std::pair<int, int> { 4, 4 }; };
    openPatternWindow (std::move (cb));
}

// ---------- Instrumente (seit Build 41) ----------

std::set<int> DrummedEditor::lanesWithNotes() const
{
    std::set<int> s;
    for (const auto& n : gridState.notes)
        s.insert (n.lane);
    return s;
}

// Eigenes Mapping: Lanes auf Aus ausblenden, solange sie keine Noten haben (Wunsch Housi 06.12.2026). Mitgelieferte Mappings
// blenden nichts aus, dort laesst sich eine fehlende Note im Hauptfenster noch von Hand setzen.
void DrummedEditor::updateMapOffLanes()
{
    const int t = processor.target.load();
    std::vector<bool> off ((size_t) numLanes(), false);
    if (targetCustom (t))
    {
        const auto noted = lanesWithNotes();
        for (int l = 0; l < numLanes(); ++l)
            off[(size_t) l] = processor.noteForLane (l, t) < 0 && noted.count (l) == 0;
    }
    if (off != processor.layout.mapOff)
    {
        processor.layout.mapOff = off;
        lanesChanged();
    }
}

void DrummedEditor::lanesChanged()
{
    auto& lay = processor.layout;
    lay.relayout();
    const auto vis = lay.visibleLanes();
    if (! vis.empty() && ! lay.hasLane (gridState.cursorLane))
        gridState.cursorLane = vis.front();
    if (! vis.empty() && ! lay.listed (gridState.selectedLane))
        gridState.selectedLane = vis.front();
    repaint();
}


// Bildlauf beim Abspielen waehlen (global gespeichert)
void DrummedEditor::showFollowChoice()
{
    std::vector<ButtonPopup::Item> items {
        { "Strich zentriert", colInfo, [this] { setFollow (0); }, follow == 0, "Bildlauf beim Abspielen", true, false,
          "Der Strich bleibt in der Mitte, das Grid wandert" },
        { de ("Bild f\xc3\xbcr Bild"), colInfo, [this] { setFollow (1); }, follow == 1, "Bildlauf beim Abspielen", true, false,
          de ("Das Grid springt weiter, wenn der Strich den rechten Rand erreicht") },
        { "Aus",              colInfo, [this] { setFollow (2); }, follow == 2, "Bildlauf beim Abspielen", true, false,
          "Die Ansicht bleibt stehen" },
    };
    showPopup ("Bildlauf", std::move (items), 1, 170.0f, 30.0f, followAnchor);
}

void DrummedEditor::setFollow (int mode)
{
    follow = juce::jlimit (0, 2, mode);
    setFollowMode (follow);
    const char* names[] = { "Strich zentriert", "Bild f\xc3\xbcr Bild", "aus" };
    bFollow->setTooltip (de ("Bildlauf beim Abspielen: ") + de (names[follow]) + de (". Klick w\xc3\xa4hlt: Strich zentriert, Bild f\xc3\xbcr Bild oder aus."));
    repaint();
}

// Ziel-Mapping waehlen (je Drummed-Spur, im Projekt gespeichert): fuer welches Drum-Plugin die Noten ausgegeben werden
void DrummedEditor::showTargetChoice()
{
    // Zuerst die eigenen, dann die geprueften (EZD3, MT Power, GM), dann die ungeprueften aus DrumMaps.json
    std::vector<ButtonPopup::Item> items;
    const int kinds[] = { kindCustom, kindVerified, kindUnverified };
    const char* sections[] = { "Eigene", "Gepr\xc3\xbc" "ft", "Ungepr\xc3\xbc" "ft (drumverter.com): vor Gebrauch nachh\xc3\xb6ren" };
    for (int pass = 0; pass < 3; ++pass)
        for (int t = 0; t < numTargets(); ++t)
        {
            if (targetDef (t).kind != kinds[pass] || targetDef (t).hidden)
                continue;
            // Name ohne Klammerzusatz, z. B. "Superior Drummer 3" statt "... (Toontrack GM Extended)"; ganz steht er im Info-Text
            const auto full = targetName (t);
            const auto text = full.contains (" (") ? full.upToFirstOccurrenceOf (" (", false, false) : full;
            items.push_back ({ text, colZiel, [this, t]
                               {
                                   processor.target.store (t);
                                   updateTargetButton();
                                   repaint();
                               },
                               t == processor.target.load(), de (sections[pass]), true, false,
                               full + de (pass == 2 ? ": ungepr\xc3\xbc" "ft, Noten im Drum-Plugin nachh\xc3\xb6ren" : ": Ziel-Mapping f\xc3\xbcr diese Spur") });
        }
    items.push_back ({ de ("Mappings verwalten \xe2\x80\xa6"), colAusgabe, [this] { openMappings(); }, false,
                       de ("Eigene erstellen, kopieren, bearbeiten, Import / Export"), true, false, de ("\xc3\x96" "ffnet das Fenster Mappings") });
    showPopup ("Ziel-Mapping", std::move (items), 3, 190.0f, 28.0f, zielAnchor);
}

// Fenster Mappings; Rueckrufe ueber SafePointer, weil das Fenster offen bleiben kann, wenn das Plugin-Fenster schliesst
void DrummedEditor::openMappings()
{
    juce::Component::SafePointer<DrummedEditor> safe (this);
    auto* proc = &processor;
    openMappingWindow ([safe, proc] { return safe != nullptr ? proc->target.load() : -1; },
                       [safe, proc] (int t)
                       {
                           if (safe == nullptr)
                               return;
                           proc->target.store (t);
                           safe->updateTargetButton();
                           safe->repaint();
                       },
                       [safe, proc] (int note) { if (safe != nullptr) proc->previewNote (note); });
}

void DrummedEditor::updateTargetButton()
{
    const int t = processor.target.load();
    bZiel->setButtonText ("Map - " + targetShort (t));                 // Wunsch Housi 06.12.2026: MAP - Name
    bZiel->setTooltip (de ("Ziel-Mapping: ") + targetName (t)
                       + (targetVerified (t) ? juce::String() : de (" (ungepr\xc3\xbc" "ft, Quelle drumverter.com: Noten im Drum-Plugin nachh\xc3\xb6ren)"))
                       + de (". Drummed gibt die Noten f\xc3\xbcr dieses Drum-Plugin aus, die Hauptnoten links folgen dem Mapping. "
                             "Klick w\xc3\xa4hlt das Drum-Plugin. Gilt f\xc3\xbcr diese Spur, im Projekt gespeichert."));
}

// Hauptnote einer Lane waehlen: Noten im Mapping des Ziels (EZD3: gleiche Artikulation, MT Power: gleiches Instrument), dazu Aus
void DrummedEditor::showNoteChoice (int lane)
{
    const int t = processor.target.load();
    const auto choices = noteChoices (lane, t);
    const int current = processor.noteForLane (lane);
    const juce::String section = juce::String ("Noten im ") + targetShort (t) + "-Mapping";
    std::vector<ButtonPopup::Item> items;
    auto choose = [this, lane] (int note)
    {
        const auto before = takeSnapshot();
        processor.setNoteForLane (lane, note);
        commitSnapshot (before);
        if (note >= 0)
            processor.previewNote (note);
        repaint();
    };
    for (const auto& c : choices)
    {
        const int note = c.note;
        const juce::String label = juce::String (note) + "  " + choiceLabel (c, t);
        items.push_back ({ label, laneColour (lane), [choose, note] { choose (note); }, note == current, section, true, false,
                           label + de (": als Hauptnote w\xc3\xa4hlen und anspielen") });
    }
    items.push_back ({ "Aus", colInfo, [choose] { choose (-1); }, current < 0,
                       choices.empty() ? juce::String ("Gibt es in ") + targetShort (t) + " nicht" : de ("Keine Ausgabe"), true, false,
                       de ("Dieses Instrument gibt keine Note aus") });

    // Tafel rechts neben der Lane-Liste, Oberkante auf Hoehe der Lane (die Tafel liegt rechtsbuendig unter dem Anker).
    // Ziele aus DrumMaps.json: laengere Bezeichnungen (breitere Knoepfe), bei vielen Noten mehr Spalten
    const bool longLabels = t != targetEzd3 && t != targetMtPower;
    const float bw = longLabels ? 132.0f : 86.0f, bh = longLabels ? 24.0f : 28.0f;
    const int n = (int) choices.size();
    const int cols = juce::jmax (1, juce::jmin (n > 40 ? 6 : n > 20 ? 5 : 4, n));
    const float w = 24.0f + (float) cols * bw + (float) (cols - 1) * 6.0f;
    const float y = A.lanes.getY() + processor.layout.laneY (lane);
    const auto anchor = juce::Rectangle<float> (A.lanes.getRight() + 6.0f + w - 1.0f, y - 6.0f - 1.0f, 1.0f, 1.0f);
    showPopup (de ("Hauptnote \xc2\xb7 ") + processor.laneName (lane), std::move (items), cols, bw, bh, anchor);
}

// ---------- Grid-Editor ----------

void DrummedEditor::publishNotes()
{
    processor.pattern.set (gridState.notes);
    seenPatternVersion = processor.pattern.getVersion();
    if (processor.layout.showLanesWithNotes (gridState.notes))   // z. B. Pattern mit ausgeblendeten Lanes eingesetzt
        lanesChanged();
}

// Notenaenderung abschliessen: Zustand vorher = jetziger Zustand mit den alten Noten
void DrummedEditor::commitNotes (std::vector<Note> before, const std::vector<SongPart>* partsBefore)
{
    auto s = takeSnapshot();
    s.notes = std::move (before);
    if (partsBefore != nullptr)                                   // Songteile sind mitgewandert (Build 84)
        s.parts = *partsBefore;
    commitSnapshot (s);
}

// ---------- Rueckgaengig fuer alles ----------

DrummedEditor::Snapshot DrummedEditor::takeSnapshot() const
{
    Snapshot s;
    s.notes = gridState.notes;
    s.order = processor.layout.order;
    s.laneOrder = processor.layout.laneOrder;
    s.collapsed = processor.layout.collapsed;
    for (int t = 0; t < numTargets(); ++t)                                // Hauptnoten aller Ziele
        for (int i = 0; i < numLanes(); ++i)
            s.laneNotes.push_back (processor.noteForLane (i, t));
    for (int i = 0; i < numLanes(); ++i)
        s.laneNames.push_back (processor.laneNames[(size_t) i]);
    for (int g = 0; g < numGroups(); ++g)
        s.groupNames.push_back (processor.groupNames[(size_t) g]);
    s.parts = parts;
    return s;
}

void DrummedEditor::applySnapshot (const Snapshot& s)
{
    if (gridState.notes != s.notes)
    {
        gridState.notes = s.notes;
        gridState.selection.clear();
        publishNotes();
    }
    auto& lay = processor.layout;
    lay.order = s.order;
    lay.laneOrder = s.laneOrder;                                        // Klapp-Zustand bleibt, wie er gerade ist
    lay.relayout();
    for (int t = 0; t < numTargets(); ++t)
        for (int i = 0; i < numLanes(); ++i)
            if ((size_t) (t * numLanes() + i) < s.laneNotes.size()
                && processor.noteForLane (i, t) != s.laneNotes[(size_t) (t * numLanes() + i)])   // nur Geaendertes (F30)
                processor.setNoteForLane (i, s.laneNotes[(size_t) (t * numLanes() + i)], t);
    for (int i = 0; i < numLanes() && i < (int) s.laneNames.size(); ++i)
        processor.laneNames[(size_t) i] = s.laneNames[(size_t) i];
    for (int g = 0; g < numGroups() && g < (int) s.groupNames.size(); ++g)
        processor.groupNames[(size_t) g] = s.groupNames[(size_t) g];
    if (parts != s.parts)
    {
        parts = s.parts;
        clearPartSelection();
        publishParts();
    }
    repaint();
}

void DrummedEditor::commitSnapshot (const Snapshot& before)
{
    const auto after = takeSnapshot();
    if (after == before)
        return;
    undoManager.beginNewTransaction();
    undoManager.perform (new StepAction ([this, after] { applySnapshot (after); },
                                         [this, before] { applySnapshot (before); },
                                         (int) (before.notes.size() + after.notes.size()) + 1));
    updateUndoButtons();
}

void DrummedEditor::updateUndoButtons()
{
    bUndo->setEnabled (undoManager.canUndo());
    bRedo->setEnabled (undoManager.canRedo());
}

void DrummedEditor::setTool (GridState::Tool t)
{
    gridState.tool = t;
    gridComp.updateCursor();
    bEdit->setToggleState (t == GridState::Tool::edit, juce::dontSendNotification);
    bSelect->setToggleState (t == GridState::Tool::select, juce::dontSendNotification);
    repaint();
}

// Tastatur: Rueckgaengig, Ausschneiden/Kopieren/Einfuegen, Pfeile, Enter, Entf/Ruecktaste, Esc
bool DrummedEditor::keyPressed (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();
    const int code = key.getKeyCode();
    const bool cmd = mods.isCommandDown() || mods.isCtrlDown();

    if (patternDrag.active)                                       // Pattern wird gezogen: Esc bricht ab, sonst keine Tasten
    {
        if (key == juce::KeyPress::escapeKey)
        {
            pressedPatternRow = -1;
            endPatternDrag (false);
        }
        return true;
    }

    // Gewaehlter Songteil: Entf loescht ihn samt Noten, Esc hebt die Wahl auf (Build 61)
    if (! selParts.empty() && (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey))
    {
        deleteParts (selParts);
        return true;
    }
    if (! selParts.empty() && key == juce::KeyPress::escapeKey)
    {
        clearPartSelection();
        repaintDesign (A.songLane.expanded (2.0f));
        return true;
    }

    if (cmd && code == 'Z' && ! mods.isShiftDown())                     { undoManager.undo(); updateUndoButtons(); return true; }
    if (cmd && (code == 'Y' || (code == 'Z' && mods.isShiftDown())))    { undoManager.redo(); updateUndoButtons(); return true; }
    if (cmd && code == 'C') { gridState.copySelection(); return true; }
    if (cmd && code == 'X') { gridState.cutSelection(); return true; }
    if (cmd && code == 'V') { gridState.paste(); return true; }
    if (cmd && code == 'A') { gridState.selectAll(); return true; }

    if (code == juce::KeyPress::leftKey)  { gridState.moveCursor (0, -1); return true; }
    if (code == juce::KeyPress::rightKey) { gridState.moveCursor (0, 1);  return true; }
    if (code == juce::KeyPress::upKey)    { gridState.moveCursor (-1, 0); return true; }
    if (code == juce::KeyPress::downKey)  { gridState.moveCursor (1, 0);  return true; }
    if (code == juce::KeyPress::returnKey)
    {
        gridState.setAtCursor (mods.isShiftDown());                    // Umschalt+Enter: setzen und einen Schritt weiter
        return true;
    }
    if (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey)
    {
        gridState.deleteSelectionOrCursor();
        return true;
    }
    if (code == juce::KeyPress::escapeKey)
    {
        gridState.selection.clear();
        repaint();
        return true;
    }
    return false;
}

// ---------- Lane-Liste (links) ----------

const LaneLayout::Row* DrummedEditor::laneListRowAt (juce::Point<float> d) const
{
    if (! A.lanes.contains (d))
        return nullptr;
    return processor.layout.rowAt (d.y - A.lanes.getY());
}

juce::Rectangle<float> DrummedEditor::noteBoxFor (const LaneLayout::Row& r) const
{
    return { A.lanes.getRight() - 34.0f, A.lanes.getY() + r.y + 2.0f, 30.0f, r.h - 4.0f };
}

// Grenze zwischen Lane-Liste und Grid (Entwurfskoordinaten): schmaler Streifen dazwischen
juce::Rectangle<float> DrummedEditor::splitterArea() const
{
    return { A.lanes.getRight(), A.lanes.getY(), A.grid.getX() - A.lanes.getRight(), A.velo.getBottom() - A.lanes.getY() };
}

void DrummedEditor::mouseMove (const juce::MouseEvent& e)
{
    const auto d = e.position / uiScale();
    setMouseCursor (splitterArea().expanded (2.0f, 0.0f).contains (d) ? juce::MouseCursor::LeftRightResizeCursor
                                                                        : juce::MouseCursor::NormalCursor);
    // Pattern-Liste: Zeile unter der Maus zeigt ihre Vorschau (Build 74)
    const int row = patternRowAt (d);
    const auto hov = row >= 0 ? projectPatternKeys()[(size_t) row] : juce::String();
    if (hov != hoverPatternKey)
    {
        hoverPatternKey = hov;
        repaintDesign (A.patternList.getUnion (A.patternPreview).expanded (4.0f));
    }
}

void DrummedEditor::mouseExit (const juce::MouseEvent&)
{
    if (hoverPatternKey.isNotEmpty())
    {
        hoverPatternKey = {};
        repaintDesign (A.patternList.getUnion (A.patternPreview).expanded (4.0f));
    }
}

void DrummedEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto d = e.position / uiScale();
    pressedHeader = -1;
    headerDragged = false;
    pressedLane = -1;
    laneDragged = false;
    splitterDrag = false;
    rulerDrag = false;

    // Pattern-Liste rechts (Build 74)
    if (A.patternList.contains (d))
    {
        patternListMouseDown (e, d);
        return;
    }

    // Grenze Lanes/Grid ziehen
    if (splitterArea().expanded (2.0f, 0.0f).contains (d))
    {
        splitterDrag = true;
        return;
    }

    // Taktleiste: Klick setzt den Cursor (Build 59), Ziehen zieht eine Zeitauswahl auf, Rechtsklick entfernt sie (Build 64).
    // Raster wie im Grid, mit Umschalt frei. In Reaper wandern Cursor und Zeitauswahl mit.
    if (A.ruler.contains (d))
    {
        grabKeyboardFocus();
        if (e.mods.isPopupMenu())
        {
            setTimeSelection (0.0, 0.0, true);
            return;
        }
        rulerDrag = true;
        rulerSelecting = false;
        rulerPressPpq = rulerPpqAt (d.x, e.mods.isShiftDown());
        setEditCursor (rulerPressPpq, true);
        return;
    }

    // Song-Spur: Songteile einfuegen, waehlen, verschieben, verlaengern (Build 61)
    partDrag = PartDrag::none;
    if (A.songLane.contains (d))
    {
        grabKeyboardFocus();
        songLaneMouseDown (e, d);
        return;
    }

    if (auto* r = laneListRowAt (d))
    {
        if (r->header)
        {
            // Gruppenkopf: Klick klappt, Ziehen verschiebt (Entscheid beim Loslassen)
            pressedHeader = r->group;
            headerPressY = headerDragY = d.y;
            return;
        }

        grabKeyboardFocus();
        if (noteBoxFor (*r).contains (d))
        {
            showNoteChoice (r->lane);                                   // Hauptnote waehlen
            return;
        }

        // Lane waehlen und Note vorhoeren; Ziehen verschiebt die Lane innerhalb ihrer Gruppe
        gridState.selectedLane = r->lane;
        gridState.cursorLane = r->lane;
        if (processor.noteForLane (r->lane) >= 0)
            processor.previewNote (processor.noteForLane (r->lane));
        pressedLane = r->lane;
        lanePressY = laneDragY = d.y;
        repaint();
    }
}

void DrummedEditor::mouseDrag (const juce::MouseEvent& e)
{
    const auto d = e.position / uiScale();
    if (pressedPatternRow >= 0)                                  // Pattern-Liste (P21, Build 78)
    {
        patternListMouseDrag (e, d);
        return;
    }
    if (splitterDrag)
    {
        lanesW = juce::jlimit (110.0f, 320.0f, d.x - A.lanes.getX());
        resized();
        repaint();
        return;
    }
    if (rulerDrag)
    {
        if (e.getDistanceFromDragStartX() != 0 && std::abs (e.getDistanceFromDragStartX()) > 4)
            rulerSelecting = true;
        if (rulerSelecting)
        {
            const double p = rulerPpqAt (d.x, e.mods.isShiftDown());
            setTimeSelection (juce::jmin (rulerPressPpq, p), juce::jmax (rulerPressPpq, p), false);   // Reaper erst beim Loslassen
        }
        return;
    }
    if (partDrag != PartDrag::none)
    {
        songLaneMouseDrag (e, d);
        return;
    }
    if (pressedHeader >= 0)
    {
        headerDragY = d.y;
        if (std::abs (headerDragY - headerPressY) > 4.0f)
            headerDragged = true;
        repaint();
    }
    else if (pressedLane >= 0)
    {
        laneDragY = d.y;
        if (std::abs (laneDragY - lanePressY) > 4.0f)
            laneDragged = true;
        repaint();
    }
}

void DrummedEditor::mouseUp (const juce::MouseEvent& e)
{
    auto& lay = processor.layout;
    if (pressedPatternRow >= 0)                                  // Pattern-Liste: ausloesen beim Loslassen (P21, Build 78)
    {
        patternListMouseUp();
        return;
    }

    if (partDrag != PartDrag::none)
    {
        songLaneMouseUp (e);
        return;
    }

    if (splitterDrag)
    {
        splitterDrag = false;
        setLanesWidth (lanesW);
        return;
    }
    if (rulerDrag)
    {
        rulerDrag = false;
        if (rulerSelecting)
        {
            rulerSelecting = false;
            setTimeSelection (gridState.selStart, gridState.selEnd, true);
            if (gridState.hasTimeSel())
                setEditCursor (gridState.selStart, true);        // wie in Reaper: Cursor an den Anfang der Auswahl
        }
        return;
    }

    if (pressedLane >= 0)
    {
        if (laneDragged)
        {
            // Neue Position in der Gruppe: Anzahl der anderen Lanes der Gruppe, deren Mitte oberhalb der Loslass-Position liegt
            const auto before = takeSnapshot();
            const int grp = laneDefs()[(size_t) pressedLane].group;
            const float dropY = laneDragY - A.lanes.getY();
            int index = 0;
            for (int l : lay.laneOrder)
                if (l != pressedLane && laneDefs()[(size_t) l].group == grp && lay.hasLane (l) && lay.laneY (l) + lay.laneH * 0.5f < dropY)
                    ++index;
            lay.moveLane (pressedLane, index);
            commitSnapshot (before);
        }
        pressedLane = -1;
        laneDragged = false;
        repaint();
        return;
    }

    if (pressedHeader < 0)
        return;

    if (! headerDragged)
    {
        // Klappen ist nur Ansicht, kein Schritt fuer Rueckgaengig
        lay.collapsed[(size_t) pressedHeader] = ! lay.collapsed[(size_t) pressedHeader];
        lay.relayout();
        updateFoldButton();
    }
    else
    {
        // Neue Position: Anzahl der anderen Gruppen, deren Kopf oberhalb der Loslass-Position liegt
        const auto before = takeSnapshot();
        const float dropY = headerDragY - A.lanes.getY();
        int index = 0;
        for (int g : lay.order)
            if (g != pressedHeader && lay.hasHeader (g) && lay.headerY (g) + groupHeaderH * 0.5f < dropY)
                ++index;
        lay.moveGroup (pressedHeader, index);
        commitSnapshot (before);
    }

    // Cursor und gewaehlte Lane muessen sichtbar bleiben
    const auto vis = lay.visibleLanes();
    if (! vis.empty() && ! lay.hasLane (gridState.cursorLane))
        gridState.cursorLane = vis.front();

    pressedHeader = -1;
    headerDragged = false;
    repaint();
}

// Doppelklick auf eine Lane (Name) oder einen Gruppenkopf: umbenennen
void DrummedEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto d = e.position / uiScale();
    if (A.songLane.contains (d))
    {
        const int idx = partAt (d.x);
        if (idx >= 0)
            startPartRename (idx);
        return;
    }
    if (auto* r = laneListRowAt (d))
    {
        if (! r->header && noteBoxFor (*r).contains (d))
            return;                                                     // Feld der Hauptnote: kein Umbenennen
        // Gruppenkopf: der erste Klick hat geklappt, das Loslassen des zweiten klappt zurueck (Zustand bleibt gleich)
        startRename (*r);
    }
}

void DrummedEditor::startRename (const LaneLayout::Row& r)
{
    renameLane  = r.header ? -1 : r.lane;
    renameGroup = r.header ? r.group : -1;
    const auto row = juce::Rectangle<float> (A.lanes.getX() + (r.header ? 8.0f : 18.0f), A.lanes.getY() + r.y,
                                             A.lanes.getWidth() - (r.header ? 30.0f : 54.0f), r.h);
    nameEditor.setFont (interFont (11.5f * uiScale(), r.header));
    nameEditor.setBounds (scaledInt (row));
    nameEditor.setText (r.header ? processor.groupName (r.group) : processor.laneName (r.lane), false);
    nameEditor.setVisible (true);
    nameEditor.grabKeyboardFocus();
    nameEditor.selectAll();
}

void DrummedEditor::finishRename (bool save)
{
    if (! nameEditor.isVisible())
        return;
    const auto before = takeSnapshot();
    if (save)
    {
        auto text = nameEditor.getText().trim();
        if (renameLane >= 0)
        {
            const juce::String def = juce::String::fromUTF8 (laneDefs()[(size_t) renameLane].name);
            processor.laneNames[(size_t) renameLane] = (text == def ? juce::String() : text);   // leer = Standardname
        }
        else if (renameGroup >= 0)
        {
            const juce::String def = juce::String::fromUTF8 (groupDefs()[(size_t) renameGroup].name);
            processor.groupNames[(size_t) renameGroup] = (text == def ? juce::String() : text);
        }
        else if (renamePart >= 0 && renamePart < (int) parts.size() && text.isNotEmpty())
        {
            parts[(size_t) renamePart].name = text;
            publishParts();
        }
        commitSnapshot (before);
    }
    renameLane = renameGroup = renamePart = -1;
    nameEditor.setVisible (false);
    grabKeyboardFocus();
    repaint();
}

// Infos beim Darueberfahren fuer gezeichnete Flaechen (Knoepfe, Grid und Status haben eigene Infos)
juce::String DrummedEditor::getTooltip()
{
    const auto d = getMouseXYRelative().toFloat() / uiScale();

    if (A.songLane.contains (d))
    {
        const int idx = partAt (d.x);
        if (idx >= 0)
        {
            const auto& p = parts[(size_t) idx];
            const int bars = gridState.barMap.barsBetween (p.start, p.end());
            return de ("Pattern \xe2\x80\x9e") + p.name + de ("\xe2\x80\x9c, ") + juce::String (bars) + (bars == 1 ? " Takt" : " Takte")
                 + de (". Ziehen verschiebt (Strg: kopiert), rechter Rand verl\xc3\xa4ngert und wiederholt, Doppelklick benennt um, "
                       "Entf l\xc3\xb6scht (mit Noten), Rechtsklick: Men\xc3\xbc. Ein anderes Pattern aus der Liste auf den Anfang ziehen: ersetzen.");
        }
        return de ("Song-Spur: Pattern rechts aus der Liste hierher ziehen. Es rastet auf Takte ein (mit Umschalt auf das Raster), die Noten landen im Grid und "
                   "ersetzen alles, was dort im Bereich steht. Ins Grid gezogen ersetzt es nur die Lanes, die es benutzt.");
    }

    if (A.patternList.contains (d))
    {
        const int row = patternRowAt (d);
        if (row >= 0 && d.x < A.patternList.getX() + 2.0f + patternPlayW)
            return de ("Vorschau: spielt das Pattern als Schleife im Tempo von Reaper, nochmals Klick stoppt. Den Ton macht das "
                       "Drum-Plugin nach Drummed. Geht nur, solange Reaper steht, und endet, sobald Reaper startet.");
        return de ("Patterns dieses Projekts: ins Grid oder in die Song-Spur ziehen setzt das Pattern ein (rastet auf Takte ein, "
                   "mit Umschalt auf das Raster, Esc bricht ab). Klick zeigt es unten, Rechtsklick entfernt es aus der Liste.");
    }
    if (A.patternPreview.contains (d))
        return de ("Noten des Patterns unter der Maus, sonst des angeklickten. Helligkeit = Velocity.");

    if (A.ruler.contains (d))
        return de ("Taktleiste: Klick setzt den Cursor, Ziehen zieht eine Zeitauswahl auf, Rechtsklick entfernt sie "
                   "(auf das Raster, mit Umschalt frei). Am Cursor wird eingef\xc3\xbcgt. ")
             + (processor.reaperHost.cursorAvailable() ? de ("In Reaper wandern Cursor und Zeitauswahl mit (auch umgekehrt), Play startet am Cursor. ")
                                                       : juce::String())
             + de ("Beim Abspielen gilt die Position des Hosts, setzt du im Host den Cursor, folgt Drummed.");

    if (auto* r = laneListRowAt (d))
    {
        if (r->header)
            return processor.groupName (r->group) + de (": Klick klappt auf oder zu, Ziehen verschiebt die Gruppe, Doppelklick benennt um");
        const int note = processor.noteForLane (r->lane);
        const int t = processor.target.load();
        const juce::String mapName = targetShort (t);
        if (note < 0)
            return processor.laneName (r->lane) + de (": keine Ausgabe f\xc3\xbcr ") + targetName (t)
                 + (defaultNote (r->lane, t) >= 0 ? juce::String (" (Aus)")
                    : targetVerified (t) ? de (" (diesen Schlag gibt es dort nicht)") : de (" (im ungepr\xc3\xbc" "ften Mapping nicht gefunden)"))
                 + de (". Klick aufs Feld w\xc3\xa4hlt eine Note.");
        if (noteBoxFor (*r).contains (d))
            return de ("Hauptnote von ") + processor.laneName (r->lane) + " (" + mapName + "): " + juce::String (note) + " " + noteName (note, t)
                 + de (". Klick w\xc3\xa4hlt aus ") + juce::String ((int) noteChoices (r->lane, t).size())
                 + de (" Noten im ") + mapName + de ("-Mapping oder Aus.")
                 + (targetVerified (t) ? juce::String() : de (" Mapping ungepr\xc3\xbc" "ft: im Drum-Plugin nachh\xc3\xb6ren."));
        return processor.laneName (r->lane) + de (": Klick spielt die Note ") + juce::String (note)
             + de (" zum Vorh\xc3\xb6ren und w\xc3\xa4hlt die Lane f\xc3\xbcr die Velocity-Lane. Doppelklick benennt um.");
    }
    if (A.showTitle && A.title.contains (d))
        return "Drummed " + juce::String (DRUMMED_VERSION) + " " + middot() + " Build " + DRUMMED_BUILD + " " + middot() + " Made by Housi";
    if (A.tPos.contains (d))
        return de ("Position im Song: Takt . Schlag . Sechzehntel (1 . 1 . 1 = Anfang von Takt 1). Folgt Reaper.")
             + (processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone ? de (" Standalone: ohne Host, Position steht.") : juce::String());
    if (A.tBpm.contains (d))
        return de ("Tempo von Reaper in BPM (Schl\xc3\xa4ge pro Minute)");
    if (A.tSig.contains (d))
        return de ("Taktart von Reaper (z. B. 4/4)");
    if (A.song.contains (d))
        return de ("Kurzhilfe zur Song-Spur unter der Taktleiste");
    if (A.styleBox.contains (d))
        return de ("Velocity Style wie EZdrummer 3 (folgt): Standard global gespeichert, sperrbar");
    if (A.outlier.contains (d))
        return de ("Ausreisser: Noten mit anderem Velocity Style (folgt)");
    if (A.knob.contains (d))
        return de ("Lebendig: kleine Velocity-Streuung nach dem Angleichen (folgt)");
    if (A.phase.contains (d))
        return de ("Phase Pre-Alpha: Funktionen k\xc3\xb6nnen sich \xc3\xa4ndern oder fehlen noch");
    if (A.footerVersion.contains (d))
        return "Drummed " + juce::String (DRUMMED_VERSION) + " " + middot() + " Build " + DRUMMED_BUILD;
    return {};
}

// Grafik-Engine des Fensters setzen (Windows: "Software Renderer" oder "Direct2D"), sobald das Fenster einen Peer hat
void DrummedEditor::applyGraphics()
{
    auto* peer = getPeer();
    if (peer == nullptr || peer == graphicsPeer)
        return;
    graphicsPeer = peer;
    const auto engines = peer->getAvailableRenderingEngines();
    const int want = engines.indexOf (graphicsMode() == 1 ? "Software Renderer" : "Direct2D");
    if (want >= 0 && want != peer->getCurrentRenderingEngine())
        peer->setCurrentRenderingEngine (want);
    if (Diag::enabled())
        Diag::log ("Fenster offen, Grafik: " + engines[peer->getCurrentRenderingEngine()] + " (verfuegbar: " + engines.joinIntoString (", ") + ")");
}

void DrummedEditor::setGraphics (int mode)
{
    setGraphicsMode (mode);
    graphicsPeer = nullptr;                                      // neu anwenden
    applyGraphics();
    repaint();
}

void DrummedEditor::timerCallback()
{
    applyGraphics();
    if (++hostWindowTimer % 5 == 0)
    {
        checkHostWindow();
        PanelWindow::keepAllAbove();
    }
    if (patternDrag.active)                                       // Umschalt gedrueckt oder losgelassen, ohne die Maus zu bewegen
        updatePatternDrag (false);
    // Pattern-Vorschau gestartet, beendet (auch vom Host) oder Host spielt: Symbole in der Liste nachfuehren (Build 96)
    if (const auto pk = processor.patternPreviewKey(); pk != seenPreviewKey || processor.transport.playing.load() != seenPlaying)
    {
        seenPreviewKey = pk;
        seenPlaying = processor.transport.playing.load();
        repaintDesign (A.patternList.expanded (2.0f));
    }
    // Messprotokoll: Timer-Luecke = Message-Thread war blockiert (von Drummed oder vom Host); Audio einmal pro Sekunde
    if (Diag::enabled())
    {
        const double nowMs = Diag::now();
        if (lastTimerMs > 0.0 && nowMs - lastTimerMs > 100.0)
            Diag::log ("Fenster blockiert: " + Diag::ms (nowMs - lastTimerMs) + " ohne Timer (normal 33 ms)");
        lastTimerMs = nowMs;
        if (++diagTicks % 30 == 0 && processor.diagBlocks.load() > 0 && processor.transport.playing.load())
        {
            Diag::log ("Audio: " + juce::String (processor.diagBlocks.exchange (0)) + " Bloecke/s, laengster "
                       + Diag::ms (processor.diagMaxBlockMs.exchange (0.0)) + ", groesster Abstand "
                       + Diag::ms (processor.diagMaxGapMs.exchange (0.0)) + " (Block = " + Diag::ms (processor.diagBlockLenMs.load()) + ")");
        }
    }
    // Mapping-Register geaendert (Fenster Mappings, anderes Drummed): Ziel-Knopf und Hauptnoten neu zeichnen
    if (MappingRegistry::get().getVersion() != seenMappingVersion)
    {
        seenMappingVersion = MappingRegistry::get().getVersion();
        updateTargetButton();
        repaint();
    }

    // Pattern-Bibliothek geaendert (Fenster Patterns, Auswahl gespeichert): Werkzeug und Knopf nachfuehren
    if (PatternLibrary::get().getVersion() != seenPatternLibVersion)
    {
        seenPatternLibVersion = PatternLibrary::get().getVersion();
        if (patternKey.isNotEmpty() && PatternLibrary::get().indexForKey (patternKey) < 0)
            patternKey = {};                                      // geloescht
        updatePatternButton();
        refreshPatternPreview();
    }

    // Noten neu laden, wenn der Host den Zustand gesetzt hat (Projekt geladen)
    if (processor.pattern.getVersion() != seenPatternVersion)
    {
        gridState.notes = processor.pattern.get();
        gridState.selection.clear();
        seenPatternVersion = processor.pattern.getVersion();
        undoManager.clearUndoHistory();
        updateUndoButtons();
    }
    // Aus-Lanes des eigenen Mappings: nur pruefen, wenn sich Mapping, Ziel oder Noten geaendert haben
    {
        const int key = MappingRegistry::get().getVersion() * 31 + processor.target.load() * 7 + processor.pattern.getVersion() * 131;
        if (key != lastMapOffKey)
        {
            lastMapOffKey = key;
            updateMapOffLanes();
        }
    }

    if (processor.song.getVersion() != seenSongVersion)          // Songteile aus dem Projekt geladen
    {
        parts = processor.song.get();
        seenSongVersion = processor.song.getVersion();
        clearPartSelection();
        repaintDesign (A.songLane.expanded (2.0f));
    }
    if (processor.layoutVersion.load() != seenLayoutVersion)
    {
        seenLayoutVersion = processor.layoutVersion.load();
        updateTargetButton();                                    // Projekt geladen: Ziel-Mapping kann anders sein
        updateFoldButton();                                      // Klapp-Zustand aus dem Projekt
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
    const double oldStart = gridState.startPpq, oldPlayhead = gridState.playheadPpq;
    gridState.sigNum = juce::jmax (1, t.sigNum.load());
    gridState.sigDen = juce::jmax (1, t.sigDen.load());
    const bool hostTime = t.known.load() && processor.wrapperType != juce::AudioProcessor::wrapperType_Standalone;
    gridState.playheadPpq = hostTime ? juce::jmax (0.0, t.ppq.load()) : -1.0;

    // Taktkarte und Taktzaehlung wie in Reaper (Build 75/76): Taktartwechsel aus Reaper, Takt-Versatz (Projekteinstellungen
    // Starttakt/Startzeit). Zwei Mal pro Sekunde bei Reaper abfragen. Sonst: eine Taktart vom Host, Zaehlung ab 1
    if (++barOffsetTick >= 15)
    {
        barOffsetTick = 0;
        BarMap map = BarMap::constant (gridState.sigNum, gridState.sigDen);
        int off = hostTime ? barOffset : 0;                       // anderes Projekt aktiv: Versatz behalten (Build 77)
        std::vector<ReaperHost::MeasureSeg> segs;
        if (hostTime && processor.reaperHost.barMap (segs))
        {
            map.segs.clear();
            for (const auto& s : segs)
                map.segs.push_back ({ s.qn, s.bar, s.num, s.den, s.len });
        }
        if (hostTime)
        {
            const int k = map.barIndex (juce::jmax (0.0, gridState.editCursor));
            int m = 0;
            if (processor.reaperHost.measureAt (map.barQn (k) + 0.01, m))
                off = m - (k + 1);
        }
        if (map != gridState.barMap || off != barOffset)
        {
            gridState.barMap = std::move (map);
            barOffset = off;
            gridComp.repaint();
            repaint();
        }
    }
    // Bildlauf: zentriert = Strich bleibt in der Mitte, Bild fuer Bild = taktweise weiterblaettern, aus = Ansicht bleibt stehen
    if (hostTime && t.playing.load() && follow != 2 && ! gridState.marqueeActive)
    {
        const double ph = gridState.playheadPpq, view = gridState.viewPpq();
        if (follow == 0)
            gridState.startPpq = juce::jmax (0.0, ph - view * 0.5);
        else if (ph < gridState.startPpq || ph >= gridState.startPpq + view)
            gridState.startPpq = gridState.barMap.barStart (ph);
    }

    // Cursor: Im Stillstand folgt er dem Host nur, wenn dieser seine Position aendert (z. B. Klick in Reapers Zeitleiste).
    // Sonst bleibt der in Drummed gesetzte Cursor stehen. Beim Abspielen gilt die Abspielposition, der Cursor bleibt (Build 59).
    if (hostTime && ! t.playing.load())
    {
        const double hp = juce::jmax (0.0, t.ppq.load());
        if ((lastHostPpq >= 0.0 && std::abs (hp - lastHostPpq) > 1e-6 && std::abs (hp - gridState.editCursor) > 1e-4)
            || lastHostPpq < 0.0)                               // (Rundung Viertel -> Sekunden -> Viertel nicht als Bewegung werten)
        {
            setEditCursor (hp, false);
            if (! gridState.marqueeActive && (hp < gridState.startPpq || hp >= gridState.startPpq + gridState.viewPpq()))
                gridState.startPpq = gridState.barMap.barStart (hp);   // Ansicht springt zum Cursor (Build 77)
        }
        lastHostPpq = hp;
    }
    else if (! hostTime)
        lastHostPpq = -1.0;

    // Zeitauswahl aus Reaper: aendert sie sich dort, folgt Drummed (nicht waehrend in der Taktleiste gezogen wird), Build 64
    if (! rulerDrag && processor.reaperHost.timeSelAvailable())
    {
        double s = 0.0, e = 0.0;
        if (! processor.reaperHost.getTimeSelection (s, e))
            s = e = 0.0;
        if (std::abs (s - lastHostSelStart) > 1e-6 || std::abs (e - lastHostSelEnd) > 1e-6)
        {
            lastHostSelStart = s;
            lastHostSelEnd = e;
            setTimeSelection (s, e, false);
        }
    }

    // Nur neu zeichnen, was sich bewegt hat (vorher: ganzes Fenster 30x pro Sekunde, Lag in Reaper beim Abspielen)
    if (gridState.startPpq != oldStart || gridState.sigNum != lastSigNum || gridState.sigDen != lastSigDen)
    {
        gridComp.repaint();                                      // Ansicht verschoben: ganzes Grid
        veloComp.repaint();
        repaintDesign (A.ruler.getUnion (A.songLane).expanded (2.0f));
    }
    else if (gridState.playheadPpq != oldPlayhead)
    {
        repaintPlayhead (oldPlayhead);                           // nur die Abspiellinie: alte und neue Lage
        repaintPlayhead (gridState.playheadPpq);
        repaintRulerAt (oldPlayhead);
        repaintRulerAt (gridState.playheadPpq);
    }
    lastSigNum = gridState.sigNum;
    lastSigDen = gridState.sigDen;

    const auto key = transportKey();                             // Displays Position, BPM, Takt
    if (key != lastTransportKey)
    {
        lastTransportKey = key;
        repaintDesign (A.tPos.getUnion (A.tBpm).getUnion (A.tSig).expanded (4.0f));
    }

    for (auto* l : lamps)                                        // Status-Symbole: leuchtend oder umgeschaltet
        l->tick();

    const float sw = currentSweep();                             // gemeinsames Glanzband
    if (sw != lastSweep)
    {
        repaintSweep (lastSweep, sw);
        lastSweep = sw;
    }

}

// Tastatur-Cursor im Grid zeigt sich nur mit Fokus: bei Fokuswechsel neu zeichnen (vorher erledigte das der Timer)
void DrummedEditor::focusGained (FocusChangeType)                  { repaintEditArea(); }
void DrummedEditor::focusLost (FocusChangeType)                    { repaintEditArea(); }
void DrummedEditor::focusOfChildComponentChanged (FocusChangeType) { repaintEditArea(); }

bool DrummedEditor::anyGroupCollapsed() const
{
    for (int g = 0; g < numGroups(); ++g)
        if (processor.layout.collapsed[(size_t) g])
            return true;
    return false;
}

// Alle Gruppen zu- oder aufklappen (nur Ansicht, kein Schritt fuer Rueckgaengig, im Projekt gespeichert wie einzelnes Klappen)
void DrummedEditor::foldAllGroups (bool close)
{
    auto& lay = processor.layout;
    for (int g = 0; g < numGroups(); ++g)
        lay.collapsed[(size_t) g] = close;
    lay.relayout();
    updateFoldButton();
    repaint();
}

void DrummedEditor::updateFoldButton()
{
    if (bFold == nullptr)
        return;
    bFold->setTooltip (anyGroupCollapsed() ? de ("Alle Gruppen aufklappen (Klick auf einen Gruppenkopf klappt nur diese Gruppe)")
                                           : de ("Alle Gruppen zuklappen: jede Gruppe zeigt dann nur ihre Kopfzeile mit allen Noten"));
    bFold->repaint();
}

// ---------- MIDI ziehen (Build 53) ----------
// Noten als Standard-MIDI-Datei (Typ 1, 960 Ticks pro Viertel, Kanal 10) mit Tempo und Taktart von Reaper.
// Gewaehlte Noten, sonst alle. Noten im Ziel-Mapping der Spur; Lanes ohne Ausgabe (Aus) fehlen.
// Auswahl: Datei beginnt beim Takt der ersten Note (Item laesst sich taktgenau ablegen); alles: ab Takt 1.
juce::File DrummedEditor::writeMidiFile (int& count)
{
    count = 0;
    std::vector<Note> notes;
    for (const auto& n : gridState.notes)
        if (gridState.selection.empty() || gridState.isSelected (n))
            notes.push_back (n);
    if (notes.empty())
        return {};

    double offset = 0.0;
    if (! gridState.selection.empty())
    {
        double first = notes.front().ppq;
        for (const auto& n : notes)
            first = juce::jmin (first, n.ppq);
        offset = gridState.barMap.barStart (first);            // Taktkarte (Build 76)
    }

    constexpr int tpq = 960;
    juce::MidiMessageSequence seq;
    auto& t = processor.transport;
    const double bpm = t.bpm.load() > 0.0 ? t.bpm.load() : 120.0;
    auto tempo = juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / bpm));
    tempo.setTimeStamp (0.0);
    seq.addEvent (tempo);
    // Taktart am Anfang und jeder Taktartwechsel danach (Build 76)
    {
        const auto& s0 = gridState.barMap.segAt (offset);
        auto sig = juce::MidiMessage::timeSignatureMetaEvent (s0.num, s0.den);
        sig.setTimeStamp (0.0);
        seq.addEvent (sig);
        for (const auto& s : gridState.barMap.segs)
            if (s.qn > offset + 1e-6)
            {
                auto m = juce::MidiMessage::timeSignatureMetaEvent (s.num, s.den);
                m.setTimeStamp ((s.qn - offset) * tpq);
                seq.addEvent (m);
            }
    }
    auto name = juce::MidiMessage::textMetaEvent (3, "Drummed");
    name.setTimeStamp (0.0);
    seq.addEvent (name);

    const double len = 0.125;                                   // 1/32: Drum-Plugins spielen One-Shots, die Laenge zaehlt nicht
    for (const auto& n : notes)
    {
        const int note = processor.noteForLane (n.lane);
        if (note < 0)
            continue;
        const double on = (n.ppq - offset) * tpq, off = (n.ppq - offset + len) * tpq;
        auto a = juce::MidiMessage::noteOn (outputChannel, note, (juce::uint8) juce::jlimit (1, 127, n.velocity));
        a.setTimeStamp (on);
        auto b = juce::MidiMessage::noteOff (outputChannel, note);
        b.setTimeStamp (off);
        seq.addEvent (a);
        seq.addEvent (b);
        ++count;
    }
    if (count == 0)
        return {};
    seq.updateMatchedPairs();

    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (tpq);
    mf.addTrack (seq);

    // Dokumente\Drummed\MIDI (nicht Temp: Reaper kann die Datei im Projekt referenzieren, sie darf nicht verschwinden)
    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Drummed").getChildFile ("MIDI");
    dir.createDirectory();
    auto file = dir.getNonexistentChildFile ("Drummed " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S"), ".mid", false);
    juce::FileOutputStream out (file);
    if (! out.openedOk() || ! mf.writeTo (out))
        return {};
    out.flush();
    return file;
}

void DrummedEditor::startMidiDrag()
{
    int count = 0;
    const auto file = writeMidiFile (count);
    Diag::log ("MIDI ziehen: " + juce::String (count) + " Noten, " + (file.existsAsFile() ? file.getFullPathName() : juce::String ("keine Datei")));
    if (! file.existsAsFile())
        return;
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, bZiehen);
}

void DrummedEditor::repaintDesign (juce::Rectangle<float> r)
{
    const float s = uiScale();
    repaint (juce::Rectangle<float> (r.getX() * s, r.getY() * s, r.getWidth() * s, r.getHeight() * s)
                 .getSmallestIntegerContainer().expanded (2));
}

void DrummedEditor::repaintEditArea()
{
    repaintDesign (A.lanes.getUnion (A.grid).getUnion (A.velo).getUnion (A.ruler).getUnion (A.songLane).expanded (4.0f));
}

// ---------- Songteile (Pattern-Spur wie in EZD3, Freigabe Housi 06.12.2026, Build 61) ----------
// Bloecke sind Kopien: Noten im Grid gehoeren zum Block, solange sie in seinem Bereich liegen. Noten ohne Block sind erlaubt.

float DrummedEditor::laneXOf (double ppq) const
{
    return A.ruler.getX() + (float) ((ppq - gridState.startPpq) / gridState.viewPpq()) * A.ruler.getWidth();
}

double DrummedEditor::lanePpqAt (float x) const
{
    return gridState.startPpq + (double) ((x - A.ruler.getX()) / juce::jmax (1.0f, A.ruler.getWidth())) * gridState.viewPpq();
}

int DrummedEditor::partAt (float x) const
{
    const double ppq = lanePpqAt (x);
    for (int i = (int) parts.size() - 1; i >= 0; --i)
        if (ppq >= parts[(size_t) i].start && ppq < parts[(size_t) i].end())
            return i;
    return -1;
}

void DrummedEditor::publishParts()
{
    processor.song.set (parts);                                   // sortiert nach Start
    parts = processor.song.get();
    seenSongVersion = processor.song.getVersion();
    repaintDesign (A.songLane.expanded (2.0f));
}

// Bereich freimachen: Noten darin loeschen, Bloecke darin entfernen, angeschnittene kuerzen
void DrummedEditor::clearSongRange (double from, double to)
{
    constexpr double eps = 1e-6;
    auto& n = gridState.notes;
    n.erase (std::remove_if (n.begin(), n.end(), [&] (const Note& x) { return x.ppq >= from - eps && x.ppq < to - eps; }), n.end());
    std::vector<SongPart> kept;
    for (auto p : parts)
    {
        if (p.start >= from - eps && p.end() <= to + eps)
            continue;                                             // ganz drin: weg
        if (p.start < from - eps && p.end() > from + eps)
            p.length = from - p.start;                            // hinten angeschnitten
        else if (p.start < to - eps && p.end() > to + eps)
        {
            p.length = p.end() - to;                              // vorne angeschnitten
            p.start = to;
        }
        kept.push_back (p);
    }
    parts = std::move (kept);
}

// Pattern einsetzen (Build 74, Wunsch Housi 13.12.2026): ab at mit Laenge len (kuerzer als das Pattern = gekuerzt).
// replaced: bestehender Block, der ersetzt wird (seine Noten und er selbst fallen weg). Am Ziel wird ersetzt wie bisher.
void DrummedEditor::insertPattern (const juce::String& key, double at, double len, std::optional<SongPart> replaced)
{
    auto& lib = PatternLibrary::get();
    const int i = lib.indexForKey (key);
    if (i < 0)
        return;
    const auto& pat = lib.at (i);
    const auto before = takeSnapshot();
    constexpr double eps = 1e-6;
    if (replaced.has_value())
    {
        const auto r = *replaced;
        auto& n = gridState.notes;
        n.erase (std::remove_if (n.begin(), n.end(), [&] (const Note& x) { return x.ppq >= r.start - eps && x.ppq < r.end() - eps; }), n.end());
        parts.erase (std::remove (parts.begin(), parts.end(), r), parts.end());
    }
    SongPart p;
    p.start = juce::jmax (0.0, at);
    p.patternLen = juce::jmax (0.25, pat.lengthPpq);
    p.length = juce::jlimit (0.25, p.patternLen, len);
    p.name = pat.name;
    p.patternKey = key;
    clearSongRange (p.start, p.end());
    for (const auto& n : pat.toNotes (p.start))
        if (n.ppq < p.end() - eps)
            gridState.notes.push_back (n);
    sortNotes (gridState.notes);
    parts.push_back (p);
    gridState.selection.clear();
    publishNotes();
    publishParts();
    selectParts ({ p });
    addProjectPattern (key);
    commitSnapshot (before);
    repaintEditArea();
}

// Gewaehltes Pattern (Liste rechts) in die Song-Spur setzen. Reicht es in den naechsten Block hinein: Nachfrage
// Kuerzen / Ueberschreiben / Abbrechen. replaced: Block, der ersetzt wird (nach Nachfrage beim Klick auf einen Block)
void DrummedEditor::placePattern (double at, std::optional<SongPart> replaced)
{
    auto& lib = PatternLibrary::get();
    const int i = patternKey.isNotEmpty() ? lib.indexForKey (patternKey) : -1;
    if (i < 0)
        return;
    const auto key = patternKey;
    const auto& pat = lib.at (i);
    const double len = juce::jmax (0.25, pat.lengthPpq);
    constexpr double eps = 1e-6;
    const SongPart* next = nullptr;
    for (const auto& q : parts)
        if (! (replaced.has_value() && q == *replaced) && q.start > at + eps && q.start < at + len - eps
            && (next == nullptr || q.start < next->start))
            next = &q;
    if (next == nullptr)
    {
        const double to = juce::jmax (at + len, replaced.has_value() ? replaced->end() : 0.0);
        const int count = (int) std::count_if (gridState.notes.begin(), gridState.notes.end(), [&] (const Note& n) { return n.ppq >= at - eps && n.ppq < to - eps; });
        confirmReplace (count, replaced.has_value() ? de ("Der Block \xe2\x80\x9e") + replaced->name + de ("\xe2\x80\x9c f\xc3\xa4llt weg.")
                                                    : de ("In der Song-Spur gilt das f\xc3\xbcr alle Instrumente im Bereich."),
                        [this, key, at, len, replaced] { insertPattern (key, at, len, replaced); });
        return;
    }
    const double room = next->start - at;
    const int nextBar = gridState.barMap.barIndex (next->start + 1e-6) + 1 + barOffset;
    auto opts = juce::MessageBoxOptions()
                    .withIconType (juce::MessageBoxIconType::QuestionIcon)
                    .withTitle ("Pattern einsetzen")
                    .withMessage (de ("\xe2\x80\x9e") + pat.name + de ("\xe2\x80\x9c reicht in das Pattern \xe2\x80\x9e") + next->name
                                  + de ("\xe2\x80\x9c hinein (ab Takt ") + juce::String (nextBar) + de (").\n\nK\xc3\xbcrzen: endet vor \xe2\x80\x9e")
                                  + next->name + de ("\xe2\x80\x9c.\n\xc3\x9c" "berschreiben: \xe2\x80\x9e") + next->name
                                  + de ("\xe2\x80\x9c wird vorne gek\xc3\xbcrzt oder ersetzt.\n\nNoten im Bereich davor werden in beiden F\xc3\xa4llen ersetzt."))
                    .withButton (de ("K\xc3\xbcrzen"))
                    .withButton (de ("\xc3\x9c" "berschreiben"))
                    .withButton ("Abbrechen")
                    .withAssociatedComponent (this);
    juce::AlertWindow::showAsync (opts, [safe = juce::Component::SafePointer<DrummedEditor> (this), key, at, len, room, replaced] (int result)
    {
        if (safe == nullptr || result == 0)
            return;                                                   // 1 = Kuerzen, 2 = Ueberschreiben, 0 = Abbrechen
        safe->insertPattern (key, at, result == 1 ? room : len, replaced);
    });
}

void DrummedEditor::clearPartSelection()
{
    selParts.clear();
    partAnchor = -1;
}

// Nach einer Aenderung (parts neu sortiert) die gewuenschten Bloecke wieder waehlen
void DrummedEditor::selectParts (const std::vector<SongPart>& wanted)
{
    selParts.clear();
    for (const auto& w : wanted)
        for (int k = 0; k < (int) parts.size(); ++k)
            if (parts[(size_t) k] == w)
                selParts.insert (k);
    partAnchor = selParts.empty() ? -1 : *selParts.begin();
}

// Verschieben oder kopieren (Strg) aller gewaehlten Bloecke um delta: Noten wandern mit, am Ziel wird ersetzt (Build 67)
void DrummedEditor::moveParts (std::set<int> idx, double delta, bool copy)
{
    std::vector<SongPart> src;
    for (int i : idx)
        if (i >= 0 && i < (int) parts.size())
            src.push_back (parts[(size_t) i]);
    if (src.empty())
        return;
    double minStart = src.front().start;
    for (const auto& p : src)
        minStart = juce::jmin (minStart, p.start);
    delta = juce::jmax (delta, -minStart);                          // nicht vor Takt 1
    if (std::abs (delta) < 1e-9)
        return;
    const auto before = takeSnapshot();
    constexpr double eps = 1e-6;
    auto inPart = [eps] (const SongPart& p, double t) { return t >= p.start - eps && t < p.end() - eps; };

    std::vector<Note> moved;
    for (const auto& n : gridState.notes)
        for (const auto& p : src)
            if (inPart (p, n.ppq))
            {
                moved.push_back ({ n.lane, n.ppq + delta, n.velocity });
                break;
            }
    if (! copy)
    {
        auto& n = gridState.notes;
        n.erase (std::remove_if (n.begin(), n.end(), [&] (const Note& x)
                 {
                     for (const auto& p : src)
                         if (inPart (p, x.ppq))
                             return true;
                     return false;
                 }), n.end());
        parts.erase (std::remove_if (parts.begin(), parts.end(), [&] (const SongPart& p)
                     { return std::find (src.begin(), src.end(), p) != src.end(); }), parts.end());
    }
    std::vector<SongPart> dst;
    for (auto q : src)
    {
        q.start += delta;
        dst.push_back (q);
    }
    for (const auto& q : dst)                                       // erst alle Ziele freimachen, dann einsetzen
        clearSongRange (q.start, q.end());
    for (const auto& n : moved)
        gridState.notes.push_back (n);
    sortNotes (gridState.notes);
    for (const auto& q : dst)
        parts.push_back (q);
    gridState.selection.clear();
    publishNotes();
    publishParts();
    selectParts (dst);
    commitSnapshot (before);
    repaintEditArea();
}

// Laenge aendern: kuerzer loescht die Noten dahinter, laenger wiederholt den ersten Durchgang des Blocks (Pattern-Laenge)
void DrummedEditor::resizePart (int idx, double newLen)
{
    if (idx < 0 || idx >= (int) parts.size())
        return;
    auto p = parts[(size_t) idx];
    if (std::abs (newLen - p.length) < 1e-9 || newLen <= 0.0)
        return;
    const auto before = takeSnapshot();
    constexpr double eps = 1e-6;
    const double loopLen = juce::jlimit (0.25, p.length, p.patternLen);
    std::vector<Note> loop;                                       // erster Durchgang, Zeit ab Blockanfang
    for (const auto& n : gridState.notes)
        if (n.ppq >= p.start - eps && n.ppq < p.start + loopLen - eps)
            loop.push_back ({ n.lane, n.ppq - p.start, n.velocity });

    parts.erase (parts.begin() + idx);
    const double oldEnd = p.end(), newEnd = p.start + newLen;
    if (newEnd < oldEnd)
    {
        auto& n = gridState.notes;
        n.erase (std::remove_if (n.begin(), n.end(), [&] (const Note& x) { return x.ppq >= newEnd - eps && x.ppq < oldEnd - eps; }), n.end());
    }
    else
    {
        clearSongRange (oldEnd, newEnd);
        for (double off = 0.0; p.start + off < newEnd - eps; off += loopLen)
            for (const auto& n : loop)
            {
                const double at = p.start + off + n.ppq;
                if (at >= oldEnd - eps && at < newEnd - eps)
                    gridState.notes.push_back ({ n.lane, at, n.velocity });
            }
        sortNotes (gridState.notes);
    }
    p.length = newLen;
    parts.push_back (p);
    gridState.selection.clear();
    publishNotes();
    publishParts();
    selectParts ({ p });
    commitSnapshot (before);
    repaintEditArea();
}

void DrummedEditor::deleteParts (std::set<int> idx)
{
    std::vector<SongPart> src;
    for (int i : idx)
        if (i >= 0 && i < (int) parts.size())
            src.push_back (parts[(size_t) i]);
    if (src.empty())
        return;
    const auto before = takeSnapshot();
    constexpr double eps = 1e-6;
    auto& n = gridState.notes;
    n.erase (std::remove_if (n.begin(), n.end(), [&] (const Note& x)
             {
                 for (const auto& p : src)
                     if (x.ppq >= p.start - eps && x.ppq < p.end() - eps)
                         return true;
                 return false;
             }), n.end());
    parts.erase (std::remove_if (parts.begin(), parts.end(), [&] (const SongPart& p)
                 { return std::find (src.begin(), src.end(), p) != src.end(); }), parts.end());
    clearPartSelection();
    gridState.selection.clear();
    publishNotes();
    publishParts();
    commitSnapshot (before);
    repaintEditArea();
}


void DrummedEditor::showPartMenu (int idx)
{
    // Menue gilt fuer alle gewaehlten Bloecke (Build 67); Umbenennen nur fuer den angeklickten
    const auto sel = selParts.count (idx) > 0 ? selParts : std::set<int> { idx };
    double first = parts[(size_t) *sel.begin()].start, last = 0.0;
    for (int i : sel)
    {
        first = juce::jmin (first, parts[(size_t) i].start);
        last = juce::jmax (last, parts[(size_t) i].end());
    }
    const int count = (int) sel.size();
    std::vector<ButtonPopup::Item> items;
    if (count == 1)
        items.push_back ({ "Umbenennen", colInfo, [this, idx] { startPartRename (idx); }, false, {}, true, false, de ("Name dieses Blocks \xc3\xa4ndern") });
    items.push_back ({ count == 1 ? juce::String ("Kopie dahinter") : "Kopie dahinter (" + juce::String (count) + ")", colPinsel,
                       [this, sel, first, last] { moveParts (sel, last - first, true); }, false, {}, true, false,
                       de ("Kopiert mit allen Noten direkt dahinter. Was dort steht, wird ersetzt.") });
    items.push_back ({ count == 1 ? de ("L\xc3\xb6schen (mit Noten)") : de ("L\xc3\xb6schen (") + juce::String (count) + ", mit Noten)", colPinsel,
                       [this, sel] { deleteParts (sel); }, false, {}, true, false, de ("L\xc3\xb6scht mit allen Noten darin. Strg+Z holt es zur\xc3\xbc" "ck.") });
    const auto& p = parts[(size_t) idx];
    showPopup (count == 1 ? p.name : juce::String (count) + " Patterns", std::move (items), 1, 180.0f, 28.0f,
               { juce::jmax (A.songLane.getX(), laneXOf (p.start)), A.songLane.getY(), 40.0f, A.songLane.getHeight() });
}

void DrummedEditor::startPartRename (int idx)
{
    if (idx < 0 || idx >= (int) parts.size())
        return;
    renameLane = renameGroup = -1;
    renamePart = idx;
    const auto& p = parts[(size_t) idx];
    const float x1 = juce::jmax (A.songLane.getX(), laneXOf (p.start));
    const float x2 = juce::jmin (A.songLane.getRight(), laneXOf (p.end()));
    nameEditor.setFont (interFont (11.0f * uiScale(), true));
    nameEditor.setBounds (scaledInt ({ x1, A.songLane.getY() + 1.0f, juce::jmax (90.0f, x2 - x1), A.songLane.getHeight() - 2.0f }));
    nameEditor.setText (p.name, false);
    nameEditor.setVisible (true);
    nameEditor.grabKeyboardFocus();
    nameEditor.selectAll();
}

void DrummedEditor::songLaneMouseDown (const juce::MouseEvent& e, juce::Point<float> d)
{
    const int idx = partAt (d.x);
    if (e.mods.isPopupMenu())
    {
        if (idx >= 0)
        {
            if (selParts.count (idx) == 0)
            {
                selParts = { idx };
                partAnchor = idx;
            }
            repaintDesign (A.songLane.expanded (2.0f));
            showPartMenu (idx);
        }                                                          // leer: kein Menu mehr (Housi 13.12.2026)
        return;
    }
    if (idx >= 0)
    {
        // Strg + Klick: Block dazu oder weg (beim Loslassen, damit Strg + Ziehen weiter kopiert);
        // Shift + Klick: alle Bloecke vom letzten bis zu diesem; Klick: nur dieser (Build 67)
        const bool ctrl = e.mods.isCtrlDown() || e.mods.isCommandDown();
        partToggleOnUp = partSingleOnUp = false;

        if (e.mods.isShiftDown())
        {
            const int a = partAnchor >= 0 && partAnchor < (int) parts.size() ? partAnchor : idx;
            if (! ctrl)
                selParts.clear();
            for (int k = juce::jmin (a, idx); k <= juce::jmax (a, idx); ++k)
                selParts.insert (k);
        }
        else if (ctrl)
        {
            if (selParts.count (idx) == 0)
            {
                selParts.insert (idx);
                partAnchor = idx;
            }
            else
                partToggleOnUp = true;
        }
        else if (selParts.count (idx) == 0)
        {
            selParts = { idx };
            partAnchor = idx;
        }
        else
            partSingleOnUp = true;                                 // gewaehlt: Ziehen bewegt alle, Klick waehlt nur diesen
        dragPart = idx;
        const auto& p = parts[(size_t) idx];
        partDrag = d.x > laneXOf (p.end()) - 7.0f ? PartDrag::resize : PartDrag::move;
        partPressX = d.x;
        partPressPpq = lanePpqAt (d.x);
        ghostStart = p.start;
        ghostLen = p.length;
        partDragged = false;
    }
    else
        clearPartSelection();                                      // eingesetzt wird durch Ziehen aus der Liste (Build 96)
    repaintDesign (A.songLane.expanded (2.0f));
}

void DrummedEditor::songLaneMouseDrag (const juce::MouseEvent&, juce::Point<float> d)
{
    if (dragPart < 0 || dragPart >= (int) parts.size())
        return;
    if (std::abs (d.x - partPressX) > 3.0f)
        partDragged = true;
    if (! partDragged)
        return;
    const auto& p = parts[(size_t) dragPart];
    const auto& bm = gridState.barMap;                              // Taktkarte (Build 76: Taktartwechsel)
    if (partDrag == PartDrag::move)
    {
        double minStart = p.start;                                  // alle gewaehlten zusammen: keiner vor Takt 1
        for (int i : selParts)
            if (i >= 0 && i < (int) parts.size())
                minStart = juce::jmin (minStart, parts[(size_t) i].start);
        const double press = bm.snapToBar (partPressPpq), now = bm.snapToBar (juce::jmax (0.0, lanePpqAt (d.x)));
        const int nb = bm.barIndex (now + 1e-6) - bm.barIndex (press + 1e-6);
        ghostStart = p.start + juce::jmax (-minStart, bm.addBars (p.start, nb) - p.start);
    }
    else
        ghostLen = juce::jmax (bm.barLen (p.start), bm.snapToBar (lanePpqAt (d.x)) - p.start);
    repaintDesign (A.songLane.expanded (2.0f));
}

void DrummedEditor::songLaneMouseUp (const juce::MouseEvent& e)
{
    const auto drag = partDrag;
    partDrag = PartDrag::none;
    if (! partDragged)
    {
        if (dragPart >= 0 && partToggleOnUp)
        {
            selParts.erase (dragPart);
            if (partAnchor == dragPart)
                partAnchor = selParts.empty() ? -1 : *selParts.begin();
        }
        else if (dragPart >= 0 && partSingleOnUp)
        {
            selParts = { dragPart };
            partAnchor = dragPart;
        }
        partToggleOnUp = partSingleOnUp = false;
        dragPart = -1;
        repaintDesign (A.songLane.expanded (2.0f));
        return;
    }
    partDragged = false;
    partToggleOnUp = partSingleOnUp = false;
    if (drag == PartDrag::move && dragPart >= 0 && dragPart < (int) parts.size())
    {
        selParts.insert (dragPart);
        moveParts (selParts, ghostStart - parts[(size_t) dragPart].start, e.mods.isCtrlDown() || e.mods.isCommandDown());
    }
    else if (drag == PartDrag::resize)
        resizePart (dragPart, ghostLen);
    dragPart = -1;
    repaintDesign (A.songLane.expanded (2.0f));
}

// Song-Spur zeichnen: Bloecke mit Farbe nach Name (gleicher Name = gleiche Farbe), Wiederholungen als feine Striche
void DrummedEditor::drawSongLane (juce::Graphics& g)
{
    label (g, { 22.0f, A.songLane.getY() + 4.0f, lanesW - 10.0f, 13.0f }, "Patterns");
    const auto R = A.songLane;
    drawScreen (g, R, 5.0f);
    juce::Graphics::ScopedSaveState st (g);
    g.reduceClipRegion (R.toNearestInt());

    static const juce::uint32 palette[] = { 0xffe8b030, 0xff2fb5c8, 0xffff7a3d, 0xff8a7dff, 0xff5fd07a, 0xffff5a8a };
    auto colourFor = [] (const juce::String& name)
    {
        return juce::Colour (palette[(size_t) ((juce::uint32) name.toLowerCase().hashCode() % 6u)]);
    };

    if (parts.empty())
    {
        g.setColour (mutedCol);
        g.setFont (interFont (10.5f));
        g.drawText (de ("Pattern rechts aus der Liste hierher oder ins Grid ziehen"), R.reduced (8.0f, 0.0f), juce::Justification::centredLeft, false);
    }

    for (int i = 0; i < (int) parts.size(); ++i)
    {
        const auto& p = parts[(size_t) i];
        const float x1 = laneXOf (p.start), x2 = laneXOf (p.end());
        if (x2 < R.getX() || x1 > R.getRight())
            continue;
        const auto c = colourFor (p.name);
        const auto r = juce::Rectangle<float> (x1 + 1.0f, R.getY() + 2.0f, juce::jmax (3.0f, x2 - x1 - 2.0f), R.getHeight() - 4.0f);
        g.setColour (c.withAlpha (0.30f));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (c.withAlpha (0.9f));
        g.fillRoundedRectangle (r.withHeight (3.0f), 1.5f);
        if (p.patternLen > 0.0 && p.length > p.patternLen + 1e-6)          // Wiederholungen
            for (double q = p.start + p.patternLen; q < p.end() - 1e-6; q += p.patternLen)
            {
                g.setColour (c.withAlpha (0.45f));
                g.fillRect (laneXOf (q), r.getY() + 5.0f, 1.0f, r.getHeight() - 7.0f);
            }
        g.setColour (textCol);
        g.setFont (interFont (10.0f, true));
        g.drawText (p.name, r.reduced (5.0f, 0.0f).withTrimmedTop (2.0f), juce::Justification::centredLeft, true);
        const bool sel = selParts.count (i) > 0;
        g.setColour (sel ? juce::Colours::white : c.withAlpha (0.8f));
        g.drawRoundedRectangle (r, 3.0f, sel ? 1.6f : 1.0f);
    }

    // Vorschau beim Ziehen (beim Verschieben fuer alle gewaehlten Bloecke, sonst fuer das Pattern aus der Liste)
    auto ghost = [&] (double s, double len)
    {
        const float x1 = laneXOf (s), x2 = laneXOf (s + len);
        g.setColour (accent.withAlpha (0.18f));
        g.fillRoundedRectangle (x1 + 1.0f, R.getY() + 1.0f, x2 - x1 - 2.0f, R.getHeight() - 2.0f, 3.0f);
        g.setColour (accent);
        g.drawRoundedRectangle (x1 + 1.0f, R.getY() + 1.0f, x2 - x1 - 2.0f, R.getHeight() - 2.0f, 3.0f, 1.5f);
    };
    if (patternDrag.active && gridState.ghost.active && patternDrag.makesPart)
        ghost (gridState.ghost.start, patternDrag.length);
    if (partDrag != PartDrag::none && partDragged && dragPart >= 0 && dragPart < (int) parts.size())
    {
        if (partDrag == PartDrag::move)
        {
            const double delta = ghostStart - parts[(size_t) dragPart].start;
            auto all = selParts;
            all.insert (dragPart);
            for (int i : all)
                if (i >= 0 && i < (int) parts.size())
                    ghost (parts[(size_t) i].start + delta, parts[(size_t) i].length);
        }
        else
            ghost (ghostStart, ghostLen);
    }

    // Cursor und Abspielposition
    const double view = gridState.viewPpq();
    if (gridState.editCursor >= gridState.startPpq && gridState.editCursor <= gridState.startPpq + view)
    {
        g.setColour (accent.withAlpha (0.7f));
        g.fillRect (laneXOf (gridState.editCursor) - 0.5f, R.getY(), 1.0f, R.getHeight());
    }
    if (gridState.playheadPpq >= gridState.startPpq && gridState.playheadPpq <= gridState.startPpq + view)
    {
        g.setColour (accent);
        g.fillRect (laneXOf (gridState.playheadPpq) - 1.0f, R.getY(), 2.0f, R.getHeight());
    }
}

void DrummedEditor::repaintRulerAt (double ppq)
{
    const double view = gridState.viewPpq();
    if (ppq < gridState.startPpq - 1e-9 || ppq > gridState.startPpq + view + 1e-9)
        return;
    const float x = A.ruler.getX() + (float) ((ppq - gridState.startPpq) / view) * A.ruler.getWidth();
    repaintDesign ({ x - 8.0f, A.ruler.getY() - 2.0f, 16.0f, A.songLane.getBottom() - A.ruler.getY() + 4.0f });   // Leiste und Song-Spur
}

// Cursor setzen (Taktleiste oder Host). toHost: in Reaper auch dessen Bearbeitungs-Cursor, damit Play dort startet
void DrummedEditor::setEditCursor (double ppq, bool toHost)
{
    ppq = juce::jmax (0.0, ppq);
    const double old = gridState.editCursor;
    if (std::abs (ppq - old) < 1e-9 && ! toHost)
        return;
    gridState.editCursor = ppq;
    gridState.cursorPpq = ppq;                                   // Tastatur-Cursor (Einfuegen) springt mit
    if (toHost)
        processor.reaperHost.setCursor (ppq);
    repaintRulerAt (old);
    repaintRulerAt (ppq);
    repaintPlayhead (old);
    repaintPlayhead (ppq);
}

double DrummedEditor::rulerPpqAt (float x, bool free) const
{
    const float rel = juce::jlimit (0.0f, 1.0f, (x - A.ruler.getX()) / juce::jmax (1.0f, A.ruler.getWidth()));
    double ppq = gridState.startPpq + (double) rel * gridState.viewPpq();
    if (! free)
        ppq = std::round (ppq / gridState.rasterPpq()) * gridState.rasterPpq();
    return juce::jmax (0.0, ppq);
}

// Zeitauswahl setzen (Build 64). In Reaper ist sie meist mit den Loop-Punkten verknuepft: Loop spielt dann diesen Bereich.
void DrummedEditor::setTimeSelection (double from, double to, bool toHost)
{
    if (to <= from + 1e-9)
        from = to = 0.0;
    const bool changed = std::abs (from - gridState.selStart) > 1e-9 || std::abs (to - gridState.selEnd) > 1e-9;
    gridState.selStart = from;
    gridState.selEnd = to;
    if (toHost && processor.reaperHost.timeSelAvailable())
    {
        processor.reaperHost.setTimeSelection (from, to);
        double s = 0.0, e = 0.0;                                 // so gelesen, wie Reaper sie jetzt meldet: kein Echo im Timer
        if (processor.reaperHost.getTimeSelection (s, e)) { lastHostSelStart = s; lastHostSelEnd = e; }
        else                                              { lastHostSelStart = lastHostSelEnd = 0.0; }
    }
    if (changed)
    {
        repaintDesign (A.ruler.getUnion (A.songLane).expanded (2.0f));
        gridComp.repaint();
    }
}

// Taktleiste: Taktnummern, Schlagstriche, Cursor (Dreieck + Linie) und Abspielposition
void DrummedEditor::drawRuler (juce::Graphics& g)
{
    const auto R = A.ruler;
    drawScreen (g, R, 5.0f);
    const double view = gridState.viewPpq();
    auto xOf = [&] (double p) { return R.getX() + (float) ((p - gridState.startPpq) / view) * R.getWidth(); };
    const auto& bm = gridState.barMap;

    juce::Graphics::ScopedSaveState st (g);
    g.reduceClipRegion (R.toNearestInt());
    // Takt fuer Takt nach der Taktkarte (Build 76): Taktstrich mit Nummer wie in Reaper, Schlagstriche nach der Taktart des Takts.
    // Neue Taktart: steht klein hinter der Nummer
    for (int b = bm.barIndex (gridState.startPpq); bm.barQn (b) <= gridState.startPpq + view + 1e-9; ++b)
    {
        const double q = bm.barQn (b), e = bm.barQn (b + 1);
        const auto& s = bm.segOfBar (b);
        const double beat = 4.0 / (double) s.den;
        if ((beat / view) * R.getWidth() >= 8.0)
            for (double p = q + beat; p < e - 1e-6; p += beat)
            {
                g.setColour (juce::Colours::white.withAlpha (0.15f));
                g.fillRect (xOf (p), R.getBottom() - 5.0f, 1.0f, 5.0f);
            }
        const float x = xOf (q);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.fillRect (x, R.getY() + 3.0f, 1.0f, R.getHeight() - 3.0f);
        juce::String label (b + 1 + barOffset);
        if (s.bar == b && (b > 0 || bm.segs.size() > 1))
            label << "  " << s.num << "/" << s.den;
        g.setColour (dimCol);
        g.setFont (interFont (9.5f, true));
        g.drawText (label, juce::Rectangle<float> (x + 4.0f, R.getY() + 2.0f, 60.0f, 12.0f), juce::Justification::centredLeft, false);
    }

    if (gridState.hasTimeSel())                                  // Zeitauswahl (Build 64)
    {
        const float x1 = xOf (gridState.selStart), x2 = xOf (gridState.selEnd);
        g.setColour (juce::Colours::white.withAlpha (0.16f));
        g.fillRect (x1, R.getY() + 1.0f, x2 - x1, R.getHeight() - 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.6f));
        g.fillRect (x1, R.getY() + 1.0f, 1.0f, R.getHeight() - 2.0f);
        g.fillRect (x2 - 1.0f, R.getY() + 1.0f, 1.0f, R.getHeight() - 2.0f);
    }
    if (gridState.playheadPpq >= gridState.startPpq && gridState.playheadPpq <= gridState.startPpq + view)
    {
        g.setColour (accent.withAlpha (0.5f));
        g.fillRect (xOf (gridState.playheadPpq) - 1.0f, R.getY(), 2.0f, R.getHeight());
    }
    if (gridState.editCursor >= gridState.startPpq && gridState.editCursor <= gridState.startPpq + view)
    {
        const float x = xOf (gridState.editCursor);
        juce::Path tri;
        tri.addTriangle (x - 6.0f, R.getY() + 2.0f, x + 6.0f, R.getY() + 2.0f, x, R.getY() + 10.0f);
        g.setColour (accent);
        g.fillPath (tri);
        g.fillRect (x - 0.5f, R.getY() + 2.0f, 1.0f, R.getHeight() - 2.0f);
    }
}

// Glanzband: schraeges Band (Breite glossBandW, Steigung glossSlope, Lage sweep auf Hoehe 0) in Streifen zerlegt,
// damit nicht das ganze umschliessende Rechteck neu gezeichnet wird
void DrummedEditor::repaintSweep (float from, float to)
{
    const float bw = Drummed::glossBandW, sl = Drummed::glossSlope, W = designWidth();
    auto band = [&] (float a, float b)
    {
        const float lo = juce::jmin (a, b), hi = juce::jmax (a, b);
        constexpr int slabs = 10;
        const float h = baseH / (float) slabs;
        for (int i = 0; i < slabs; ++i)
        {
            const float y0 = h * (float) i, y1 = y0 + h;
            const float x0 = lo - sl * y1 - 3.0f, x1 = hi - sl * y0 + bw + 3.0f;
            if (x1 < 0.0f || x0 > W)
                continue;
            repaintDesign ({ x0, y0, x1 - x0, h });
        }
    };
    if (std::abs (to - from) < 60.0f)
        band (from, to);
    else
    {
        band (from, from);                                       // Sprung (neuer Durchgang): beide Lagen einzeln
        band (to, to);
    }
}

void DrummedEditor::repaintPlayhead (double ppq)
{
    const double view = gridState.viewPpq();
    if (ppq < gridState.startPpq || ppq > gridState.startPpq + view)
        return;
    const float s = gridState.scale;
    const float x = (float) ((ppq - gridState.startPpq) / view) * (float) gridComp.getWidth();
    gridComp.repaint (juce::Rectangle<float> (x - 6.0f * s - 2.0f, 0.0f, 12.0f * s + 4.0f, (float) gridComp.getHeight())
                          .getSmallestIntegerContainer());
}

juce::String DrummedEditor::transportKey() const
{
    auto& t = processor.transport;
    if (! t.known.load())
        return "-";
    const auto& bm = gridState.barMap;                             // wie das Display Position (Taktkarte, Build 76)
    const double ppq = juce::jmax (0.0, t.ppq.load()), beatLen = bm.beatLen (ppq), inBar = ppq - bm.barStart (ppq);
    return juce::String (bm.barIndex (ppq) + barOffset) + "|"
         + juce::String ((int) std::floor (inBar / beatLen)) + "|" + juce::String ((int) std::floor (std::fmod (inBar, beatLen) / 0.25)) + "|"
         + juce::String (t.bpm.load(), 1) + "|" + juce::String (bm.segAt (ppq).num) + "/" + juce::String (bm.segAt (ppq).den);
}

juce::Rectangle<int> DrummedEditor::scaledInt (juce::Rectangle<float> r) const
{
    const float s = uiScale();
    const int x = juce::roundToInt (r.getX() * s), y = juce::roundToInt (r.getY() * s);
    return { x, y, juce::roundToInt (r.getRight() * s) - x, juce::roundToInt (r.getBottom() * s) - y };
}

// Knopf anlegen; Info beim Darueberfahren. active = false: Knopf ist noch Platzhalter (Hinweis in der Info).
Drummed::DisplayButton& DrummedEditor::makeButton (const juce::String& text, juce::Colour glow, const juce::String& tip, bool active)
{
    auto* b = buttons.add (new DisplayButton (text, glow));
    b->setTooltip (active ? tip : tip + " " + middot() + " " + noFunction());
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

void DrummedEditor::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (wheel.deltaY == 0.0f)
        return;

    // Ueber der Pattern-Liste rechts: scrollen (Build 74)
    if (A.patternList.contains (e.position / uiScale()) && ! (e.mods.isCtrlDown() || e.mods.isCommandDown()))
    {
        patternListScroll -= wheel.deltaY * 80.0f;
        repaintDesign (A.patternList.expanded (2.0f));
        return;
    }

    // Ueber der Taktleiste und der Song-Spur: wie im Grid (scrollen, Strg = Grid-Zoom)
    if (A.ruler.getUnion (A.songLane).contains (e.position / uiScale()))
    {
        gridState.wheel (e, wheel, juce::jlimit (0.0f, 1.0f, (e.position.x / uiScale() - A.ruler.getX()) / juce::jmax (1.0f, A.ruler.getWidth())));
        return;
    }

    // Ueber der Lane-Liste mit Strg oder Alt: Hoehen-Zoom der Lanes (Build 68)
    if (A.lanes.contains (e.position / uiScale()) && (e.mods.isCtrlDown() || e.mods.isCommandDown() || e.mods.isAltDown()))
    {
        processor.layout.zoomHeight (wheel.deltaY > 0.0f ? 1.15f : 1.0f / 1.15f, e.position.y / uiScale() - A.lanes.getY());
        repaint();
        return;
    }

    // Ueber der Lane-Liste: Lanes senkrecht scrollen, wenn nicht alle Platz haben
    if (A.lanes.contains (e.position / uiScale()) && processor.layout.maxScroll() > 0.0f)
    {
        processor.layout.scrollBy (-wheel.deltaY * 80.0f);
        repaint();
    }
}

void DrummedEditor::resized()
{
    const float W = designWidth();

    // Spalten: Lanes links (Breite mit der Maus verschiebbar, 110 bis 320), Grid flexibel, rechte Spalte (124, Wunsch Housi)
    A.rightW = 124.0f;
    A.rightX = W - 16.0f - A.rightW;
    lanesW = juce::jlimit (110.0f, juce::jmax (110.0f, A.rightX - 14.0f - 16.0f - 8.0f - 200.0f), lanesW);   // Grid mind. 200 breit
    const float gx = 16.0f + lanesW + 8.0f, gw = A.rightX - 14.0f - gx;

    // Kopfzeile. Bei schmalem Fenster entfaellt der Titel, damit der Transport Platz hat.
    A.showTitle = W >= 1000.0f;
    A.title = { 24.0f, 16.0f, 172.0f, 40.0f };
    // Kopfzeile rechts (Wunsch Housi 06.12.2026): Mapping, ? und Menue auf einer Zeile, gleich hoch, ohne Beschriftungen
    A.viewX = W - 16.0f - 30.0f - 6.0f - 30.0f - 8.0f - 150.0f - 8.0f - 112.0f;
    const float tx = A.showTitle ? 210.0f : 24.0f;
    A.transport = { tx, 16.0f, juce::jmax (150.0f, A.viewX - 16.0f - tx), 40.0f };
    {
        // Drei Displays (Wunsch Housi 29.11.2026), je so breit wie der laengste Wert braucht (Wunsch Housi 06.12.2026)
        auto need = [] (const char* widest) { return juce::GlyphArrangement::getStringWidth (displayFont (17.0f), widest) + 26.0f; };
        auto t = A.transport;
        A.tPos = t.removeFromLeft (need ("888 . 8 . 8"));
        t.removeFromLeft (8.0f);
        A.tBpm = t.removeFromLeft (need ("888.8"));
        t.removeFromLeft (8.0f);
        A.tSig = t.removeFromLeft (juce::jmax (64.0f, need ("16/16")));
    }

    const float vx = A.viewX;


    zielAnchor = { vx + 120.0f, 26.0f, 150.0f, 30.0f };
    place (*bZiel, zielAnchor);
    place (*bTipps, { W - 16.0f - 30.0f - 6.0f - 30.0f, 26.0f, 30.0f, 30.0f });
    menuAnchor = { W - 16.0f - 30.0f, 26.0f, 30.0f, 30.0f };
    place (*bMenu, menuAnchor);

    // Eine offene Knopf-Tafel passt nicht mehr zur neuen Groesse: schliessen
    popup.reset();

    // Song-Track, rechts davon runde Knoepfe (Bearbeiten, Waehlen, Bildlauf), Raster und +
    const float right = gx + gw;
    place (*bPlus, { right - 30.0f, 66.0f, 30.0f, 30.0f });
    rasterAnchor = { right - 30.0f - 8.0f - 64.0f, 66.0f, 64.0f, 30.0f };
    place (*bRaster, rasterAnchor);
    followAnchor = { rasterAnchor.getX() - 10.0f - 30.0f, 66.0f, 30.0f, 30.0f };
    place (*bFollow, followAnchor);
    place (*bSelect, { followAnchor.getX() - 14.0f - 30.0f, 66.0f, 30.0f, 30.0f });
    place (*bEdit,   { followAnchor.getX() - 14.0f - 30.0f - 6.0f - 30.0f, 66.0f, 30.0f, 30.0f });
    A.song = { gx, 66.0f, juce::jmax (40.0f, followAnchor.getX() - 14.0f - 66.0f - 8.0f - gx), 30.0f };

    // Lanes, Grid, Velocity
    // Taktleiste ueber dem Grid (Build 59): Taktnummern, Klick setzt den Cursor. Lanes und Grid beginnen darunter.
    // Darunter die Song-Spur mit den Songteilen (Build 61), beide auf der Zeitachse des Grids
    A.ruler    = { gx, 104.0f, gw, 16.0f };
    A.songLane = { gx, 122.0f, gw, 22.0f };
    A.lanes = { 16.0f, 148.0f, lanesW, 342.0f };
    A.grid  = { gx, 148.0f, gw, 342.0f };
    A.velo  = { gx, 498.0f, gw, 64.0f };
    place (*bFold, { 16.0f + lanesW - 30.0f, 66.0f, 30.0f, 30.0f });   // rechts ueber der Lane-Liste
    gridState.scale = uiScale();
    gridComp.setBounds (scaledInt (A.grid));
    veloComp.setBounds (scaledInt (A.velo));
    const float ub = (lanesW - 12.0f) * 0.5f;
    place (*bUndo, { 22.0f, 538.0f, ub, 22.0f });
    place (*bRedo, { 22.0f + ub + 6.0f, 538.0f, ub, 22.0f });

    // Rechte Spalte: Humanizer (ein Knopf, Tafel mit Style, Anwenden, Ausreisser, Lebendig, A/B) mit Schloss, Patterns
    const float rx = A.rightX, rw = A.rightW;
    A.styleBox = { rx, 128.0f, rw - 36.0f, 30.0f };
    place (*bStyle, A.styleBox);
    place (*bLock, { rx + rw - 30.0f, 128.0f, 30.0f, 30.0f });
    A.outlier = {};
    A.knob = {};
    A.patternAnchor = { rx, 202.0f, rw, 30.0f };
    place (*bPattern, A.patternAnchor);
    place (*bSavePattern, { rx, 238.0f, rw, 26.0f });
    A.patternList    = { rx, 270.0f, rw, 196.0f };                    // Patterns dieses Projekts (Build 74)
    A.patternPreview = { rx, 472.0f, rw, 90.0f };                     // Vorschau der Noten

    // Ausgabe; Status als fuenf runde Symbole rechts davon (Host, Play, Pause, Rec, MIDI Out)
    const float oy = 584.0f;
    if (gw >= 208.0f + (float) lamps.size() * 40.0f + (float) (lamps.size() - 1) * 12.0f)
    {
        place (*bZiehen, { gx, oy, 200.0f, 40.0f });
        A.status = { gx + 208.0f, oy, gw - 208.0f - 126.0f, 40.0f };  // rechts Platz fuer das Housi-Logo (Build 82)
    }
    else
    {
        place (*bZiehen, { gx, oy, gw - 126.0f, 40.0f });
        A.status = {};
    }
    for (int i = 0; i < lamps.size(); ++i)
    {
        lamps[i]->setVisible (! A.status.isEmpty());
        const float size = 40.0f, gap = 12.0f;
        const float startX = A.status.getRight() - (float) lamps.size() * size - (float) (lamps.size() - 1) * gap;
        lamps[i]->setBounds (scaledInt ({ startX + (float) i * (size + gap), oy, size, size }));
    }
    // Phasen-Abzeichen als Knopf (Klick = Changelog)
    A.phase = {};
    place (*bPhase, { rx, oy, rw, 40.0f });
    place (*bHousi, { rx - 12.0f - 114.0f, oy, 114.0f, 40.0f });         // Housi-Logo links neben dem Abzeichen (Build 82)

    // Update-Hinweis in der Fusszeile, rechts neben dem Zoom-Hinweis
    place (*bUpdate, { 430.0f, 638.0f, 150.0f, 22.0f });
    A.footerVersion = { W - 500.0f, 641.0f, 476.0f, 16.0f };
}

void DrummedEditor::label (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text) const
{
    g.setColour (dimCol);
    g.setFont (interFont (10.0f, true));
    g.drawText (upperDe (text), r, juce::Justification::centredLeft, true);
}

void DrummedEditor::paint (juce::Graphics& g)
{
    struct DiagPaint
    {
        double start = Diag::now(); juce::Rectangle<int> clip;
        ~DiagPaint() { const double d = Diag::now() - start; if (d > 8.0 && Diag::enabled()) Diag::log ("Zeichnen: " + Diag::ms (d) + ", Bereich " + clip.toString()); }
    } diagPaint;
    diagPaint.clip = g.getClipBounds();
    // Carbon-Basis: Gehaeuse-Verlauf, darauf Kohlefaser
    juce::ColourGradient body (juce::Colour (0xff35383e), 0.0f, 0.0f,
                               juce::Colour (0xff1a1c1f), 0.0f, (float) getHeight(), false);
    g.setGradientFill (body);
    g.fillAll();

    g.addTransform (juce::AffineTransform::scale (uiScale()));
    drawCarbonPanel (g, weaveTile, juce::Rectangle<float> (0.0f, 0.0f, designWidth(), baseH).reduced (8.0f), 10.0f);

    // Teile ausserhalb des neu zu zeichnenden Bereichs ueberspringen (Build 45: oft nur Glanzband oder Abspiellinie)
    auto hit = [&g] (juce::Rectangle<float> r) { return g.clipRegionIntersects (r.getSmallestIntegerContainer().expanded (4)); };
    if (A.showTitle && hit (A.title))
        drawTitle (g);
    if (hit (A.tPos.getUnion (A.tBpm).getUnion (A.tSig)))
        drawTransport (g);

    // Beschriftungen der Kopfzeile

    drawSongTrack (g);
    if (hit (A.ruler))
        drawRuler (g);
    if (hit (A.songLane.withLeft (16.0f)))
        drawSongLane (g);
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

    // Pfad-id nicht gefunden (z. B. nach dem Bearbeiten in Inkscape neu vergeben): erster Pfad der Datei = Schriftzug
    std::function<juce::XmlElement* (juce::XmlElement&)> first = [&] (juce::XmlElement& e) -> juce::XmlElement*
    {
        if (e.hasTagName ("path"))
            return &e;
        for (auto* c : e.getChildIterator())
            if (auto* f = first (*c))
                return f;
        return nullptr;
    };
    if (auto* p = first (*xml))
        return juce::Drawable::parseSVGPath (p->getStringAttribute ("d"));
    return {};
}

// Titel oben links: Schriftzug aus "Drummed Schriftzug und Icon.svg" (Pfad path8 "DRUMMED") als Glas mit Verlauf in den Gruppenfarben
// und dem gemeinsamen Glanzband (wie der Titel von RoutedMidi). Notbehelf ohne SVG: Text in Russo One.
void DrummedEditor::drawTitle (juce::Graphics& g)
{
    if (logoPath.isEmpty())
    {
        logoPath = loadSvgPath (BinaryData::Drummed_Schriftzug_und_Icon_svg, BinaryData::Drummed_Schriftzug_und_Icon_svgSize, "path8");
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

// Transport: drei Displays (Position, Tempo, Taktart), folgen dem Host. Zustand zeigen die runden Symbole unten.
void DrummedEditor::drawTransport (juce::Graphics& g)
{
    auto& t = processor.transport;
    const bool known = t.known.load();

    juce::String posText ("-"), bpmText ("-"), sigText ("-");
    if (known)
    {
        const auto& bm = gridState.barMap;                         // Taktkarte (Build 76), Takt wie in Reaper (Build 75)
        const double ppq = juce::jmax (0.0, t.ppq.load()), barStart = bm.barStart (ppq);
        const int num = bm.segAt (ppq).num, den = bm.segAt (ppq).den;
        const double beatLen = 4.0 / (double) den;
        const double inBar = juce::jmax (0.0, ppq - barStart);
        const int bar = bm.barIndex (ppq) + 1 + barOffset;
        const int beat = (int) std::floor (inBar / beatLen) + 1;
        const int six = (int) std::floor (std::fmod (inBar, beatLen) / 0.25) + 1;
        posText = juce::String (bar) + " . " + juce::String (beat) + " . " + juce::String (six);
        if (t.bpm.load() > 0.0)
            bpmText = juce::String (t.bpm.load(), 1);
        sigText = juce::String (num) + "/" + juce::String (den);
    }

    // Ein Display: kleine Beschriftung oben, Wert gross darunter, beides mittig (Wunsch Housi 06.12.2026)
    auto display = [&] (juce::Rectangle<float> r, const juce::String& caption, const juce::String& value, float size)
    {
        if (r.getWidth() < 20.0f)
            return;
        drawGlass (g, r, 8.0f, colTransport);
        g.setColour (dimCol);
        g.setFont (interFont (10.0f, true));
        g.drawText (upperDe (caption), juce::Rectangle<float> { r.getX() + 4.0f, r.getY() + 3.0f, r.getWidth() - 8.0f, 13.0f },
                    juce::Justification::centred, true);
        g.setColour (textCol);
        g.setFont (displayFont (size));
        g.drawFittedText (value, juce::Rectangle<int> ((int) r.getX() + 6, (int) r.getY() + 15, (int) r.getWidth() - 12, 23),
                          juce::Justification::centred, 1, 0.7f);
        drawGloss (g, r, 8.0f, currentSweep());
    };

    display (A.tPos, "Position", posText, 17.0f);                   // nur "Position" (Wunsch Housi 06.12.2026), Rest in der Info
    display (A.tBpm, "BPM", bpmText, 17.0f);
    display (A.tSig, "Takt", sigText, 17.0f);
}

void DrummedEditor::drawSongTrack (juce::Graphics& g)
{
    drawSection (g, { 22.0f, 74.0f, lanesW - 46.0f, 13.0f }, "Song-Track", accent);   // rechts davon Knopf alle auf/zu
    drawScreen (g, A.song, 6.0f);
    g.setColour (mutedCol);
    g.setFont (interFont (11.0f));
    g.drawText (de ("Song-Spur: Pattern aus der Liste hineinziehen \xc2\xb7 Ziehen verschiebt \xc2\xb7 Strg kopiert \xc2\xb7 "
                    "Rand wiederholt \xc2\xb7 Doppelklick benennt um"),
                A.song.reduced (10.0f, 0.0f), juce::Justification::centredLeft, true);
}

// Lane-Liste: Gruppenkoepfe (Pfeil = auf/zu, ziehen = verschieben), Lanes mit Hauptnote rechts (Klick = waehlen)
void DrummedEditor::drawLanesAndGrid (juce::Graphics& g)
{
    drawScreen (g, A.lanes, 8.0f);
    drawScreen (g, A.grid, 8.0f);

    const auto& L = A.lanes;
    const auto& lay = processor.layout;
    juce::Graphics::ScopedSaveState clipState (g);
    g.reduceClipRegion (L.toNearestInt());                         // gescrollte Zeilen nicht ausserhalb der Liste zeichnen
    for (const auto& r : lay.rows)
    {
        const auto row = juce::Rectangle<float> (L.getX(), L.getY() + r.y, L.getWidth(), r.h);
        if (row.getBottom() < L.getY() || row.getY() > L.getBottom())
            continue;
        if (! g.clipRegionIntersects (row.getSmallestIntegerContainer().expanded (2)))
            continue;                                              // nur Zeilen im neu zu zeichnenden Bereich (Build 45)
        if (r.header)
        {
            const bool closed = lay.collapsed[(size_t) r.group];
            juce::String name = processor.groupName (r.group);
            if (closed)
            {
                int count = 0;
                count = lay.shownInGroup (r.group);
                name << "  (" << count << ")";
            }
            if (pressedHeader == r.group && headerDragged)
            {
                g.setColour (accent.withAlpha (0.15f));
                g.fillRoundedRectangle (row.reduced (2.0f, 0.0f), 3.0f);
            }
            drawListHeader (g, row, name, groupColour (r.group), closed);
            continue;
        }
        drawListRow (g, row, processor.laneName (r.lane), laneColour (r.lane), r.lane == gridState.selectedLane);

        // Hauptnote: kleines Feld, anklickbar; Amber, wenn nicht die Standardnote, - = keine Ausgabe
        const int note = processor.noteForLane (r.lane);
        drawListBox (g, noteBoxFor (r), note < 0 ? juce::String ("-") : juce::String (note), note != defaultNote (r.lane, processor.target.load()));
    }

    // Bildlauf-Anzeige rechts in der Liste (nur wenn nicht alle Lanes Platz haben)
    if (lay.maxScroll() > 0.0f)
    {
        const float h = L.getHeight() * lay.viewH / lay.contentH;
        const float y = L.getY() + (L.getHeight() - h) * lay.scrollY / lay.maxScroll();
        g.setColour (juce::Colour (0x50ffffff));
        g.fillRoundedRectangle (L.getRight() - 4.0f, y + 2.0f, 2.5f, h - 4.0f, 1.25f);
    }

    // Einfuegelinie beim Verschieben einer Lane (innerhalb ihrer Gruppe)
    if (pressedLane >= 0 && laneDragged)
    {
        const float y = juce::jlimit (L.getY(), L.getBottom(), laneDragY);
        g.setColour (laneColour (pressedLane));
        g.fillRoundedRectangle (L.getX() + 14.0f, y - 1.0f, L.getWidth() - 18.0f, 2.0f, 1.0f);
    }

    // Einfuegelinie beim Verschieben einer Gruppe
    if (pressedHeader >= 0 && headerDragged)
    {
        const float y = juce::jlimit (L.getY(), L.getBottom(), headerDragY);
        g.setColour (accent);
        g.fillRoundedRectangle (L.getX() + 4.0f, y - 1.0f, L.getWidth() - 8.0f, 2.0f, 1.0f);
    }
}

void DrummedEditor::drawVelocity (juce::Graphics& g)
{
    const int lane = juce::jlimit (0, numLanes() - 1, gridState.selectedLane);
    if (! gridState.selection.empty())                           // markierte Noten aller Lanes (Build 62)
        drawSection (g, { 22.0f, A.velo.getY() + 4.0f, lanesW - 10.0f, 13.0f },
                     "Velocity " + middot() + " Auswahl (" + juce::String ((int) gridState.selection.size()) + ")", accent);
    else
        drawSection (g, { 22.0f, A.velo.getY() + 4.0f, lanesW - 10.0f, 13.0f },
                     "Velocity " + middot() + " " + processor.laneName (lane), laneColour (lane));
    g.setColour (dimCol);
    g.setFont (interFont (10.0f));
    g.drawText (de ("H\xc3\xb6he ziehen = Velocity"), juce::Rectangle<float> (22.0f, A.velo.getY() + 20.0f, lanesW - 10.0f, 14.0f),
                juce::Justification::centredLeft, true);
    drawScreen (g, A.velo, 8.0f);
}

void DrummedEditor::drawHumanizer (juce::Graphics& g)
{
    const float rx = A.rightX, rw = A.rightW;
    drawSection (g, { rx, 110.0f, rw, 13.0f }, "Humanizer", colHuman);

    // Humanizer: Knopf bStyle (Tafel mit Style, Anwenden, Ausreisser, Lebendig, A/B) und Schloss; darunter Lebendig als Text
    g.setColour (dimCol);
    g.setFont (interFont (10.0f));
    g.drawText ("Lebendig " + juce::String (lively) + " %", juce::Rectangle<float> (rx, 160.0f, rw, 14.0f), juce::Justification::centredLeft, true);

    // Patterns: Knopf "Pattern" (alle), Auswahl speichern, Liste der Projekt-Patterns, Vorschau (Build 74)
    drawSection (g, { rx, 184.0f, rw, 13.0f }, "Patterns", colPinsel);
    drawPatternList (g);
    drawPatternPreview (g);
}

void DrummedEditor::drawOutput (juce::Graphics& g)
{
    drawSection (g, { 22.0f, 593.0f, lanesW - 10.0f, 13.0f }, "Ausgabe", colAusgabe);

    // Status: runde Symbole (StatusLamp, eigene Komponenten mit Info), ohne Beschriftung (Wunsch Housi 29.11.2026)
    // Phasen-Abzeichen ist jetzt ein Knopf (bPhase, Klick = Changelog)

    // Grenze Lanes/Grid: kleiner Griff in der Mitte (ziehen verschiebt die Grenze)
    const auto sp = splitterArea();
    g.setColour (splitterDrag ? accent : juce::Colour (0x40ffffff));
    for (int i = -1; i <= 1; ++i)
        g.fillEllipse (sp.getCentreX() - 1.5f, sp.getCentreY() + (float) i * 7.0f - 1.5f, 3.0f, 3.0f);
}

void DrummedEditor::drawFooter (juce::Graphics& g)
{
    g.setColour (mutedCol);
    g.setFont (interFont (10.0f));
    g.drawText (de ("Im Grid: Mausrad scrollt, mit Strg zoomt es \xc2\xb7 Ecke unten rechts ziehen = Fenstergr\xc3\xb6sse"),
                juce::Rectangle<float> (22.0f, 641.0f, 400.0f, 16.0f),
                juce::Justification::centredLeft, true);

    g.setColour (silkCol);
    g.drawText ("Drummed  " + middot() + "  v" + juce::String (DRUMMED_VERSION) + "  " + middot() + "  Build " + DRUMMED_BUILD
                    + "  " + middot() + "  Made by Housi  " + middot() + "  Coded with Claude",
                A.footerVersion, juce::Justification::centredRight, true);
}
