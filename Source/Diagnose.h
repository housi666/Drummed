// Drummed v0.0.10.8 · Build 49 · 2026-12-06 · Pre-Alpha
// Messprotokoll fuer die Fehlersuche (Lag beim Klicken in Reaper, 06.12.2026). Nur aktiv, wenn die Datei
// %APPDATA%\Drummed\diagnose.on existiert. Schreibt nach %APPDATA%\Drummed\Diagnose.txt (hoechstens 2 MB).
// Gemessen: Zustand speichern/laden (Reaper fragt ihn ab), Zeichnen, Klick-Verarbeitung, Luecken im Timer
// (Message-Thread blockiert), Audio-Bloecke (Dauer und Abstand). Fuer Benutzer ohne die Datei: keine Wirkung.
#pragma once

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>

namespace Drummed::Diag
{
    inline juce::File folder()  { return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Drummed"); }
    inline juce::File logFile() { return folder().getChildFile ("Diagnose.txt"); }

    inline bool enabled()
    {
        static const bool on = folder().getChildFile ("diagnose.on").existsAsFile();
        return on;
    }

    inline double now() { return juce::Time::getMillisecondCounterHiRes(); }

    inline void log (const juce::String& text)
    {
        if (! enabled())
            return;
        static juce::CriticalSection cs;
        const juce::ScopedLock sl (cs);
        auto f = logFile();
        if (f.getSize() > 2 * 1024 * 1024)
            return;
        const auto t = juce::Time::getCurrentTime();
        const auto* mm = juce::MessageManager::getInstanceWithoutCreating();
        const bool msgThread = mm != nullptr && mm->isThisTheMessageThread();
        f.appendText (t.formatted ("%H:%M:%S") + "." + juce::String (t.getMilliseconds()).paddedLeft ('0', 3)
                      + (msgThread ? "  " : "  [anderer Thread] ") + text + "\n", false, false, "\r\n");
    }

    // Dauer in ms mit einer Nachkommastelle
    inline juce::String ms (double v) { return juce::String (v, 1) + " ms"; }
}
