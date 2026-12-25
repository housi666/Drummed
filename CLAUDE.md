Drummed v0.0.13.3 · Build 82 · 2026-12-25 · CLAUDE.md

# Drummed (vorher DrumEditor)

Drum-Editor als VST3 + Standalone (Windows, Reaper), Basis-Idee wie EZdrummer 3, aber übersichtlicher und im Carbon-Design.
Nur Editor mit MIDI-Ausgabe und Mapping: kein eigener Sampler, kein Groove-Browser für Housi selbst (schreibt alle Drums selbst).
Seit 25.12.2026 geplant: mitgelieferte Beats für andere Benutzer: von Housi, T.2.B, von Claude geschrieben, Groove MIDI Dataset (CC BY 4.0). RoadMap MITGELIEFERTE BEATS.
Gemeinsame Regeln: ..\CLAUDE.md

## Stand
- Pre-Alpha (Freigabe 28.11.2026). Plugin-Gerüst, Grundfunktionen (Update, Tipps, Changelog, Support, Rechtstexte) und
  Grid-Editor (erster Schritt, v0.0.3.0) stehen. Offen: Reaper-Test des Grid-Editors durch Housi.
- Infos beim Darüberfahren überall: jeder neue Knopf bekommt eine Info, Platzhalter zusätzlich „Noch ohne Funktion“.
- Mausrad: im Grid scrollen, Strg+Mausrad Grid-Zoom, sonst Fenster-Zoom (F15, bewusste Abweichung vom Regelwerk).
- Produktakzent Amber #ff9a1f. Layout gemäss Layout-Skizze.html (fürs Erste, Änderungen im Verlauf erwartet).
- Alles Inhaltliche steht in RoadMap.txt: zuerst lesen.

## Dateien
- RoadMap.txt: Konzept, Fahrplan, Entscheide, offene Fragen (F-Nummern)
- Changelog.txt
- Layout-Skizze.html: Entwurf der Hauptansicht (Carbon-Stil aus RoutedMidi\Source\DisplayStyle.h)
- CMakeLists.txt (Version, Build, Phase von Hand), build.bat, installer\Drummed.iss (AppId nie ändern)
- Source\: PluginProcessor (MIDI-Effekt, Transport, Ausgabe, Speichern), PluginEditor (Hauptfenster),
  DrumModel.h (Lanes mit festen ids, Noten, Raster, Pattern), GridEditor.h (Grid, Velocity-Lane),
  ButtonPopup.h (Knopf-Tafel für Menü und Auswahlen; Auswahlen immer so, keine Windows-Menüs), DisplayStyle.h (Glas, Glanz, Farben),
  CarbonLookAndFeel.h (Schriften aus ..\Fonts), Settings.h (%APPDATA%\Drummed), Umlaut.h (Umlaute als UTF-8-Escape mit de()),
  ReaperHost.h/.cpp (Reaper-Transport Play/Pause über IReaperHostApplication, nur VST3 in Reaper),
  UpdateChecker.h + UpdateWindow.h (Update; Download über den Browser seit Build 71, Drummed prüft im Download-Ordner), Diagnose.h (Messprotokoll, Menü > Fehlersuche, schreibt Dokumente\Drummed\Diagnose.txt;
  Achtung: Claude sieht %APPDATA% nur umgeleitet (App-Paket), echte Dateien dort sind für Claude unsichtbar), InfoWindows.h (Tipps, Changelog, Support, Rechtstexte), Dialogs.h (Fenster, Text-Parser)
- Tipps.txt, ChangelogProgramm.txt, Rechtstexte.txt: Texte der Fenster (UTF-8, eingebettet). Bei jeder Version für Benutzer
  einen Eintrag in ChangelogProgramm.txt ergänzen; Tipps nur zu Funktionen, die es wirklich gibt.
- „Drummed Schriftzug und Icon.svg“ (von Housi, Kopie aus ..\Logos): Pfad path8 = Schriftzug „DRUMMED“ (Titel im Fenster), path9 = „DM“.
  Drummed-Icon.svg = Programm-Icon daraus. „Housi Logo.svg“ (von Housi, 19.12.2026) = Logo-Knopf unten rechts, in Drummed hell gezeichnet. Die alte „Schriftzug und Icon.svg“ (DD) wird nicht mehr verwendet (F23)
- Regelwerk-Vorschlag.txt: vorbereitete Einträge für die Regelwerk-Tabelle (Housi entscheidet)
- Mapping_EZD3.csv (eingebettet, Quelle der Hauptnoten-Wahl je Lane; alle 128 Noten, aus „EZD3 Mapping.pdf“; die PDF ist gelöscht und gehört nie ins Repo), Mapping_MTPower.csv (eingebettet, Ziel-Mapping MT Power), „Mapping MT Power.PDKmap“,
  MappingWindow.h (Fenster Mappings: eigene Mappings erstellen, bearbeiten, Import/Export .drummedmap; gespeichert in %APPDATA%\Drummed\Mappings),
  PatternLibrary.h (eigene Patterns, %APPDATA%\Drummed\Patterns, .drummedpattern; ersetzen den Metal-Pinsel seit Build 40),
  PatternWindow.h (Fenster Patterns: eigenes Grid, Neu, Kopieren, Löschen, Import/Export),
  LaneWindow.h (Fenster Instrumente, seit Build 73 nicht mehr eingebunden: Ausblenden nur über „Aus“ im eigenen Mapping),
  DrumMaps.json (eingebettet, von Housi: GM und 20 ungeprüfte Ziel-Mappings aus drumverter.com; Schlüssel nie ändern, sie stehen in Projekten)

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
  Wege (F6): Aufnahme der MIDI-Ausgabe (bisheriger Weg von Housi), Drag & Drop („MIDI ziehen“, seit Build 53). Knopf „Ins Projekt schreiben“ verworfen (Housi 06.12.2026).
- Repo: github.com/housi666/Drummed (GitHub Desktop). Claude darf committen, pushen und GitHub-Releases anlegen
  (GitHub CLI, Konto housi666): Abweichung von Regel P25 auf Anweisung von Housi, 05.12.2026 (Regelwerk-Tabelle X21).
  Release: Tag vX.Y.Z.R, nur das Setup aus fertig\ anhängen, kein Pre-Release, danach SHA-256 (digest) prüfen.
  Vor dem Hochladen das Setup mit Defender prüfen: MpCmdRun.exe -Scan -ScanType 3 -File <Setup> -DisableRemediation.
  Bei Treffer (z. B. Contebrew.A!ml, Fehlalarm seit 13.12.2026) nicht hochladen, mit nächster Build-Nummer neu bauen.
  Immer direkt nach jedem fertigen Build committen, pushen und veröffentlichen, ohne Nachfrage (Housi, 05.12.2026).
- Plugin-Gerüst übernimmt den Aufbau von RoutedMidi und Shuttered (CMake, build.bat, Installer, Update-Funktion).
- Update-Funktion kommt immer in Pre-Alpha, nicht erst in Beta (Regel von Housi, 28.11.2026).
