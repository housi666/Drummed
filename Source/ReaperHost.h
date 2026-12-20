// Drummed v0.0.12.16 · Build 77 · 2026-12-20 · Pre-Alpha
// Verbindung zu Reaper (nur VST3 in Reaper ab v5.02): Reaper gibt dem Plugin ueber IReaperHostApplication
// Funktionen seiner Extension-API. Drummed nutzt die Transport-Knoepfe (OnPlayButton, OnPauseButton), setzt
// den Bearbeitungs-Cursor (SetEditCurPos, seit Build 59), liest und setzt die Zeitauswahl (GetSet_LoopTimeRange2)
// und den Loop (GetSetRepeat, beide seit Build 64). Umrechnung Viertel <-> Sekunden mit TimeMap2_QNToTime / TimeMap2_timeToQN.
// Seit Build 76 auch die Taktkarte (TimeMap_GetMeasureInfo, Tempo-/Taktart-Marker) und die Taktzahl wie angezeigt (format_timestr_pos).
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
        void play()  const { if (onPlayEx  != nullptr) onPlayEx (project()); else if (onPlay  != nullptr) onPlay(); }
        void pause() const { if (onPauseEx != nullptr) onPauseEx (project()); else if (onPause != nullptr) onPause(); }

        // Bearbeitungs-Cursor von Reaper auf eine Position in Vierteln (eigenes Projekt), Ansicht bleibt, Abspielen springt nicht
        void setCursor (double qn) const
        {
            if (cursorAvailable())
            {
                if (setEditCurPos2 != nullptr)
                    setEditCurPos2 (project(), qnToTime (project(), qn), false, false);
                else if (isActiveProject())
                    setEditCurPos (qnToTime (project(), qn), false, false);
            }
        }

        // Zeitauswahl (nicht die Loop-Punkte; in Reaper meist verknuepft) in Vierteln. Keine Auswahl: false
        bool getTimeSelection (double& qnStart, double& qnEnd) const
        {
            if (! timeSelAvailable())
                return false;
            double s = 0.0, e = 0.0;
            loopTimeRange (project(), false, false, &s, &e, false);
            if (e <= s)
                return false;
            qnStart = timeToQN (project(), s);
            qnEnd = timeToQN (project(), e);
            return true;
        }

        // Zeitauswahl setzen (qnEnd <= qnStart: Auswahl entfernen)
        void setTimeSelection (double qnStart, double qnEnd) const
        {
            if (! timeSelAvailable())
                return;
            double s = qnEnd > qnStart ? qnToTime (project(), qnStart) : 0.0;
            double e = qnEnd > qnStart ? qnToTime (project(), qnEnd) : 0.0;
            loopTimeRange (project(), true, false, &s, &e, false);
        }

        int  repeat() const              { return getSetRepeatEx != nullptr ? getSetRepeatEx (project(), -1) : getSetRepeat != nullptr ? getSetRepeat (-1) : -1; }   // 1 = Loop an
        void toggleRepeat() const        { if (getSetRepeatEx != nullptr) getSetRepeatEx (project(), 2); else if (getSetRepeat != nullptr) getSetRepeat (2); }

        // Taktkarte des eigenen Projekts (Build 76): je Takt Anfang, Ende und Taktart ueber TimeMap_GetMeasureInfo, bis einen Takt
        // nach dem letzten Tempo-/Taktart-Marker (danach bleibt alles gleich). Zusammengefasst zu Abschnitten gleicher Taktlaenge.
        // segs: { qn, bar, num, den, len }. Kein Reaper: false
        struct MeasureSeg { double qn; int bar; int num, den; double len; };
        bool barMap (std::vector<MeasureSeg>& out) const
        {
            if (countTempoMarkers == nullptr || getTempoMarker == nullptr || measureInfo == nullptr)
                return false;
            int last = 0;
            const int n = countTempoMarkers (project());
            for (int i = 0; i < n; ++i)
            {
                double tpos = 0.0, beatpos = 0.0, bpm = 0.0;
                int meas = 0, num = 0, den = 0;
                bool lin = false;
                if (getTempoMarker (project(), i, &tpos, &meas, &beatpos, &bpm, &num, &den, &lin))
                    last = juce::jmax (last, meas);
            }
            last = juce::jmin (last + 1, 20000);
            out.clear();
            for (int m = 0; m <= last; ++m)
            {
                double qs = 0.0, qe = 0.0, tempo = 0.0;
                int num = 0, den = 0;
                measureInfo (project(), m, &qs, &qe, &num, &den, &tempo);
                const double len = qe - qs;
                if (len <= 1e-6)
                    break;
                den = den > 0 ? den : 4;
                num = num > 0 ? num : juce::jmax (1, juce::roundToInt (len * (double) den / 4.0));
                if (! out.empty())
                {
                    const auto& p = out.back();
                    if (p.num == num && p.den == den && std::abs (p.len - len) < 1e-6
                        && std::abs (p.qn + (double) (m - p.bar) * p.len - qs) < 1e-6)
                        continue;                                       // gleicher Abschnitt
                }
                out.push_back ({ qs, m, num, den, len });
            }
            return ! out.empty();
        }

        // Taktzahl, die Reaper an dieser Position anzeigt (Projekteinstellungen Starttakt und Startzeit eingerechnet, Build 75).
        // Ueber format_timestr_pos im Format Takte.Schlaege, z. B. "2.4.00". Kein Reaper: false
        bool measureAt (double qn, int& measure) const
        {
            if (formatTimestrPos == nullptr || qnToTime == nullptr || ! isActiveProject())   // zaehlt nur im aktiven Projekt
                return false;
            char buf[64] = {};
            formatTimestrPos (qnToTime (project(), qn), buf, (int) sizeof (buf), 2);
            const auto s = juce::String (buf).trim();
            if (s.isEmpty() || ! s.containsChar ('.'))
                return false;
            measure = s.upToFirstOccurrenceOf (".", false, false).getIntValue();
            return true;
        }

    private:
        // Eigenes Projekt (Build 77, Meldung Housi 20.12.2026): Bei mehreren offenen Projekten muss jede Drummed-Instanz ihr
        // eigenes Projekt abfragen, nicht das aktive Tab. getReaperParent(3) liefert das Projekt dieser Instanz (ReaperHost.cpp).
        // Nicht bekannt: nullptr = aktives Projekt (wie vor Build 77)
        void* project() const;
        bool isActiveProject() const
        {
            void* p = project();
            return p == nullptr || enumProjects == nullptr || enumProjects (-1, nullptr, 0) == p;
        }
        void* app = nullptr;                                           // IReaperHostApplication dieser Instanz
        void (*onPlayEx) (void* proj) = nullptr;                       // OnPlayButtonEx
        void (*onPauseEx) (void* proj) = nullptr;                      // OnPauseButtonEx
        void (*setEditCurPos2) (void* proj, double time, bool moveView, bool seekPlay) = nullptr;
        int (*getSetRepeatEx) (void* proj, int val) = nullptr;
        void* (*enumProjects) (int idx, char* fn, int fnSize) = nullptr;   // EnumProjects (-1 = aktives Projekt)
        void (*onPlay)()  = nullptr;                                   // Reaper: wie der Play-Knopf
        void (*onPause)() = nullptr;                                   // Reaper: wie der Pause-Knopf (Pause / weiter)
        double (*qnToTime) (void* proj, double qn) = nullptr;          // TimeMap2_QNToTime (proj nullptr = aktives Projekt)
        double (*timeToQN) (void* proj, double tpos) = nullptr;        // TimeMap2_timeToQN
        void (*setEditCurPos) (double time, bool moveView, bool seekPlay) = nullptr;
        void (*loopTimeRange) (void* proj, bool isSet, bool isLoop, double* start, double* end, bool allowAutoSeek) = nullptr;   // GetSet_LoopTimeRange2
        int (*getSetRepeat) (int val) = nullptr;                       // -1 abfragen, 0 aus, 1 an, 2 umschalten
        void (*formatTimestrPos) (double tpos, char* buf, int bufSize, int mode) = nullptr;   // format_timestr_pos (2 = Takte.Schlaege)
        int (*countTempoMarkers) (void* proj) = nullptr;                                     // CountTempoTimeSigMarkers
        bool (*getTempoMarker) (void* proj, int idx, double* tpos, int* measure, double* beat, double* bpm,
                                int* num, int* den, bool* linear) = nullptr;                 // GetTempoTimeSigMarker
        double (*measureInfo) (void* proj, int measure, double* qnStart, double* qnEnd, int* num, int* den,
                               double* tempo) = nullptr;                                     // TimeMap_GetMeasureInfo
    };
}
