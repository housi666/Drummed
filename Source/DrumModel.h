// Drummed v0.0.6.0 · Build 37 · 2026-12-05 · Pre-Alpha
// Datenmodell des Grid-Editors: Lanes (Artikulationen mit Ausgabenote), Hauptnoten aus dem EZD3-Mapping,
// Gruppen-Ansicht (Reihenfolge, zugeklappt), Noten, Raster und das Pattern, das Editor und Audio-Thread gemeinsam nutzen.
#pragma once

#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>
#include <vector>
#include <array>
#include <atomic>
#include <algorithm>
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

    // Ziel-Mapping je Drummed-Instanz (im Projekt gespeichert): fuer welches Drum-Plugin die Noten ausgegeben werden
    enum Target { targetEzd3 = 0, targetMtPower = 1, numTargets = 2 };
    inline const char* targetShort (int t) { return t == targetMtPower ? "MT Power" : "EZD3"; }
    inline const char* targetName (int t)  { return t == targetMtPower ? "MT Power Drum Kit 2" : "EZdrummer 3"; }

    inline const std::vector<GroupDef>& groupDefs()
    {
        static const std::vector<GroupDef> g {
            { "F\xc3\xbcsse", 0xffff4a4a },
            { "Snare",        0xffffd23a },
            { "Hi-Hat",       0xff4dd4ff },
            { "Toms",         0xff3dff7a },
            { "Becken",       0xffb466ff },
        };
        return g;
    }

    inline const std::vector<LaneDef>& laneDefs()
    {
        static const std::vector<LaneDef> l {
            // MT-Power-Noten aus Mapping_MTPower.csv; nur dort abweichend, wo die EZD3-Note in MT Power etwas anderes spielt
            { "kick",        "Kick",       36, 0, 36 },
            { "snare",       "Center",     38, 1, 38 },
            { "rimshot",     "Rimshot",    40, 1, 40 },   // MT Power: 40 = Snare Alt 2 (wie bisher, F24)
            { "sidestick",   "Sidestick",  37, 1, 37 },
            { "snare_edge",  "Edge",       33, 1, -1 },   // nur EZD3 (MT Power: 33 = Kick Alt 1)
            { "snare_rim",   "Rim Only",   71, 1, -1 },   // nur EZD3 (MT Power hat kein Rim Only)
            { "hh_closed",   "Closed Tip", 42, 2, 42 },
            { "hh_open",     "Open",       46, 2, 46 },
            { "hh_pedal",    "Pedal",      44, 2, 65 },   // MT Power: 44 = Hi-Hat half open, Pedal chick = 65
            { "tom1",        "Tom 1",      48, 3, 48 },   // MT Power: Tom Hi
            { "tom3",        "Tom 3",      45, 3, 45 },   // MT Power: Tom Mid
            { "floor",       "Floor",      41, 3, 41 },   // MT Power: Tom Low
            { "crash2",      "Crash 3",    57, 4, 57 },   // id bleibt "crash2"; Note 57 ist laut EZD3-Mapping Crash 3 (MT Power: Crash R)
            { "china",       "China",      52, 4, 52 },
            { "ride",        "Ride",       51, 4, 51 },
            { "bell",        "Bell",       53, 4, 53 },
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

    // ---------- Mappings (Mapping_EZD3.csv und Mapping_MTPower.csv, eingebettet) ----------
    // EZD3: Note;Name;Instrument;Artikulation. MT Power: Note;Name;Instrument;Rolle (Main, Alt 1, Alt 2) -> articulation = Rolle
    struct MappingEntry { int note; juce::String name, instrument, articulation; };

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
                out.push_back ({ f[0].getIntValue(), f[1].trim(), f[2].trim(), f[3].trim() });
        }
        return out;
    }

    inline const std::vector<MappingEntry>& ezd3Mapping()
    {
        static const auto m = parseMapping (BinaryData::Mapping_EZD3_csv, BinaryData::Mapping_EZD3_csvSize);
        return m;
    }

    inline const std::vector<MappingEntry>& mtPowerMapping()
    {
        static const auto m = parseMapping (BinaryData::Mapping_MTPower_csv, BinaryData::Mapping_MTPower_csvSize);
        return m;
    }

    inline const std::vector<MappingEntry>& mappingFor (int target) { return target == targetMtPower ? mtPowerMapping() : ezd3Mapping(); }

    inline int defaultNote (int lane, int target)
    {
        const auto& d = laneDefs()[(size_t) lane];
        return target == targetMtPower ? d.mtNote : d.note;
    }

    // Waehlbare Hauptnoten einer Lane im Mapping des Ziels:
    // EZD3: gleiches Instrument und gleiche Artikulation wie die Standardnote (z. B. Kick: 34, 35, 36; Ride Bell: 15 Noten).
    // MT Power: gleiches Instrument (Main, Alt 1, Alt 2; z. B. Kick: 33, 35, 36). Leer, wenn es den Schlag im Ziel nicht gibt.
    inline std::vector<MappingEntry> noteChoices (int lane, int target)
    {
        const int def = defaultNote (lane, target);
        if (def < 0)
            return {};
        const auto& map = mappingFor (target);
        const MappingEntry* base = nullptr;
        for (const auto& e : map)
            if (e.note == def)
                base = &e;
        if (base == nullptr)
            return { { def, {}, {}, {} } };
        std::vector<MappingEntry> out;
        for (const auto& e : map)
            if (e.instrument == base->instrument && (target == targetMtPower || e.articulation == base->articulation))
                out.push_back (e);
        return out;
    }

    // Name einer Note im Mapping des Ziels (EZD3: Notenname wie C1, MT Power: Instrument und Rolle)
    inline juce::String noteName (int note, int target = targetEzd3)
    {
        for (const auto& e : mappingFor (target))
            if (e.note == note)
                return target == targetMtPower ? e.instrument + " " + e.articulation : e.name;
        return {};
    }

    // ---------- Ansicht: Reihenfolge der Gruppen und zugeklappte Gruppen ----------
    // Hoehen in Entwurfskoordinaten. Alles aufgeklappt: 2 + 5 x 15 + 16 x 19 = 381 (passt in die Grid-Hoehe 382)
    constexpr float lanesTopPad = 2.0f, groupHeaderH = 15.0f, laneRowH = 19.0f;

    struct LaneLayout
    {
        struct Row { bool header; int group; int lane; float y; float h; };

        std::vector<int> order;          // Gruppen von oben nach unten
        std::vector<bool> collapsed;     // je Gruppe (Index = Gruppe)
        std::vector<int> laneOrder;      // alle Lanes in Anzeige-Reihenfolge (innerhalb ihrer Gruppe verschiebbar)
        std::vector<Row> rows;

        LaneLayout()
        {
            for (int g = 0; g < numGroups(); ++g)
                order.push_back (g);
            collapsed.assign ((size_t) numGroups(), false);
            for (int l = 0; l < numLanes(); ++l)
                laneOrder.push_back (l);
            relayout();
        }

        void relayout()
        {
            rows.clear();
            float y = lanesTopPad;
            for (int g : order)
            {
                rows.push_back ({ true, g, -1, y, groupHeaderH });
                y += groupHeaderH;
                if (collapsed[(size_t) g])
                    continue;
                for (int l : laneOrder)
                    if (laneDefs()[(size_t) l].group == g)
                    {
                        rows.push_back ({ false, g, l, y, laneRowH });
                        y += laneRowH;
                    }
            }
        }

        // Lane innerhalb ihrer Gruppe an eine neue Position (0 = oberste Lane der Gruppe) verschieben
        void moveLane (int lane, int newIndexInGroup)
        {
            const int grp = laneDefs()[(size_t) lane].group;
            std::vector<int> inGroup;
            for (int l : laneOrder)
                if (laneDefs()[(size_t) l].group == grp && l != lane)
                    inGroup.push_back (l);
            newIndexInGroup = juce::jlimit (0, (int) inGroup.size(), newIndexInGroup);
            inGroup.insert (inGroup.begin() + newIndexInGroup, lane);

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
                int l = -1;
                for (int i = 0; i < numLanes(); ++i)
                    if (t.trim() == laneDefs()[(size_t) i].id) l = i;
                if (l >= 0 && std::find (o.begin(), o.end(), l) == o.end())
                    o.push_back (l);
            }
            for (int l = 0; l < numLanes(); ++l)                     // fehlende Lanes (neuere Version) hinten anhaengen
                if (std::find (o.begin(), o.end(), l) == o.end())
                    o.push_back (l);
            laneOrder = o;
            relayout();
        }

        const Row* rowAt (float y) const
        {
            for (const auto& r : rows)
                if (y >= r.y && y < r.y + r.h)
                    return &r;
            return nullptr;
        }

        int laneAt (float y) const          { auto* r = rowAt (y); return (r != nullptr && ! r->header) ? r->lane : -1; }
        int headerAt (float y) const        { auto* r = rowAt (y); return (r != nullptr && r->header) ? r->group : -1; }

        // Oberste Lane einer Gruppe (Hauptklang, Wunsch Housi 29.11.2026)
        int topLane (int group) const
        {
            for (int l : laneOrder)
                if (laneDefs()[(size_t) l].group == group)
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

        float laneY (int lane) const        // -1: Lane ist zugeklappt
        {
            for (const auto& r : rows)
                if (! r.header && r.lane == lane)
                    return r.y;
            return -1.0f;
        }

        float headerY (int group) const
        {
            for (const auto& r : rows)
                if (r.header && r.group == group)
                    return r.y;
            return -1.0f;
        }

        std::vector<int> visibleLanes() const
        {
            std::vector<int> v;
            for (const auto& r : rows)
                if (! r.header)
                    v.push_back (r.lane);
            return v;
        }

        // Gruppe an eine neue Position (0 = ganz oben) verschieben
        void moveGroup (int group, int newIndex)
        {
            auto it = std::find (order.begin(), order.end(), group);
            if (it == order.end())
                return;
            order.erase (it);
            newIndex = juce::jlimit (0, (int) order.size(), newIndex);
            order.insert (order.begin() + newIndex, group);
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
}
