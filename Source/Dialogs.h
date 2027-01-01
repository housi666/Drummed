// Drummed v0.0.15.0 · Build 97 · 2027-01-01 · Pre-Alpha
// Gemeinsame Teile der Fenster (Update, Tipps, Changelog, Support, Rechtstexte): Hintergrund mit Akzent-Streifen,
// Fenster oeffnen bzw. ein offenes nach vorn holen, Texte aus den eingebetteten Textdateien lesen.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>
#include "BinaryData.h"
#include "CarbonLookAndFeel.h"
#include "DisplayStyle.h"
#include "HostWindow.h"
#include "Settings.h"

namespace Drummed
{
    // Infofenster beim Darueberschweben: zeigt nichts, solange es im Menue ausgeschaltet ist (P69, Build 96)
    class InfoTips : public juce::TooltipWindow
    {
    public:
        explicit InfoTips (juce::Component* parent) : juce::TooltipWindow (parent, 600) { setOpaque (false); }   // runde Glasecken
        juce::String getTipFor (juce::Component& c) override
        {
            return infosEnabled() ? juce::TooltipWindow::getTipFor (c) : juce::String();
        }
    };

    inline const juce::Colour dialogBg (0xff131a26);

    // Grundflaeche aller Fenster: Kartenfarbe, oben ein Streifen in Akzentfarbe
    class DialogPanel : public juce::Component
    {
    public:
        DialogPanel()  { setLookAndFeel (&lnf); }
        ~DialogPanel() override { setLookAndFeel (nullptr); }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (dialogBg);
            g.setColour (accent);
            g.fillRect (0, 0, getWidth(), 3);
        }

    protected:
        static void styleTitle (juce::Label& l, const juce::String& text)
        {
            l.setText (text, juce::dontSendNotification);
            l.setFont (displayFont (21.0f));
            l.setColour (juce::Label::textColourId, textCol);
        }

        static void styleText (juce::Label& l, float size = 13.0f)
        {
            l.setFont (interFont (size));
            l.setColour (juce::Label::textColourId, dimCol);
            l.setJustificationType (juce::Justification::topLeft);
        }

        CarbonLookAndFeel lnf;
        InfoTips infos { this };      // jedes Fenster braucht ein eigenes, sonst bleiben seine Infos unsichtbar (Build 96)
    };

    // Hauptfenster, in dem zuletzt geklickt wurde: zu ihm gehoeren die danach geoeffneten Fenster
    inline juce::Component::SafePointer<juce::Component>& dialogOwner()
    {
        static juce::Component::SafePointer<juce::Component> owner;
        return owner;
    }

    // Eigenes Fenster (Patterns, Mappings, Tipps ...). Sperrt das Hauptfenster nicht (Wunsch Housi 01.01.2027, Build 97),
    // bleibt aber davor und schliesst mit ihm: sonst bliebe Code des Plugins in Gebrauch, wenn der Host es entlaedt.
    class PanelWindow : public juce::DialogWindow
    {
    public:
        PanelWindow (const juce::String& title, juce::Component* content, bool canResize, bool esc)
            : juce::DialogWindow (title, dialogBg, esc, true), escCloses (esc)
        {
            setContentOwned (content, true);
            centreAroundComponent (nullptr, getWidth(), getHeight());
            setResizable (canResize, false);
            setUsingNativeTitleBar (true);
            setAlwaysOnTop (juce::WindowUtils::areThereAnyAlwaysOnTopWindows());
            setOwner (dialogOwner().getComponent());
            all().push_back (this);
            setVisible (true);
            toFront (true);
        }

        ~PanelWindow() override { all().erase (std::remove (all().begin(), all().end(), this), all().end()); }

        void setOwner (juce::Component* o) { owner = o; stayAbove(); }
        bool belongsTo (const juce::Component* o) const { return owner.getComponent() == o; }

        // Aus einem Klick im Fenster selbst heraus: erst verstecken, geloescht wird nach dem Klick
        void closeLater()
        {
            setVisible (false);
            juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<PanelWindow> (this)] { delete safe.getComponent(); });
        }

        void closeButtonPressed() override { closeLater(); }
        bool escapeKeyPressed() override
        {
            if (escCloses)
                closeLater();
            return escCloses;
        }

        static void closeAllOf (const juce::Component* o)                 // Hauptfenster schliesst
        {
            for (auto* w : std::vector<PanelWindow*> (all()))
                if (w->belongsTo (o))
                    delete w;
        }

        static void keepAllAbove()                                       // Timer des Hauptfensters (z. B. FX-Fenster neu angedockt)
        {
            for (auto* w : all())
                w->stayAbove();
        }

    private:
        static std::vector<PanelWindow*>& all() { static std::vector<PanelWindow*> v; return v; }

        void stayAbove()
        {
            auto* mine = getPeer();
            auto* host = owner != nullptr ? owner->getPeer() : nullptr;
            if (mine != nullptr && host != nullptr)
                keepAboveHost (mine->getNativeHandle(), host->getNativeHandle());
        }

        juce::Component::SafePointer<juce::Component> owner;
        bool escCloses;
    };

    // Fenster oeffnen; ist es schon offen, wird es nach vorn geholt
    inline void openDialog (juce::Component::SafePointer<PanelWindow>& window, juce::Component* content,
                            const juce::String& title, bool resizable, bool escCloses = true)
    {
        if (window != nullptr && window->isVisible())
        {
            delete content;
            window->setOwner (dialogOwner().getComponent());
            window->toFront (true);
            return;
        }
        window = new PanelWindow (title, content, resizable, escCloses);
    }

    // Fenster mit Rueckrufen ins Hauptfenster: schon offen und vom selben Hauptfenster = nach vorn holen (true), sonst schliessen
    inline bool reusePanel (juce::Component::SafePointer<PanelWindow>& window)
    {
        if (window != nullptr && window->isVisible() && window->belongsTo (dialogOwner().getComponent()))
        {
            window->toFront (true);
            return true;
        }
        delete window.getComponent();
        return false;
    }

    // Texte aus eingebetteten UTF-8-Dateien (Tipps.txt, Rechtstexte.txt, ChangelogProgramm.txt im Projektordner).
    // Aufbau: erste Zeile = Kopfzeile (wird uebersprungen), "# " = Abschnitt, "## " = Eintrag mit Titel,
    // "- " = Stichpunkt auf eigener Zeile, alle anderen Zeilen = Fliesstext (Leerzeile = neuer Absatz).
    // Zeilen mit "//" am Anfang sind Kommentare.
    struct TextItem    { juce::String title, text; };
    struct TextSection { juce::String title, body; std::vector<TextItem> items; };

    inline std::vector<TextSection> parseTextResource (const char* data, int size)
    {
        std::vector<TextSection> out;
        auto lines = juce::StringArray::fromLines (juce::String::fromUTF8 (data, size));
        lines.remove (0);

        auto append = [] (juce::String& target, const juce::String& line)
        {
            if (line.trim().isEmpty())
            {
                if (target.isNotEmpty() && ! target.endsWith ("\n\n"))
                    target << "\n\n";
                return;
            }
            if (line.trim().startsWith ("- "))                  // Stichpunkt: eigene Zeile
            {
                if (target.isNotEmpty() && ! target.endsWith ("\n"))
                    target << "\n";
                target << line.trim().substring (2).trim();
                return;
            }
            if (target.isNotEmpty() && ! target.endsWith ("\n"))
                target << " ";
            target << line.trim();
        };

        for (const auto& raw : lines)
        {
            const auto line = raw.trimEnd();
            if (line.startsWith ("//"))
                continue;
            if (line.startsWith ("## "))
            {
                if (out.empty())
                    out.push_back ({});
                out.back().items.push_back ({ line.substring (3).trim(), {} });
            }
            else if (line.startsWith ("# "))
            {
                out.push_back ({ line.substring (2).trim(), {}, {} });
            }
            else if (! out.empty())
            {
                auto& s = out.back();
                append (s.items.empty() ? s.body : s.items.back().text, line);
            }
        }

        for (auto& s : out)
        {
            s.body = s.body.trim();
            for (auto& i : s.items)
                i.text = i.text.trim();
        }
        return out;
    }
}
