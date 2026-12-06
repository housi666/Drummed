// Drummed v0.0.12.7 · Build 68 · 2026-12-06 · Pre-Alpha
// Datenmodell des Grid-Editors: Lanes (Artikulationen mit Ausgabenote), Hauptnoten aus dem EZD3-Mapping,
// Gruppen-Ansicht (Reihenfolge, zugeklappt), Noten, Raster und das Pattern, das Editor und Audio-Thread gemeinsam nutzen.
#pragma once

#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>
#include <juce_events/juce_events.h>
#include <vector>
#include <array>
#include <atomic>
#include <algorithm>
#include <deque>
#include "BinaryData.h"

namespace Drummed
{
    // MIDI-Kanal der Ausgabe: 10 = GM-Schlagzeugkanal. EZdrummer 3 und MT Power hoeren standardmaessig auf allen Kanaelen.
    constexpr int outputChannel = 10;

    // Gruppen und Lanes. Standard-Ausgabenoten = Hauptnoten aus der RoadMap (MAPPING), gueltig fuer EZD3 und MT Power.
    // Die id ist der Schluessel im gespeicherten Projekt und darf nie geaendert werden (Anzeigename darf sich aendern).
    struct GroupDef { const char* name; juce::uint32 colour; };   // name als UTF-8
    // note = Standardnote EZD3, mtNote = Standardnote MT Power Drum Kit 2 (-1 = gibt es dort nicht, keine Ausgabe)
    struct LaneDef  { const char* id; const char* name; int note; int group; int mtNote; };

    // Ziel-Mapping je Drummed-Instanz (im Projekt gespeichert): fuer welches Drum-Plugin die Noten ausgegeben werden.
    // 0 = EZD3 und 1 = MT Power (gepruefte Mappings, eigene CSV), danach die Ziele aus DrumMaps.json (ab v0.0.7.0)
    enum Target { targetEzd3 = 0, targetMtPower = 1 };
    constexpr int maxTargets = 64;   // mitgeliefert 23, Rest fuer eigene Mappings

    inline const std::vector<GroupDef>& groupDefs()
    {
        static const std::vector<GroupDef> g {
            { "F\xc3\xbcsse", 0xffff4a4a },
            { "Snare",        0xffffd23a },
            { "Hi-Hat",       0xff4dd4ff },
            { "Toms",         0xff3dff7a },
            { "Becken",       0xffb466ff },
            { "Percussion",   0xffff8fd0 },   // seit Build 41 (One Shot, Shaker, Tambourine)
        };
        return g;
    }

    // Hoechstzahl Lanes (Platz in den Notentabellen fuer Audio-Thread und Mappings)
    constexpr int maxLanes = 128;
    // Die ersten 16 Lanes sind die bisherigen (bis Build 40): Knopf "Standard (16)" im Fenster Instrumente
    constexpr int numStandardLanes = 16;

    // Alle Schlaege aus dem EZD3-Mapping (Mapping_EZD3.csv, 66 verschiedene Instrument + Artikulation; Wunsch Housi 05.12.2026:
    // EZD3 als Vorlage). Gleiche Schlaege auf mehreren Noten = eine Lane, die anderen Noten sind als Hauptnote waehlbar.
    // Standardnote: die bisherige, sonst die tiefste Note im Bereich 33..59, sonst die tiefste ab 27, sonst die tiefste.
    inline const std::vector<LaneDef>& laneDefs()
    {
        static const std::vector<LaneDef> l {
            // ----- bisherige 16 Lanes (ids nie aendern) -----
            // MT-Power-Noten aus Mapping_MTPower.csv; nur dort abweichend, wo die EZD3-Note in MT Power etwas anderes spielt
            { "kick",        "Kick",       36, 0, 36 },
            { "snare",       "Center",     38, 1, 38 },
            { "rimshot",     "Rimshot",    40, 1, 40 },   // MT Power: 40 = Snare Alt 2 (wie bisher, F24)
            { "sidestick",   "Sidestick",  37, 1, 37 },
            { "snare_edge",  "Edge",       33, 1, -1 },   // nur EZD3 (MT Power: 33 = Kick Alt 1)
            { "snare_rim",   "Rim Only",   71, 1, -1 },   // nur EZD3 (MT Power hat kein Rim Only)
            { "hh_closed",   "Closed Tip", 42, 2, 42 },
            { "hh_open",     "Open Edge 2", 46, 2, 46 },  // bis Build 40 "Open"
            { "hh_pedal",    "Pedal",      44, 2, 65 },   // MT Power: 44 = Hi-Hat half open, Pedal chick = 65
            { "tom1",        "Tom 1",      48, 3, 48 },   // MT Power: Tom Hi
            { "tom3",        "Tom 3",      45, 3, 45 },   // MT Power: Tom Mid
            { "floor",       "Floor 2",    41, 3, 41 },   // EZD3 Floortom 2 (bis Build 40 "Floor"); MT Power: Tom Low
            { "crash2",      "Crash 3",    57, 4, 57 },   // id bleibt "crash2"; Note 57 ist laut EZD3-Mapping Crash 3 (MT Power: Crash R)
            { "china",       "China",      52, 4, 52 },
            { "ride",        "Ride",       51, 4, 51 },
            { "bell",        "Bell",       53, 4, 53 },

            // ----- dazu seit Build 41: alle weiteren Schlaege aus EZD3 -----
            // MT Power nur dort, wo dieselbe Note in MT Power denselben Schlag spielt (sonst -1 = keine Ausgabe)
            { "snare_zone",    "Zone Trigger",  6, 1, -1 },
            { "hh_closed_edge","Closed Edge",  65, 2, -1 },   // MT Power: 65 = Pedal chick, nicht dasselbe
            { "hh_tight_tip",  "Tight Tip",    63, 2, 63 },   // MT Power: Hi-Hat closed Alt 2
            { "hh_tight_edge", "Tight Edge",   62, 2, 62 },   // MT Power: Hi-Hat closed Alt 1
            { "hh_open_e0",    "Open Edge 0",  64, 2, -1 },
            { "hh_open_e1",    "Open Edge 1",  24, 2, -1 },
            { "hh_open_e3",    "Open Edge 3",  26, 2, -1 },
            { "hh_open_e4",    "Open Edge 4",  60, 2, 60 },   // MT Power: Hi-Hat open Alt 1
            { "hh_open_e5",    "Open Edge 5", 124, 2, -1 },
            { "hh_open_t0",    "Open Tip 0",   12, 2, -1 },
            { "hh_open_t1",    "Open Tip 1",   13, 2, -1 },
            { "hh_open_t2",    "Open Tip 2",   14, 2, -1 },
            { "hh_open_t3",    "Open Tip 3",   15, 2, -1 },
            { "hh_open_t4",    "Open Tip 4",   16, 2, -1 },
            { "hh_open_t5",    "Open Tip 5",   17, 2, -1 },
            { "hh_pedal_open", "Pedal Open",   23, 2, -1 },
            { "hh_edge_trig",  "Edge Trigger",  7, 2, -1 },
            { "hh_tip_trig",   "Tip Trigger",   8, 2, -1 },
            { "tom2",          "Tom 2",        47, 3, 47 },   // EZD3 Racktom 2; MT Power: Tom Mid Alt 1
            { "floor1",        "Floor 1",      43, 3, 43 },   // EZD3 Floortom 1; MT Power: Tom Low Alt 1
            { "tom1_rimshot",  "Tom 1 Rimshot", 82, 3, -1 },
            { "tom1_rimonly",  "Tom 1 Rim Only", 81, 3, -1 },
            { "tom2_rimshot",  "Tom 2 Rimshot", 80, 3, -1 },
            { "tom2_rimonly",  "Tom 2 Rim Only", 79, 3, -1 },
            { "tom3_rimshot",  "Tom 3 Rimshot", 78, 3, -1 },
            { "tom3_rimonly",  "Tom 3 Rim Only", 77, 3, -1 },
            { "floor1_rimshot","Floor 1 Rimshot", 75, 3, -1 },
            { "floor1_rimonly","Floor 1 Rim Only", 74, 3, -1 },
            { "floor2_rimshot","Floor 2 Rimshot", 73, 3, -1 },
            { "floor2_rimonly","Floor 2 Rim Only", 72, 3, -1 },
            { "crash1",        "Crash 1",      86, 4, -1 },
            { "crash1_bow",    "Crash 1 Bow",  84, 4, -1 },
            { "crash1_muted",  "Crash 1 Muted", 83, 4, -1 },
            { "c2_crash",      "Crash 2",      49, 4, 49 },   // MT Power: Crash L
            { "c2_bow",        "Crash 2 Bow",  27, 4, -1 },
            { "c2_muted",      "Crash 2 Muted", 50, 4, -1 },  // MT Power: 50 = Tom Hi Alt 1
            { "c3_bow",        "Crash 3 Bow",  31, 4, -1 },
            { "c3_muted",      "Crash 3 Muted", 58, 4, 58 },  // MT Power: Crash R choked
            { "c4_crash",      "Crash 4",      98, 4, -1 },
            { "c4_bow",        "Crash 4 Bow",  96, 4, -1 },
            { "c4_muted",      "Crash 4 Muted", 95, 4, -1 },
            { "china_bow",     "China Bow",   108, 4, -1 },
            { "china_muted",   "China Muted",  54, 4, -1 },
            { "splash",        "Splash",       55, 4, 55 },   // MT Power: Splash
            { "splash_muted",  "Splash Muted", 56, 4, -1 },
            { "ride_edge",     "Ride Edge",    59, 4, -1 },
            { "ride_muted",    "Ride Muted",  118, 4, -1 },
            { "perc_oneshot",  "One Shot",      1, 5, -1 },
            { "perc_shaker",   "Shaker",        2, 5, -1 },
            { "perc_tambourine","Tambourine",   3, 5, -1 },
        };
        return l;
    }

    inline int numLanes()  { return (int) laneDefs().size(); }
    inline int numGroups() { return (int) groupDefs().size(); }
    inline juce::Colour laneColour (int lane)   { return juce::Colour (groupDefs()[(size_t) laneDefs()[(size_t) lane].group].colour); }
    inline juce::Colour groupColour (int group) { return juce::Colour (groupDefs()[(size_t) group].colour); }

    inline int laneIndexForId (const juce::String& id)
    {
        for (int i = 0; i < numLanes(); ++i)
            if (id == laneDefs()[(size_t) i].id)
                return i;
        return -1;
    }

    // Standard-Reihenfolge der Lanes in ihrer Gruppe (Wunsch Housi 05.12.2026: logisch sortiert statt neue hinten angehaengt):
    // Hi-Hat geschlossen, offen, Pedal, Trigger; jeder Tom mit Rimshot und Rim Only darunter; Crash 1 bis 4, Splash, China, Ride
    inline const std::vector<int>& defaultLaneOrder()
    {
        static const std::vector<int> order = []
        {
            static const char* ids[] = {
                "kick",
                "snare", "rimshot", "sidestick", "snare_edge", "snare_rim", "snare_zone",
                "hh_closed", "hh_closed_edge", "hh_tight_tip", "hh_tight_edge",
                "hh_open_e0", "hh_open_e1", "hh_open", "hh_open_e3", "hh_open_e4", "hh_open_e5",
                "hh_open_t0", "hh_open_t1", "hh_open_t2", "hh_open_t3", "hh_open_t4", "hh_open_t5",
                "hh_pedal", "hh_pedal_open", "hh_tip_trig", "hh_edge_trig",
                "tom1", "tom1_rimshot", "tom1_rimonly", "tom2", "tom2_rimshot", "tom2_rimonly",
                "tom3", "tom3_rimshot", "tom3_rimonly", "floor1", "floor1_rimshot", "floor1_rimonly",
                "floor", "floor2_rimshot", "floor2_rimonly",
                "crash1", "crash1_bow", "crash1_muted", "c2_crash", "c2_bow", "c2_muted",
                "crash2", "c3_bow", "c3_muted", "c4_crash", "c4_bow", "c4_muted",
                "splash", "splash_muted", "china", "china_bow", "china_muted",
                "ride", "bell", "ride_edge", "ride_muted",
                "perc_oneshot", "perc_shaker", "perc_tambourine" };
            std::vector<int> o;
            for (auto* id : ids)
            {
                const int l = laneIndexForId (id);
                if (l >= 0 && std::find (o.begin(), o.end(), l) == o.end())
                    o.push_back (l);
            }
            for (int l = 0; l < numLanes(); ++l)                     // nicht aufgefuehrte (sollte es nicht geben) hinten
                if (std::find (o.begin(), o.end(), l) == o.end())
                    o.push_back (l);
            return o;
        }();
        return order;
    }

    // ---------- Mappings ----------
    // Gepruefte Ziele: Mapping_EZD3.csv (Note;Name;Instrument;Artikulation) und Mapping_MTPower.csv (Note;Name;Instrument;Rolle).
    // Weitere Ziele: DrumMaps.json (von Housi, 05.12.2026). GM gilt als Standard, alle anderen sind ungeprueft
    // (Quelle drumverter.com, normalisierte Bezeichnungen). Dort: instrument = Gruppe (Kick, Snare, Hi-Hat, Toms, Becken,
    // Percussion), articulation = Bezeichnung (z. B. "Rack Tom 1"), name = Notenname (60 = C3).
    struct MappingEntry { int note; juce::String name, instrument, articulation, group; };   // group: Kick, Snare, Hi-Hat, Toms, Becken, Percussion

    // Gruppe aus dem Instrumentnamen (EZD3: "Racktom 1", MT Power: "HH - Pedal chick", DrumMaps: schon die Gruppe)
    inline juce::String groupOfName (const juce::String& instrument)
    {
        for (auto* g : { "Kick", "Snare", "Hi-Hat", "Toms", "Becken", "Percussion" })
            if (instrument == g)
                return g;
        const auto s = instrument.toLowerCase();
        if (s.contains ("hi-hat") || s.contains ("hihat") || s.startsWith ("hh"))   return "Hi-Hat";
        if (s.contains ("kick"))                                                    return "Kick";
        if (s.contains ("snare") || s.contains ("side"))                            return "Snare";
        if (s.contains ("tom"))                                                     return "Toms";
        if (s.contains ("crash") || s.contains ("china") || s.contains ("ride") || s.contains ("bell")
            || s.contains ("splash") || s.contains ("stack") || s.contains ("cymbal"))
            return "Becken";
        return "Percussion";
    }

    inline std::vector<MappingEntry> parseMapping (const char* data, int size)
    {
        std::vector<MappingEntry> out;
        for (auto line : juce::StringArray::fromLines (juce::String::fromUTF8 (data, size)))
        {
            line = line.trim();
            if (line.isEmpty() || line.startsWith ("#") || line.startsWith ("Note"))
                continue;
            juce::StringArray f;
            f.addTokens (line, ";", "");
            if (f.size() >= 4 && f[0].containsOnly ("0123456789"))
                out.push_back ({ f[0].getIntValue(), f[1].trim(), f[2].trim(), f[3].trim(), groupOfName (f[2].trim()) });
        }
        return out;
    }

    // Art eines Ziel-Mappings: mitgeliefert und geprueft, mitgeliefert und ungeprueft, oder eigenes (von Housi erstellt)
    enum TargetKind { kindVerified = 0, kindUnverified = 1, kindCustom = 2 };

    struct TargetDef
    {
        juce::String key;            // im Projekt gespeichert: "ezd3", "mtpower", Schluessel aus DrumMaps.json oder "eigen-..."
        juce::String name, shortName, maker, source;
        int kind = kindUnverified;
        bool verified = false;       // false: Mapping ungeprueft (vor Gebrauch mit dem Plugin vergleichen); eigene gelten als geprueft
        bool hidden = false;         // eigenes Mapping geloescht (Index bleibt bis zum Neustart belegt)
        std::vector<MappingEntry> map;
        std::vector<int> defaults;   // Standard-Hauptnote je Lane (-1 = keine Ausgabe); eigene: siehe MappingRegistry::laneNote
        juce::File file;             // eigene: Datei in %APPDATA%\Drummed\Mappings
    };

    // Kurznamen fuer den Ziel-Knopf (Schluessel aus DrumMaps.json); unbekannte Schluessel zeigen den vollen Namen
    inline juce::String targetShortFor (const juce::String& key, const juce::String& name)
    {
        static const std::vector<std::pair<const char*, const char*>> s {
            { "general-midi", "GM" },               { "superior-drummer-3", "SD3" },      { "ezdrummer-2", "EZD2" },
            { "addictive-drums-2", "AD2" },         { "ssd-5", "SSD 5" },                 { "bfd-3", "BFD3" },
            { "ggd-invasion", "GGD Invasion" },     { "ggd-modern-massive-2", "GGD M&M 2" }, { "ugritone-kvlt-2", "KVLT 2" },
            { "perfect-drums", "Perfect Drums" },   { "mixwave-duplantier", "Duplantier" }, { "mixwave-archey", "Archey" },
            { "bogren-krimh", "Krimh" },            { "odeholm", "Odeholm" },             { "solemn-tones-mjolnir", "Mj\xc3\xb6lnir" },
            { "ml-drums", "ML Drums" },             { "ni-studio-drummer", "Studio Drummer" }, { "logic-pro-drummer", "Logic Drummer" },
            { "guitar-pro", "Guitar Pro" },         { "roland-td-27", "TD-27" },          { "alesis-nitro", "Alesis" } };
        for (auto& p : s)
            if (key == p.first)
                return juce::String::fromUTF8 (p.second);
        return name;
    }

    // Standard-Hauptnote je Lane fuer Ziele aus DrumMaps.json: erste vorhandene Bezeichnung der Liste; gibt es sie auf
    // mehreren Noten, die Note am naechsten bei der GM-Note der Lane (z. B. Kick 36 statt 35). Nichts gefunden: -1.
    inline int derivedDefault (const std::vector<MappingEntry>& map, const char* laneId)
    {
        struct Pref { const char* id; int gm; std::vector<const char*> labels; };
        static const std::vector<Pref> prefs {
            { "kick",       36, { "Kick" } },
            { "snare",      38, { "Snare" } },
            { "rimshot",    40, { "Snare Rimshot" } },
            { "sidestick",  37, { "Side Stick" } },
            { "snare_edge", 33, { "Snare (Side)" } },
            { "snare_rim",  71, { "Snare Rim" } },
            { "hh_closed",  42, { "Hi-Hat Closed", "Hi-Hat Closed Tip", "Hi-Hat Closed Edge" } },
            { "hh_open",    46, { "Hi-Hat Open 2", "Hi-Hat Open 2 Edge", "Hi-Hat Open 1", "Hi-Hat Open 1 Edge" } },
            { "hh_pedal",   44, { "Hi-Hat Pedal" } },
            { "tom1",       48, { "Rack Tom 1" } },
            { "tom3",       45, { "Rack Tom 3", "Rack Tom 2" } },
            { "floor",      41, { "Floor Tom 2", "Floor Tom 1" } },
            { "crash2",     57, { "Crash 2", "Crash 1" } },
            { "china",      52, { "China 1", "China" } },
            { "ride",       51, { "Ride" } },
            { "bell",       53, { "Ride Bell", "Bell 1" } } };
        for (const auto& p : prefs)
        {
            if (juce::String (p.id) != laneId)
                continue;
            for (auto* label : p.labels)
            {
                int best = -1;
                for (const auto& e : map)
                    if (e.articulation == label && (best < 0 || std::abs (e.note - p.gm) < std::abs (best - p.gm)))
                        best = e.note;
                if (best >= 0)
                    return best;
            }
        }
        return -1;
    }

    // ---------- Mapping-Register: mitgelieferte und eigene Ziel-Mappings ----------
    // Reihenfolge: 0 EZD3, 1 MT Power (eigene CSV), danach DrumMaps.json (GM und ungepruefte), danach eigene Mappings.
    // Eigene liegen als .drummedmap (JSON) in %APPDATA%\Drummed\Mappings und gelten in allen Projekten; das Projekt
    // speichert zusaetzlich eine Kopie des gewaehlten eigenen Mappings (siehe PluginProcessor).
    // Indizes bleiben waehrend der Sitzung gleich (Loeschen blendet nur aus). Struktur nur im Message-Thread aendern;
    // der Audio-Thread liest nur isCustom und laneNote (atomar).
    class MappingRegistry : public juce::ChangeBroadcaster
    {
    public:
        static MappingRegistry& get()
        {
            static MappingRegistry r;
            return r;
        }

        int size() const                     { return count.load(); }
        int getVersion() const               { return version.load(); }   // steigt bei jeder Aenderung (Hauptfenster neu zeichnen)
        const TargetDef& at (int t) const    { return list[(size_t) juce::jlimit (0, size() - 1, t)]; }
        bool isCustom (int t) const          { return t >= 0 && t < maxTargets && custom[(size_t) t].load(); }

        int laneNote (int t, int lane) const
        {
            return notes[(size_t) juce::jlimit (0, maxTargets - 1, t)][(size_t) juce::jlimit (0, maxLanes - 1, lane)].load();
        }

        // Hauptnote einer Lane in einem eigenen Mapping setzen und sofort speichern (Message-Thread)
        void setLaneNote (int t, int lane, int note)
        {
            if (! isCustom (t))
                return;
            auto& slot = notes[(size_t) t][(size_t) juce::jlimit (0, maxLanes - 1, lane)];
            const int value = note < 0 ? -1 : juce::jlimit (0, 127, note);
            if (slot.load() == value)
                return;                        // unveraendert: nicht speichern (Build 52, F30: 66 Dateizugriffe pro Klick)
            if (value < 0 && slot.load() >= 0)  // Ausschalten: Note bleibt hinterlegt (Wunsch Housi 06.12.2026, Build 56)
                kept[(size_t) t][(size_t) juce::jlimit (0, maxLanes - 1, lane)].store (slot.load());
            slot.store (value);
            save (t);
            changed();
        }

        // Hinterlegte Note einer ausgeschalteten Lane (eigenes Mapping), -1 = keine
        int keptNote (int t, int lane) const
        {
            if (! isCustom (t))
                return -1;
            return kept[(size_t) juce::jlimit (0, maxTargets - 1, t)][(size_t) juce::jlimit (0, maxLanes - 1, lane)].load();
        }

        // Aus/An umschalten: Aus merkt sich die Note, An holt sie zurueck
        void toggleLane (int t, int lane)
        {
            if (laneNote (t, lane) >= 0)
                setLaneNote (t, lane, -1);
            else if (keptNote (t, lane) >= 0)
                setLaneNote (t, lane, keptNote (t, lane));
        }

        int indexForKey (const juce::String& key) const
        {
            for (int t = 0; t < size(); ++t)
                if (list[(size_t) t].key == key && ! list[(size_t) t].hidden)
                    return t;
            return -1;
        }

        static juce::File folder()
        {
            return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                       .getChildFile ("Drummed").getChildFile ("Mappings");
        }

        // Neues eigenes Mapping: Kopie von t (Notennamen und Hauptnoten) oder leer (from < 0: alle Lanes Aus)
        int createCustom (const juce::String& name, int from)
        {
            TargetDef d;
            d.key = "eigen-" + juce::Uuid().toString().substring (0, 12);
            d.name = name;
            d.kind = kindCustom;
            d.verified = true;
            std::vector<int> laneNotes ((size_t) numLanesInModel(), -1);
            if (from >= 0 && from < size())
            {
                const auto& src = at (from);
                d.map = src.map;
                d.source = "Kopie von " + src.name;
                for (int l = 0; l < numLanesInModel(); ++l)
                    laneNotes[(size_t) l] = noteOf (from, l);
            }
            else
            {
                d.source = "Neu erstellt";
            }
            return add (std::move (d), laneNotes, true);
        }

        void rename (int t, const juce::String& newName)
        {
            if (! isCustom (t) || newName.trim().isEmpty())
                return;
            auto& d = list[(size_t) t];
            d.name = newName.trim();
            d.shortName = shortFor (d.name);
            save (t);
            changed();
        }

        // Eigenes Mapping loeschen: Datei weg, Eintrag ausgeblendet (Projekte mit diesem Mapping behalten ihre Kopie)
        void remove (int t)
        {
            if (! isCustom (t))
                return;
            auto& d = list[(size_t) t];
            d.file.deleteFile();
            d.hidden = true;
            changed();
        }

        // ---------- Datei-Format .drummedmap (JSON) ----------
        juce::String toJson (int t) const
        {
            const auto& d = at (t);
            juce::DynamicObject::Ptr o = new juce::DynamicObject();
            o->setProperty ("format", "Drummed-Mapping");
            o->setProperty ("version", 1);
            o->setProperty ("key", d.key);
            o->setProperty ("name", d.name);
            o->setProperty ("source", d.source);
            juce::DynamicObject::Ptr lanes = new juce::DynamicObject();
            for (int l = 0; l < numLanesInModel(); ++l)
                lanes->setProperty (laneIdOf (l), noteOf (t, l));
            o->setProperty ("lanes", juce::var (lanes.get()));
            juce::DynamicObject::Ptr off = new juce::DynamicObject();   // ausgeschaltete Lanes: hinterlegte Note (seit Build 56)
            for (int l = 0; l < numLanesInModel(); ++l)
                if (noteOf (t, l) < 0 && keptNote (t, l) >= 0)
                    off->setProperty (laneIdOf (l), keptNote (t, l));
            if (off->getProperties().size() > 0)
                o->setProperty ("off", juce::var (off.get()));
            juce::Array<juce::var> arr;
            for (const auto& e : d.map)
            {
                juce::DynamicObject::Ptr n = new juce::DynamicObject();
                n->setProperty ("note", e.note);
                n->setProperty ("name", e.name);
                n->setProperty ("instrument", e.instrument);
                n->setProperty ("label", e.articulation);
                n->setProperty ("group", e.group);
                arr.add (juce::var (n.get()));
            }
            o->setProperty ("notes", arr);
            return juce::JSON::toString (juce::var (o.get()));
        }

        // Mapping aus JSON uebernehmen. keepKey: Schluessel behalten (Kopie aus dem Projekt), sonst neuer Schluessel (Import).
        // Rueckgabe: Index oder -1 (kein Drummed-Mapping)
        int addFromJson (const juce::String& text, bool keepKey)
        {
            const auto v = juce::JSON::parse (text);
            if (v.getProperty ("format", {}).toString() != "Drummed-Mapping")
                return -1;
            TargetDef d;
            d.key = keepKey ? v.getProperty ("key", {}).toString() : juce::String();
            if (! d.key.startsWith ("eigen-"))
                d.key = "eigen-" + juce::Uuid().toString().substring (0, 12);
            d.name = v.getProperty ("name", "Eigenes Mapping").toString().trim();
            if (d.name.isEmpty())
                d.name = "Eigenes Mapping";
            d.source = v.getProperty ("source", {}).toString();
            d.kind = kindCustom;
            d.verified = true;
            if (auto* arr = v.getProperty ("notes", {}).getArray())
                for (auto& n : *arr)
                {
                    const int note = (int) n.getProperty ("note", -1);
                    if (note < 0 || note > 127)
                        continue;
                    MappingEntry e { note, n.getProperty ("name", {}).toString(), n.getProperty ("instrument", {}).toString(),
                                     n.getProperty ("label", {}).toString(), n.getProperty ("group", {}).toString() };
                    if (e.group.isEmpty())
                        e.group = groupOfInstrument (e.instrument);
                    d.map.push_back (e);
                }
            std::vector<int> laneNotes ((size_t) numLanesInModel(), -1);
            const auto lanes = v.getProperty ("lanes", {});
            for (int l = 0; l < numLanesInModel(); ++l)
            {
                const auto n = lanes.getProperty (laneIdOf (l), -1);
                laneNotes[(size_t) l] = juce::jlimit (-1, 127, (int) n);
            }
            std::vector<int> keptNotes ((size_t) numLanesInModel(), -1);
            const auto off = v.getProperty ("off", {});
            for (int l = 0; l < numLanesInModel(); ++l)
                if (laneNotes[(size_t) l] < 0)
                    keptNotes[(size_t) l] = juce::jlimit (-1, 127, (int) off.getProperty (laneIdOf (l), -1));
            return add (std::move (d), laneNotes, true, keptNotes);
        }

        // Exportieren: jedes Mapping (auch mitgelieferte) als .drummedmap
        bool exportTo (int t, const juce::File& f) const   { return f.replaceWithText (toJson (t)); }
        int importFrom (const juce::File& f)                { return addFromJson (f.loadFileAsString(), false); }

        // Hauptnote einer Lane in Mapping t (mitgeliefert: Standardnote, eigen: eingestellte Note)
        int noteOf (int t, int lane) const
        {
            if (isCustom (t))
                return laneNote (t, lane);
            const auto& d = at (t).defaults;
            return lane >= 0 && lane < (int) d.size() ? d[(size_t) lane] : -1;
        }

        // Zuordnung Instrument -> Gruppe (Kick, Snare, Hi-Hat, Toms, Becken, Percussion) fuer EZD3, MT Power und eigene
        static juce::String groupOfInstrument (const juce::String& instrument) { return groupOfName (instrument); }

    private:
        MappingRegistry()
        {
            for (auto& c : custom) c.store (false);
            for (auto& row : notes) for (auto& n : row) n.store (-1);
            for (auto& row : kept) for (auto& n : row) n.store (-1);

            TargetDef ezd3 { "ezd3", "EZdrummer 3", "EZD3", "Toontrack", "Mapping_EZD3.csv (Export aus EZD3, Kit Bright Room)",
                             kindVerified, true, false,
                             parseMapping (BinaryData::Mapping_EZD3_csv, BinaryData::Mapping_EZD3_csvSize), {}, {} };
            TargetDef mt   { "mtpower", "MT Power Drum Kit 2", "MT Power", "Manda Audio", "Mapping_MTPower.csv (aus dem Plugin abgelesen)",
                             kindVerified, true, false,
                             parseMapping (BinaryData::Mapping_MTPower_csv, BinaryData::Mapping_MTPower_csvSize), {}, {} };
            for (int l = 0; l < numLanesInModel(); ++l)
            {
                ezd3.defaults.push_back (laneNoteEzd3 (l));
                mt.defaults.push_back (laneNoteMt (l));
            }
            add (std::move (ezd3), {}, false);
            add (std::move (mt), {}, false);

            auto json = juce::JSON::parse (juce::String::fromUTF8 (BinaryData::DrumMaps_json, BinaryData::DrumMaps_jsonSize));
            if (auto* maps = json.getProperty ("maps", {}).getDynamicObject())
                for (auto& prop : maps->getProperties())
                {
                    const juce::String key = prop.name.toString();
                    if (key == "ezdrummer-3" || key == "mt-power-drum-kit-2")
                        continue;                                    // EZD3 und MT Power kommen aus den eigenen CSV
                    const auto& m = prop.value;
                    TargetDef t;
                    t.key = key;
                    t.name = m.getProperty ("name", key).toString();
                    t.maker = m.getProperty ("maker", {}).toString();
                    t.source = m.getProperty ("source", {}).toString();
                    t.verified = m.getProperty ("status", {}).toString() == "Standard";
                    t.kind = t.verified ? kindVerified : kindUnverified;
                    t.shortName = targetShortFor (key, t.name);
                    if (auto* arr = m.getProperty ("notes", {}).getArray())
                        for (auto& n : *arr)
                        {
                            const int note = (int) n.getProperty ("note", -1);
                            const auto grp = n.getProperty ("group", {}).toString();
                            if (note >= 0 && note <= 127)
                                t.map.push_back ({ note, n.getProperty ("note_c3", {}).toString(), juce::String(),   // Instrument leer: Bezeichnung ist schon vollstaendig
                                                   n.getProperty ("label", {}).toString(), grp });
                        }
                    for (int l = 0; l < numLanesInModel(); ++l)
                        t.defaults.push_back (derivedDefault (t.map, laneIdOf (l)));
                    add (std::move (t), {}, false);
                }

            // Eigene Mappings aus %APPDATA%\Drummed\Mappings (beim Laden nichts schreiben; doppelte Schluessel: erste Datei gilt)
            loading = true;
            for (auto& f : folder().findChildFiles (juce::File::findFiles, false, "*.drummedmap"))
            {
                const auto text = f.loadFileAsString();
                if (indexForKey (juce::JSON::parse (text).getProperty ("key", {}).toString()) >= 0)
                    continue;
                const int t = addFromJson (text, true);
                if (t >= 0)
                    list[(size_t) t].file = f;
            }
            loading = false;
        }

        static juce::String shortFor (const juce::String& name)
        {
            return name.length() > 16 ? name.substring (0, 15).trimEnd() + juce::String::fromUTF8 ("\xe2\x80\xa6") : name;
        }

        int add (TargetDef d, const std::vector<int>& laneNotes, bool isCustomMap, const std::vector<int>& keptNotes = {})
        {
            const juce::ScopedLock sl (lock);
            const int existing = isCustomMap ? indexForKey (d.key) : -1;
            if (existing >= 0)
                return existing;                                      // schon da (z. B. Kopie aus dem Projekt): das globale gilt
            if (size() >= maxTargets)
                return -1;
            const int t = size();
            if (d.shortName.isEmpty())
                d.shortName = shortFor (d.name);
            if (isCustomMap)
            {
                d.file = folder().getChildFile (d.key + ".drummedmap");
                for (int l = 0; l < maxLanes; ++l)            // vorher 64: Lanes 65 und 66 gingen verloren (Fix Build 56)
                {
                    notes[(size_t) t][(size_t) l].store (l < (int) laneNotes.size() ? laneNotes[(size_t) l] : -1);
                    kept[(size_t) t][(size_t) l].store (l < (int) keptNotes.size() ? keptNotes[(size_t) l] : -1);
                }
            }
            list.push_back (std::move (d));
            custom[(size_t) t].store (isCustomMap);
            count.store (t + 1);
            if (isCustomMap && ! loading)
            {
                save (t);
                changed();
            }
            return t;
        }

        void save (int t) const
        {
            if (! isCustom (t) || loading)
                return;
            const auto& d = list[(size_t) t];
            if (d.hidden)
                return;
            d.file.getParentDirectory().createDirectory();
            d.file.replaceWithText (toJson (t));
        }

        // Zugriff auf die Lane-Definitionen (stehen in DrumModel.h vor dieser Klasse)
        static int numLanesInModel();
        static const char* laneIdOf (int lane);
        static int laneNoteEzd3 (int lane);
        static int laneNoteMt (int lane);

        void changed()                        { version.fetch_add (1); if (! loading) sendChangeMessage(); }
        std::atomic<int> version { 0 };
        bool loading = false;                 // true waehrend des Einlesens beim Start: nichts speichern
        juce::CriticalSection lock;
        std::deque<TargetDef> list;
        std::atomic<int> count { 0 };
        std::array<std::atomic<bool>, maxTargets> custom;
        std::array<std::array<std::atomic<int>, maxLanes>, maxTargets> notes;
        std::array<std::array<std::atomic<int>, maxLanes>, maxTargets> kept;   // hinterlegte Note bei Aus (Build 56)
    };

    inline int MappingRegistry::numLanesInModel()      { return (int) laneDefs().size(); }
    inline const char* MappingRegistry::laneIdOf (int l) { return laneDefs()[(size_t) l].id; }
    inline int MappingRegistry::laneNoteEzd3 (int l)   { return laneDefs()[(size_t) l].note; }
    inline int MappingRegistry::laneNoteMt (int l)     { return laneDefs()[(size_t) l].mtNote; }

    inline int numTargets()                  { return MappingRegistry::get().size(); }
    inline const TargetDef& targetDef (int t) { return MappingRegistry::get().at (t); }
    inline juce::String targetShort (int t)  { return targetDef (t).shortName; }
    inline juce::String targetName (int t)   { return targetDef (t).name; }
    inline bool targetVerified (int t)       { return targetDef (t).verified; }
    inline bool targetCustom (int t)         { return MappingRegistry::get().isCustom (t); }

    inline int targetIndexForKey (const juce::String& key)
    {
        const int t = MappingRegistry::get().indexForKey (key);
        return t >= 0 ? t : (int) targetEzd3;
    }

    inline const std::vector<MappingEntry>& ezd3Mapping()    { return targetDef (targetEzd3).map; }
    inline const std::vector<MappingEntry>& mtPowerMapping() { return targetDef (targetMtPower).map; }
    inline const std::vector<MappingEntry>& mappingFor (int target) { return targetDef (target).map; }

    // Standard-Hauptnote (eigene Mappings: die im Mapping eingestellte Note)
    inline int defaultNote (int lane, int target) { return MappingRegistry::get().noteOf (target, lane); }

    // Gruppe der Lane (Fuesse, Snare, Hi-Hat, Toms, Becken) als Gruppenname der Mappings
    inline juce::String mapGroupForLane (int lane)
    {
        static const char* names[] = { "Kick", "Snare", "Hi-Hat", "Toms", "Becken", "Percussion" };
        const int g = laneDefs()[(size_t) lane].group;
        return g >= 0 && g < 6 ? names[g] : "";
    }

    // Waehlbare Hauptnoten einer Lane im Mapping des Ziels:
    // EZD3: gleiches Instrument und gleiche Artikulation wie die Standardnote (z. B. Kick: 34, 35, 36; Ride Bell: 15 Noten).
    // MT Power: gleiches Instrument (Main, Alt 1, Alt 2; z. B. Kick: 33, 35, 36). Leer, wenn es den Schlag im Ziel nicht gibt.
    // Alle anderen (DrumMaps.json, eigene): alle Noten derselben Gruppe (z. B. alle Toms), auch ohne Standardnote.
    inline std::vector<MappingEntry> noteChoices (int lane, int target)
    {
        const auto& map = mappingFor (target);
        if (target != targetEzd3 && target != targetMtPower)
        {
            const auto grp = mapGroupForLane (lane);
            std::vector<MappingEntry> out;
            for (const auto& e : map)
                if (e.group == grp)
                    out.push_back (e);
            std::sort (out.begin(), out.end(), [] (const MappingEntry& a, const MappingEntry& b) { return a.note < b.note; });
            return out;
        }
        const int def = defaultNote (lane, target);
        if (def < 0)
            return {};
        const MappingEntry* base = nullptr;
        for (const auto& e : map)
            if (e.note == def)
                base = &e;
        if (base == nullptr)
            return { { def, {}, {}, {}, {} } };
        std::vector<MappingEntry> out;
        for (const auto& e : map)
            if (e.instrument == base->instrument && (target == targetMtPower || e.articulation == base->articulation))
                out.push_back (e);
        return out;
    }

    // Bezeichnung einer Mapping-Note: "Rack Tom 1" (DrumMaps, ohne Instrument), "Kick Hit" (EZD3), "Kick Main" (MT Power)
    inline juce::String entryLabel (const MappingEntry& e)
    {
        if (e.instrument.isEmpty())
            return e.articulation;
        return e.articulation.isEmpty() ? e.instrument : e.instrument + " " + e.articulation;
    }

    // Text einer Note in der Hauptnoten-Auswahl: EZD3 Notenname (C1), MT Power Rolle (Main), sonst Bezeichnung
    inline juce::String choiceLabel (const MappingEntry& e, int target)
    {
        if (target == targetEzd3)    return e.name;
        if (target == targetMtPower) return e.articulation;
        return entryLabel (e);
    }

    // Notenname nach Toontrack (C1 = 36), fuer Noten ohne Eintrag im Mapping
    inline juce::String plainNoteName (int note)
    {
        static const char* n[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return note < 0 ? juce::String ("-") : juce::String (n[note % 12]) + juce::String (note / 12 - 2);
    }

    // Name einer Note im Mapping des Ziels (EZD3: Notenname wie C1, MT Power: Instrument und Rolle, sonst Bezeichnung)
    inline juce::String noteName (int note, int target = targetEzd3)
    {
        for (const auto& e : mappingFor (target))
            if (e.note == note)
                return target == targetEzd3 ? e.name : target == targetMtPower ? e.instrument + " " + e.articulation : entryLabel (e);
        return {};
    }

    // ---------- Ansicht: Reihenfolge der Gruppen, zugeklappte Gruppen, eingeblendete Lanes, senkrechter Bildlauf ----------
    // Hoehen in Entwurfskoordinaten. Sichtbar ist viewH (Grid-Hoehe 382); was nicht Platz hat, wird gescrollt (seit Build 41).
    // Die y-Werte in rows sind schon um scrollY verschoben (Ansichtskoordinaten), Zeilen ausserhalb werden abgeschnitten.
    constexpr float lanesTopPad = 2.0f, groupHeaderH = 15.0f, laneRowH = 19.0f;

    struct LaneLayout
    {
        struct Row { bool header; int group; int lane; float y; float h; };
        static constexpr float noRow = -1.0e6f;   // laneY / headerY: Lane oder Gruppe hat keine Zeile (zugeklappt, ausgeblendet)

        std::vector<int> order;          // Gruppen von oben nach unten
        std::vector<bool> collapsed;     // je Gruppe (Index = Gruppe)
        std::vector<int> laneOrder;      // alle Lanes in Anzeige-Reihenfolge (innerhalb ihrer Gruppe verschiebbar)
        std::vector<bool> shown;         // je Lane: eingeblendet (Fenster Instrumente, im Projekt gespeichert)
        std::vector<Row> rows;
        float scrollY = 0.0f, viewH = 382.0f, contentH = 0.0f;
        float laneH = laneRowH;          // Zeilenhoehe der Lanes, Hoehen-Zoom (Alt + Mausrad, Build 68), im Projekt gespeichert
        static constexpr float minLaneH = 12.0f, maxLaneH = 48.0f;

        // Hoehen-Zoom: Lane-Hoehe mal factor, die Zeile unter anchorY (Ansichtskoordinate) bleibt moeglichst an ihrem Platz
        void zoomHeight (float factor, float anchorY)
        {
            const float oldH = laneH;
            const float newH = juce::jlimit (minLaneH, maxLaneH, std::round (laneH * factor));
            if (newH == oldH)
                return;
            const float contentY = scrollY + anchorY;
            laneH = newH;
            scrollY = contentY * (newH / oldH) - anchorY;
            relayout();
        }
        void setLaneHeight (float h) { laneH = juce::jlimit (minLaneH, maxLaneH, h); relayout(); }

        LaneLayout()
        {
            for (int g = 0; g < numGroups(); ++g)
                order.push_back (g);
            collapsed.assign ((size_t) numGroups(), false);
            laneOrder = defaultLaneOrder();
            setAllShown();                                            // Standard: alle Lanes ein (Wunsch Housi, Build 42)
        }

        void setAllShown()
        {
            shown.assign ((size_t) numLanes(), true);
            relayout();
        }

        // Knopf Standard (16): die bisherigen 16 Lanes eingeblendet, alle weiteren aus
        void setStandardShown()
        {
            shown.assign ((size_t) numLanes(), false);
            for (int l = 0; l < numLanes() && l < numStandardLanes; ++l)
                shown[(size_t) l] = true;
            relayout();
        }

        bool isShown (int lane) const { return lane >= 0 && lane < (int) shown.size() && shown[(size_t) lane]; }
        // Lane steht in der Liste: eingeblendet und nicht im eigenen Mapping auf Aus (ohne Noten), Wunsch Housi 06.12.2026, Build 63
        std::vector<bool> mapOff;
        bool listed (int lane) const { return isShown (lane) && ! (lane < (int) mapOff.size() && mapOff[(size_t) lane]); }

        int shownInGroup (int group) const
        {
            int c = 0;
            for (int l = 0; l < numLanes(); ++l)
                if (laneDefs()[(size_t) l].group == group && listed (l))
                    ++c;
            return c;
        }

        void relayout()
        {
            rows.clear();
            float y = lanesTopPad;
            for (int g : order)
            {
                if (shownInGroup (g) == 0)
                    continue;                                         // Gruppe ohne eingeblendete Lane: kein Kopf
                rows.push_back ({ true, g, -1, y, groupHeaderH });
                y += groupHeaderH;
                if (collapsed[(size_t) g])
                    continue;
                for (int l : laneOrder)
                    if (laneDefs()[(size_t) l].group == g && listed (l))
                    {
                        rows.push_back ({ false, g, l, y, laneH });
                        y += laneH;
                    }
            }
            contentH = y + lanesTopPad;
            scrollY = juce::jlimit (0.0f, maxScroll(), scrollY);
            for (auto& r : rows)
                r.y -= scrollY;
        }

        float maxScroll() const              { return juce::jmax (0.0f, contentH - viewH); }
        void setScroll (float y)             { scrollY = y; relayout(); }
        void scrollBy (float d)              { setScroll (scrollY + d); }

        // Zeile einer Lane in den sichtbaren Bereich holen (Tastatur-Cursor)
        void ensureLaneVisible (int lane)
        {
            for (const auto& r : rows)
                if (! r.header && r.lane == lane)
                {
                    if (r.y < 0.0f)                 setScroll (scrollY + r.y - groupHeaderH);
                    else if (r.y + r.h > viewH)     setScroll (scrollY + r.y + r.h - viewH);
                    return;
                }
        }

        // Lanes mit Noten immer einblenden (z. B. nach Pattern einsetzen oder Laden). Rueckgabe: etwas geaendert
        template <typename NoteList>
        bool showLanesWithNotes (const NoteList& notes)
        {
            bool any = false;
            for (const auto& n : notes)
                if (n.lane >= 0 && n.lane < (int) shown.size() && ! shown[(size_t) n.lane])
                {
                    shown[(size_t) n.lane] = true;
                    any = true;
                }
            if (any)
                relayout();
            return any;
        }

        // Lane innerhalb ihrer Gruppe verschieben: neue Position unter den EINGEBLENDETEN Lanes der Gruppe (0 = oberste)
        void moveLane (int lane, int newIndexAmongShown)
        {
            const int grp = laneDefs()[(size_t) lane].group;
            std::vector<int> inGroup;
            for (int l : laneOrder)
                if (laneDefs()[(size_t) l].group == grp && l != lane)
                    inGroup.push_back (l);
            // Einfuegestelle: vor der newIndex-ten eingeblendeten Lane, sonst hinter der letzten eingeblendeten
            int pos = (int) inGroup.size(), seen = 0, lastShown = -1;
            for (int i = 0; i < (int) inGroup.size(); ++i)
                if (listed (inGroup[(size_t) i]))
                {
                    if (seen == newIndexAmongShown) { pos = i; break; }
                    ++seen;
                    lastShown = i;
                }
            if (seen < newIndexAmongShown || pos == (int) inGroup.size())
                pos = lastShown + 1;
            pos = juce::jlimit (0, (int) inGroup.size(), pos);
            inGroup.insert (inGroup.begin() + pos, lane);

            // Gruppen-Lanes in der neuen Reihenfolge an ihre bisherigen Plaetze in laneOrder schreiben
            size_t k = 0;
            for (auto& l : laneOrder)
                if (laneDefs()[(size_t) l].group == grp)
                    l = inGroup[k++];
            relayout();
        }

        juce::String laneOrderToString() const
        {
            juce::StringArray s;
            for (int l : laneOrder) s.add (laneDefs()[(size_t) l].id);
            return s.joinIntoString (",");
        }

        void laneOrderFromString (const juce::String& text)
        {
            juce::StringArray s;
            s.addTokens (text, ",", "");
            std::vector<int> o;
            for (auto& t : s)
            {
                const int l = laneIndexForId (t.trim());
                if (l >= 0 && std::find (o.begin(), o.end(), l) == o.end())
                    o.push_back (l);
            }
            // Nie von Hand verschoben (gespeicherte Lanes stehen in der alten Index-Reihenfolge, wie bis Build 42):
            // logische Standard-Reihenfolge (seit Build 43)
            if (std::is_sorted (o.begin(), o.end()))
            {
                laneOrder = defaultLaneOrder();
                relayout();
                return;
            }
            for (int l : defaultLaneOrder())                         // fehlende Lanes (neuere Version) hinten anhaengen
                if (std::find (o.begin(), o.end(), l) == o.end())
                    o.push_back (l);
            laneOrder = o;
            relayout();
        }

        // Eingeblendete Lanes als Liste der ids (im Projekt und in Vorlagen gespeichert)
        juce::String shownToString() const
        {
            juce::StringArray s;
            for (int l = 0; l < numLanes(); ++l)
                if (shown[(size_t) l]) s.add (laneDefs()[(size_t) l].id);
            return s.joinIntoString (",");
        }

        // Leer oder fehlend (Projekt vor Build 41): alle Lanes eingeschaltet (seit Build 42, vorher die 16 Standard-Lanes)
        void shownFromString (const juce::String& text)
        {
            if (text.trim().isEmpty())
            {
                setAllShown();
                return;
            }
            shown.assign ((size_t) numLanes(), false);
            juce::StringArray s;
            s.addTokens (text, ",", "");
            for (auto& t : s)
            {
                const int l = laneIndexForId (t.trim());
                if (l >= 0)
                    shown[(size_t) l] = true;
            }
            relayout();
        }

        const Row* rowAt (float y) const
        {
            if (y < 0.0f || y >= viewH)
                return nullptr;
            for (const auto& r : rows)
                if (y >= r.y && y < r.y + r.h)
                    return &r;
            return nullptr;
        }

        int laneAt (float y) const          { auto* r = rowAt (y); return (r != nullptr && ! r->header) ? r->lane : -1; }
        int headerAt (float y) const        { auto* r = rowAt (y); return (r != nullptr && r->header) ? r->group : -1; }

        // Oberste eingeblendete Lane einer Gruppe (Hauptklang, Wunsch Housi 29.11.2026)
        int topLane (int group) const
        {
            for (int l : laneOrder)
                if (laneDefs()[(size_t) l].group == group && listed (l))
                    return l;
            return -1;
        }

        // Lane zum Setzen und Loeschen im Grid: auf einer Lane diese, auf dem Gruppenkopf die oberste Lane der Gruppe
        int editLaneAt (float y) const
        {
            auto* r = rowAt (y);
            if (r == nullptr)
                return -1;
            return r->header ? topLane (r->group) : r->lane;
        }

        bool hasLane (int lane) const
        {
            for (const auto& r : rows)
                if (! r.header && r.lane == lane)
                    return true;
            return false;
        }

        bool hasHeader (int group) const
        {
            for (const auto& r : rows)
                if (r.header && r.group == group)
                    return true;
            return false;
        }

        float laneY (int lane) const        // noRow: Lane ist zugeklappt oder ausgeblendet
        {
            for (const auto& r : rows)
                if (! r.header && r.lane == lane)
                    return r.y;
            return noRow;
        }

        float headerY (int group) const
        {
            for (const auto& r : rows)
                if (r.header && r.group == group)
                    return r.y;
            return noRow;
        }

        std::vector<int> visibleLanes() const
        {
            std::vector<int> v;
            for (const auto& r : rows)
                if (! r.header)
                    v.push_back (r.lane);
            return v;
        }

        // Gruppe verschieben: neue Position unter den Gruppen MIT Kopf (0 = ganz oben)
        void moveGroup (int group, int newIndexAmongVisible)
        {
            auto it = std::find (order.begin(), order.end(), group);
            if (it == order.end())
                return;
            order.erase (it);
            int pos = (int) order.size(), seen = 0, lastVisible = -1;
            for (int i = 0; i < (int) order.size(); ++i)
                if (shownInGroup (order[(size_t) i]) > 0)
                {
                    if (seen == newIndexAmongVisible) { pos = i; break; }
                    ++seen;
                    lastVisible = i;
                }
            if (seen < newIndexAmongVisible || pos == (int) order.size())
                pos = lastVisible + 1;
            pos = juce::jlimit (0, (int) order.size(), pos);
            order.insert (order.begin() + pos, group);
            relayout();
        }

        juce::String orderToString() const
        {
            juce::StringArray s;
            for (int g : order) s.add (juce::String (g));
            return s.joinIntoString (",");
        }

        juce::String collapsedToString() const
        {
            juce::String s;
            for (bool c : collapsed) s << (c ? "1" : "0");
            return s;
        }

        void fromStrings (const juce::String& orderText, const juce::String& collapsedText)
        {
            juce::StringArray s;
            s.addTokens (orderText, ",", "");
            std::vector<int> o;
            for (auto& t : s)
            {
                const int g = t.getIntValue();
                if (t.isNotEmpty() && g >= 0 && g < numGroups() && std::find (o.begin(), o.end(), g) == o.end())
                    o.push_back (g);
            }
            for (int g = 0; g < numGroups(); ++g)                    // fehlende Gruppen (neuere Version) hinten anhaengen
                if (std::find (o.begin(), o.end(), g) == o.end())
                    o.push_back (g);
            order = o;
            for (int g = 0; g < numGroups(); ++g)
                collapsed[(size_t) g] = g < collapsedText.length() && collapsedText[g] == '1';
            relayout();
        }
    };

    // ---------- Raster ----------
    // Raster in Vierteln (ppq): gerade 1/1 bis 1/64, Triolen 1/4T bis 1/64T (Triole = 2/3 der geraden Laenge)
    struct Raster { const char* label; double ppq; bool triplet; };
    inline const std::array<Raster, 12>& rasters()
    {
        static const std::array<Raster, 12> r { {
            { "1/1",   4.0,        false }, { "1/2",   2.0,        false }, { "1/4",   1.0,         false },
            { "1/8",   0.5,        false }, { "1/16",  0.25,       false }, { "1/32",  0.125,       false },
            { "1/64",  0.0625,     false },
            { "1/4T",  2.0 / 3.0,  true },  { "1/8T",  1.0 / 3.0,  true },  { "1/16T", 1.0 / 6.0,   true },
            { "1/32T", 1.0 / 12.0, true },  { "1/64T", 1.0 / 24.0, true } } };
        return r;
    }
    constexpr int defaultRaster = 4;   // 1/16

    // ---------- Noten und Pattern ----------
    struct Note
    {
        int lane = 0;
        double ppq = 0.0;     // Startzeit in Vierteln ab Projektanfang
        int velocity = 100;

        bool operator== (const Note& o) const { return lane == o.lane && ppq == o.ppq && velocity == o.velocity; }
        bool operator!= (const Note& o) const { return ! (*this == o); }
    };

    inline void sortNotes (std::vector<Note>& n)
    {
        std::sort (n.begin(), n.end(), [] (const Note& a, const Note& b)
        {
            return a.ppq != b.ppq ? a.ppq < b.ppq : a.lane < b.lane;
        });
    }

    // Gemeinsames Pattern: der Editor ersetzt die ganze Liste (kurz gesperrt), der Audio-Thread liest unter derselben Sperre.
    class Pattern
    {
    public:
        void set (std::vector<Note> newNotes)
        {
            sortNotes (newNotes);
            {
                const juce::SpinLock::ScopedLockType l (lock);
                std::swap (notes, newNotes);
            }
            version.fetch_add (1);
        }

        std::vector<Note> get() const
        {
            const juce::SpinLock::ScopedLockType l (lock);
            return notes;
        }

        int getVersion() const { return version.load(); }

        // Nur fuer den Audio-Thread: ruft fn fuer jede Note mit Start in [from, to) auf
        template <typename Fn>
        void forEachInRange (double from, double to, Fn&& fn) const
        {
            const juce::SpinLock::ScopedLockType l (lock);
            auto it = std::lower_bound (notes.begin(), notes.end(), from, [] (const Note& n, double p) { return n.ppq < p; });
            for (; it != notes.end() && it->ppq < to; ++it)
                fn (*it);
        }

    private:
        mutable juce::SpinLock lock;
        std::vector<Note> notes;
        std::atomic<int> version { 0 };
    };

    // Songteil (Build 61, Pattern-Spur wie die Song-Spur in EZD3): Block auf der Zeitachse. Die Noten stehen als Kopie im Grid,
    // der Block merkt sich nur Lage, Laenge, Namen, Herkunfts-Pattern und dessen Laenge (fuer das Wiederholen beim Verlaengern).
    struct SongPart
    {
        double start = 0.0, length = 4.0;          // Viertel
        juce::String name, patternKey;
        double patternLen = 4.0;                   // Laenge des Patterns beim Einfuegen (Viertel)
        double end() const { return start + length; }
        bool operator== (const SongPart& o) const
        {
            return start == o.start && length == o.length && name == o.name && patternKey == o.patternKey && patternLen == o.patternLen;
        }
    };

    // Songteile eines Projekts; Editor (Message-Thread) schreibt, Speichern kann aus einem anderen Thread lesen
    class SongTrack
    {
    public:
        void set (std::vector<SongPart> p)
        {
            std::sort (p.begin(), p.end(), [] (const SongPart& a, const SongPart& b) { return a.start < b.start; });
            {
                const juce::SpinLock::ScopedLockType l (lock);
                std::swap (parts, p);
            }
            version.fetch_add (1);
        }
        std::vector<SongPart> get() const
        {
            const juce::SpinLock::ScopedLockType l (lock);
            return parts;
        }
        int getVersion() const { return version.load(); }

    private:
        mutable juce::SpinLock lock;
        std::vector<SongPart> parts;
        std::atomic<int> version { 0 };
    };
}
