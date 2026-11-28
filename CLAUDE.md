Drummed v0.0.2.3 · Build 21 · 2026-11-28 · CLAUDE.md

# Drummed (vorher DrumEditor)

Drum-Editor als VST3 + Standalone (Windows, Reaper), Basis-Idee wie EZdrummer 3, aber übersichtlicher und im Carbon-Design.
Nur Editor mit MIDI-Ausgabe und Mapping: kein eigener Sampler, kein Groove-Browser (Housi schreibt alle Drums selbst).
Gemeinsame Regeln: ..\CLAUDE.md

## Stand
- Pre-Alpha (Freigabe 28.11.2026). Plugin-Gerüst und Grundfunktionen (Update, Tipps, Changelog, Support, Rechtstexte) stehen,
  die Editor-Knöpfe sind noch ohne Funktion. Offen: Reaper-Test durch Housi, danach Grid-Editor.
- Produktakzent Amber #ff9a1f. Layout gemäss Layout-Skizze.html (fürs Erste, Änderungen im Verlauf erwartet).
- Alles Inhaltliche steht in RoadMap.txt: zuerst lesen.

## Dateien
- RoadMap.txt: Konzept, Fahrplan, Entscheide, offene Fragen (F-Nummern)
- Changelog.txt
- Layout-Skizze.html: Entwurf der Hauptansicht (Carbon-Stil aus RoutedMidi\Source\DisplayStyle.h)
- CMakeLists.txt (Version, Build, Phase von Hand), build.bat, installer\Drummed.iss (AppId nie ändern)
- Source\: PluginProcessor (MIDI-Effekt, Transport), PluginEditor (Hauptfenster), DisplayStyle.h (Glas, Glanz, Farben),
  CarbonLookAndFeel.h (Schriften aus ..\Fonts), Settings.h (%APPDATA%\Drummed), Umlaut.h (Umlaute als UTF-8-Escape mit de()),
  UpdateChecker.h + UpdateWindow.h (Update), InfoWindows.h (Tipps, Changelog, Support, Rechtstexte), Dialogs.h (Fenster, Text-Parser)
- Tipps.txt, ChangelogProgramm.txt, Rechtstexte.txt: Texte der Fenster (UTF-8, eingebettet). Bei jeder Version für Benutzer
  einen Eintrag in ChangelogProgramm.txt ergänzen; Tipps nur zu Funktionen, die es wirklich gibt.
- Mapping_EZD3.csv (alle 128 Noten, aus „EZD3 Mapping.pdf“; die PDF ist gelöscht und gehört nie ins Repo), Mapping_MTPower.csv, „Mapping MT Power.PDKmap“

## Versionsregel
- Vierstellig vX.Y.Z.R (neues Projekt ab 23.11.2026): die letzten beiden Zahlen erhöht Claude automatisch, die ersten beiden bestimmt Housi.
- Jede Änderung: neuer Eintrag in Changelog.txt, Build +1, Kopfzeilen aller geänderten Dateien nachführen.

## Wichtig zu wissen
- Ziel-Plugins: EZdrummer 3 und MT Power Drum Kit 2. Notennummern aus den echten Mappings, nie raten.
- In Reaper: Drummed als erstes FX, Drum-Plugin danach. Housis Setup verteilt MIDI per Sends auf mehrere EZD3- und MT-Power-Spuren.
- Kernproblem EZD3: Klappmenüs pro Instrument. Lösung: eine Lane pro Artikulation, frei ein- und ausblendbar, Ansichts-Profile.
- Humanizer: Velocity Style wie EZD3 (Normal / Half Time / Double Time / Blast Beat + Soft / Regular / Hard), sperrbar,
  Standard-Style global in %APPDATA%\Drummed (nicht pro Projekt). Housi will „Blast hard“, nicht ständig „Normal“.
- Ergebnis soll am Ende als normales MIDI-Item in Reaper landen (1 MIDI-Drum-Spur für Mastering und Release), danach braucht das Projekt das Plugin nicht mehr.
  Drei Wege (F6): Aufnahme der MIDI-Ausgabe (bisheriger Weg von Housi), Drag & Drop, Knopf „Ins Projekt schreiben“ (nur Reaper, Machbarkeit prüfen).
- Repo: github.com/housi666/Drummed (GitHub Desktop). Housi committet und pusht selbst.
- Plugin-Gerüst übernimmt den Aufbau von RoutedMidi und Shuttered (CMake, build.bat, Installer, Update-Funktion).
- Update-Funktion kommt immer in Pre-Alpha, nicht erst in Beta (Regel von Housi, 28.11.2026).
