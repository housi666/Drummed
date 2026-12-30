// Drummed v0.0.13.13 · Build 92 · 2026-12-30 · Pre-Alpha
// Messprotokoll fuer die Fehlersuche (Lag beim Klicken in Reaper, F30). Einschalten: Menue > Fehlersuche > Messprotokoll
// (global in Drummed.settings, "diagnose"). Schreibt nach Dokumente\Drummed\Diagnose.txt (hoechstens 2 MB).
// Seit Build 51 in Dokumente statt %APPDATA%: Claude laeuft als App-Paket, dort wird %APPDATA% umgeleitet, so dass Claude
// die echte Datei nicht sieht und eine von Claude angelegte Schalter-Datei fuer Reaper unsichtbar war.
// Gemessen: Zustand speichern/laden, Zeichnen, Klick-Verarbeitung, Luecken im Timer (Message-Thread blockiert), Audio-Bloecke.
#pragma once

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <atomic>
#include "Settings.h"

namespace Drummed::Diag
{
    inline juce::File folder()  { return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Drummed"); }
    inline juce::File logFile() { return folder().getChildFile ("Diagnose.txt"); }

    inline std::atomic<int>& state() { static std::atomic<int> s { -1 }; return s; }   // -1 = noch nicht gelesen

    inline bool enabled()
    {
        int s = state().load();
        if (s < 0)
        {
            juce::PropertiesFile p (settingsOptions());
            s = p.getBoolValue ("diagnose", false) ? 1 : 0;
            state().store (s);
        }
        return s == 1;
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
        f.getParentDirectory().createDirectory();
        const auto t = juce::Time::getCurrentTime();
        const auto* mm = juce::MessageManager::getInstanceWithoutCreating();
        const bool msgThread = mm != nullptr && mm->isThisTheMessageThread();
        f.appendText (t.formatted ("%H:%M:%S") + "." + juce::String (t.getMilliseconds()).paddedLeft ('0', 3)
                      + (msgThread ? "  " : "  [anderer Thread] ") + text + "\n", false, false, "\r\n");
    }

    // Ein- und ausschalten (Menue); gilt sofort fuer alle Instanzen in diesem Prozess, gespeichert fuer spaeter
    inline void setEnabled (bool on)
    {
        if (! on)
            log ("Messprotokoll aus");
        state().store (on ? 1 : 0);
        writeSettings ([&] (juce::PropertiesFile& p) { p.setValue ("diagnose", on); });
        if (on)
            log ("Messprotokoll an");
    }

    // Dauer in ms mit einer Nachkommastelle
    inline juce::String ms (double v) { return juce::String (v, 1) + " ms"; }
}
