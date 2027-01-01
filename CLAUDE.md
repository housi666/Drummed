Drummed v0.0.15.0 · Build 97 · 2027-01-01 · CLAUDE.md

# Drummed (vorher DrumEditor)

Drum-Editor als VST3 + Standalone (Windows, Reaper), Basis-Idee wie EZdrummer 3, aber übersichtlicher und im Carbon-Design.
Nur Editor mit MIDI-Ausgabe und Mapping: kein eigener Sampler, kein Groove-Browser für Housi selbst (schreibt alle Drums selbst).
Geplant: mitgelieferte Beats für andere Benutzer: von Claude geschrieben und Groove MIDI Dataset (CC BY 4.0), seit 01.01.2027 ohne Housis Songs und T.2.B. RoadMap MITGELIEFERTE BEATS.
Gemeinsame Regeln: ..\CLAUDE.md

## Stand
- Pre-Alpha (Freigabe 28.11.2026). Plugin-Gerüst, Grundfunktionen (Update, Tipps, Changelog, Support, Rechtstexte) und
  Grid-Editor (erster Schritt, v0.0.3.0) stehen. Offen: Reaper-Test des Grid-Editors durch Housi.
- Infos beim Darüberfahren überall: jeder neue Knopf bekommt eine Info, Platzhalter zusätzlich „Noch ohne Funktion“.
- Mausrad: im Grid scrollen, Strg+Mausrad Grid-Zoom. Kein Fenster-Zoom mehr (Housi 01.01.2027, bewusste Abweichung vom Regelwerk).
- Eigene Fenster (PanelWindow in Dialogs.h) sperren das Hauptfenster nicht. Neue Fenster immer mit openDialog öffnen.
- build.bat startet Housi selbst (Housi, 01.01.2027).
- Produktakzent Amber #ff9a1f. Layout gemäss Layout-Skizze.html (fürs Erste, Änderungen im Verlauf erwartet).
- Alles Inhaltliche steht in RoadMap.txt: zuerst lesen.

## Dateien
- RoadMap.txt: Konzept, Fahrplan, Entscheide, offene Fragen (F-Nummern)
- Changelog.txt
- Layout-Skizze.html: Entwurf der Hauptansicht (Carbon-Stil aus RoutedMidi\Source\DisplayStyle.h)
- CMakeLists.txt (Version, Build, Phase von Hand), build.bat (alte Setups über alte_setups.ps1 in den Papierkorb), veroeffentlichen.ps1, installer\Drummed.iss (AppId nie ändern)
- Source\: PluginProcessor (MIDI-Effekt, Transport, Ausgabe, Speichern), PluginEditor (Hauptfenster),
  DrumModel.h (Lanes mit festen ids, Noten, Raster, Pattern), GridEditor.h (Grid, Velocity-Lane),
  ButtonPopup.h (Knopf-Tafel für Menü und Auswahlen; Auswahlen immer so, keine Windows-Menüs), DisplayStyle.h (Glas, Glanz, Farben),
  CarbonLookAndFeel.h (Schriften aus ..\Fonts), Settings.h (%APPDATA%\Drummed), Umlaut.h (Umlaute als UTF-8-Escape mit de()),
  HostWindow.h/.cpp (Lage des FX-Fensters und Arbeitsfläche des Bildschirms, nur lesend; nie das Fenster des Hosts verändern),
  ReaperHost.h/.cpp (Reaper-Transport Play/Pause über IReaperHostApplication, nur VST3 in Reaper),
  UpdateChecker.h + UpdateWindow.h (Update; Download und Installation direkt in Drummed seit Build 92, Prüfung von Grösse und SHA-256, Browser nur als Ausweg bei einer Sperre), Diagnose.h (Messprotokoll, Menü > Fehlersuche, schreibt Dokumente\Drummed\Diagnose.txt;
  Achtung: Claude sieht %APPDATA% nur umgeleitet (App-Paket), echte Dateien dort sind für Claude unsichtbar), InfoWindows.h (Tipps, Changelog, Support, Rechtstexte), Dialogs.h (Fenster, Text-Parser)
- README.md: Kurzbeschreibung für GitHub, mit Quellenhinweis zu Hypik (P59)
- Tipps.txt, ChangelogProgramm.txt, Rechtstexte.txt: Texte der Fenster (UTF-8, eingebettet). Bei jeder Version für Benutzer
  einen Eintrag in ChangelogProgramm.txt ergänzen; Tipps nur zu Funktionen, die es wirklich gibt.
- „Drummed Schriftzug und Icon.svg“ (von Housi, Kopie aus ..\Logos): Pfad path8 = Schriftzug „DRUMMED“ (Titel im Fenster), path9 = „DM“.
  Drummed-Icon.svg = Programm-Icon daraus. „Housi Logo.svg“ (von Housi, 19.12.2026) = Logo-Knopf unten rechts, in Drummed hell gezeichnet.
- Regelwerk-Vorschlag.txt: vorbereitete Einträge für die Regelwerk-Tabelle (Housi entscheidet)
- Mapping_EZD3.csv (eingebettet, Quelle der Hauptnoten-Wahl je Lane; alle 128 Noten, aus „EZD3 Mapping.pdf“; die PDF ist gelöscht und gehört nie ins Repo), Mapping_MTPower.csv (eingebettet, Ziel-Mapping MT Power), „Mapping MT Power.PDKmap“,
  MappingWindow.h (Fenster Mappings: eigene Mappings erstellen, bearbeiten, Import/Export .drummedmap; gespeichert in %APPDATA%\Drummed\Mappings),
  PatternLibrary.h (eigene Patterns, %APPDATA%\Drummed\Patterns, .drummedpattern; ersetzen den Metal-Pinsel seit Build 40),
  PatternWindow.h (Fenster Patterns: eigenes Grid, Neu, Kopieren, Löschen, Import/Export),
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
  (GitHub CLI, Konto housi666): auf Anweisung von Housi, 05.12.2026 (P25 seit 29.11.2026 aufgehoben, Regelwerk-Tabelle X32).
  Release immer mit veroeffentlichen.ps1 (Housi, 30.12.2026): nach dem Build committen und pushen, dann
  .\veroeffentlichen.ps1 -Probelauf, dann .\veroeffentlichen.ps1. Es prüft Git, Version, Setup und Defender, legt das Release an
  (Tag vX.Y.Z.R, nur das Setup, kein Pre-Release), vergleicht SHA-256 und löscht danach ohne Nachfrage ältere Releases:
  neuestes und vorletztes bleiben, alle Tags bleiben (P60). Ist das vorletzte gesperrt oder fehlerhaft: -OhneAufraeumen und Housi fragen. Bricht es ab: Ursache beheben, nie von Hand daran vorbei.
  Bei einem Defender-Treffer (z. B. Contebrew.A!ml, Fehlalarm seit 13.12.2026) nicht hochladen, mit nächster Build-Nummer neu bauen.
  Bis auf weiteres nicht mehr automatisch committen, pushen und veröffentlichen, nur wenn es nötig ist (Housi, 01.01.2027; ersetzt
  die Regel vom 05.12.2026). Nötig heisst: Housi sagt es, oder Claude nennt den Grund und fragt zuerst (C).
- Plugin-Gerüst übernimmt den Aufbau von RoutedMidi und Shuttered (CMake, build.bat, Installer, Update-Funktion).
- Update-Funktion kommt immer in Pre-Alpha, nicht erst in Beta (Regel von Housi, 28.11.2026).
