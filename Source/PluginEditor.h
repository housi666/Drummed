// Drummed v0.0.15.0 · Build 97 · 2027-01-01 · Pre-Alpha
// Hauptfenster nach Layout-Skizze.html (F13): Aufteilung, Carbon-Stil, Zoom, Fusszeile, Transport-Anzeige,
// Grundfunktionen (Menue, Update, Tipps, Changelog, Support, Rechtstexte), Grid-Editor mit Velocity-Lane,
// Lane-Liste (Vorhoeren, Gruppen klappen/verschieben, Hauptnote waehlen), Status-Symbole und Infos beim Darueberfahren.
// Die uebrigen Knoepfe (Ansicht, Profil, Humanizer, Ausgabe) sind noch ohne Funktion.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <optional>
#include "PluginProcessor.h"
#include "CarbonLookAndFeel.h"
#include "DisplayStyle.h"
#include "UpdateChecker.h"
#include "GridEditor.h"
#include "ButtonPopup.h"
#include "MappingWindow.h"
#include "PatternWindow.h"
#include "Humanizer.h"
#include "HostWindow.h"

namespace Drummed
{
    // Rundes Status-Symbol (Host, Play, Pause, Rec, MIDI Out) als Glas-Knopf mit Leuchten; Info beim Darueberfahren.
    // Mit onClick ist es ein Knopf: Rand in Akzentfarbe beim Druecken, Symbol 1 px tiefer, Ausloesen beim Loslassen.
    class StatusLamp : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        enum Kind { host, play, pause, loop, rec, midiOut };

        StatusLamp (Kind k, juce::Colour c, std::function<bool()> isOn, const juce::String& tip)
            : kind (k), colour (c), on (std::move (isOn))
        {
            setTooltip (tip);
            setInterceptsMouseClicks (true, false);
        }

        std::function<void()> onClick;
        std::function<bool()> clickable;     // leer = klickbar, sobald onClick gesetzt ist
        std::function<float()> sweepFn, scaleFn;   // gemeinsames Glanzband (Entwurf) und Massstab des Hauptfensters

        bool canClick() const { return onClick != nullptr && (clickable == nullptr || clickable()); }

        void mouseEnter (const juce::MouseEvent&) override
        {
            setMouseCursor (canClick() ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        }
        void mouseDown (const juce::MouseEvent&) override  { if (canClick()) { pressed = true; repaint(); } }
        void mouseUp (const juce::MouseEvent& e) override
        {
            const bool fire = pressed && getLocalBounds().contains (e.getPosition());
            pressed = false;
            repaint();
            if (fire && canClick())
                onClick();
        }

        // Vom Timer des Hauptfensters: nur neu zeichnen, wenn das Symbol leuchtet (Glanz laeuft) oder umschaltet
        void tick()
        {
            const bool lit = on && on();
            if (lit || lit != lastLit)
                repaint();
            lastLit = lit;
        }

        void paint (juce::Graphics& g) override
        {
            const bool lit = on && on();
            auto r = getLocalBounds().toFloat().reduced (3.0f);
            r = r.withSizeKeepingCentre (juce::jmin (r.getWidth(), r.getHeight()), juce::jmin (r.getWidth(), r.getHeight()));
            const float rad = r.getWidth() * 0.5f;
            if (pressed)
                r = r.translated (0.0f, 1.0f);

            if (lit)
            {
                g.setColour (colour.withAlpha (0.30f));
                g.fillEllipse (r.expanded (3.0f));
            }
            // Inaktiv: in der eigenen Farbe, aber gedaempft und ohne Leuchten (Wunsch Housi)
            drawGlass (g, r, rad, lit ? colour : colour.withMultipliedBrightness (0.45f).withMultipliedSaturation (0.8f));
            if (lit)
            {
                // Gemeinsames Glanzband des Hauptfensters (Entwurfskoordinaten) in Pixel dieses Symbols umrechnen (Build 72;
                // vorher lief jedes Symbol mit eigenem, schnellem Band)
                if (sweepFn != nullptr && scaleFn != nullptr && getParentComponent() != nullptr)
                {
                    const float k = juce::jmax (0.01f, scaleFn());
                    const auto o = getPosition().toFloat() / k;
                    drawGloss (g, r, rad, k * (sweepFn() - glossSlope * o.y - o.x), k * glossBandW);
                }
                else
                    drawGloss (g, r, rad, windowSweep (*this));
            }
            if (pressed)
            {
                g.setColour (accent);
                g.drawEllipse (r.reduced (0.5f), 1.5f);
            }

            const auto ic = r.reduced (r.getWidth() * 0.30f);
            g.setColour (pressed ? accent : lit ? juce::Colours::white : colour.withMultipliedBrightness (0.75f).withAlpha (0.85f));
            juce::Path p;
            switch (kind)
            {
                case host:  // eigenes Symbol (kein Reaper-Logo, Markenrecht): H (Host) in einem Ring, Wunsch Housi 06.12.2026
                    g.drawEllipse (ic.expanded (ic.getWidth() * 0.12f), 1.4f);
                    g.setFont (interFont (ic.getHeight() * 0.95f, true));
                    g.drawText ("H", ic, juce::Justification::centred, false);
                    break;
                case play:  p.addTriangle (ic.getX() + ic.getWidth() * 0.15f, ic.getY(), ic.getX() + ic.getWidth() * 0.15f, ic.getBottom(),
                                           ic.getRight(), ic.getCentreY()); g.fillPath (p); break;
                case pause: g.fillRoundedRectangle (ic.getX() + ic.getWidth() * 0.1f, ic.getY(), ic.getWidth() * 0.28f, ic.getHeight(), 1.0f);
                            g.fillRoundedRectangle (ic.getRight() - ic.getWidth() * 0.38f, ic.getY(), ic.getWidth() * 0.28f, ic.getHeight(), 1.0f); break;
                case rec:   g.fillEllipse (ic.reduced (ic.getWidth() * 0.05f)); break;
                case loop:  // zwei Pfeile im Kreis (Build 64)
                {
                    const auto c = ic.getCentre();
                    const float rr = ic.getWidth() * 0.42f;
                    for (int k = 0; k < 2; ++k)
                    {
                        const float a0 = juce::MathConstants<float>::pi * (0.15f + (float) k);
                        const float a1 = a0 + juce::MathConstants<float>::pi * 0.72f;
                        juce::Path arc;
                        arc.addCentredArc (c.x, c.y, rr, rr, 0.0f, a0, a1, true);
                        g.strokePath (arc, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                        const juce::Point<float> tip (c.x + rr * std::sin (a1), c.y - rr * std::cos (a1));
                        const juce::Point<float> dir (std::cos (a1), std::sin (a1));          // Richtung entlang des Bogens
                        const juce::Point<float> nrm (-dir.y, dir.x);
                        juce::Path head;
                        head.addTriangle (tip + dir * 3.2f, tip - dir * 1.0f + nrm * 2.6f, tip - dir * 1.0f - nrm * 2.6f);
                        g.fillPath (head);
                    }
                    break;
                }
                default:
                    g.drawEllipse (ic, 1.4f);                              // MIDI-Buchse (5-Pol)
                    for (int k = 0; k < 5; ++k)
                    {
                        const float a = juce::MathConstants<float>::pi * (0.75f + 0.375f * (float) k);
                        const float rr = ic.getWidth() * 0.27f;
                        g.fillEllipse (ic.getCentreX() + std::cos (a) * rr - 1.0f, ic.getCentreY() + std::sin (a) * rr - 1.0f, 2.0f, 2.0f);
                    }
                    break;
            }
        }

    private:
        Kind kind;
        juce::Colour colour;
        std::function<bool()> on;
        bool pressed = false, lastLit = false;
    };
}

class DrummedEditor : public juce::AudioProcessorEditor,
                      public juce::TooltipClient,
                      private juce::Timer
{
public:
    explicit DrummedEditor (DrummedProcessor&);
    ~DrummedEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;   // Doppelklick auf Lane oder Gruppenkopf: umbenennen
    void mouseMove (const juce::MouseEvent&) override;          // Mauszeiger ueber der Grenze Lanes/Grid
    void mouseExit (const juce::MouseEvent&) override;          // Vorschau der Pattern-Liste zuruecksetzen
    void modifierKeysChanged (const juce::ModifierKeys&) override;   // Umschalt beim Ziehen eines Patterns: Raster statt Takt
    juce::String getTooltip() override;                          // Infos fuer gezeichnete Flaechen (Lane-Liste, Displays)

private:
    // Entwurf: Hoehe 680, Breite frei (Regelwerk: Entwurfshoehe 680, Mindestbreite 780).
    // Alles wird mit uiScale() auf die echte Groesse skaliert, die Entwurfsbreite folgt der Fensterbreite.
    static constexpr float baseH = 680.0f, minDesignW = 780.0f;
    float uiScale() const { return juce::jmin ((float) (getHeight() - hiddenBottom) / baseH, (float) getWidth() / minDesignW); }
    float designWidth() const { return (float) getWidth() / uiScale(); }
    float currentSweep() const { return Drummed::globalSweep (designWidth(), baseH); }

    void timerCallback() override;

    // Fenstergroesse und Bildschirm (Build 96): nie groesser oeffnen oder zoomen, als Platz ist. Liegt ein maximiertes
    // Fenster unten hinter der Taskleiste (Reaper), wird nur bis zu deren Oberkante gezeichnet.
    void checkHostWindow();
    int hiddenBottom = 0;                                        // verdeckte Hoehe unten (Pixel des Editors)

    juce::Point<int> normalSize;                                 // letzte Groesse, die nicht maximiert war (wird gespeichert)
    bool hostMaximised = false;
    int hostWindowTick = 0, hostWindowTimer = 0;
    bool sizeChecked = false;

    // Gezielt neu zeichnen (Build 45, Lag beim Editieren waehrend Reaper spielt): nicht mehr 30x pro Sekunde das ganze Fenster
    void repaintDesign (juce::Rectangle<float> designRect);      // Flaeche in Entwurfskoordinaten
    void repaintEditArea();                                      // Lane-Liste, Grid, Velocity
    void repaintSweep (float from, float to);                    // Glanzband (schraeg) in waagrechten Streifen
    void repaintPlayhead (double ppq);                           // schmaler Streifen um die Abspiellinie
    juce::String transportKey() const;                           // Anzeige der Displays Position, BPM, Takt
    float lastSweep = -1.0e6f;
    double lastTimerMs = 0.0;                                    // Messprotokoll: Timer-Luecken
    int diagTicks = 0;
    juce::ComponentPeer* graphicsPeer = nullptr;                 // Grafik-Engine schon gesetzt fuer diesen Peer
    void applyGraphics();                                        // Direct2D oder Software (Menue, global)
    void setGraphics (int mode);

    // MIDI ziehen (Build 53): Knopf festhalten und ziehen startet Drag & Drop einer .mid-Datei nach Reaper
    struct DragStarter : public juce::MouseListener
    {
        std::function<void()> onStart;
        bool started = false;
        void mouseDown (const juce::MouseEvent&) override { started = false; }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (! started && e.getDistanceFromDragStart() > 6 && onStart)
            {
                started = true;
                onStart();
            }
        }
    } midiDrag;
    juce::File writeMidiFile (int& count);                       // gewaehlte Noten (sonst alle) als .mid
    void startMidiDrag();
    double lastPlayheadPpq = -2.0;
    int lastSigNum = 0, lastSigDen = 0;
    void focusGained (FocusChangeType) override;
    bool anyGroupCollapsed() const;                              // Knopf alle auf/zu (Build 47)
    void foldAllGroups (bool close);
    void updateFoldButton();
    void focusLost (FocusChangeType) override;
    void focusOfChildComponentChanged (FocusChangeType) override;
    juce::String lastTransportKey;

    Drummed::DisplayButton& makeButton (const juce::String& text, juce::Colour glow, const juce::String& tip, bool active = false);
    void place (Drummed::DisplayButton& b, juce::Rectangle<float> designRect);

    void drawTitle (juce::Graphics&);
    void drawTransport (juce::Graphics&);
    void drawSongTrack (juce::Graphics&);
    void drawRuler (juce::Graphics&);                            // Taktleiste ueber dem Grid mit Cursor (Build 59)
    void setEditCursor (double ppq, bool toHost);                // Cursor setzen; toHost: in Reaper auch dessen Cursor
    void repaintRulerAt (double ppq);                            // schmaler Streifen der Taktleiste
    bool rulerDrag = false, rulerSelecting = false;
    double rulerPressPpq = 0.0;
    double rulerPpqAt (float x, bool free) const;                // x in der Taktleiste -> Zeit (Raster, free = ohne Raster)
    void setTimeSelection (double from, double to, bool toHost); // Zeitauswahl (to <= from: keine); toHost: in Reaper setzen
    double lastHostSelStart = -1.0, lastHostSelEnd = -1.0;       // zuletzt von Reaper gelesen (Build 64)
    double lastHostPpq = -1.0;                                   // Host-Position im Stillstand: aendert sie sich, folgt der Cursor

    // Lanes, die im eigenen Mapping auf Aus stehen und keine Noten haben, nicht in der Liste zeigen (Build 63)
    void updateMapOffLanes();
    int lastMapOffKey = -1;

    // Songteile (Pattern-Spur unter der Taktleiste, Build 61). Noten stehen als Kopie im Grid, Bloecke nur als Rahmen.
    std::vector<Drummed::SongPart> parts;
    int seenSongVersion = -1;
    std::set<int> selParts;                                      // gewaehlte Songteile (Index in parts); Strg/Shift + Klick = mehrere (Build 67)
    int partAnchor = -1;                                         // Ausgangspunkt fuer Shift + Klick
    void selectParts (const std::vector<Drummed::SongPart>& wanted);   // Auswahl nach einer Aenderung wieder finden
    void clearPartSelection();
    enum class PartDrag { none, move, resize };
    PartDrag partDrag = PartDrag::none;
    int dragPart = -1;
    bool partDragged = false, partToggleOnUp = false, partSingleOnUp = false;
    float partPressX = 0.0f;
    double partPressPpq = 0.0, ghostStart = 0.0, ghostLen = 0.0;
    int renamePart = -1;
    void drawSongLane (juce::Graphics&);
    float laneXOf (double ppq) const;                            // Zeit -> x in Taktleiste/Song-Spur (Entwurf)
    double lanePpqAt (float x) const;
    int partAt (float x) const;
    void publishParts();
    void clearSongRange (double from, double to);                // Noten und Bloecke im Bereich [from, to) entfernen bzw. kuerzen
    void insertPattern (const juce::String& key, double at, double len, std::optional<Drummed::SongPart> replaced);
    void placePattern (double at, std::optional<Drummed::SongPart> replaced = std::nullopt);   // gewaehltes Pattern setzen (Nachfrage bei Ueberlappung)

    void moveParts (std::set<int> idx, double delta, bool copy); // mehrere zusammen verschieben oder kopieren
    void resizePart (int idx, double newLen);
    void deleteParts (std::set<int> idx);
    void showPartMenu (int idx);
    void startPartRename (int idx);
    void songLaneMouseDown (const juce::MouseEvent&, juce::Point<float> d);
    void songLaneMouseDrag (const juce::MouseEvent&, juce::Point<float> d);
    void songLaneMouseUp (const juce::MouseEvent&);
    void drawLanesAndGrid (juce::Graphics&);
    void drawVelocity (juce::Graphics&);
    void drawHumanizer (juce::Graphics&);
    void drawOutput (juce::Graphics&);
    void drawFooter (juce::Graphics&);
    void label (juce::Graphics&, juce::Rectangle<float> r, const juce::String& text) const;

    // Flaechen in Entwurfskoordinaten, in resized() berechnet
    struct Areas
    {
        bool showTitle = true;
        float viewX = 0, rightX = 0, rightW = 236;
        juce::Rectangle<float> title, transport, song, ruler, songLane, lanes, grid, velo, styleBox, outlier, knob, status, phase, footerVersion, patternAnchor, patternList, patternPreview;
        juce::Rectangle<float> tPos, tBpm, tSig;   // drei Displays im Bereich transport (Position, Tempo, Taktart)
    } A;

    Drummed::CarbonLookAndFeel carbonLnf;
    DrummedProcessor& processor;
    juce::Image weaveTile;
    juce::ComponentBoundsConstrainer constrainer;
    Drummed::InfoTips tooltips { this };                         // im Menue ausschaltbar (P69, Build 96)

    juce::OwnedArray<Drummed::DisplayButton> buttons;
    Drummed::DisplayButton *bFold {}, *bZiel {}, *bTipps {}, *bMenu {},
                           *bPlus {}, *bLock {}, *bZiehen {}, *bUpdate {};

    void showMenu();
    void showRasterChoice();
    void showNoteChoice (int lane);
    void showTargetChoice();                                    // Ziel-Mapping: mitgelieferte und eigene
    void openMappings();                                        // Fenster Mappings (eigene erstellen, bearbeiten, Import/Export)
    void updateTargetButton();
    juce::Rectangle<float> zielAnchor;
    void showPopup (const juce::String& title, std::vector<Drummed::ButtonPopup::Item> items, int columns,
                    float buttonW, float buttonH, juce::Rectangle<float> anchor, const juce::String& status = {});
    std::unique_ptr<Drummed::ButtonPopup> popup;               // Knopf-Tafel (Menue, Raster, Hauptnote), liegt ueber dem Fenster
    juce::Rectangle<float> menuAnchor, rasterAnchor;           // Lage der Knoepfe (Entwurf) fuer die Tafeln
    Drummed::UpdateChecker updateChecker;    // automatische Pruefung beim Oeffnen (nur wenn eingeschaltet)
    Drummed::UpdateInfo pendingUpdate;

    // Grid-Editor
    void publishNotes();                                         // Arbeitskopie ans Pattern geben
    void commitNotes (std::vector<Drummed::Note> before, const std::vector<Drummed::SongPart>* partsBefore = nullptr);   // Schritt fuer Rueckgaengig
    std::vector<Drummed::SongPart> partsAtMove;                  // Songteile beim Greifen markierter Noten (Build 84)
    std::vector<size_t> partsFollow;                             // Index in partsAtMove: wandern mit
    void updateUndoButtons();
    void setTool (Drummed::GridState::Tool t);
    juce::Rectangle<int> scaledInt (juce::Rectangle<float> r) const;

    // Lane-Liste: Zeile unter einem Punkt (Entwurfskoordinaten), Feld der Hauptnote rechts in der Zeile
    const Drummed::LaneLayout::Row* laneListRowAt (juce::Point<float> d) const;
    juce::Rectangle<float> noteBoxFor (const Drummed::LaneLayout::Row& r) const;
    int pressedHeader = -1;                                     // Gruppe, deren Kopf gedrueckt ist (Klappen / Verschieben)
    bool headerDragged = false;
    float headerDragY = 0.0f, headerPressY = 0.0f;

    Drummed::GridState gridState;
    Drummed::GridComponent gridComp { gridState };
    Drummed::VelocityComponent veloComp { gridState };
    juce::UndoManager undoManager;
    int seenPatternVersion = -1, seenLayoutVersion = -1;
    juce::uint32 lastNotesOut = 0, midiOutLitUntil = 0;     // Anzeige MIDI Out
    juce::Path logoPath;                                     // Schriftzug aus "Drummed Schriftzug und Icon.svg" (Entwurfskoordinaten)
    Drummed::DisplayButton *bRaster {}, *bUndo {}, *bRedo {}, *bEdit {}, *bSelect {}, *bFollow {};
    int seenMappingVersion = -1;                             // Mapping-Register geaendert: Ziel-Knopf und Lanes neu zeichnen
    int follow = 1;                                          // Bildlauf: 0 = zentriert, 1 = Bild fuer Bild, 2 = aus (global gespeichert)
    void showFollowChoice();
    void setFollow (int mode);
    juce::Rectangle<float> followAnchor;

    // Umbenennen von Lanes und Gruppen (Eingabefeld ueber der Zeile, Enter speichert, Esc verwirft, leer = Standardname)
    juce::TextEditor nameEditor;
    int renameLane = -1, renameGroup = -1;
    void startRename (const Drummed::LaneLayout::Row& r);
    void finishRename (bool save);

    // Humanizer (Velocity Style, Anwenden, Ausreisser, Lebendig, A/B): ein Knopf mit eigener Knopf-Tafel
    Drummed::DisplayButton *bStyle {}, *bPhase {}, *bHousi {};
    std::unique_ptr<juce::Drawable> housiLogo;                   // Housi-Logo (Housi Logo.svg), Knopf unten rechts (Build 82)
    int styleIndex = 11, lively = 35;
    void showHumanizer();

    // Patterns (ersetzen den Metal-Pinsel, 05.12.2026): Knopf zeigt das gewaehlte Pattern, Tafel zum Waehlen,
    // Auswahl im Grid als Pattern speichern, Fenster Patterns. Eingesetzt wird durch Ziehen aus der Liste (Build 96).
    Drummed::DisplayButton *bPattern {}, *bSavePattern {};
    juce::String patternKey;                                   // gewaehltes Pattern (leer = keins)
    int barOffset = 0, barOffsetTick = 0;                      // Takt-Versatz wie in Reaper (Build 75): angezeigter Takt = intern + barOffset
    // Patterns dieses Projekts (Liste rechts, Build 74): gespeicherte (processor.projectPatterns) und in der Song-Spur benutzte
    std::vector<juce::String> projectPatternKeys() const;
    void addProjectPattern (const juce::String& key);
    void removeProjectPattern (const juce::String& key);
    void drawPatternList (juce::Graphics&);
    void drawPatternPreview (juce::Graphics&);
    int patternRowAt (juce::Point<float> d) const;              // Zeile der Liste (Index in projectPatternKeys) oder -1
    void patternListMouseDown (const juce::MouseEvent&, juce::Point<float> d);
    void patternListMouseDrag (const juce::MouseEvent&, juce::Point<float> d);
    void patternListMouseUp();
    int pressedPatternRow = -1;                                  // gedrueckte Zeile (Klick-Rueckmeldung P21, Build 78)
    bool pressedPatternPopup = false, pressedPatternOver = false, pressedPatternPlay = false;
    static constexpr float patternPlayW = 18.0f;                 // Feld des Play-Symbols links in der Zeile

    // Pattern aus der Liste ins Grid oder in die Song-Spur ziehen (Wunsch Housi 30.12.2026, Build 96).
    // Einrasten auf Takte, mit Umschalt auf das Raster. Vorschau an der Zielstelle: gridState.ghost
    struct PatternDrag
    {
        bool active = false, toSong = false, makesPart = false;
        juce::String key;
        juce::Point<float> last;                                 // letzte Mausposition (Entwurf)
        std::vector<Drummed::Note> notes;
        double length = 4.0;
        double freeUntil = 0.0;                                  // Umschalt zaehlt kurz nach: oft wird es mit der Maus losgelassen (Build 97)
    } patternDrag;
    void beginPatternDrag (const juce::String& key);
    void updatePatternDrag (bool shift);
    void endPatternDrag (bool drop);
    void dragFromWindow (juce::Point<int> screen, bool shift);   // aus dem Fenster Patterns gezogen (Build 97)
    void dropOnGrid (const juce::String& key, double at);
    // Vor dem Ersetzen von Noten fragen: Ueberschreiben, nie wieder fragen, Abbrechen (Wunsch Housi 01.01.2027, Build 97)
    void confirmReplace (int count, const juce::String& what, std::function<void()> go);

    // Merkt sich, in welchem Hauptfenster zuletzt geklickt wurde: zu ihm gehoeren danach geoeffnete Fenster
    struct OwnerMark : juce::MouseListener
    {
        explicit OwnerMark (juce::Component& c) : comp (c) {}
        void mouseDown (const juce::MouseEvent&) override { Drummed::dialogOwner() = &comp; }
        juce::Component& comp;
    } ownerMark { *this };

    // Pattern-Vorschau mit Ton (Build 96)
    void togglePatternPreview (const juce::String& key);
    void refreshPatternPreview();                                // Pattern bearbeitet oder geloescht
    juce::String seenPreviewKey;
    bool seenPlaying = false;
    float patternListScroll = 0.0f;
    juce::String hoverPatternKey;                              // Maus ueber einer Zeile: Vorschau zeigt dieses Pattern
    static constexpr float patternRowH = 24.0f;
    int seenPatternLibVersion = -1;
    void choosePattern (const juce::String& key);

    void updatePatternButton();
    void savePatternFromSelection();
    void openPatterns();

    void lanesChanged();                                       // Auswahl geaendert: neu anordnen, Cursor nachfuehren, zeichnen
    std::set<int> lanesWithNotes() const;
    void updateStyleButton();
    int humanVelocity (int lane, double ppq, int orig) const;   // Humanizer (Build 79): Style-Velocity, orig < 0 = neue Note
    void applyHumanizer (int scope, bool confirmed = false);                            // 0 = alle Noten, 1 = Auswahl, 2 = gewaehlte Patterns der Song-Spur
    void reopenHumanizer (const juce::String& result);          // Tafel offen halten, result = Rueckmeldung (Build 86)
    juce::String humanResult;

    // Rueckgaengig fuer alles: Noten, Reihenfolge, Klappen, Hauptnoten, Namen (ganzer Zustand vorher / nachher)
    struct Snapshot
    {
        std::vector<Drummed::Note> notes;
        std::vector<int> order, laneOrder;
        std::vector<bool> collapsed;
        std::vector<int> laneNotes;
        std::vector<juce::String> laneNames, groupNames;
        std::vector<Drummed::SongPart> parts;                    // Songteile (Build 61)
        bool operator== (const Snapshot& o) const
        {
            // Klapp-Zustand ist nur Ansicht und zaehlt nicht als Aenderung
            return notes == o.notes && order == o.order && laneOrder == o.laneOrder
                && laneNotes == o.laneNotes && laneNames == o.laneNames && groupNames == o.groupNames && parts == o.parts;
        }
    };
    Snapshot takeSnapshot() const;
    void applySnapshot (const Snapshot& s);
    void commitSnapshot (const Snapshot& before);               // Schritt abschliessen, wenn sich etwas geaendert hat

    // Lanes verschieben (Ziehen in der Liste) und Grenze Lanes/Grid (Ziehen mit der Maus)
    int pressedLane = -1;
    bool laneDragged = false;
    float laneDragY = 0.0f, lanePressY = 0.0f;
    float lanesW = 150.0f;
    bool splitterDrag = false;
    juce::Rectangle<float> splitterArea() const;
    juce::OwnedArray<Drummed::StatusLamp> lamps;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrummedEditor)
};
