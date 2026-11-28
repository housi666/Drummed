// Drummed v0.0.4.0 · Build 29 · 2026-11-28 · Pre-Alpha
// Hauptfenster nach Layout-Skizze.html (F13): Aufteilung, Carbon-Stil, Zoom, Fusszeile, Transport-Anzeige,
// Grundfunktionen (Menue, Update, Tipps, Changelog, Support, Rechtstexte), Grid-Editor mit Velocity-Lane,
// Lane-Liste (Vorhoeren, Gruppen klappen/verschieben, Hauptnote waehlen), Status-Symbole und Infos beim Darueberfahren.
// Die uebrigen Knoepfe (Ansicht, Profil, Ziel-Mapping, Humanizer, Pinsel, Ausgabe) sind noch ohne Funktion.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "CarbonLookAndFeel.h"
#include "DisplayStyle.h"
#include "UpdateChecker.h"
#include "GridEditor.h"
#include "ButtonPopup.h"

namespace Drummed
{
    // Rundes Status-Symbol (Play, Pause, Rec, MIDI Out) als Glas-Knopf mit Leuchten; Info beim Darueberfahren
    class StatusLamp : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        enum Kind { play, pause, rec, midiOut };

        StatusLamp (Kind k, juce::Colour c, std::function<bool()> isOn, const juce::String& tip)
            : kind (k), colour (c), on (std::move (isOn))
        {
            setTooltip (tip);
            setInterceptsMouseClicks (true, false);
        }

        void paint (juce::Graphics& g) override
        {
            const bool lit = on && on();
            auto r = getLocalBounds().toFloat().reduced (3.0f);
            r = r.withSizeKeepingCentre (juce::jmin (r.getWidth(), r.getHeight()), juce::jmin (r.getWidth(), r.getHeight()));
            const float rad = r.getWidth() * 0.5f;

            if (lit)
            {
                g.setColour (colour.withAlpha (0.30f));
                g.fillEllipse (r.expanded (3.0f));
            }
            drawGlass (g, r, rad, lit ? colour : juce::Colour (0xff3a3d44));
            if (lit)
                drawGloss (g, r, rad, localSweep (r.getRight(), r.getBottom()));

            const auto ic = r.reduced (r.getWidth() * 0.30f);
            g.setColour (lit ? juce::Colours::white : juce::Colour (0xff8a8f9a));
            juce::Path p;
            switch (kind)
            {
                case play:  p.addTriangle (ic.getX() + ic.getWidth() * 0.15f, ic.getY(), ic.getX() + ic.getWidth() * 0.15f, ic.getBottom(),
                                           ic.getRight(), ic.getCentreY()); g.fillPath (p); break;
                case pause: g.fillRoundedRectangle (ic.getX() + ic.getWidth() * 0.1f, ic.getY(), ic.getWidth() * 0.28f, ic.getHeight(), 1.0f);
                            g.fillRoundedRectangle (ic.getRight() - ic.getWidth() * 0.38f, ic.getY(), ic.getWidth() * 0.28f, ic.getHeight(), 1.0f); break;
                case rec:   g.setColour (lit ? juce::Colours::white : juce::Colour (0xffb04040)); g.fillEllipse (ic.reduced (ic.getWidth() * 0.05f)); break;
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
    juce::String getTooltip() override;                           // Infos fuer gezeichnete Flaechen (Lane-Liste, Displays)

private:
    // Entwurf: Hoehe 680, Breite frei (Regelwerk: Entwurfshoehe 680, Mindestbreite 780).
    // Alles wird mit uiScale() auf die echte Groesse skaliert, die Entwurfsbreite folgt der Fensterbreite.
    static constexpr float baseH = 680.0f, minDesignW = 780.0f;
    float uiScale() const { return juce::jmin ((float) getHeight() / baseH, (float) getWidth() / minDesignW); }
    float designWidth() const { return (float) getWidth() / uiScale(); }
    float currentSweep() const { return Drummed::globalSweep (designWidth(), baseH); }

    void timerCallback() override;

    Drummed::DisplayButton& makeButton (const juce::String& text, juce::Colour glow, const juce::String& tip, bool active = false);
    void place (Drummed::DisplayButton& b, juce::Rectangle<float> designRect);

    void drawTitle (juce::Graphics&);
    void drawTransport (juce::Graphics&);
    void drawSongTrack (juce::Graphics&);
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
        juce::Rectangle<float> title, transport, song, lanes, grid, velo, styleBox, outlier, knob, status, phase, footerVersion;
    } A;

    Drummed::CarbonLookAndFeel carbonLnf;
    DrummedProcessor& processor;
    juce::Image weaveTile;
    juce::ComponentBoundsConstrainer constrainer;
    juce::TooltipWindow tooltips { this, 600 };

    juce::OwnedArray<Drummed::DisplayButton> buttons;
    Drummed::DisplayButton *bLanes {}, *bKompakt {}, *bBelegte {}, *bProfil {}, *bZiel {}, *bTipps {}, *bMenu {},
                           *bPlus {}, *bLock {}, *bAlle {}, *bAuswahl {}, *bSongTeil {}, *bAngleichen {}, *bAB {},
                           *bZiehen {}, *bSchreiben {}, *bChangelog {}, *bUpdate {};
    juce::Array<Drummed::DisplayButton*> pinsel;

    void showMenu();
    void showRasterChoice();
    void showNoteChoice (int lane);
    void showPopup (const juce::String& title, std::vector<Drummed::ButtonPopup::Item> items, int columns,
                    float buttonW, float buttonH, juce::Rectangle<float> anchor);
    std::unique_ptr<Drummed::ButtonPopup> popup;               // Knopf-Tafel (Menue, Raster, Hauptnote), liegt ueber dem Fenster
    juce::Rectangle<float> menuAnchor, rasterAnchor;           // Lage der Knoepfe (Entwurf) fuer die Tafeln
    Drummed::UpdateChecker updateChecker;    // automatische Pruefung beim Oeffnen (nur wenn eingeschaltet)
    Drummed::UpdateInfo pendingUpdate;

    // Grid-Editor
    void publishNotes();                                         // Arbeitskopie ans Pattern geben
    void commitNotes (std::vector<Drummed::Note> before);        // Schritt fuer Rueckgaengig
    void applyNotes (const std::vector<Drummed::Note>& notes);   // von Rueckgaengig / Wiederholen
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
    juce::Path logoPath;                                     // Schriftzug aus "Schriftzug und Icon.svg" (Entwurfskoordinaten)
    Drummed::DisplayButton *bRaster {}, *bUndo {}, *bRedo {}, *bEdit {}, *bSelect {};
    juce::OwnedArray<Drummed::StatusLamp> lamps;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrummedEditor)
};
