// Drummed v0.0.5.0 · Build 34 · 2026-11-29 · Pre-Alpha
// Verbindung zu Reaper (nur VST3 in Reaper ab v5.02): Reaper gibt dem Plugin ueber IReaperHostApplication
// Funktionen seiner Extension-API. Drummed nutzt nur die Transport-Knoepfe (OnPlayButton, OnPauseButton).
// In anderen Hosts und in der Standalone-App bleibt alles leer, die Knoepfe tun dann nichts.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace Drummed
{
    class ReaperHost : public juce::VST3ClientExtensions
    {
    public:
        void setIHostApplication (Steinberg::FUnknown* host) override;   // ReaperHost.cpp

        bool available() const { return onPlay != nullptr && onPause != nullptr; }

        // Nur im Message-Thread aufrufen (Reaper-API ist nicht threadsicher)
        void play()  const { if (onPlay  != nullptr) onPlay(); }
        void pause() const { if (onPause != nullptr) onPause(); }

    private:
        void (*onPlay)()  = nullptr;   // Reaper: wie der Play-Knopf
        void (*onPause)() = nullptr;   // Reaper: wie der Pause-Knopf (Pause / weiter)
    };
}
