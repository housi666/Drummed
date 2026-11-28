// Drummed v0.0.2.1 · Build 19 · 2026-11-28 · Pre-Alpha
// Hauptfenster nach Layout-Skizze.html (F13). Gerüst: Aufteilung, Carbon-Stil, Zoom, Fusszeile, Transport-Anzeige.
// Grundfunktionen (Menue, Update, Tipps, Changelog, Support, Rechtstexte) sind verdrahtet.
// Die uebrigen Knoepfe sind noch ohne Funktion; Grid-Editor, Mapping und Ausgabe folgen in den naechsten Pre-Alpha-Schritten.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "CarbonLookAndFeel.h"
#include "DisplayStyle.h"
#include "UpdateChecker.h"

class DrummedEditor : public juce::AudioProcessorEditor,
                         private juce::Timer
{
public:
    explicit DrummedEditor (DrummedProcessor&);
    ~DrummedEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    // Entwurf: Hoehe 680, Breite frei (Regelwerk: Entwurfshoehe 680, Mindestbreite 780).
    // Alles wird mit uiScale() auf die echte Groesse skaliert, die Entwurfsbreite folgt der Fensterbreite.
    static constexpr float baseH = 680.0f, minDesignW = 780.0f;
    float uiScale() const { return juce::jmin ((float) getHeight() / baseH, (float) getWidth() / minDesignW); }
    float designWidth() const { return (float) getWidth() / uiScale(); }
    float currentSweep() const { return Drummed::globalSweep (designWidth(), baseH); }

    void timerCallback() override { repaint(); }

    Drummed::DisplayButton& makeButton (const juce::String& text, juce::Colour glow);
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
        juce::Rectangle<float> title, transport, song, lanes, grid, velo, styleBox, outlier, knob, status, phase;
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
    Drummed::UpdateChecker updateChecker;    // automatische Pruefung beim Oeffnen (nur wenn eingeschaltet)
    Drummed::UpdateInfo pendingUpdate;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrummedEditor)
};
