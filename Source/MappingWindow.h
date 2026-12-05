// Drummed v0.0.10.2 · Build 43 · 2026-12-05 · Pre-Alpha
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
    // Notenfeld: zeigt "36  Kick"; Mausrad oder Ziehen aendert um 1 (Umschalt: Oktave)
    class NoteField : public juce::Component
    {
    public:
        std::function<void (int)> onChange;     // neue Note (-1 = Aus)
        std::function<juce::String (int)> labelFor;

        void setNote (int n, bool editable)     { note = n; canEdit = editable; repaint(); }

        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat().reduced (1.0f);
            g.setColour (juce::Colour (0xff0b1018));
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (canEdit ? juce::Colour (0x50ffffff) : juce::Colour (0x22ffffff));
            g.drawRoundedRectangle (r, 4.0f, 1.0f);
            g.setFont (interFont (13.0f));
            g.setColour (note < 0 ? mutedCol : textCol);
            const auto text = note < 0 ? juce::String ("-   Aus") : juce::String (note) + "   " + (labelFor ? labelFor (note) : juce::String());
            g.drawText (text, r.reduced (8.0f, 0.0f), juce::Justification::centredLeft, true);
        }

        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
        {
            if (! canEdit || w.deltaY == 0.0f)
                return;
            step ((w.deltaY > 0 ? 1 : -1) * (e.mods.isShiftDown() ? 12 : 1));
        }

        void mouseDown (const juce::MouseEvent& e) override { dragStart = e.position.y; dragNote = note; }

        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (! canEdit)
                return;
            const int d = (int) ((dragStart - e.position.y) / 6.0f);
            const int n = juce::jlimit (0, 127, (dragNote < 0 ? 36 : dragNote) + d);
            if (n != note && onChange)
                onChange (n);
        }

        void step (int d)
        {
            if (! onChange)
                return;
            onChange (note < 0 ? (d > 0 ? 36 : 35) : juce::jlimit (0, 127, note + d));
        }

    private:
        int note = -1, dragNote = -1;
        float dragStart = 0.0f;
        bool canEdit = false;
    };

    class MappingPanel : public DialogPanel, private juce::ChangeListener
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
                row->minus.onClick = [this, row] { row->field.step (-1); };
                row->plus.onClick  = [this, row] { row->field.step (1); };
                row->off.onClick   = [this, l] { setNote (l, -1); };
                row->play.onClick  = [this, l]
                {
                    const int n = MappingRegistry::get().noteOf (selected, l);
                    if (n >= 0 && hear)
                        hear (n);
                };
                for (auto* c : std::initializer_list<juce::Component*> { &row->name, &row->field, &row->minus, &row->plus, &row->off, &row->play })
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
                r->plus.setBounds (row.removeFromRight (30));
                row.removeFromRight (4);
                r->minus.setBounds (row.removeFromLeft (30));
                row.removeFromLeft (4);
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
            juce::Label name;
            NoteField field;
            DisplayButton minus { "-", colZiel }, plus { "+", colZiel }, off { "Aus", colInfo }, play { "Spielen", colTransport };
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
            hint.setText (editable ? de ("Name oben \xc3\xa4ndern. Note: Mausrad, Ziehen oder -/+ (Umschalt + Mausrad: Oktave). Wird sofort gespeichert.")
                                   : de ("Mitgeliefert: nicht \xc3\xa4nderbar. \xe2\x80\x9eKopieren\xe2\x80\x9c erstellt eine eigene Version zum Bearbeiten."),
                          juce::dontSendNotification);

            for (auto* r : rows)
            {
                r->field.setNote (MappingRegistry::get().noteOf (selected, r->lane), editable);
                r->minus.setEnabled (editable);
                r->plus.setEnabled (editable);
                r->off.setEnabled (editable);
            }
            bDelete.setEnabled (editable);
            const int cur = getCurrent ? getCurrent() : -1;
            bUse.setMarked (cur == selected);
            bUse.setButtonText (cur == selected ? de ("Aktiv f\xc3\xbcr diese Spur") : de ("F\xc3\xbcr diese Spur verwenden"));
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
                            .withMessage (de ("\xe2\x80\x9e") + targetName (t) + de ("\xe2\x80\x9c endg\xc3\xbcltig l\xc3\xb6schen? Die Datei in %APPDATA%\\Drummed\\Mappings wird entfernt. "
                                              "Projekte, die dieses Mapping nutzen, behalten ihre Kopie.\n\nTipp: vorher exportieren."))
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

        DisplayButton bNew { "Neu", colAusgabe }, bCopy { "Kopieren", colAusgabe }, bDelete { de ("L\xc3\xb6schen"), colPinsel },
                      bImport { "Importieren", colInfo }, bExport { "Exportieren", colInfo }, bUse { de ("F\xc3\xbcr diese Spur verwenden"), colZiel };
    };

    inline void openMappingWindow (std::function<int()> currentTarget, std::function<void (int)> useTarget, std::function<void (int)> preview)
    {
        static juce::Component::SafePointer<juce::DialogWindow> window;
        if (window != nullptr)
        {
            window->exitModalState (0);
            delete window.getComponent();
        }
        window = nullptr;
        openDialog (window, new MappingPanel (std::move (currentTarget), std::move (useTarget), std::move (preview)), "Mappings", false);
    }
}
