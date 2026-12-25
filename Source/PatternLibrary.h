// Drummed v0.0.13.4 · Build 83 · 2026-12-25 · Pre-Alpha
// Pattern-Bibliothek (ersetzt den Metal-Pinsel, Wunsch Housi 05.12.2026): eigene Patterns, global in
// %APPDATA%\Drummed\Patterns als .drummedpattern (JSON), in allen Projekten verfuegbar, Export und Import als Datei.
// Ein Pattern = Laenge (ganze Takte) + Noten mit Lane-Schluessel, Position ab Pattern-Anfang (Viertel) und Velocity.
// Nur im Message-Thread benutzen (der Audio-Thread braucht die Bibliothek nicht).
#pragma once

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <deque>
#include "DrumModel.h"

namespace Drummed
{
    struct PatternNote { juce::String lane; double ppq; int velocity; };

    struct DrumPattern
    {
        juce::String key, name;
        juce::String category;           // Ordner im Browser (Build 83), leer = Eigene. Beim Import: Name des Ordners der Datei
        double lengthPpq = 4.0;          // Laenge in Vierteln (ganze Takte)
        int sigNum = 4, sigDen = 4;      // Taktart beim Speichern (nur zur Anzeige der Takte)
        std::vector<PatternNote> notes;
        bool hidden = false;             // geloescht (Index bleibt bis zum Neustart)
        juce::File file;

        double ppqPerBar() const { return (double) sigNum * 4.0 / (double) juce::jmax (1, sigDen); }
        int bars() const         { return juce::jmax (1, juce::roundToInt (lengthPpq / ppqPerBar())); }

        // Noten als Grid-Noten (Lane-Index), unbekannte Lanes (neuere Version) fallen weg
        std::vector<Note> toNotes (double offset = 0.0) const
        {
            std::vector<Note> out;
            for (const auto& n : notes)
            {
                const int l = laneIndexForId (n.lane);
                if (l >= 0)
                    out.push_back ({ l, offset + n.ppq, juce::jlimit (1, 127, n.velocity) });
            }
            sortNotes (out);
            return out;
        }

        void setNotes (const std::vector<Note>& src, double offset = 0.0)
        {
            notes.clear();
            for (const auto& n : src)
                if (n.ppq - offset >= -1e-9 && n.ppq - offset < lengthPpq - 1e-9)
                    notes.push_back ({ laneDefs()[(size_t) n.lane].id, n.ppq - offset, n.velocity });
        }
    };

    class PatternLibrary : public juce::ChangeBroadcaster
    {
    public:
        static PatternLibrary& get()
        {
            static PatternLibrary p;
            return p;
        }

        int size() const                         { return (int) list.size(); }
        const DrumPattern& at (int i) const      { return list[(size_t) juce::jlimit (0, juce::jmax (0, size() - 1), i)]; }
        int getVersion() const                   { return version; }

        int visibleCount() const
        {
            int c = 0;
            for (auto& p : list) if (! p.hidden) ++c;
            return c;
        }

        int indexForKey (const juce::String& key) const
        {
            for (int i = 0; i < size(); ++i)
                if (list[(size_t) i].key == key && ! list[(size_t) i].hidden)
                    return i;
            return -1;
        }

        static juce::File folder()
        {
            return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                       .getChildFile ("Drummed").getChildFile ("Patterns");
        }

        // Neues Pattern speichern; Rueckgabe: Index
        int add (DrumPattern p)
        {
            p.key = "pattern-" + juce::Uuid().toString().substring (0, 12);
            if (p.name.trim().isEmpty())
                p.name = uniqueName ("Pattern");
            p.file = folder().getChildFile (p.key + ".drummedpattern");
            list.push_back (std::move (p));
            save (size() - 1);
            changed();
            return size() - 1;
        }

        // Pattern ersetzen (Pattern-Editor): Name, Laenge, Noten
        void update (int i, const DrumPattern& p)
        {
            if (i < 0 || i >= size() || list[(size_t) i].hidden)
                return;
            auto& d = list[(size_t) i];
            d.name = p.name.trim().isEmpty() ? d.name : p.name.trim();
            d.lengthPpq = p.lengthPpq;
            d.sigNum = p.sigNum;
            d.sigDen = p.sigDen;
            d.notes = p.notes;
            save (i);
            changed();
        }

        void rename (int i, const juce::String& name)
        {
            if (i < 0 || i >= size() || name.trim().isEmpty())
                return;
            list[(size_t) i].name = name.trim();
            save (i);
            changed();
        }

        int duplicate (int i)
        {
            if (i < 0 || i >= size())
                return -1;
            auto p = list[(size_t) i];
            p.name = uniqueName (p.name + " Kopie");
            p.hidden = false;
            return add (std::move (p));
        }

        void remove (int i)
        {
            if (i < 0 || i >= size())
                return;
            list[(size_t) i].file.deleteFile();
            list[(size_t) i].hidden = true;
            changed();
        }

        juce::String uniqueName (const juce::String& base) const
        {
            auto exists = [this] (const juce::String& n)
            {
                for (auto& p : list)
                    if (! p.hidden && p.name == n)
                        return true;
                return false;
            };
            if (! exists (base))
                return base;
            for (int k = 2; k < 1000; ++k)
                if (! exists (base + " " + juce::String (k)))
                    return base + " " + juce::String (k);
            return base;
        }

        // ---------- Datei-Format .drummedpattern (JSON) ----------
        static juce::String toJson (const DrumPattern& p)
        {
            juce::DynamicObject::Ptr o = new juce::DynamicObject();
            o->setProperty ("format", "Drummed-Pattern");
            o->setProperty ("version", 1);
            o->setProperty ("key", p.key);
            o->setProperty ("name", p.name);
            if (p.category.isNotEmpty())
                o->setProperty ("category", p.category);
            o->setProperty ("length", p.lengthPpq);
            o->setProperty ("sigNum", p.sigNum);
            o->setProperty ("sigDen", p.sigDen);
            juce::Array<juce::var> arr;
            for (auto& n : p.notes)
            {
                juce::DynamicObject::Ptr e = new juce::DynamicObject();
                e->setProperty ("lane", n.lane);
                e->setProperty ("ppq", n.ppq);
                e->setProperty ("vel", n.velocity);
                arr.add (juce::var (e.get()));
            }
            o->setProperty ("notes", arr);
            return juce::JSON::toString (juce::var (o.get()));
        }

        static bool fromJson (const juce::String& text, DrumPattern& p)
        {
            const auto v = juce::JSON::parse (text);
            if (v.getProperty ("format", {}).toString() != "Drummed-Pattern")
                return false;
            p.key = v.getProperty ("key", {}).toString();
            p.name = v.getProperty ("name", "Pattern").toString();
            p.category = v.getProperty ("category", {}).toString();
            p.lengthPpq = juce::jmax (0.25, (double) v.getProperty ("length", 4.0));
            p.sigNum = juce::jlimit (1, 32, (int) v.getProperty ("sigNum", 4));
            p.sigDen = juce::jlimit (1, 32, (int) v.getProperty ("sigDen", 4));
            p.notes.clear();
            if (auto* arr = v.getProperty ("notes", {}).getArray())
                for (auto& n : *arr)
                    p.notes.push_back ({ n.getProperty ("lane", {}).toString(), (double) n.getProperty ("ppq", 0.0),
                                         juce::jlimit (1, 127, (int) n.getProperty ("vel", 100)) });
            return true;
        }

        bool exportTo (int i, const juce::File& f) const { return i >= 0 && i < size() && f.replaceWithText (toJson (at (i))); }

        int importFrom (const juce::File& f)
        {
            DrumPattern p;
            if (! fromJson (f.loadFileAsString(), p))
                return -1;
            p.name = uniqueName (p.name);
            if (p.category.isEmpty())                            // Ordner der Datei als Kategorie (nicht Dokumente/Desktop)
            {
                const auto dir = f.getParentDirectory();
                if (dir != juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                    && dir != juce::File::getSpecialLocation (juce::File::userDesktopDirectory) && ! dir.isRoot())
                    p.category = dir.getFileName();
            }
            return add (std::move (p));                          // neuer Schluessel, damit nichts ueberschrieben wird
        }

        // Ganzen Ordner mit Unterordnern importieren (Build 83). Rueckgabe: Anzahl, bad = Dateien, die keine Patterns sind
        int importFolder (const juce::File& dir, juce::StringArray& bad)
        {
            int n = 0;
            auto files = dir.findChildFiles (juce::File::findFiles, true, "*.drummedpattern");
            files.sort();
            for (auto& f : files)
            {
                if (importFrom (f) >= 0)
                    ++n;
                else
                    bad.add (f.getFileName());
            }
            return n;
        }

        // Kategorien der sichtbaren Patterns, sortiert (leer = "Eigene" zuerst)
        juce::StringArray categories() const
        {
            juce::StringArray c;
            for (auto& p : list)
                if (! p.hidden)
                    c.addIfNotAlreadyThere (p.category);
            c.sortNatural();
            return c;
        }

        void setCategory (int i, const juce::String& cat)
        {
            if (i < 0 || i >= size() || list[(size_t) i].hidden)
                return;
            list[(size_t) i].category = cat.trim();
            save (i);
            changed();
        }

    private:
        PatternLibrary()
        {
            for (auto& f : folder().findChildFiles (juce::File::findFiles, false, "*.drummedpattern"))
            {
                DrumPattern p;
                if (! fromJson (f.loadFileAsString(), p) || p.key.isEmpty() || indexForKey (p.key) >= 0)
                    continue;
                p.file = f;
                list.push_back (std::move (p));
            }
            std::stable_sort (list.begin(), list.end(), [] (const DrumPattern& a, const DrumPattern& b)
            {
                return a.name.compareNatural (b.name) < 0;
            });
        }

        void save (int i) const
        {
            const auto& p = list[(size_t) i];
            if (p.hidden)
                return;
            p.file.getParentDirectory().createDirectory();
            p.file.replaceWithText (toJson (p));
        }

        void changed() { ++version; sendChangeMessage(); }

        std::deque<DrumPattern> list;
        int version = 0;
    };
}
