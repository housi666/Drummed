// Drummed v0.0.13.0 · Build 79 · 2026-12-25 · Pre-Alpha
// Humanizer: Velocity Style wie EZD3 (Freigabe Housi 25.12.2026). Die Werte sind aus MIDI gemessen, das EZD3 selbst erzeugt hat
// (C:\Music PC\humanizer*.mid, 25.12.2026, gleiche 8 Takte in allen Styles, Stufe Regular; Normal zusaetzlich Soft und Hard).
// Gemessen: Der Style aendert nur die Velocity, nie das Timing. Er betont je Instrument andere Zaehlzeiten und behaelt das
// eigene Spiel je nach Style und Instrument mehr oder weniger (Anteil k). Annahmen (nicht gemessen): 16tel „e/a“ der Hi-Hat,
// Soft/Hard fuer Half Time, Double Time und Blast Beat (gleiche Kurve wie bei Normal), Taktarten ausser 4/4.
#pragma once

#include <juce_core/juce_core.h>
#include "DrumModel.h"

namespace Drummed
{
    namespace Humanizer
    {
        enum Kind  { normal = 0, halfTime, doubleTime, blastBeat };
        enum Level { soft = 0, regular, hard };
        enum Inst  { kick = 0, snare, hats, toms, crash, numInst };

        // Instrumentklasse einer Lane: Ride, Bell und Percussion halten den Takt wie die Hi-Hat, Crash/China/Splash eigen
        inline Inst instOf (int lane)
        {
            const auto& d = laneDefs()[(size_t) lane];
            const juce::String id (d.id);
            switch (d.group)
            {
                case 0: return kick;
                case 1: return snare;
                case 2: return hats;
                case 3: return toms;
                case 4: return id.startsWith ("ride") || id == "bell" ? hats : crash;
                default: return hats;
            }
        }

        // Zielwerte (Regular) je Lage im Takt: down = Schlag 1, mid = Taktmitte (Schlag 3 in 4/4), back = Backbeat (2 und 4),
        // on = andere Schlaege, plus = 8tel dazwischen („und“), ea = 16tel und feiner. k = Anteil des eigenen Spiels (0..1)
        struct Row { int down, mid, back, on, plus, ea; float k; };

        inline const Row& row (Kind kind, Inst inst)
        {
            static const Row t[4][numInst] = {
                // Kick                              Snare                              Hi-Hat / Ride / Percussion          Toms                               Crash / China / Splash
                { { 122, 121, 115, 115, 113, 108, 0.6f }, {  95,  95, 126,  95, 105, 100, 0.8f }, { 119, 119, 119, 119,  47,  50, 0.9f },  { 117, 117, 117, 117, 117, 117, 0.6f }, { 123, 123, 123, 123, 123, 123, 0.5f } },   // Normal
                { { 119, 107,  92,  92,  90,  88, 0.5f }, {  60, 126,  79,  79,  47,  50, 0.1f }, { 100, 114, 100, 104,  50,  50, 0.85f }, { 103, 103, 103, 103, 103, 103, 0.6f }, { 113, 113, 113, 113, 113, 113, 0.5f } },   // Half Time
                { { 123, 116,  92, 100,  95,  90, 0.5f }, { 116, 126, 116, 116, 105,  60, 0.25f },{ 114, 114, 114, 114,  59,  60, 0.85f }, { 109, 109, 109, 109, 109, 109, 0.6f }, { 120, 120, 120, 120, 120, 120, 0.5f } },   // Double Time
                { { 123, 120, 115, 115, 112, 108, 0.5f }, { 115, 112, 122, 115,  95,  98, 0.4f }, { 118, 118, 118, 118,  71,  70, 0.75f }, { 104, 104, 104, 104, 104, 104, 0.6f }, { 121, 121, 121, 121, 121, 121, 0.5f } },   // Blast Beat
            };
            return t[juce::jlimit (0, 3, (int) kind)][juce::jlimit (0, (int) numInst - 1, (int) inst)];
        }

        // Lage einer Note im Takt: barStart, beatLen und num aus der Taktkarte
        inline int target (const Row& r, double ppq, double barStart, double beatLen, int num)
        {
            const double in = juce::jmax (0.0, ppq - barStart);
            const int beat = (int) std::floor (in / beatLen + 1e-6);
            const double f = in / beatLen - (double) beat;
            const bool onBeat = f < 0.02 || f > 0.98;
            if (! onBeat)
                return std::abs (f - 0.5) < 0.02 ? r.plus : r.ea;
            if (beat == 0)
                return r.down;
            if (num % 2 == 0 && beat == num / 2)
                return r.mid;
            return beat % 2 == 1 ? r.back : r.on;
        }

        // Stufe als Kurve ueber Regular (gemessen bei Normal): Hard drueckt gegen 127, Soft senkt auf etwa 60 %
        inline double level (double v, Level lv)
        {
            if (lv == hard)
                return 127.0 - (127.0 - v) * 0.4;
            if (lv == soft)
                return v * 0.6;
            return v;
        }

        // Kleine Streuung „Lebendig“ (0..100 %): hoechstens etwa ± lively/5 Velocity. Reproduzierbar: haengt nur von Lane,
        // Position und seed ab, nicht vom Zufall
        inline double spread (int lane, double ppq, int lively, juce::uint32 seed)
        {
            if (lively <= 0)
                return 0.0;
            juce::uint32 h = seed * 2654435761u ^ (juce::uint32) lane * 40503u ^ (juce::uint32) juce::roundToInt (ppq * 960.0) * 2246822519u;
            h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16;
            const double u = (double) (h & 0xffff) / 65535.0 * 2.0 - 1.0;   // -1..1
            return u * (double) lively / 5.0;
        }

        // Neue Velocity einer Note. style = Index wie in Settings (Art * 3 + Stufe). orig < 0: neue Note (nur Zielwert)
        inline int velocity (int style, int lane, double ppq, double barStart, double beatLen, int num, int orig, int lively, juce::uint32 seed = 0)
        {
            const auto kind = (Kind) juce::jlimit (0, 3, style / 3);
            const auto lv = (Level) juce::jlimit (0, 2, style % 3);
            const auto& r = row (kind, instOf (lane));
            const double t = (double) target (r, ppq, barStart, beatLen, juce::jmax (1, num));
            const double mixed = orig < 0 ? t : (1.0 - r.k) * t + r.k * (double) orig;
            return juce::jlimit (1, 127, juce::roundToInt (level (mixed, lv) + spread (lane, ppq, lively, seed)));
        }
    }
}
