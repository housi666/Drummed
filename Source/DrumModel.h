// Drummed v0.0.3.4 · Build 28 · 2026-11-28 · Pre-Alpha
// Datenmodell des Grid-Editors: Lanes (Artikulationen mit Ausgabenote), Noten, Raster und das Pattern,
// das Editor (Message-Thread) und Audio-Thread gemeinsam nutzen.
#pragma once

#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>
#include <vector>
#include <array>
#include <atomic>
#include <algorithm>

namespace Drummed
{
    // MIDI-Kanal der Ausgabe: 10 = GM-Schlagzeugkanal. EZdrummer 3 und MT Power hoeren standardmaessig auf allen Kanaelen.
    constexpr int outputChannel = 10;

    // Gruppen und Lanes. Ausgabenoten = Hauptnoten aus der RoadMap (MAPPING), gueltig fuer EZD3 und MT Power.
    // Die id ist der Schluessel im gespeicherten Projekt und darf nie geaendert werden.
    struct GroupDef { const char* name; juce::uint32 colour; };   // name als UTF-8
    struct LaneDef  { const char* id; const char* name; int note; int group; };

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
            { "kick",        "Kick",       36, 0 },
            { "snare",       "Center",     38, 1 },
            { "rimshot",     "Rimshot",    40, 1 },
            { "sidestick",   "Sidestick",  37, 1 },
            { "snare_edge",  "Edge",       33, 1 },   // nur EZD3 (MT Power hat kein Edge)
            { "snare_rim",   "Rim Only",   71, 1 },   // nur EZD3 (MT Power hat kein Rim Only)
            { "hh_closed",   "Closed Tip", 42, 2 },
            { "hh_open",     "Open",       46, 2 },
            { "hh_pedal",    "Pedal",      44, 2 },
            { "tom1",        "Tom 1",      48, 3 },
            { "tom3",        "Tom 3",      45, 3 },
            { "floor",       "Floor",      41, 3 },
            { "crash2",      "Crash 2",    57, 4 },
            { "china",       "China",      52, 4 },
            { "ride",        "Ride",       51, 4 },
            { "bell",        "Bell",       53, 4 },
        };
        return l;
    }

    inline int numLanes() { return (int) laneDefs().size(); }
    inline juce::Colour laneColour (int lane) { return juce::Colour (groupDefs()[(size_t) laneDefs()[(size_t) lane].group].colour); }

    inline int laneIndexForId (const juce::String& id)
    {
        for (int i = 0; i < numLanes(); ++i)
            if (id == laneDefs()[(size_t) i].id)
                return i;
        return -1;
    }

    // Senkrechte Aufteilung (Entwurfskoordinaten, relativ zur Oberkante von Lane-Liste und Grid)
    // 5 Gruppen und 16 Lanes muessen in die Hoehe von 382 passen: 2 + 5 x 15 + 16 x 19 = 381
    constexpr float lanesTopPad = 2.0f, groupHeaderH = 15.0f, laneRowH = 19.0f;

    inline float groupHeaderY (int group)
    {
        float y = lanesTopPad;
        for (int g = 0; g < group; ++g)
        {
            y += groupHeaderH;
            for (const auto& l : laneDefs())
                if (l.group == g)
                    y += laneRowH;
        }
        return y;
    }

    inline float laneRowY (int lane)
    {
        const int grp = laneDefs()[(size_t) lane].group;
        float y = groupHeaderY (grp) + groupHeaderH;
        for (int i = 0; i < lane; ++i)
            if (laneDefs()[(size_t) i].group == grp)
                y += laneRowH;
        return y;
    }

    inline int laneAtY (float y)
    {
        for (int i = 0; i < numLanes(); ++i)
        {
            const float top = laneRowY (i);
            if (y >= top && y < top + laneRowH)
                return i;
        }
        return -1;
    }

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
