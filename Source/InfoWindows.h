// Drummed v0.0.14.0 · Build 96 · 2027-01-01 · Pre-Alpha
// Fenster nach Regelwerk (Vorbild StageMate / RoutedMidi):
//  - Tipps (Hinweis "Dieses Tool wurde mit Claude (KI) erstellt", Kategorien auf-/zuklappbar)
//  - Changelog im Programm (Typen neu / besser / fix / intern)
//  - Support & Social Media (Instagram, TikTok housi_666, Rechtstexte)
//  - Rechtstexte (Nutzungsbedingungen, Datenschutz, Lizenzen)
// Die Inhalte stehen in Tipps.txt, ChangelogProgramm.txt und Rechtstexte.txt (Projektordner, UTF-8) und werden eingebettet.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>
#include "Dialogs.h"
#include "Umlaut.h"

namespace Drummed
{
    // Aufklappbare Liste: Kategorien mit Eintraegen (optional Typ-Abzeichen, Titel, Text)
    class ExpandList : public juce::Component
    {
    public:
        struct Entry    { juce::String badge, title, text; };
        struct Category { juce::String title; std::vector<Entry> entries; bool open = false; };

        std::vector<Category> cats;

        void setAllOpen (bool shouldBeOpen)
        {
            for (auto& c : cats)
                c.open = shouldBeOpen;
            relayout();
        }

        // Berechnet die Zeilen fuer die Breite und liefert die noetige Hoehe
        int layoutFor (int width)
        {
            rows.clear();
            const float textW = textWidth (width);
            int y = 4;
            for (int ci = 0; ci < (int) cats.size(); ++ci)
            {
                rows.push_back ({ y, 36, ci, -1, 0 });
                y += 40;
                if (! cats[(size_t) ci].open)
                    continue;

                for (int ei = 0; ei < (int) cats[(size_t) ci].entries.size(); ++ei)
                {
                    const auto& e = cats[(size_t) ci].entries[(size_t) ei];
                    const int textH = (int) std::ceil (makeLayout (e.text, textW).getHeight());
                    const int h = (e.title.isNotEmpty() ? 10 + 20 : 8) + textH + 10;
                    rows.push_back ({ y, h, ci, ei, textH });
                    y += h;
                }
                y += 6;
            }
            return y + 4;
        }

        void paint (juce::Graphics& g) override
        {
            const float textW = textWidth (getWidth());
            for (const auto& r : rows)
            {
                const auto& cat = cats[(size_t) r.cat];
                if (r.entry < 0)
                {
                    auto b = juce::Rectangle<float> (8.0f, (float) r.y, (float) getWidth() - 16.0f, (float) r.h);
                    g.setColour (juce::Colour (0xff1a2233));
                    g.fillRoundedRectangle (b, 8.0f);
                    g.setColour (juce::Colour (0x14ffffff));
                    g.drawRoundedRectangle (b, 8.0f, 1.0f);
                    if (pressedCat == r.cat)                       // Klick-Rueckmeldung wie bei den Knoepfen
                    {
                        g.setColour (accent.withAlpha (0.8f));
                        g.drawRoundedRectangle (b, 8.0f, 1.5f);
                    }

                    juce::Path arrow;                              // Pfeil: rechts = zu, unten = auf
                    const float ax = b.getX() + 16.0f, ay = b.getCentreY();
                    if (cat.open)
                        arrow.addTriangle (ax - 5.0f, ay - 3.0f, ax + 5.0f, ay - 3.0f, ax, ay + 4.0f);
                    else
                        arrow.addTriangle (ax - 3.0f, ay - 5.0f, ax - 3.0f, ay + 5.0f, ax + 4.0f, ay);
                    g.setColour (accent);
                    g.fillPath (arrow);

                    g.setColour (textCol);
                    g.setFont (interFont (14.0f, true));
                    g.drawText (cat.title, b.withTrimmedLeft (34.0f), juce::Justification::centredLeft);

                    g.setColour (dimCol);
                    g.setFont (interFont (12.0f));
                    g.drawText ("(" + juce::String ((int) cat.entries.size()) + ")", b.withTrimmedRight (14.0f), juce::Justification::centredRight);
                }
                else
                {
                    const auto& e = cat.entries[(size_t) r.entry];
                    const float x = 24.0f, tx = x + 66.0f;
                    float ty = (float) r.y + 8.0f;

                    if (e.badge.isNotEmpty())
                    {
                        const auto bc = badgeColour (e.badge);
                        auto pill = juce::Rectangle<float> (x, (float) r.y + 9.0f, 56.0f, 18.0f);
                        g.setColour (bc.withAlpha (0.22f));
                        g.fillRoundedRectangle (pill, 9.0f);
                        g.setColour (bc);
                        g.drawRoundedRectangle (pill, 9.0f, 1.0f);
                        g.setFont (interFont (11.0f, true));
                        g.drawText (upperDe (e.badge), pill, juce::Justification::centred);
                    }
                    else
                    {
                        g.setColour (accent);                        // Symbol: Punkt in Akzentfarbe mit hellem Kern
                        g.fillEllipse (x, (float) r.y + 15.0f, 10.0f, 10.0f);
                        g.setColour (juce::Colour (0xffffe0b8));
                        g.fillEllipse (x + 3.0f, (float) r.y + 18.0f, 4.0f, 4.0f);
                    }

                    const float left = e.badge.isNotEmpty() ? tx : x + 22.0f;
                    if (e.title.isNotEmpty())
                    {
                        g.setColour (textCol);
                        g.setFont (interFont (13.0f, true));
                        g.drawText (e.title, juce::Rectangle<float> (left, (float) r.y + 10.0f, textW, 20.0f), juce::Justification::centredLeft);
                        ty = (float) r.y + 32.0f;
                    }
                    makeLayout (e.text, textW).draw (g, juce::Rectangle<float> (left, ty, textW, (float) r.textH + 4.0f));
                }
            }
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            for (const auto& r : rows)
                if (r.entry < 0 && e.y >= r.y && e.y < r.y + r.h)
                {
                    pressedCat = r.cat;
                    repaint();
                    return;
                }
        }

        // Auf- und Zuklappen beim Loslassen, bis dahin zeigt der Rand die Rueckmeldung
        void mouseUp (const juce::MouseEvent& e) override
        {
            const int cat = pressedCat;
            pressedCat = -1;
            for (const auto& r : rows)
                if (r.entry < 0 && r.cat == cat && e.y >= r.y && e.y < r.y + r.h)
                {
                    cats[(size_t) r.cat].open = ! cats[(size_t) r.cat].open;
                    relayout();
                    return;
                }
            repaint();
        }

    private:
        struct Row { int y, h, cat, entry, textH; };

        float textWidth (int width) const
        {
            bool anyBadge = false;
            for (const auto& c : cats)
                for (const auto& e : c.entries)
                    anyBadge = anyBadge || e.badge.isNotEmpty();
            return (float) juce::jmax (80, width - (anyBadge ? 90 : 46) - 16);
        }

        static juce::Colour badgeColour (const juce::String& type)
        {
            if (type.equalsIgnoreCase ("neu"))    return colTransport.brighter (0.3f);
            if (type.equalsIgnoreCase ("besser")) return colAnsicht.brighter (0.4f);
            if (type.equalsIgnoreCase ("fix"))    return juce::Colour (0xffff4a4a);
            return mutedCol.brighter (0.4f);                        // intern
        }

        static juce::TextLayout makeLayout (const juce::String& text, float width)
        {
            juce::AttributedString as;
            as.setJustification (juce::Justification::topLeft);
            as.append (text, juce::Font (interFont (13.0f)), juce::Colour (0xffc9ced8));
            juce::TextLayout tl;
            tl.createLayout (as, width);
            return tl;
        }

        void relayout()
        {
            setSize (getWidth(), layoutFor (getWidth()));
            repaint();
        }

        std::vector<Row> rows;
        int pressedCat = -1;
    };

    // Fenster mit Titel, Untertitel, Knopfzeile und aufklappbarer Liste (Tipps und Changelog)
    class ListPanel : public DialogPanel
    {
    public:
        ListPanel (const juce::String& titleText, const juce::String& noteText)
        {
            styleTitle (title, titleText);
            styleText (note, 12.0f);
            note.setText (noteText, juce::dontSendNotification);

            expandAll.setTooltip (de ("Zeigt alle Eintr\xc3\xa4ge mit Text"));
            collapseAll.setTooltip (de ("Zeigt nur die \xc3\x9c" "berschriften"));
            expandAll.onClick   = [this] { list.setAllOpen (true);  fitList(); };
            collapseAll.onClick = [this] { list.setAllOpen (false); fitList(); };

            for (auto* c : std::initializer_list<juce::Component*> { &title, &note, &expandAll, &collapseAll, &viewport })
                addAndMakeVisible (c);
            viewport.setViewedComponent (&list, false);
            viewport.setScrollBarsShown (true, false);
        }

        void resized() override
        {
            auto area = getLocalBounds().reduced (16);
            area.removeFromTop (4);
            title.setBounds (area.removeFromTop (30));
            note.setBounds (area.removeFromTop (20));
            area.removeFromTop (8);
            auto row = area.removeFromTop (36);
            layoutButtons (row);
            area.removeFromTop (10);
            viewport.setBounds (area);
            fitList();
        }

    protected:
        virtual void layoutButtons (juce::Rectangle<int> row)
        {
            expandAll.setBounds (row.removeFromLeft (160));
            row.removeFromLeft (8);
            collapseAll.setBounds (row.removeFromLeft (160));
        }

        void fitList()
        {
            const int w = juce::jmax (100, viewport.getWidth() - viewport.getScrollBarThickness());
            list.setSize (w, list.layoutFor (w));
            list.repaint();
        }

        juce::Label title, note;
        DisplayButton expandAll { "Alle aufklappen", colAnsicht }, collapseAll { "Alle zuklappen", colHuman };
        juce::Viewport viewport;
        ExpandList list;
    };

    // ---------- Tipps ----------
    class TipsPanel : public ListPanel
    {
    public:
        TipsPanel() : ListPanel ("Tipps", "Dieses Tool wurde mit Claude (KI) erstellt")
        {
            title.setFont (interFont (22.0f, true));
            tutorial.setEnabled (false);                       // erst ab der Prerelease-Phase
            tutorial.setTooltip (de ("Verf\xc3\xbcgbar ab der Prerelease-Phase"));
            addAndMakeVisible (tutorial);

            bool first = true;
            for (const auto& s : parseTextResource (BinaryData::Tipps_txt, BinaryData::Tipps_txtSize))
            {
                ExpandList::Category c;
                c.title = s.title;
                c.open = first;                                // erste Kategorie ("Diese Seite") aufgeklappt
                first = false;
                for (const auto& i : s.items)
                    c.entries.push_back ({ {}, i.title, i.text });
                list.cats.push_back (c);
            }
            setSize (580, 640);
        }

    protected:
        void layoutButtons (juce::Rectangle<int> row) override
        {
            tutorial.setBounds (row.removeFromLeft (120));
            row.removeFromLeft (8);
            ListPanel::layoutButtons (row);
        }

    private:
        DisplayButton tutorial { "Tutorial", colPinsel };
    };

    inline void openTipsWindow()
    {
        static juce::Component::SafePointer<juce::DialogWindow> window;
        openDialog (window, new TipsPanel(), "Tipps", true);
    }

    // ---------- Changelog im Programm ----------
    class ChangelogPanel : public ListPanel
    {
    public:
        ChangelogPanel() : ListPanel ("CHANGELOG", de ("Neueste Version zuerst \xc2\xb7 neu / besser / fix / intern"))
        {
            bool first = true;
            for (const auto& s : parseTextResource (BinaryData::ChangelogProgramm_txt, BinaryData::ChangelogProgramm_txtSize))
            {
                ExpandList::Category c;
                c.title = s.title;
                c.open = first;                                // neueste Version aufgeklappt
                first = false;

                // Jede Zeile "typ: text" ist ein Eintrag
                for (auto line : juce::StringArray::fromLines (s.body.replace ("\n\n", "\n")))
                {
                    line = line.trim();
                    if (line.isEmpty())
                        continue;
                    const auto type = line.upToFirstOccurrenceOf (":", false, false).trim();
                    const bool known = type.equalsIgnoreCase ("neu") || type.equalsIgnoreCase ("besser")
                                    || type.equalsIgnoreCase ("fix") || type.equalsIgnoreCase ("intern");
                    c.entries.push_back ({ known ? type.toLowerCase() : juce::String ("intern"), {},
                                           known ? line.fromFirstOccurrenceOf (":", false, false).trim() : line });
                }
                list.cats.push_back (c);
            }
            setSize (560, 560);
        }
    };

    inline void openChangelogWindow()
    {
        static juce::Component::SafePointer<juce::DialogWindow> window;
        openDialog (window, new ChangelogPanel(), "Changelog", true);
    }

    // ---------- Rechtstexte ----------
    class LegalPanel : public DialogPanel
    {
    public:
        explicit LegalPanel (int startTab)
        {
            setSize (600, 560);
            styleTitle (title, "RECHTSTEXTE");
            sections = parseTextResource (BinaryData::Rechtstexte_txt, BinaryData::Rechtstexte_txtSize);

            text.setMultiLine (true, true);
            text.setReadOnly (true);
            text.setScrollbarsShown (true);
            text.setCaretVisible (false);
            text.setFont (interFont (13.0f));
            text.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0b0e18));
            text.setColour (juce::TextEditor::textColourId, juce::Colour (0xffc9ced8));
            text.setColour (juce::TextEditor::outlineColourId, juce::Colour (0x20ffffff));
            text.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colour (0x20ffffff));

            addAndMakeVisible (title);
            addAndMakeVisible (text);
            for (int i = 0; i < (int) sections.size(); ++i)
            {
                auto* b = tabs.add (new DisplayButton (sections[(size_t) i].title, colInfo));
                b->setClickingTogglesState (true);
                b->setRadioGroupId (7);
                // JUCE loest beim Wechsel auch den Klick des Reiters aus, der gerade ausgeht: diesen ignorieren, sonst
                // schaltet er sich wieder ein und zwei Reiter sind markiert (Build 94)
                b->setTooltip ("Diesen Rechtstext anzeigen");
                b->onClick = [this, i, b] { if (b->getToggleState()) show (i); };
                addAndMakeVisible (b);
            }
            show (juce::jlimit (0, juce::jmax (0, (int) sections.size() - 1), startTab));
        }

        void resized() override
        {
            auto a = getLocalBounds().reduced (20);
            title.setBounds (a.removeFromTop (30));
            a.removeFromTop (8);
            auto row = a.removeFromTop (36);
            const int n = juce::jmax (1, tabs.size());
            const int w = (row.getWidth() - (n - 1) * 8) / n;
            for (auto* b : tabs)
            {
                b->setBounds (row.removeFromLeft (w));
                row.removeFromLeft (8);
            }
            a.removeFromTop (12);
            text.setBounds (a);
        }

    private:
        void show (int i)
        {
            if (i < 0 || i >= (int) sections.size())
                return;
            if (auto* b = tabs[i])
                b->setToggleState (true, juce::dontSendNotification);

            juce::String body = sections[(size_t) i].body;
            for (const auto& item : sections[(size_t) i].items)
                body << (body.isEmpty() ? "" : "\n\n") << upperDe (item.title) << "\n" << item.text;
            text.setText (body, false);
            text.moveCaretToTop (false);
        }

        juce::Label title;
        juce::TextEditor text;
        juce::OwnedArray<DisplayButton> tabs;
        std::vector<TextSection> sections;
    };

    // startTab: 0 = Nutzungsbedingungen, 1 = Datenschutz, 2 = Lizenzen (Reihenfolge wie in Rechtstexte.txt)
    inline void openLegalWindow (int startTab = 0)
    {
        static juce::Component::SafePointer<juce::DialogWindow> window;
        if (window != nullptr)
            window->exitModalState (0);                            // neu oeffnen, damit der gewuenschte Teil gezeigt wird
        window = nullptr;
        openDialog (window, new LegalPanel (startTab), "Rechtstexte", true);
    }

    // ---------- Support & Social Media ----------
    class SupportPanel : public DialogPanel
    {
    public:
        SupportPanel()
        {
            setSize (440, 380);
            styleTitle (title, "SUPPORT & SOCIAL MEDIA");
            text.setText (de ("Fragen, Probleme oder Ideen zu Drummed? Schreib mir \xc3\xbc" "ber einen dieser Kan\xc3\xa4le - "
                              "das ist gleichzeitig der Support-Kontakt."),
                          juce::dontSendNotification);
            styleText (text, 14.0f);
            text.setColour (juce::Label::textColourId, juce::Colour (0xffb9bfcc));

            instagram.onClick = [] { juce::URL ("https://www.instagram.com/housi_666/").launchInDefaultBrowser(); };
            tiktok.onClick    = [] { juce::URL ("https://www.tiktok.com/@housi_666").launchInDefaultBrowser(); };
            instagram.setTooltip (de ("\xc3\x96" "ffnet das Profil im Browser"));
            tiktok.setTooltip (de ("\xc3\x96" "ffnet das Profil im Browser"));
            terms.setTooltip (de ("\xc3\x96" "ffnet die Rechtstexte bei den Nutzungsbedingungen"));
            privacy.setTooltip (de ("\xc3\x96" "ffnet die Rechtstexte beim Datenschutz"));
            terms.onClick     = [] { openLegalWindow (0); };
            privacy.onClick   = [] { openLegalWindow (1); };

            for (auto* c : std::initializer_list<juce::Component*> { &title, &text, &instagram, &tiktok, &terms, &privacy })
                addAndMakeVisible (c);
        }

        void resized() override
        {
            auto a = getLocalBounds().reduced (20);
            title.setBounds (a.removeFromTop (32));
            a.removeFromTop (8);
            text.setBounds (a.removeFromTop (60));
            a.removeFromTop (8);
            instagram.setBounds (a.removeFromTop (42));
            a.removeFromTop (10);
            tiktok.setBounds (a.removeFromTop (42));
            a.removeFromTop (22);
            auto row = a.removeFromTop (38);
            terms.setBounds (row.removeFromLeft ((row.getWidth() - 8) / 2));
            row.removeFromLeft (8);
            privacy.setBounds (row);
        }

    private:
        juce::Label title, text;
        DisplayButton instagram { "Instagram: housi_666", colPinsel };
        DisplayButton tiktok    { "TikTok: housi_666", colAnsicht };
        DisplayButton terms     { "Nutzungsbedingungen", colInfo };
        DisplayButton privacy   { "Datenschutz", colInfo };
    };

    inline void openSupportWindow()
    {
        static juce::Component::SafePointer<juce::DialogWindow> window;
        openDialog (window, new SupportPanel(), "Support & Social Media", false);
    }
}
