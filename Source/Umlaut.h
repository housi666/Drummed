// Drummed v0.0.2.1 · Build 19 · 2026-11-28 · Pre-Alpha
// Texte mit Umlauten (ä ö ü Ä Ö Ü) und Mittelpunkt: UTF-8 als Escape schreiben und mit de() einpacken, z. B. de ("F\xc3\xbcsse").
// So sind die Texte unabhaengig vom Zeichensatz der Quelldatei und des Compilers.
// Hinter einem Escape darf kein Hex-Zeichen (0-9, A-F) folgen, sonst die Literale trennen: "\xc3\x9c" "BERSICHT".
// Schweizer Schreibweise: kein ß (Grösse, gross, schliessen).
#pragma once

#include <juce_core/juce_core.h>

namespace Drummed
{
    inline juce::String de (const char* utf8) { return juce::String::fromUTF8 (utf8); }
    inline juce::String middot() { return juce::String::fromUTF8 ("\xc2\xb7"); }
}
