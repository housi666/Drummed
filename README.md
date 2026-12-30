<!-- Drummed v0.0.13.12 · Build 91 · 2026-12-30 · README -->
# Drummed

Drum-Editor als VST3-Plugin und Standalone-App für Windows, gemacht für Reaper.
Drummed schreibt und gibt nur MIDI aus: Den Klang liefert dein Drum-Plugin, zum Beispiel EZdrummer 3 oder MT Power Drum Kit 2.

**Status: Pre-Alpha.** Vieles ändert sich noch, Fehler sind möglich.

## Was es kann
- Grid mit einer Lane pro Schlag und eigener Velocity-Lane
- Eigene Patterns speichern, einsetzen, importieren und exportieren
- Song-Spur zum Anordnen der Patterns
- Humanizer für die Velocity
- Mappings für verschiedene Drum-Plugins, auch eigene. Geprüft sind EZdrummer 3, MT Power Drum Kit 2 und General MIDI
- MIDI direkt aus Drummed nach Reaper ziehen

## Installation
1. Unter [Releases](https://github.com/housi666/Drummed/releases/latest) das Setup laden und ausführen.
2. In Reaper Drummed als erstes FX auf die Spur legen, das Drum-Plugin danach.
3. Oben rechts bei MAP das passende Mapping wählen.

## Bauen
Windows, Visual Studio, CMake und Inno Setup. `build.bat` baut App, Plugin und Setup und legt alles in den Ordner `fertig`.

## Lizenzhinweise
Logo-Schrift: Hypik von Matt Cole Wilson, https://mattcolewilson.com/resources

Alle weiteren Hinweise stehen in [Rechtstexte.txt](Rechtstexte.txt) und im Programm unter Rechtstexte.

## Support
Instagram und TikTok: @housi_666

Kostenlos. Made by Housi · Coded with Claude
