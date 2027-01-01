// Drummed v0.0.15.0 · Build 97 · 2027-01-01 · Pre-Alpha
// Fenster "Mappings": mitgelieferte Mappings ansehen und exportieren, eigene neu erstellen, kopieren, umbenennen,
// bearbeiten (Hauptnote je Lane), loeschen, importieren und exportieren (.drummedmap). Eigene gelten in allen Projekten
// (%APPDATA%\Drummed\Mappings), Aenderungen werden sofort gespeichert.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include "Dialogs.h"
#include "DrumModel.h"
#include "Umlaut.h"

namespace Drummed
{
    // Notenfeld: zeigt "36  Kick"; Klick oeffnet die Liste der Instrumente, Ziehen aendert in Einzelschritten (kein Mausrad seit Build 55)
    class NoteField : public juce::Component
    {
    public:
        std::function<void (int)> onChange;     // neue Note (-1 = Aus)
        std::function<void()> onClick;          // Klick ohne Ziehen: Liste oeffnen (seit Build 45, statt -/+)
        std::function<juce::String (int)> labelFor;

        void setNote (int n, bool editable, int keptNote = -1)
        {
            note = n;
            kept = keptNote;
            canEdit = editable;
            setMouseCursor (editable ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
            repaint();
        }

        void mouseUp (const juce::MouseEvent& e) override
        {
            if (canEdit && ! dragged && e.mouseWasClicked() && onClick)
                onClick();
        }

        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat().reduced (1.0f);
            g.setColour (juce::Colour (0xff0b1018));
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (canEdit ? juce::Colour (0x50ffffff) : juce::Colour (0x22ffffff));
            g.drawRoundedRectangle (r, 4.0f, 1.0f);
            g.setFont (interFont (13.0f));
            g.setColour (note < 0 ? mutedCol : textCol);
            // Aus: hinterlegte Note bleibt sichtbar (Build 56)
            const auto text = note >= 0 ? juce::String (note) + "   " + (labelFor ? labelFor (note) : juce::String())
                            : kept >= 0 ? "Aus   (" + juce::String (kept) + "   " + (labelFor ? labelFor (kept) : juce::String()) + ")"
                                        : juce::String ("-   Aus");
            g.drawText (text, r.reduced (8.0f, 0.0f), juce::Justification::centredLeft, true);
        }

        // Kein Mausrad mehr (Wunsch Housi 06.12.2026: verstellt sich beim Scrollen aus Versehen).
        // Ohne eigenes mouseWheelMove reicht JUCE das Rad an die Liste weiter, sie scrollt.

        void mouseDown (const juce::MouseEvent& e) override { dragStart = e.position.y; dragNote = note >= 0 ? note : kept; dragged = false; }

        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (! canEdit)
                return;
            const int d = (int) ((dragStart - e.position.y) / 6.0f);
            const int n = juce::jlimit (0, 127, (dragNote < 0 ? 36 : dragNote) + d);
            if (n != note && onChange)
            {
                dragged = true;
                onChange (n);
            }
        }

        void step (int d)
        {
            if (! onChange)
                return;
            onChange (note < 0 ? (d > 0 ? 36 : 35) : juce::jlimit (0, 127, note + d));
        }

    private:
        int note = -1, dragNote = -1, kept = -1;
        float dragStart = 0.0f;
        bool canEdit = false, dragged = false;
    };

    // Lane-Name in einer Zeile: Klick oeffnet die Liste der Instrumente (wie Klick auf die Note)
    class ClickLabel : public juce::Label
    {
    public:
        std::function<void()> onClick;
        void setClickable (bool c) { clickable = c; setMouseCursor (c ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (clickable && e.mouseWasClicked() && onClick)
                onClick();
        }
    private:
        bool clickable = false;
    };

    // Liste der Instrumente eines Mappings als Tafel ueber dem Fenster (Carbon-Stil wie ButtonPopup, aber mit Bildlauf,
    // weil EZD3 128 Noten hat). Abschnitte nach Gruppe, die Gruppe der Lane zuerst. Klick waehlt, Klick daneben oder Esc schliesst.
    class NoteListPopup : public juce::Component
    {
    public:
        struct Item { juce::String text; int note; juce::String section; bool marked; };

        NoteListPopup (const juce::String& titleText, std::vector<Item> list, juce::Rectangle<int> area, std::function<void (int)> pick)
            : title (titleText), items (std::move (list)), onPick (std::move (pick))
        {
            setWantsKeyboardFocus (true);
            const int cols = 2, bw = 200, bh = 26, gap = 6, sectionH = 20;
            int y = 0, col = 0;
            juce::String current;
            int markedY = -1;
            for (size_t i = 0; i < items.size(); ++i)
            {
                if (i == 0 || items[i].section != current)
                {
                    if (col != 0) { y += bh + gap; col = 0; }
                    current = items[i].section;
                    if (current.isNotEmpty()) { content.sections.push_back ({ current, y }); y += sectionH; }
                }
                auto* b = buttons.add (new DisplayButton (items[i].text, items[i].note < 0 ? colInfo : colZiel));
                b->setMarked (items[i].marked);
                b->setTooltip (items[i].text + (items[i].note < 0 ? de (": dieses Instrument gibt keine Note aus") : de (": als Note dieser Lane w\xc3\xa4hlen")));
                b->setFontScale (0.85f);
                b->setBounds (col * (bw + gap), y, bw, bh);
                if (items[i].marked && markedY < 0)
                    markedY = y;
                const int n = items[i].note;
                b->onClick = [this, n]
                {
                    auto cb = onPick;
                    dismiss();
                    if (cb) cb (n);
                };
                content.addAndMakeVisible (b);
                if (++col == cols) { col = 0; y += bh + gap; }
            }
            if (col != 0)
                y += bh + gap;
            content.setSize (cols * bw + (cols - 1) * gap, juce::jmax (10, y - gap));

            const int pad = 12, titleH = 30;
            const int w = content.getWidth() + 2 * pad + 12;
            const int h = juce::jmin (area.getHeight() - 20, content.getHeight() + titleH + 2 * pad);
            card = juce::Rectangle<int> (w, h).withCentre (area.getCentre());
            view.setViewedComponent (&content, false);
            view.setScrollBarsShown (true, false);
            view.setBounds (card.getX() + pad, card.getY() + titleH + 4, w - 2 * pad, h - titleH - pad - 4);
            addAndMakeVisible (view);
            if (markedY > 0)
                view.setViewPosition (0, juce::jmax (0, markedY - view.getHeight() / 3));
        }

        std::function<void()> onDismiss;

        void paint (juce::Graphics& g) override
        {
            g.fillAll (juce::Colour (0x60000000));
            const auto p = card.toFloat();
            g.setColour (juce::Colour (0x80000000));
            g.fillRoundedRectangle (p.translated (0.0f, 4.0f).expanded (2.0f), 12.0f);
            juce::ColourGradient grad (juce::Colour (0xff162034), 0.0f, p.getY(), juce::Colour (0xff0c111b), 0.0f, p.getBottom(), false);
            g.setGradientFill (grad);
            g.fillRoundedRectangle (p, 10.0f);
            {
                juce::Graphics::ScopedSaveState s (g);
                juce::Path clip;
                clip.addRoundedRectangle (p, 10.0f);
                g.reduceClipRegion (clip);
                g.setColour (accent);
                g.fillRect (p.getX(), p.getY(), p.getWidth(), 3.0f);
            }
            g.setColour (juce::Colour (0x30ffffff));
            g.drawRoundedRectangle (p, 10.0f, 1.0f);
            g.setColour (textCol);
            g.setFont (displayFont (14.0f));
            g.drawText (upperDe (title), juce::Rectangle<float> (p.getX() + 12.0f, p.getY() + 10.0f, p.getWidth() - 24.0f, 18.0f),
                        juce::Justification::centredLeft, true);
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            if (! card.contains (e.getPosition()))
                dismiss();
        }

        bool keyPressed (const juce::KeyPress& k) override
        {
            if (k == juce::KeyPress::escapeKey) { dismiss(); return true; }
            return false;
        }

    private:
        struct Content : public juce::Component
        {
            struct Section { juce::String text; int y; };
            std::vector<Section> sections;
            void paint (juce::Graphics& g) override
            {
                for (auto& s : sections)
                    drawSection (g, { 2.0f, (float) s.y + 4.0f, (float) getWidth() - 4.0f, 11.0f }, s.text, accent);
            }
        };

        void dismiss()
        {
            setVisible (false);
            auto cb = onDismiss;
            juce::MessageManager::callAsync ([cb] { if (cb) cb(); });
        }

        juce::String title;
        std::vector<Item> items;
        std::function<void (int)> onPick;
        juce::Rectangle<int> card;
        juce::Viewport view;
        Content content;
        juce::OwnedArray<DisplayButton> buttons;
    };

    class MappingPanel : public DialogPanel, private juce::ChangeListener, private juce::Timer
    {
    public:
        MappingPanel (std::function<int()> currentTarget, std::function<void (int)> useTarget, std::function<void (int)> preview)
            : getCurrent (std::move (currentTarget)), use (std::move (useTarget)), hear (std::move (preview))
        {
            setSize (900, 640);
            styleTitle (title, "MAPPINGS");
            styleText (info, 12.0f);
            styleText (hint, 12.0f);
            info.setJustificationType (juce::Justification::centredLeft);
            hint.setJustificationType (juce::Justification::centredLeft);

            nameEdit.setFont (interFont (15.0f));
            nameEdit.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0b1018));
            nameEdit.setColour (juce::TextEditor::textColourId, textCol);
            nameEdit.setColour (juce::TextEditor::outlineColourId, juce::Colour (0x50ffffff));
            nameEdit.setColour (juce::TextEditor::focusedOutlineColourId, accent);
            nameEdit.onReturnKey = [this] { commitName(); };
            nameEdit.onFocusLost = [this] { commitName(); };

            listView.setViewedComponent (&listContent, false);
            listView.setScrollBarsShown (true, false);
            rowsView.setViewedComponent (&rowsContent, false);          // 66 Lanes (seit Build 41): mit Bildlauf
            rowsView.setScrollBarsShown (true, false);

            for (int l : defaultLaneOrder())                             // logisch sortiert wie im Hauptfenster (Build 43)
            {
                auto* row = rows.add (new Row());
                row->lane = l;
                row->name.setText (juce::String::fromUTF8 (laneDefs()[(size_t) l].name), juce::dontSendNotification);
                row->name.setFont (interFont (13.0f));
                row->name.setColour (juce::Label::textColourId, laneColour (l));
                row->field.labelFor = [this] (int n) { return labelFor (n); };
                row->field.onChange = [this, l] (int n) { setNote (l, n); };
                row->field.onClick = [this, l] { showNoteList (l); };
                row->name.onClick  = [this, l] { showNoteList (l); };
                row->off.setTooltip (de ("Schaltet diese Lane im Mapping aus oder wieder ein. Die Note bleibt gespeichert."));
                row->play.setTooltip (de ("Spielt die Note dieser Lane. Den Ton macht das Drum-Plugin nach Drummed."));
                row->off.onClick   = [this, l]                        // Aus/An: Note bleibt hinterlegt (Wunsch Housi 06.12.2026)
                {
                    if (! targetCustom (selected))
                        return;
                    MappingRegistry::get().toggleLane (selected, l);
                    const int n = MappingRegistry::get().noteOf (selected, l);
                    if (n >= 0 && hear)
                        hear (n);
                    refresh();
                };
                row->play.onClick  = [this, l]
                {
                    const int n = MappingRegistry::get().noteOf (selected, l);
                    if (n >= 0 && hear)
                        hear (n);
                };
                for (auto* c : std::initializer_list<juce::Component*> { &row->name, &row->field, &row->off, &row->play })
                    rowsContent.addAndMakeVisible (c);
            }

            bNew.onClick    = [this] { select (MappingRegistry::get().createCustom (uniqueName ("Eigenes Mapping"), -1)); };
            bCopy.onClick   = [this] { select (MappingRegistry::get().createCustom (uniqueName (targetName (selected) + " Kopie"), selected)); };
            bDelete.onClick = [this] { askDelete(); };
            bImport.onClick = [this] { importFile(); };
            bExport.onClick = [this] { exportFile(); };
            bUse.onClick    = [this] { if (use) use (selected); rebuildList(); refresh(); };

            for (auto* c : std::initializer_list<juce::Component*> { &title, &listView, &rowsView, &nameEdit, &info, &hint,
                                                                      &bNew, &bCopy, &bDelete, &bImport, &bExport, &bUse })
                addAndMakeVisible (c);

            setTips();
            selected = getCurrent ? getCurrent() : 0;
            MappingRegistry::get().addChangeListener (this);
            seenTarget = getCurrent ? getCurrent() : -1;
            startTimerHz (4);
            rebuildList();
            refresh();
        }

        ~MappingPanel() override { MappingRegistry::get().removeChangeListener (this); }

        void resized() override
        {
            auto a = getLocalBounds().reduced (18);
            title.setBounds (a.removeFromTop (30));
            a.removeFromTop (6);

            auto bottom = a.removeFromBottom (36);
            const int bw = (bottom.getWidth() - 5 * 8) / 6;
            for (auto* b : { &bNew, &bCopy, &bDelete, &bImport, &bExport, &bUse })
            {
                b->setBounds (bottom.removeFromLeft (bw));
                bottom.removeFromLeft (8);
            }
            a.removeFromBottom (10);

            listView.setBounds (a.removeFromLeft (250));
            layoutList();
            a.removeFromLeft (16);

            nameEdit.setBounds (a.removeFromTop (30));
            a.removeFromTop (4);
            info.setBounds (a.removeFromTop (18));
            hint.setBounds (a.removeFromTop (18));
            a.removeFromTop (6);

            rowsView.setBounds (a);
            const int rowH = 28;
            rowsContent.setSize (a.getWidth() - rowsView.getScrollBarThickness() - 4, rows.size() * rowH);
            auto inner = rowsContent.getLocalBounds();
            for (auto* r : rows)
            {
                auto row = inner.removeFromTop (rowH).reduced (0, 2);
                r->name.setBounds (row.removeFromLeft (110));
                r->play.setBounds (row.removeFromRight (44));
                row.removeFromRight (6);
                r->off.setBounds (row.removeFromRight (50));
                row.removeFromRight (6);
                r->field.setBounds (row);
            }
        }

        void paint (juce::Graphics& g) override
        {
            DialogPanel::paint (g);
            // Abschnitts-Titel in der Liste zeichnet die Liste selbst
        }

    private:
        struct Row
        {
            int lane = 0;
            ClickLabel name;
            NoteField field;
            DisplayButton off { "Aus", colInfo }, play { "Spielen", colTransport };
        };

        // Liste links: Abschnitte Eigene, Gepr. und Ungepr., je Mapping ein Knopf
        class ListContent : public juce::Component
        {
        public:
            struct Section { juce::String text; int y; };
            std::vector<Section> sections;
            void paint (juce::Graphics& g) override
            {
                for (auto& s : sections)
                    drawSection (g, { 4.0f, (float) s.y + 4.0f, (float) getWidth() - 8.0f, 11.0f }, s.text, accent);
            }
        };

        void rebuildList()
        {
            for (auto* b : listButtons)
                listContent.removeChildComponent (b);
            listButtons.clear();
            listIndex.clear();
            listContent.sections.clear();

            const int cur = getCurrent ? getCurrent() : -1;
            const char* titles[] = { "Eigene", "Mitgeliefert, gepr\xc3\xbc" "ft", "Mitgeliefert, ungepr\xc3\xbc" "ft" };
            const int order[] = { kindCustom, kindVerified, kindUnverified };
            int y = 0;
            for (int k = 0; k < 3; ++k)
            {
                listContent.sections.push_back ({ de (titles[k]), y });
                y += 20;
                bool any = false;
                for (int t = 0; t < numTargets(); ++t)
                {
                    const auto& d = targetDef (t);
                    if (d.hidden || d.kind != order[k])
                        continue;
                    const auto full = d.name;
                    auto* b = listButtons.add (new DisplayButton ((t == cur ? juce::String::fromUTF8 ("\xe2\x97\x8f ") : juce::String())
                                                                  + (full.contains (" (") ? full.upToFirstOccurrenceOf (" (", false, false) : full),
                                                                  d.kind == kindCustom ? colAusgabe : colZiel));
                    b->setMarked (t == selected);
                    b->setTooltip (full + de (": anzeigen und bearbeiten. Der Punkt zeigt das Ziel-Mapping dieser Spur."));
                    b->onClick = [this, t] { select (t); };
                    listIndex.push_back ({ t, y });
                    listContent.addAndMakeVisible (b);
                    y += 30;
                    any = true;
                }
                if (! any)
                {
                    listIndex.push_back ({ -1, y });
                    y += 6;
                }
                y += 6;
            }
            listHeight = y;
            layoutList();
        }

        void layoutList()
        {
            const int w = listView.getWidth() - listView.getScrollBarThickness() - 2;
            listContent.setSize (juce::jmax (100, w), juce::jmax (listHeight, 10));
            int i = 0;
            for (auto& e : listIndex)
                if (e.first >= 0 && i < listButtons.size())
                    listButtons[i++]->setBounds (2, e.second, w - 4, 26);
        }

        void select (int t)
        {
            if (t < 0 || t >= numTargets())
                return;
            selected = t;
            rebuildList();
            refresh();
            // gewaehlten Eintrag sichtbar machen
            for (auto& e : listIndex)
                if (e.first == t)
                    listView.setViewPosition (0, juce::jmax (0, e.second - listView.getHeight() / 2));
        }

        void refresh()
        {
            const auto& d = targetDef (selected);
            const bool editable = targetCustom (selected) && ! d.hidden;
            nameEdit.setText (d.name, juce::dontSendNotification);
            nameEdit.setReadOnly (! editable);
            nameEdit.setColour (juce::TextEditor::textColourId, editable ? textCol : dimCol);

            juce::String kind = d.kind == kindCustom ? "Eigenes Mapping" : d.kind == kindVerified ? de ("Mitgeliefert, gepr\xc3\xbc" "ft")
                                                                                                    : de ("Mitgeliefert, ungepr\xc3\xbc" "ft");
            info.setText (kind + (d.source.isNotEmpty() ? juce::String::fromUTF8 (" \xc2\xb7 ") + d.source : juce::String()), juce::dontSendNotification);
            hint.setText (editable ? de ("Name oben \xc3\xa4ndern. Klick auf Instrument oder Note: Liste w\xc3\xa4hlen. Feinschritt: Ziehen. Wird sofort gespeichert.")
                                   : de ("Mitgeliefert: nicht \xc3\xa4nderbar. \xe2\x80\x9eKopieren\xe2\x80\x9c erstellt eine eigene Version zum Bearbeiten."),
                          juce::dontSendNotification);

            for (auto* r : rows)
            {
                const int n = MappingRegistry::get().noteOf (selected, r->lane), k = MappingRegistry::get().keptNote (selected, r->lane);
                r->field.setNote (n, editable, k);
                r->name.setClickable (editable);
                r->off.setButtonText (n < 0 && k >= 0 ? "An" : "Aus");
                r->off.setEnabled (editable && (n >= 0 || k >= 0));
            }
            bDelete.setEnabled (editable);
            const int cur = getCurrent ? getCurrent() : -1;
            bUse.setMarked (cur == selected);
            bUse.setButtonText (cur == selected ? de ("Aktiv f\xc3\xbcr diese Spur") : de ("F\xc3\xbcr diese Spur verwenden"));
        }

        // Liste der Instrumente fuer eine Lane: alle Noten des Mappings (leer, z. B. "Neu": die von EZD3), nach Gruppe,
        // Gruppe der Lane zuerst, dazu "Aus". Klick setzt die Note (und spielt sie zum Vorhoeren).
        void showNoteList (int lane)
        {
            if (! targetCustom (selected) || targetDef (selected).hidden)
                return;
            const auto& map = mappingFor (selected).empty() ? ezd3Mapping() : mappingFor (selected);
            const int cur = MappingRegistry::get().noteOf (selected, lane);
            const auto own = mapGroupForLane (lane);
            std::vector<juce::String> groups { own };
            for (auto* gname : { "Kick", "Snare", "Hi-Hat", "Toms", "Becken", "Percussion" })
                if (own != gname)
                    groups.push_back (gname);
            groups.push_back ({});                                        // ohne erkannte Gruppe: "Weitere"

            std::vector<NoteListPopup::Item> items;
            items.push_back ({ "Aus", -1, {}, cur < 0 });
            for (const auto& gname : groups)
            {
                std::vector<MappingEntry> in;
                for (const auto& e : map)
                {
                    const bool known = juce::StringArray { "Kick", "Snare", "Hi-Hat", "Toms", "Becken", "Percussion" }.contains (e.group);
                    if (gname.isEmpty() ? ! known : e.group == gname)
                        in.push_back (e);
                }
                std::sort (in.begin(), in.end(), [] (const MappingEntry& a, const MappingEntry& b) { return a.note < b.note; });
                for (const auto& e : in)
                {
                    const auto l = entryLabel (e);
                    items.push_back ({ juce::String (e.note) + "  " + (l.isNotEmpty() ? l : e.name), e.note,
                                       gname.isEmpty() ? juce::String ("Weitere") : gname, e.note == cur });
                }
            }

            noteList = std::make_unique<NoteListPopup> (juce::String::fromUTF8 (laneDefs()[(size_t) lane].name) + de (" \xc2\xb7 Instrument w\xc3\xa4hlen"),
                                                        std::move (items), getLocalBounds(),
                                                        [this, lane] (int n) { setNote (lane, n); });
            noteList->onDismiss = [safe = juce::Component::SafePointer<MappingPanel> (this)] { if (safe != nullptr) safe->noteList.reset(); };
            noteList->setBounds (getLocalBounds());
            addAndMakeVisible (*noteList);
            noteList->grabKeyboardFocus();
        }

        juce::String labelFor (int note) const
        {
            for (const auto& e : mappingFor (selected))
                if (e.note == note)
                {
                    const auto l = entryLabel (e);
                    return l.isNotEmpty() ? l : e.name;
                }
            return plainNoteName (note);
        }

        void setNote (int lane, int note)
        {
            if (! targetCustom (selected))
                return;
            MappingRegistry::get().setLaneNote (selected, lane, note);
            if (note >= 0 && hear)
                hear (note);
            refresh();
        }

        void commitName()
        {
            if (targetCustom (selected) && nameEdit.getText().trim() != targetName (selected))
            {
                if (nameEdit.getText().trim().isEmpty())
                    nameEdit.setText (targetName (selected), juce::dontSendNotification);
                else
                    MappingRegistry::get().rename (selected, nameEdit.getText());
            }
        }

        juce::String uniqueName (const juce::String& base) const
        {
            auto exists = [] (const juce::String& n)
            {
                for (int t = 0; t < numTargets(); ++t)
                    if (! targetDef (t).hidden && targetDef (t).name == n)
                        return true;
                return false;
            };
            if (! exists (base))
                return base;
            for (int i = 2; i < 100; ++i)
                if (! exists (base + " " + juce::String (i)))
                    return base + " " + juce::String (i);
            return base;
        }

        void askDelete()
        {
            if (! targetCustom (selected))
                return;
            const int t = selected;
            auto opts = juce::MessageBoxOptions()
                            .withIconType (juce::MessageBoxIconType::WarningIcon)
                            .withTitle (de ("Mapping l\xc3\xb6schen"))
                            .withMessage (de ("\xe2\x80\x9e") + targetName (t) + de ("\xe2\x80\x9c in den Papierkorb legen? Projekte, die dieses Mapping nutzen, behalten ihre Kopie."))
                            .withButton (de ("L\xc3\xb6schen"))
                            .withButton ("Abbrechen")
                            .withAssociatedComponent (this);
            juce::AlertWindow::showAsync (opts, [safe = juce::Component::SafePointer<MappingPanel> (this), t] (int result)
            {
                if (safe == nullptr || result != 1)
                    return;
                const bool wasCurrent = safe->getCurrent && safe->getCurrent() == t;
                MappingRegistry::get().remove (t);
                if (wasCurrent && safe->use)
                    safe->use (targetEzd3);
                safe->select (targetEzd3);
            });
        }

        void importFile()
        {
            chooser = std::make_unique<juce::FileChooser> ("Mapping importieren", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                                                           "*.drummedmap");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [safe = juce::Component::SafePointer<MappingPanel> (this)] (const juce::FileChooser& fc)
            {
                if (safe == nullptr || fc.getResult() == juce::File())
                    return;
                const int t = MappingRegistry::get().importFrom (fc.getResult());
                if (t < 0)
                {
                    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::WarningIcon)
                                                      .withTitle ("Import").withMessage (de ("Diese Datei ist kein Drummed-Mapping (.drummedmap)."))
                                                      .withButton ("OK"), nullptr);
                    return;
                }
                safe->select (t);
            });
        }

        void exportFile()
        {
            const auto name = juce::File::createLegalFileName (targetName (selected).upToFirstOccurrenceOf (" (", false, false));
            chooser = std::make_unique<juce::FileChooser> ("Mapping exportieren",
                                                           juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (name + ".drummedmap"),
                                                           "*.drummedmap");
            const int t = selected;
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                      | juce::FileBrowserComponent::warnAboutOverwriting,
                                  [t] (const juce::FileChooser& fc)
            {
                auto f = fc.getResult();
                if (f == juce::File())
                    return;
                if (! f.hasFileExtension ("drummedmap"))
                    f = f.withFileExtension ("drummedmap");
                MappingRegistry::get().exportTo (t, f);
            });
        }

        // Ziel-Mapping im Hauptfenster gewechselt: Markierung nachfuehren (das Fenster sperrt es seit Build 97 nicht mehr)
        void timerCallback() override
        {
            const int t = getCurrent ? getCurrent() : -1;
            if (std::exchange (seenTarget, t) == t)
                return;
            rebuildList();
            refresh();
        }
        int seenTarget = -1;

        void changeListenerCallback (juce::ChangeBroadcaster*) override
        {
            if (selected >= numTargets() || targetDef (selected).hidden)
                selected = targetEzd3;
            rebuildList();
            refresh();
        }

        void setTips()
        {
            bNew.setTooltip (de ("Neues eigenes Mapping, alle Lanes auf Aus. Danach Noten einstellen."));
            bCopy.setTooltip (de ("Kopie des gew\xc3\xa4hlten Mappings als eigenes Mapping (mit Notennamen), danach bearbeitbar."));
            bDelete.setTooltip (de ("Eigenes Mapping l\xc3\xb6schen (mit Nachfrage). Mitgelieferte lassen sich nicht l\xc3\xb6schen."));
            bImport.setTooltip (de ("Drummed-Mapping (.drummedmap) laden. Es kommt als neues eigenes Mapping dazu."));
            bExport.setTooltip (de ("Gew\xc3\xa4hltes Mapping als .drummedmap speichern (zum Sichern oder Weitergeben)."));
            bUse.setTooltip (de ("Gew\xc3\xa4hltes Mapping als Ziel-Mapping dieser Drummed-Spur verwenden."));
        }

        std::function<int()> getCurrent;
        std::function<void (int)> use, hear;
        int selected = 0;

        juce::Label title, info, hint;
        juce::TextEditor nameEdit;
        juce::Viewport listView;
        ListContent listContent;
        juce::OwnedArray<DisplayButton> listButtons;
        std::vector<std::pair<int, int>> listIndex;   // Ziel, y
        int listHeight = 0;
        juce::OwnedArray<Row> rows;
        juce::Viewport rowsView;
        juce::Component rowsContent;
        std::unique_ptr<juce::FileChooser> chooser;
        std::unique_ptr<NoteListPopup> noteList;                     // Liste der Instrumente (Klick auf Name oder Note)

        DisplayButton bNew { "Neu", colAusgabe }, bCopy { "Kopieren", colAusgabe }, bDelete { de ("L\xc3\xb6schen"), colPinsel },
                      bImport { "Importieren", colInfo }, bExport { "Exportieren", colInfo }, bUse { de ("F\xc3\xbcr diese Spur verwenden"), colZiel };
    };

    inline void openMappingWindow (std::function<int()> currentTarget, std::function<void (int)> useTarget, std::function<void (int)> preview)
    {
        static juce::Component::SafePointer<PanelWindow> window;
        if (reusePanel (window))
            return;
        openDialog (window, new MappingPanel (std::move (currentTarget), std::move (useTarget), std::move (preview)), "Mappings", false);
    }
}
