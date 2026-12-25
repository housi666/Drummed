// Drummed v0.0.13.0 · Build 79 · 2026-12-25 · Pre-Alpha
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

    // Grafik (Build 50, Lag-Suche F30): 0 = Direct2D (JUCE-Standard unter Windows), 1 = Software. Global fuer alle Instanzen.
    inline int graphicsMode()
    {
        juce::PropertiesFile p (settingsOptions());
        return juce::jlimit (0, 1, p.getIntValue ("graphics", 0));
    }

    inline void setGraphicsMode (int mode)
    {
        juce::PropertiesFile p (settingsOptions());
        p.setValue ("graphics", juce::jlimit (0, 1, mode));
        p.saveIfNeeded();
    }

    // Bildlauf beim Abspielen: 0 = Strich zentriert, 1 = Bild fuer Bild (Standard), 2 = aus. Gilt fuer alle Projekte.
    inline int followMode()
    {
        juce::PropertiesFile p (settingsOptions());
        return juce::jlimit (0, 2, p.getIntValue ("followMode", 1));
    }

    inline void setFollowMode (int mode)
    {
        juce::PropertiesFile p (settingsOptions());
        p.setValue ("followMode", juce::jlimit (0, 2, mode));
        p.saveIfNeeded();
    }

    // Velocity Style (wie EZD3): Index = Art * 3 + Staerke, Art 0..3 = Normal, Half Time, Double Time, Blast Beat,
    // Staerke 0..2 = Soft, Regular, Hard. Standard global (nicht im Projekt), Vorgabe Blast Beat Hard (Wunsch Housi).
    inline int velocityStyle()
    {
        juce::PropertiesFile p (settingsOptions());
        return juce::jlimit (0, 11, p.getIntValue ("velocityStyle", 11));
    }

    inline void setVelocityStyle (int style)
    {
        juce::PropertiesFile p (settingsOptions());
        p.setValue ("velocityStyle", juce::jlimit (0, 11, style));
        p.saveIfNeeded();
    }

    // Humanizer „Lebendig“ in % (Streuung der Velocity, Build 79), global wie der Style. Vorgabe 35
    inline int humanLively()
    {
        juce::PropertiesFile p (settingsOptions());
        return juce::jlimit (0, 100, p.getIntValue ("humanLively", 35));
    }

    inline void setHumanLively (int v)
    {
        juce::PropertiesFile p (settingsOptions());
        p.setValue ("humanLively", juce::jlimit (0, 100, v));
        p.saveIfNeeded();
    }

    // Breite der Lane-Liste links (Grenze zum Grid mit der Maus verschiebbar), gilt fuer alle Projekte
    inline float lanesWidth()
    {
        juce::PropertiesFile p (settingsOptions());
        return (float) juce::jlimit (110.0, 320.0, p.getDoubleValue ("lanesWidth", 150.0));
    }

    inline void setLanesWidth (float w)
    {
        juce::PropertiesFile p (settingsOptions());
        p.setValue ("lanesWidth", juce::jlimit (110.0, 320.0, (double) w));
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
