// Drummed v0.0.2.1 · Build 19 · 2026-11-28 · Pre-Alpha
#include "PluginEditor.h"
#include "Settings.h"
#include "UpdateWindow.h"
#include "InfoWindows.h"
#include "Umlaut.h"
#include "Version.h"

using namespace Drummed;

namespace
{
    // Lanes wie in der Layout-Skizze. Notennummern = Hauptnoten aus Mapping_EZD3.csv / RoadMap (MAPPING).
    // Platzhalter: Das echte Lane-Modell (alle Artikulationen, ein-/ausblendbar, Profile) folgt mit dem Grid-Editor.
    struct LaneInfo  { const char* name; int note; };
    struct GroupInfo { const char* name; juce::Colour colour; int count; LaneInfo lanes[4]; };

    const GroupInfo& group (int i)
    {
        static const GroupInfo groups[] = {
            { "F\xc3\xbcsse", grpFuss,   1, { { "Kick", 36 } } },
            { "Snare",        grpSnare,  3, { { "Center", 38 }, { "Rimshot", 40 }, { "Sidestick", 37 } } },
            { "Hi-Hat",       grpHiHat,  3, { { "Closed Tip", 42 }, { "Open", 46 }, { "Pedal", 44 } } },
            { "Toms",         grpToms,   3, { { "Tom 1", 48 }, { "Tom 3", 45 }, { "Floor", 41 } } },
            { "Becken",       grpBecken, 4, { { "Crash 2", 57 }, { "China", 52 }, { "Ride", 51 }, { "Bell", 53 } } },
        };
        return groups[i];
    }
    constexpr int numGroups = 5;
    constexpr float groupH = 17.0f, laneH = 21.0f;

    const juce::String noFunction() { return de ("Noch ohne Funktion (Pre-Alpha)"); }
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

void DrummedEditor::showMenu()
{
    juce::PopupMenu m;
    m.setLookAndFeel (&carbonLnf);
    m.addSectionHeader ("Drummed " + juce::String (DRUMMED_VERSION));
    m.addItem (1, "Update ...");
    m.addItem (2, "Tipps");
    m.addItem (3, "Changelog");
    m.addSeparator();
    m.addItem (4, "Support & Social Media");
    m.addItem (5, "Rechtstexte");

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (bMenu).withParentComponent (this),
                     [] (int result)
                     {
                         switch (result)
                         {
                             case 1: openUpdateWindow(); break;
                             case 2: openTipsWindow(); break;
                             case 3: openChangelogWindow(); break;
                             case 4: openSupportWindow(); break;
                             case 5: openLegalWindow (0); break;
                             default: break;
                         }
                     });
}

DrummedEditor::~DrummedEditor()
{
    stopTimer();
    setSavedWindowSize (getWidth(), getHeight());
    setLookAndFeel (nullptr);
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

    // Song-Track
    A.song = { gx, 66.0f, gw - 38.0f, 30.0f };
    place (*bPlus, { gx + gw - 30.0f, 66.0f, 30.0f, 30.0f });

    // Lanes, Grid, Velocity
    A.lanes = { 16.0f, 108.0f, 190.0f, 382.0f };
    A.grid  = { gx, 108.0f, gw, 382.0f };
    A.velo  = { gx, 498.0f, gw, 64.0f };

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
    place (*bUpdate, { 250.0f, 638.0f, 150.0f, 22.0f });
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

// Titel oben links: Glas mit Verlauf in den Gruppenfarben und dem gemeinsamen Glanzband (wie der Titel von RoutedMidi)
void DrummedEditor::drawTitle (juce::Graphics& g)
{
    juce::GlyphArrangement ga;
    ga.addFittedText (displayFont (25.0f), "DRUMMED", A.title.getX(), A.title.getY(), A.title.getWidth(), A.title.getHeight(),
                      juce::Justification::centredLeft, 1);
    juce::Path path;
    ga.createPath (path);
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

    const auto& L = A.lanes;
    const auto& G = A.grid;

    // Raster: 4 Takte zu 16 Sechzehnteln (Platzhalter fuer den Grid-Editor)
    const int steps = 64;
    const float sw = G.getWidth() / (float) steps;
    {
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (G.toNearestInt());

        float y = G.getY() + 2.0f;
        for (int gi = 0; gi < numGroups; ++gi)
        {
            const auto& grp = group (gi);
            g.setColour (juce::Colour (0x06ffffff));
            g.fillRect (G.getX(), y, G.getWidth(), groupH);
            y += groupH;
            for (int i = 0; i < grp.count; ++i)
            {
                g.setColour (juce::Colour (0x0dffffff));
                g.fillRect (G.getX(), y + laneH - 1.0f, G.getWidth(), 1.0f);
                y += laneH;
            }
        }

        for (int i = 0; i <= steps; ++i)
        {
            const bool bar = i % 16 == 0, beat = i % 4 == 0;
            g.setColour (juce::Colours::white.withAlpha (bar ? 0.18f : beat ? 0.08f : 0.03f));
            g.fillRect (G.getX() + (float) i * sw, G.getY(), 1.0f, G.getHeight());
        }

        // Hinweis in der Mitte
        g.setColour (mutedCol);
        g.setFont (interFont (12.0f));
        g.drawText (de ("Grid-Editor folgt im n\xc3\xa4" "chsten Pre-Alpha-Schritt"), G.withTrimmedTop (G.getHeight() - 40.0f),
                    juce::Justification::centred, true);

        // Abspielposition: folgt dem Host, 4 Takte als Fenster
        auto& t = processor.transport;
        if (t.known.load())
        {
            const double span = 4.0 * (double) t.sigNum.load() * 4.0 / (double) t.sigDen.load();
            const double pos = std::fmod (juce::jmax (0.0, t.ppq.load()), span) / span;
            const float px = G.getX() + (float) pos * G.getWidth();
            g.setColour (accent.withAlpha (0.25f));
            g.fillRect (px - 3.0f, G.getY(), 7.0f, G.getHeight());
            g.setColour (accent);
            g.fillRect (px - 1.0f, G.getY(), 2.0f, G.getHeight());
        }
    }

    // Lane-Liste nach Gruppen
    float y = L.getY() + 2.0f;
    for (int gi = 0; gi < numGroups; ++gi)
    {
        const auto& grp = group (gi);
        drawSection (g, { L.getX(), y + 3.0f, L.getWidth(), groupH - 6.0f }, de (grp.name), grp.colour);
        y += groupH;
        for (int li = 0; li < grp.count; ++li)
        {
            const auto& lane = grp.lanes[li];
            const auto row = juce::Rectangle<float> (L.getX(), y, L.getWidth(), laneH);
            g.setColour (dimCol);
            g.fillEllipse (row.getX() + 5.0f, row.getCentreY() - 4.5f, 9.0f, 9.0f);   // Auge: Lane sichtbar
            g.setColour (textCol);
            g.setFont (interFont (11.5f));
            g.drawText (lane.name, row.withTrimmedLeft (20.0f), juce::Justification::centredLeft, true);
            g.setColour (mutedCol);
            g.setFont (interFont (9.5f));
            g.drawText (juce::String (lane.note), row.withTrimmedRight (8.0f), juce::Justification::centredRight, false);
            y += laneH;
        }
    }
}

void DrummedEditor::drawVelocity (juce::Graphics& g)
{
    drawSection (g, { 22.0f, A.velo.getY() + 4.0f, 180.0f, 13.0f }, "Velocity", grpFuss);
    g.setColour (dimCol);
    g.setFont (interFont (10.0f));
    g.drawFittedText (de ("Velocity der gew\xc3\xa4hlten Lane"), juce::Rectangle<int> (22, (int) A.velo.getY() + 22, 180, 30),
                      juce::Justification::topLeft, 2);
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

    if (! A.status.isEmpty())
    {
        const auto& s = A.status;
        const bool rec = processor.transport.recording.load();
        drawGlass (g, s, 8.0f, rec ? juce::Colour (0xffff4a4a) : colTransport);
        label (g, { s.getX() + 10.0f, s.getY() + 4.0f, s.getWidth() - 20.0f, 13.0f }, "Status Aufnahme");
        g.setColour (textCol);
        g.setFont (interFont (11.0f));
        g.drawText (rec ? de ("Reaper nimmt auf (Record output MIDI)") : de ("Bereit f\xc3\xbcr Record output (MIDI)"),
                    juce::Rectangle<float> (s.getX() + 10.0f, s.getY() + 18.0f, s.getWidth() - 20.0f, 18.0f),
                    juce::Justification::centredLeft, true);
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
    g.drawText (de ("Mausrad = Zoom \xc2\xb7 Ecke ziehen = Gr\xc3\xb6sse frei"), juce::Rectangle<float> (22.0f, 641.0f, 360.0f, 16.0f),
                juce::Justification::centredLeft, true);

    g.setColour (silkCol);
    g.drawText ("Drummed  " + middot() + "  v" + juce::String (DRUMMED_VERSION) + "  " + middot() + "  Build " + DRUMMED_BUILD
                    + "  " + middot() + "  Made by Housi  " + middot() + "  Coded with Claude",
                juce::Rectangle<float> (W - 500.0f, 641.0f, 476.0f, 16.0f), juce::Justification::centredRight, true);
}
