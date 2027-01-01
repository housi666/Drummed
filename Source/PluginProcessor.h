// Drummed v0.0.15.0 · Build 97 · 2027-01-01 · Pre-Alpha
// MIDI-Effekt: liest den Transport von Reaper, spielt die Noten des Grid-Editors im Takt aus
// (Kanal 10, kurze Noten) und reicht eingehendes MIDI unveraendert weiter.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include "DrumModel.h"
#include "ReaperHost.h"
#include "Diagnose.h"

class DrummedProcessor : public juce::AudioProcessor
{
public:
    DrummedProcessor();
    ~DrummedProcessor() override = default;

    void prepareToPlay (double sr, int) override { sampleRate = sr > 0.0 ? sr : 44100.0; }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override { return true; }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return true; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Transport des Hosts fuer die Anzeige (vom Audio-Thread geschrieben, vom Editor gelesen)
    struct Transport
    {
        std::atomic<double> bpm { 0.0 };          // 0 = unbekannt
        std::atomic<double> ppq { 0.0 };          // Position in Vierteln
        std::atomic<double> barStartPpq { 0.0 };  // Beginn des aktuellen Takts in Vierteln
        std::atomic<int>    sigNum { 4 }, sigDen { 4 };
        std::atomic<bool>   playing { false }, recording { false }, known { false }, looping { false };   // looping: Host-Loop (Build 64)
        std::atomic<juce::uint32> notesOut { 0 };  // Zaehler der ausgegebenen Noten (Anzeige MIDI Out)
    };
    Transport transport;

    // Messprotokoll (Diagnose.h): Audio-Bloecke, vom Editor-Timer einmal pro Sekunde ausgegeben
    std::atomic<double> diagMaxBlockMs { 0.0 }, diagMaxGapMs { 0.0 }, diagBlockLenMs { 0.0 };
    std::atomic<int> diagBlocks { 0 };
    double diagLastBlock = 0.0;                                   // nur Audio-Thread

    // Noten des Grid-Editors (im Reaper-Projekt gespeichert)
    Drummed::Pattern pattern;
    Drummed::SongTrack song;                                      // Songteile (Pattern-Spur, Build 61), im Projekt gespeichert
    juce::StringArray projectPatterns;                            // Patterns dieses Projekts (Liste rechts, Build 74), nur Message-Thread

    // Ziel-Mapping (Index in Drummed::targets(): EZD3, MT Power, GM und weitere), im Projekt gespeichert als Schluessel
    std::atomic<int> target { Drummed::targetEzd3 };

    // Ausgabenote je Lane und Ziel (Hauptnote aus dem Mapping des Ziels; -1 = keine Ausgabe). Im Projekt gespeichert.
    // Eigene Mappings: die Note steht im Mapping selbst (global, fuer alle Projekte gleich), nicht im Projekt
    int noteForLane (int lane, int t) const
    {
        if (Drummed::MappingRegistry::get().isCustom (t))
            return Drummed::MappingRegistry::get().laneNote (t, lane);
        return laneNotes[(size_t) juce::jlimit (0, Drummed::numTargets() - 1, t)][(size_t) juce::jlimit (0, Drummed::numLanes() - 1, lane)].load();
    }
    int noteForLane (int lane) const { return noteForLane (lane, target.load()); }
    void setNoteForLane (int lane, int note, int t)
    {
        if (Drummed::MappingRegistry::get().isCustom (t))
        {
            Drummed::MappingRegistry::get().setLaneNote (t, lane, note);   // aendert das eigene Mapping (Message-Thread)
            return;
        }
        laneNotes[(size_t) juce::jlimit (0, Drummed::numTargets() - 1, t)][(size_t) juce::jlimit (0, Drummed::numLanes() - 1, lane)]
            .store (note < 0 ? -1 : juce::jlimit (0, 127, note));
    }
    void setNoteForLane (int lane, int note) { setNoteForLane (lane, note, target.load()); }

    // Vorhoeren: Note sofort ausgeben (Klick auf eine Lane links), auch ohne laufenden Transport
    void previewNote (int note, int velocity = 100);

    // Pattern-Vorschau (Wunsch Housi 30.12.2026, Build 96): Pattern als Schleife ausgeben, solange der Host steht.
    // Startet der Host, endet sie. Aufrufe nur vom Message-Thread; false = Host spielt gerade.
    bool startPatternPreview (const juce::String& key, std::vector<Drummed::Note> notes, double lengthPpq);
    void updatePatternPreview (std::vector<Drummed::Note> notes, double lengthPpq);   // Pattern bearbeitet: laeuft weiter
    void stopPatternPreview() { loopOn.store (false); }
    double patternPreviewPos() const { return loopShown.load(); }                    // Viertel ab Anfang des Patterns
    juce::String patternPreviewKey() const { return loopOn.load() ? loopKey : juce::String(); }   // leer = keine Vorschau

    // Eigene Namen fuer Lanes und Gruppen (leer = Standardname); nur Message-Thread, im Projekt gespeichert
    juce::String laneName (int lane) const
    {
        const auto& n = laneNames[(size_t) juce::jlimit (0, Drummed::numLanes() - 1, lane)];
        return n.isNotEmpty() ? n : juce::String::fromUTF8 (Drummed::laneDefs()[(size_t) lane].name);
    }
    juce::String groupName (int group) const
    {
        const auto& n = groupNames[(size_t) juce::jlimit (0, Drummed::numGroups() - 1, group)];
        return n.isNotEmpty() ? n : juce::String::fromUTF8 (Drummed::groupDefs()[(size_t) group].name);
    }
    std::array<juce::String, Drummed::maxLanes> laneNames;
    std::array<juce::String, 16> groupNames;

    // Ansicht (Reihenfolge, zugeklappte Gruppen); nur Message-Thread, im Projekt gespeichert
    Drummed::LaneLayout layout;
    std::atomic<int> layoutVersion { 0 };       // erhoeht, wenn der Host einen Zustand geladen hat

    // Host an/aus (runder Knopf mit R): aus = Drummed spielt beim Abspielen keine Noten aus. Im Projekt gespeichert
    std::atomic<bool> hostOn { true };

    // Reaper-Transport (Play, Pause) fuer die runden Knoepfe unten; nur in Reaper (VST3) verfuegbar
    Drummed::ReaperHost reaperHost;
    juce::VST3ClientExtensions* getVST3ClientExtensions() override { return &reaperHost; }

private:
    void flushNoteOffs (juce::MidiBuffer& midi, int sampleOffset);

    std::array<std::array<std::atomic<int>, Drummed::maxLanes>, Drummed::maxTargets> laneNotes {};
    void resetLaneNotes();
    juce::SpinLock previewLock;
    std::vector<std::pair<int, int>> previewQueue;   // Note, Velocity (unter previewLock)

    // Pattern-Vorschau: Noten, Laenge und Position unter previewLock
    void renderPatternPreview (juce::MidiBuffer& midi, int numSamples);
    std::atomic<double> loopShown { 0.0 };           // Position fuer die Anzeige (Strich im Fenster Patterns)
    std::atomic<bool> loopOn { false };
    std::vector<Drummed::Note> loopNotes;
    double loopLen = 4.0, loopPos = 0.0;             // Viertel
    juce::String loopKey;                            // nur Message-Thread

    double sampleRate = 44100.0;
    bool wasPlaying = false, wasOn = true;
    double expectedPpq = -1.0;                    // erwartete Position am Anfang des naechsten Blocks (Sprung erkennen)

    // Noch auszugebende Note-Offs (nur Audio-Thread)
    struct PendingOff { int note; int samplesLeft; };
    std::array<PendingOff, 512> pending {};
    int numPending = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrummedProcessor)
};
