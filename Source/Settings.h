// Drummed v0.0.15.0 · Build 97 · 2027-01-01 · Pre-Alpha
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

    // Die Standalone-App von JUCE haelt eine eigene Kopie genau dieser Datei und schreibt sie beim Beenden zurueck. Eigene
    // Aenderungen an JUCE vorbei gingen dabei verloren (Build 92). Darum schreibt die App in die Kopie von JUCE.
    // Liefert nullptr im Plugin: dort bleibt es bei der eigenen Datei. Gesetzt in PluginEditor.cpp.
    using SharedSettings = juce::PropertiesFile* (*)();
    inline SharedSettings& sharedSettings()
    {
        static SharedSettings f = nullptr;
        return f;
    }

    // Einstellungen aendern und sofort speichern: immer hierueber, nie direkt in eine eigene PropertiesFile
    template <typename Change>
    void writeSettings (Change&& change)
    {
        if (auto get = sharedSettings())
        {
            if (auto* shared = get())
            {
                change (*shared);
                shared->saveIfNeeded();
                return;
            }
        }
        juce::PropertiesFile p (settingsOptions());
        change (p);
        p.saveIfNeeded();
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
        writeSettings ([&] (juce::PropertiesFile& p)
        {
            p.setValue ("autoUpdate", enabled);
        });
    }

    // Grafik (Build 50, Lag-Suche F30): 0 = Direct2D (JUCE-Standard unter Windows), 1 = Software. Global fuer alle Instanzen.
    inline int graphicsMode()
    {
        juce::PropertiesFile p (settingsOptions());
        return juce::jlimit (0, 1, p.getIntValue ("graphics", 0));
    }

    inline void setGraphicsMode (int mode)
    {
        writeSettings ([&] (juce::PropertiesFile& p)
        {
            p.setValue ("graphics", juce::jlimit (0, 1, mode));
        });
    }

    // Bildlauf beim Abspielen: 0 = Strich zentriert, 1 = Bild fuer Bild (Standard), 2 = aus. Gilt fuer alle Projekte.
    inline int followMode()
    {
        juce::PropertiesFile p (settingsOptions());
        return juce::jlimit (0, 2, p.getIntValue ("followMode", 1));
    }

    inline void setFollowMode (int mode)
    {
        writeSettings ([&] (juce::PropertiesFile& p)
        {
            p.setValue ("followMode", juce::jlimit (0, 2, mode));
        });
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
        writeSettings ([&] (juce::PropertiesFile& p)
        {
            p.setValue ("velocityStyle", juce::jlimit (0, 11, style));
        });
    }

    // Humanizer „Lebendig“ in % (Streuung der Velocity, Build 79), global wie der Style. Vorgabe 35
    inline int humanLively()
    {
        juce::PropertiesFile p (settingsOptions());
        return juce::jlimit (0, 100, p.getIntValue ("humanLively", 35));
    }

    inline void setHumanLively (int v)
    {
        writeSettings ([&] (juce::PropertiesFile& p)
        {
            p.setValue ("humanLively", juce::jlimit (0, 100, v));
        });
    }

    // Infofenster beim Darueberschweben (P69, Build 96): ein (Standard) oder aus, gilt fuer alle Projekte.
    // Im Speicher gehalten, weil es bei jeder Mausbewegung gefragt wird; gilt damit sofort in allen Drummed-Fenstern.
    inline bool& infosState()
    {
        static bool on = juce::PropertiesFile (settingsOptions()).getBoolValue ("infos", true);
        return on;
    }
    inline bool infosEnabled() { return infosState(); }

    inline void setInfosEnabled (bool enabled)
    {
        infosState() = enabled;
        writeSettings ([&] (juce::PropertiesFile& p)
        {
            p.setValue ("infos", enabled);
        });
    }

    // Nachfrage, bevor ein eingesetztes Pattern Noten ersetzt (Build 97). Aus = "nie wieder fragen", im Menue wieder einschaltbar
    inline bool askReplace()
    {
        juce::PropertiesFile p (settingsOptions());
        return p.getBoolValue ("askReplace", true);
    }

    inline void setAskReplace (bool ask)
    {
        writeSettings ([&] (juce::PropertiesFile& p)
        {
            p.setValue ("askReplace", ask);
        });
    }

    // Breite der Lane-Liste links (Grenze zum Grid mit der Maus verschiebbar), gilt fuer alle Projekte
    inline float lanesWidth()
    {
        juce::PropertiesFile p (settingsOptions());
        return (float) juce::jlimit (110.0, 320.0, p.getDoubleValue ("lanesWidth", 150.0));
    }

    inline void setLanesWidth (float w)
    {
        writeSettings ([&] (juce::PropertiesFile& p)
        {
            p.setValue ("lanesWidth", juce::jlimit (110.0, 320.0, (double) w));
        });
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
        writeSettings ([&] (juce::PropertiesFile& p)
        {
            p.setValue ("windowW", w);
            p.setValue ("windowH", h);
        });
    }
}
