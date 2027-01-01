// Drummed v0.0.15.0 · Build 97 · 2027-01-01 · Pre-Alpha
// Lage des Fensters, in dem Drummed steckt (FX-Fenster von Reaper oder Standalone), und Arbeitsflaeche des Bildschirms.
// Anlass (Housi 01.01.2027): Reaper maximiert das FX-Fenster auf ganze Bildschirmhoehe, der untere Teil liegt dann
// hinter der Taskleiste. Nur lesen, das fremde Fenster wird nie veraendert.
#pragma once

namespace Drummed
{
    struct HostWindowInfo
    {
        struct Box { int x = 0, y = 0, right = 0, bottom = 0; int w() const { return right - x; } int h() const { return bottom - y; } };
        bool valid = false;
        bool maximised = false;
        Box view;      // Fenster von Drummed (Innenflaeche), alles in echten Bildschirmpixeln
        Box root;      // aeusserstes Fenster
        Box work;      // Bildschirm ohne Taskleiste
    };

    HostWindowInfo hostWindowInfo (void* nativeHandle);

    // Eigenes Fenster (z. B. Patterns) vor dem Fenster halten, in dem Drummed steckt: nur das eigene Fenster wird geaendert (Build 97)
    void keepAboveHost (void* ownWindow, void* drummedView);
}
