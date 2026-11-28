// Drummed v0.0.2.1 · Build 19 · 2026-11-28 · Pre-Alpha
// Globale Einstellungen in %APPDATA%\Drummed (nicht im Projekt). Spaeter auch der Standard-Velocity-Style.
#pragma once

#include <juce_data_structures/juce_data_structures.h>
#include <juce_graphics/juce_graphics.h>

namespace Drummed
{
    inline juce::PropertiesFile::Options settingsOptions()
    {
        juce::PropertiesFile::Options o;
        o.applicationName     = "Drummed";
        o.filenameSuffix      = ".settings";
        o.folderName          = "Drummed";
        o.osxLibrarySubFolder = "Application Support";
        o.storageFormat       = juce::PropertiesFile::storeAsXML;
        return o;
    }

    // Automatische Update-Pruefung beim Oeffnen: standardmaessig AUS (wie RoutedMidi).
    // Auch eingeschaltet wird nur geprueft und ein Hinweis gezeigt, nie automatisch geladen oder installiert.
    inline bool autoUpdateEnabled()
    {
        juce::PropertiesFile p (settingsOptions());
        return p.getBoolValue ("autoUpdate", false);
    }

    inline void setAutoUpdateEnabled (bool enabled)
    {
        juce::PropertiesFile p (settingsOptions());
        p.setValue ("autoUpdate", enabled);
        p.saveIfNeeded();
    }

    // Fenstergroesse (Mausrad-Zoom, Ziehen an der Ecke), bleibt ueber Neustarts erhalten.
    // Grenzen und Startgroesse nach Regelwerk: 420 x 320 bis 4096 x 1600, Start 1180 x 680.
    inline juce::Point<int> savedWindowSize()
    {
        juce::PropertiesFile p (settingsOptions());
        return { juce::jlimit (420, 4096, p.getIntValue ("windowW", 1180)),
                 juce::jlimit (320, 1600, p.getIntValue ("windowH", 680)) };
    }

    inline void setSavedWindowSize (int w, int h)
    {
        juce::PropertiesFile p (settingsOptions());
        p.setValue ("windowW", w);
        p.setValue ("windowH", h);
        p.saveIfNeeded();
    }
}
