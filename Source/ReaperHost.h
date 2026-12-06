// Drummed v0.0.11.6 · Build 59 · 2026-12-06 · Pre-Alpha
// Verbindung zu Reaper (nur VST3 in Reaper ab v5.02): Reaper gibt dem Plugin ueber IReaperHostApplication
// Funktionen seiner Extension-API. Drummed nutzt die Transport-Knoepfe (OnPlayButton, OnPauseButton) und setzt
// den Bearbeitungs-Cursor (SetEditCurPos, Umrechnung Viertel -> Sekunden mit TimeMap2_QNToTime, seit Build 59).
// In anderen Hosts und in der Standalone-App bleibt alles leer, die Knoepfe tun dann nichts.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace Drummed
{
    class ReaperHost : public juce::VST3ClientExtensions
    {
    public:
        void setIHostApplication (Steinberg::FUnknown* host) override;   // ReaperHost.cpp

        bool available() const       { return onPlay != nullptr && onPause != nullptr; }
        bool cursorAvailable() const { return qnToTime != nullptr && setEditCurPos != nullptr; }

        // Nur im Message-Thread aufrufen (Reaper-API ist nicht threadsicher)
        void play()  const { if (onPlay  != nullptr) onPlay(); }
        void pause() const { if (onPause != nullptr) onPause(); }

        // Bearbeitungs-Cursor von Reaper auf eine Position in Vierteln (aktives Projekt), Ansicht bleibt, Abspielen springt nicht
        void setCursor (double qn) const
        {
            if (cursorAvailable())
                setEditCurPos (qnToTime (nullptr, qn), false, false);
        }

    private:
        void (*onPlay)()  = nullptr;                                   // Reaper: wie der Play-Knopf
        void (*onPause)() = nullptr;                                   // Reaper: wie der Pause-Knopf (Pause / weiter)
        double (*qnToTime) (void* proj, double qn) = nullptr;          // TimeMap2_QNToTime (proj nullptr = aktives Projekt)
        void (*setEditCurPos) (double time, bool moveView, bool seekPlay) = nullptr;
    };
}
