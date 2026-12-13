// Drummed v0.0.12.14 · Build 75 · 2026-12-13 · Pre-Alpha
// Verbindung zu Reaper (nur VST3 in Reaper ab v5.02): Reaper gibt dem Plugin ueber IReaperHostApplication
// Funktionen seiner Extension-API. Drummed nutzt die Transport-Knoepfe (OnPlayButton, OnPauseButton), setzt
// den Bearbeitungs-Cursor (SetEditCurPos, seit Build 59), liest und setzt die Zeitauswahl (GetSet_LoopTimeRange2)
// und den Loop (GetSetRepeat, beide seit Build 64). Umrechnung Viertel <-> Sekunden mit TimeMap2_QNToTime / TimeMap2_timeToQN.
// In anderen Hosts und in der Standalone-App bleibt alles leer, die Knoepfe tun dann nichts.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace Drummed
{
    class ReaperHost : public juce::VST3ClientExtensions
    {
    public:
        void setIHostApplication (Steinberg::FUnknown* host) override;   // ReaperHost.cpp

        bool available() const        { return onPlay != nullptr && onPause != nullptr; }
        bool cursorAvailable() const  { return qnToTime != nullptr && setEditCurPos != nullptr; }
        bool timeSelAvailable() const { return qnToTime != nullptr && timeToQN != nullptr && loopTimeRange != nullptr; }
        bool repeatAvailable() const  { return getSetRepeat != nullptr; }

        // Nur im Message-Thread aufrufen (Reaper-API ist nicht threadsicher)
        void play()  const { if (onPlay  != nullptr) onPlay(); }
        void pause() const { if (onPause != nullptr) onPause(); }

        // Bearbeitungs-Cursor von Reaper auf eine Position in Vierteln (aktives Projekt), Ansicht bleibt, Abspielen springt nicht
        void setCursor (double qn) const
        {
            if (cursorAvailable())
                setEditCurPos (qnToTime (nullptr, qn), false, false);
        }

        // Zeitauswahl (nicht die Loop-Punkte; in Reaper meist verknuepft) in Vierteln. Keine Auswahl: false
        bool getTimeSelection (double& qnStart, double& qnEnd) const
        {
            if (! timeSelAvailable())
                return false;
            double s = 0.0, e = 0.0;
            loopTimeRange (nullptr, false, false, &s, &e, false);
            if (e <= s)
                return false;
            qnStart = timeToQN (nullptr, s);
            qnEnd = timeToQN (nullptr, e);
            return true;
        }

        // Zeitauswahl setzen (qnEnd <= qnStart: Auswahl entfernen)
        void setTimeSelection (double qnStart, double qnEnd) const
        {
            if (! timeSelAvailable())
                return;
            double s = qnEnd > qnStart ? qnToTime (nullptr, qnStart) : 0.0;
            double e = qnEnd > qnStart ? qnToTime (nullptr, qnEnd) : 0.0;
            loopTimeRange (nullptr, true, false, &s, &e, false);
        }

        int  repeat() const              { return getSetRepeat != nullptr ? getSetRepeat (-1) : -1; }   // 1 = Loop an
        void toggleRepeat() const        { if (getSetRepeat != nullptr) getSetRepeat (2); }

        // Taktzahl, die Reaper an dieser Position anzeigt (Projekteinstellungen Starttakt und Startzeit eingerechnet, Build 75).
        // Ueber format_timestr_pos im Format Takte.Schlaege, z. B. "2.4.00". Kein Reaper: false
        bool measureAt (double qn, int& measure) const
        {
            if (formatTimestrPos == nullptr || qnToTime == nullptr)
                return false;
            char buf[64] = {};
            formatTimestrPos (qnToTime (nullptr, qn), buf, (int) sizeof (buf), 2);
            const auto s = juce::String (buf).trim();
            if (s.isEmpty() || ! s.containsChar ('.'))
                return false;
            measure = s.upToFirstOccurrenceOf (".", false, false).getIntValue();
            return true;
        }

    private:
        void (*onPlay)()  = nullptr;                                   // Reaper: wie der Play-Knopf
        void (*onPause)() = nullptr;                                   // Reaper: wie der Pause-Knopf (Pause / weiter)
        double (*qnToTime) (void* proj, double qn) = nullptr;          // TimeMap2_QNToTime (proj nullptr = aktives Projekt)
        double (*timeToQN) (void* proj, double tpos) = nullptr;        // TimeMap2_timeToQN
        void (*setEditCurPos) (double time, bool moveView, bool seekPlay) = nullptr;
        void (*loopTimeRange) (void* proj, bool isSet, bool isLoop, double* start, double* end, bool allowAutoSeek) = nullptr;   // GetSet_LoopTimeRange2
        int (*getSetRepeat) (int val) = nullptr;                       // -1 abfragen, 0 aus, 1 an, 2 umschalten
        void (*formatTimestrPos) (double tpos, char* buf, int bufSize, int mode) = nullptr;   // format_timestr_pos (2 = Takte.Schlaege)
    };
}
