// Drummed v0.0.12.11 · Build 72 · 2026-12-13 · Pre-Alpha
// Fenster "Instrumente" (Wunsch Housi 05.12.2026): alle Schlaege aus dem EZD3-Mapping als Lanes, einzeln ein- und ausblendbar.
// Die Auswahl gilt fuer das Projekt (im Projekt gespeichert). Als Vorlage speicherbar und in jedem Projekt ladbar:
// %APPDATA%\Drummed\Instrumente\*.drummedlanes (JSON: eingeblendete Lanes, Reihenfolge der Lanes und Gruppen).
// Lanes mit Noten bleiben immer eingeblendet (sonst wuerden unsichtbare Noten gespielt).
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <set>
#include "Dialogs.h"
#include "DrumModel.h"
#include "Umlaut.h"

namespace Drummed
{
    // ---------- Vorlagen (Instrument-Auswahl) ----------
    struct LaneProfiles
    {
        static juce::File folder()
        {
            return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                       .getChildFile ("Drummed").getChildFile ("Instrumente");
        }

        static juce::Array<juce::File> list()
        {
            auto files = folder().findChildFiles (juce::File::findFiles, false, "*.drummedlanes");
            std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
            {
                return nameOf (a).compareNatural (nameOf (b)) < 0;
            });
            return files;
        }

        static juce::String nameOf (const juce::File& f)
        {
            const auto v = juce::JSON::parse (f.loadFileAsString());
            const auto n = v.getProperty ("name", {}).toString();
            return n.isNotEmpty() ? n : f.getFileNameWithoutExtension();
        }

        static juce::File fileFor (const juce::String& name)
        {
            return folder().getChildFile (juce::File::createLegalFileName (name.trim()) + ".drummedlanes");
        }

        static bool save (const juce::String& name, const LaneLayout& lay)
        {
            juce::DynamicObject::Ptr o = new juce::DynamicObject();
            o->setProperty ("format", "Drummed-Instrumente");
            o->setProperty ("version", 1);
            o->setProperty ("name", name.trim());
            o->setProperty ("shown", lay.shownToString());
            o->setProperty ("laneOrder", lay.laneOrderToString());
            o->setProperty ("groupOrder", lay.orderToString());
            folder().createDirectory();
            return fileFor (name).replaceWithText (juce::JSON::toString (juce::var (o.get())));
        }

        // Vorlage anwenden: eingeblendete Lanes und Reihenfolge (Klapp-Zustand bleibt)
        static bool load (const juce::File& f, LaneLayout& lay)
        {
            const auto v = juce::JSON::parse (f.loadFileAsString());
            if (v.getProperty ("format", {}).toString() != "Drummed-Instrumente")
                return false;
            lay.laneOrderFromString (v.getProperty ("laneOrder", {}).toString());
            lay.fromStrings (v.getProperty ("groupOrder", {}).toString(), lay.collapsedToString());
            lay.shownFromString (v.getProperty ("shown", {}).toString());
            return true;
        }
    };

    class InstrumentPanel : public DialogPanel
    {
    public:
        struct Callbacks
        {
            std::function<LaneLayout*()> layout;                      // Ansicht des Projekts (nullptr: Plugin-Fenster zu)
            std::function<std::set<int>()> lanesWithNotes;            // Lanes, die Noten haben (bleiben eingeblendet)
            std::function<void()> changed;                            // Hauptfenster neu zeichnen
            std::function<juce::String (int)> laneName;
            std::function<juce::String()> profile;                    // Name der geladenen Vorlage
            std::function<void (const juce::String&)> setProfile;
        };

        explicit InstrumentPanel (Callbacks callbacks) : cb (std::move (callbacks))
        {
            // Groesse erst am Ende setzen: resized() positioniert die Knoepfe, die es vorher noch nicht gibt (Absturz in Reaper, fix Build 72)
            styleTitle (title, "INSTRUMENTE");
            styleText (info, 12.0f);
            styleText (status, 12.0f);
            info.setJustificationType (juce::Justification::centredLeft);
            status.setJustificationType (juce::Justification::centredLeft);
            info.setText (de ("Alle Schl\xc3\xa4ge aus dem EZdrummer-3-Mapping. Eingeschaltete Lanes stehen links im Hauptfenster (Standard: alle). "
                              "Gilt f\xc3\xbcr dieses Projekt, als Vorlage f\xc3\xbcr andere Projekte speicherbar. Lanes mit Noten bleiben eingeschaltet."),
                          juce::dontSendNotification);

            lanesView.setViewedComponent (&lanesContent, false);
            lanesView.setScrollBarsShown (true, false);
            presetView.setViewedComponent (&presetContent, false);
            presetView.setScrollBarsShown (true, false);

            for (int g = 0; g < numGroups(); ++g)
            {
                auto* all = groupButtons.add (new DisplayButton ("Alle", colAnsicht));
                auto* none = groupButtons.add (new DisplayButton ("Keine", colAnsicht));
                all->onClick  = [this, g] { setGroup (g, true); };
                none->onClick = [this, g] { setGroup (g, false); };
                all->setTooltip (de ("Alle Lanes dieser Gruppe einschalten"));
                none->setTooltip (de ("Alle Lanes dieser Gruppe ausschalten (Lanes mit Noten bleiben)"));
                lanesContent.addAndMakeVisible (all);
                lanesContent.addAndMakeVisible (none);
            }
            for (int l = 0; l < numLanes(); ++l)
            {
                auto* b = laneButtons.add (new DisplayButton (laneName (l), laneColour (l)));
                b->setClickingTogglesState (true);
                b->onClick = [this, l] { toggleLane (l); };
                lanesContent.addAndMakeVisible (b);
            }
            lanesContent.panel = this;

            bStandard.onClick = [this] { applyShown ([] (int l) { return l < numStandardLanes; }); };
            bAll.onClick      = [this] { applyShown ([] (int) { return true; }); };
            bUsed.onClick     = [this] { applyShown ([] (int) { return false; }); };
            bSave.onClick     = [this] { askSave(); };
            bLoad.onClick     = [this] { loadSelected(); };
            bDelete.onClick   = [this] { askDelete(); };
            bStandard.setTooltip (de ("Die 16 Standard-Lanes (wie bis Build 40) einschalten, alle anderen aus"));
            bAll.setTooltip (de ("Alle 66 Lanes einschalten"));
            bUsed.setTooltip (de ("Nur Lanes mit Noten eingeschaltet lassen"));
            bSave.setTooltip (de ("Aktuelle Auswahl und Reihenfolge als Vorlage speichern (gilt in allen Projekten)"));
            bLoad.setTooltip (de ("Gew\xc3\xa4hlte Vorlage in dieses Projekt laden"));
            bDelete.setTooltip (de ("Gew\xc3\xa4hlte Vorlage l\xc3\xb6schen (mit Nachfrage)"));

            for (auto* c : std::initializer_list<juce::Component*> { &title, &info, &status, &lanesView, &presetView,
                                                                      &bStandard, &bAll, &bUsed, &bSave, &bLoad, &bDelete })
                addAndMakeVisible (c);
            rebuildPresets();
            refresh();
            setSize (980, 680);
        }

        void resized() override
        {
            auto a = getLocalBounds().reduced (18);
            title.setBounds (a.removeFromTop (30));
            a.removeFromTop (4);
            info.setBounds (a.removeFromTop (34));
            a.removeFromTop (6);
            status.setBounds (a.removeFromBottom (18));
            a.removeFromBottom (6);

            auto left = a.removeFromLeft (230);
            a.removeFromLeft (16);
            auto lb = left.removeFromBottom (36 * 3 + 16);
            for (auto* b : { &bLoad, &bSave, &bDelete })
            {
                b->setBounds (lb.removeFromTop (36));
                lb.removeFromTop (8);
            }
            left.removeFromBottom (8);
            presetView.setBounds (left);
            layoutPresets();

            auto bottom = a.removeFromBottom (36);
            const int bw = (bottom.getWidth() - 2 * 8) / 3;
            for (auto* b : { &bStandard, &bAll, &bUsed })
            {
                b->setBounds (bottom.removeFromLeft (bw));
                bottom.removeFromLeft (8);
            }
            a.removeFromBottom (10);
            lanesView.setBounds (a);
            layoutLanes();
        }

    private:
        class LanesContent : public juce::Component
        {
        public:
            InstrumentPanel* panel = nullptr;
            std::vector<std::pair<int, int>> headers;     // Gruppe, y
            void paint (juce::Graphics& g) override
            {
                for (auto& h : headers)
                {
                    const int shown = panel->countShown (h.first), total = countTotal (h.first);
                    drawSection (g, { 4.0f, (float) h.second + 6.0f, (float) getWidth() - 140.0f, 12.0f },
                                 juce::String::fromUTF8 (groupDefs()[(size_t) h.first].name) + "  (" + juce::String (shown) + " / "
                                     + juce::String (total) + ")", groupColour (h.first));
                }
            }
            static int countTotal (int g)
            {
                int c = 0;
                for (auto& l : laneDefs()) c += l.group == g ? 1 : 0;
                return c;
            }
        };

        class PresetContent : public juce::Component
        {
        public:
            void paint (juce::Graphics& g) override
            {
                drawSection (g, { 4.0f, 4.0f, (float) getWidth() - 8.0f, 11.0f }, "Vorlagen", accent);
            }
        };

        juce::String laneName (int l) const
        {
            return cb.laneName ? cb.laneName (l) : juce::String::fromUTF8 (laneDefs()[(size_t) l].name);
        }

        int countShown (int g) const
        {
            auto* lay = cb.layout ? cb.layout() : nullptr;
            return lay != nullptr ? lay->shownInGroup (g) : 0;
        }

        // Lanes je Gruppe in Spalten; Reihenfolge wie im Hauptfenster (Lane-Reihenfolge des Projekts)
        void layoutLanes()
        {
            auto* lay = cb.layout ? cb.layout() : nullptr;
            const int w = lanesView.getWidth() - lanesView.getScrollBarThickness() - 4;
            const int cols = juce::jmax (1, w / 170), gap = 6;
            const int bw = (w - (cols - 1) * gap) / cols, bh = 28;
            lanesContent.headers.clear();
            int y = 0;
            std::vector<int> order;
            if (lay != nullptr) order = lay->order;
            else for (int g = 0; g < numGroups(); ++g) order.push_back (g);
            for (int g : order)
            {
                lanesContent.headers.push_back ({ g, y });
                if (g * 2 + 1 >= groupButtons.size())
                    continue;
                groupButtons[g * 2]->setBounds (w - 128, y + 2, 60, 22);
                groupButtons[g * 2 + 1]->setBounds (w - 62, y + 2, 60, 22);
                y += 30;
                int k = 0;
                std::vector<int> lanes;
                if (lay != nullptr) { for (int l : lay->laneOrder) if (laneDefs()[(size_t) l].group == g) lanes.push_back (l); }
                else                { for (int l = 0; l < numLanes(); ++l) if (laneDefs()[(size_t) l].group == g) lanes.push_back (l); }
                for (int l : lanes)
                {
                    if (auto* b = laneButtons[l])
                        b->setBounds ((k % cols) * (bw + gap), y + (k / cols) * (bh + gap), bw, bh);
                    ++k;
                }
                y += ((k + cols - 1) / cols) * (bh + gap) + 10;
            }
            lanesContent.setSize (juce::jmax (100, w), y);
        }

        void refresh()
        {
            auto* lay = cb.layout ? cb.layout() : nullptr;
            const auto used = cb.lanesWithNotes ? cb.lanesWithNotes() : std::set<int>();
            for (int l = 0; l < numLanes(); ++l)
            {
                auto* b = laneButtons[l];
                b->setToggleState (lay != nullptr && lay->isShown (l), juce::dontSendNotification);
                b->setButtonText (laneName (l));
                const int note = laneDefs()[(size_t) l].note;
                b->setTooltip (laneName (l) + de (" \xc2\xb7 EZD3-Note ") + juce::String (note)
                               + (used.count (l) > 0 ? de (" \xc2\xb7 hat Noten, bleibt eingeschaltet") : juce::String()));
            }
            int shown = 0;
            if (lay != nullptr)
                for (int l = 0; l < numLanes(); ++l) shown += lay->isShown (l) ? 1 : 0;
            const auto prof = cb.profile ? cb.profile() : juce::String();
            status.setText (lay == nullptr ? de ("Plugin-Fenster ist geschlossen: \xc3\x84nderungen nicht m\xc3\xb6glich.")
                                           : juce::String (shown) + " von " + juce::String (numLanes()) + " Lanes eingeschaltet"
                                                 + (prof.isNotEmpty() ? de (" \xc2\xb7 Vorlage \xe2\x80\x9e") + prof + de ("\xe2\x80\x9c") : juce::String()),
                            juce::dontSendNotification);
            lanesContent.repaint();
        }

        // Nach jeder Aenderung: Lanes mit Noten wieder einschalten, Hauptfenster neu zeichnen
        void commit (bool keepProfile = false)
        {
            auto* lay = cb.layout ? cb.layout() : nullptr;
            if (lay == nullptr)
                return;
            const auto used = cb.lanesWithNotes ? cb.lanesWithNotes() : std::set<int>();
            for (int l : used)
                if (l >= 0 && l < (int) lay->shown.size())
                    lay->shown[(size_t) l] = true;
            lay->relayout();
            if (! keepProfile && cb.setProfile)
                cb.setProfile ({});                                     // von Hand geaendert: keine Vorlage mehr
            if (cb.changed)
                cb.changed();
            refresh();
        }

        void toggleLane (int l)
        {
            if (auto* lay = cb.layout ? cb.layout() : nullptr)
            {
                lay->shown[(size_t) l] = laneButtons[l]->getToggleState();
                commit();
            }
        }

        void setGroup (int g, bool on)
        {
            if (auto* lay = cb.layout ? cb.layout() : nullptr)
            {
                for (int l = 0; l < numLanes(); ++l)
                    if (laneDefs()[(size_t) l].group == g)
                        lay->shown[(size_t) l] = on;
                commit();
            }
        }

        void applyShown (std::function<bool (int)> pred)
        {
            if (auto* lay = cb.layout ? cb.layout() : nullptr)
            {
                for (int l = 0; l < numLanes(); ++l)
                    lay->shown[(size_t) l] = pred (l);
                commit();
            }
        }

        // ---------- Vorlagen ----------
        void rebuildPresets()
        {
            for (auto* b : presetButtons)
                presetContent.removeChildComponent (b);
            presetButtons.clear();
            presetFiles = LaneProfiles::list();
            if (selectedPreset >= presetFiles.size())
                selectedPreset = -1;
            const auto prof = cb.profile ? cb.profile() : juce::String();
            for (int i = 0; i < presetFiles.size(); ++i)
            {
                const auto name = LaneProfiles::nameOf (presetFiles[i]);
                auto* b = presetButtons.add (new DisplayButton ((name == prof ? juce::String::fromUTF8 ("\xe2\x97\x8f ") : juce::String()) + name,
                                                                colAnsicht));
                b->setMarked (i == selectedPreset);
                b->onClick = [this, i] { selectedPreset = i; rebuildPresets(); };
                b->setTooltip (de ("Vorlage w\xc3\xa4hlen, dann \xe2\x80\x9eLaden\xe2\x80\x9c"));
                presetContent.addAndMakeVisible (b);
            }
            bLoad.setEnabled (selectedPreset >= 0);
            bDelete.setEnabled (selectedPreset >= 0);
            layoutPresets();
        }

        void layoutPresets()
        {
            const int w = presetView.getWidth() - presetView.getScrollBarThickness() - 2;
            presetContent.setSize (juce::jmax (100, w), 24 + presetButtons.size() * 32);
            for (int i = 0; i < presetButtons.size(); ++i)
                presetButtons[i]->setBounds (2, 22 + i * 32, w - 4, 28);
        }

        void loadSelected()
        {
            auto* lay = cb.layout ? cb.layout() : nullptr;
            if (lay == nullptr || selectedPreset < 0 || selectedPreset >= presetFiles.size())
                return;
            const auto f = presetFiles[selectedPreset];
            if (! LaneProfiles::load (f, *lay))
            {
                juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::WarningIcon)
                                                  .withTitle ("Vorlage").withMessage (de ("Diese Datei ist keine Drummed-Vorlage (.drummedlanes)."))
                                                  .withButton ("OK"), nullptr);
                return;
            }
            if (cb.setProfile)
                cb.setProfile (LaneProfiles::nameOf (f));
            commit (true);
            layoutLanes();
            rebuildPresets();
        }

        void askSave()
        {
            auto* lay = cb.layout ? cb.layout() : nullptr;
            if (lay == nullptr)
                return;
            const auto prof = cb.profile ? cb.profile() : juce::String();
            auto* w = new juce::AlertWindow ("Vorlage speichern",
                                             de ("Name der Vorlage (gleicher Name ersetzt die bestehende Vorlage):"),
                                             juce::MessageBoxIconType::NoIcon, this);
            w->addTextEditor ("name", prof.isNotEmpty() ? prof : juce::String ("Meine Instrumente"));
            w->addButton ("Speichern", 1, juce::KeyPress (juce::KeyPress::returnKey));
            w->addButton ("Abbrechen", 0, juce::KeyPress (juce::KeyPress::escapeKey));
            w->enterModalState (true, juce::ModalCallbackFunction::create (
                [safe = juce::Component::SafePointer<InstrumentPanel> (this), w] (int result)
                {
                    const auto name = w->getTextEditorContents ("name").trim();
                    if (safe == nullptr || result != 1 || name.isEmpty())
                        return;
                    auto* l = safe->cb.layout ? safe->cb.layout() : nullptr;
                    if (l == nullptr || ! LaneProfiles::save (name, *l))
                        return;
                    if (safe->cb.setProfile)
                        safe->cb.setProfile (name);
                    safe->rebuildPresets();
                    safe->refresh();
                }), true);
        }

        void askDelete()
        {
            if (selectedPreset < 0 || selectedPreset >= presetFiles.size())
                return;
            const auto f = presetFiles[selectedPreset];
            const auto name = LaneProfiles::nameOf (f);
            auto opts = juce::MessageBoxOptions()
                            .withIconType (juce::MessageBoxIconType::WarningIcon)
                            .withTitle (de ("Vorlage l\xc3\xb6schen"))
                            .withMessage (de ("Vorlage \xe2\x80\x9e") + name + de ("\xe2\x80\x9c l\xc3\xb6schen? Projekte behalten ihre Auswahl."))
                            .withButton (de ("L\xc3\xb6schen"))
                            .withButton ("Abbrechen")
                            .withAssociatedComponent (this);
            juce::AlertWindow::showAsync (opts, [safe = juce::Component::SafePointer<InstrumentPanel> (this), f] (int result)
            {
                if (safe == nullptr || result != 1)
                    return;
                f.deleteFile();
                safe->selectedPreset = -1;
                safe->rebuildPresets();
            });
        }

        Callbacks cb;
        juce::Label title, info, status;
        juce::Viewport lanesView, presetView;
        LanesContent lanesContent;
        PresetContent presetContent;
        juce::OwnedArray<DisplayButton> laneButtons, groupButtons, presetButtons;
        juce::Array<juce::File> presetFiles;
        int selectedPreset = -1;

        DisplayButton bStandard { "Standard (16)", colAnsicht }, bAll { "Alle einschalten", colAnsicht }, bUsed { "Nur belegte", colAnsicht };
        DisplayButton bLoad { "Laden", colAnsicht }, bSave { "Als Vorlage speichern", colAusgabe }, bDelete { de ("L\xc3\xb6schen"), colPinsel };
    };

    inline void openInstrumentWindow (InstrumentPanel::Callbacks cb)
    {
        static juce::Component::SafePointer<juce::DialogWindow> window;
        if (window != nullptr)
        {
            window->exitModalState (0);
            delete window.getComponent();
        }
        window = nullptr;
        openDialog (window, new InstrumentPanel (std::move (cb)), "Instrumente", false);
    }
}
