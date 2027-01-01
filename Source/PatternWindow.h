// Drummed v0.0.15.0 · Build 97 · 2027-01-01 · Pre-Alpha
// Fenster "Patterns" (ersetzt den Metal-Pinsel, Wunsch Housi 05.12.2026): eigene Patterns neu erstellen, kopieren,
// umbenennen, im eigenen Grid bearbeiten (Noten und Velocity), Laenge in Takten, loeschen, importieren und exportieren
// (.drummedpattern). Gespeichert global in %APPDATA%\Drummed\Patterns, Aenderungen sofort.
// "Ins Projekt" holt das Pattern in die Liste im Hauptfenster, von dort wird es ins Grid gezogen (Build 96).
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <map>
#include <set>
#include "Dialogs.h"
#include "DrumModel.h"
#include "GridEditor.h"
#include "PatternLibrary.h"
#include "Umlaut.h"

namespace Drummed
{
    class PatternPanel : public DialogPanel, private juce::ChangeListener, private juce::Timer
    {
    public:
        struct Callbacks
        {
            std::function<juce::String()> currentKey;                  // Pattern, das im Hauptfenster gewaehlt ist
            std::function<void (const juce::String&)> use;              // Pattern im Hauptfenster waehlen
            std::function<void (int)> previewLane;                      // Lane vorhoeren (Hauptnote im Ziel-Mapping)
            std::function<void (const juce::String&)> togglePreview;    // Pattern als Schleife vorspielen / stoppen (Build 96)
            std::function<juce::String()> previewKey;                   // Pattern, das gerade vorgespielt wird (leer = keins)
            std::function<double()> previewPos;                         // Position der Vorschau in Vierteln (Strich, Build 97)
            std::function<void (const juce::String&)> dragBegin;        // Pattern ins Hauptfenster ziehen (Build 97)
            std::function<void (juce::Point<int>, bool)> dragMove;      // Mausposition auf dem Bildschirm, Umschalt
            std::function<void (bool)> dragEnd;                         // true = losgelassen, false = abgebrochen
            std::function<juce::String (int)> laneName;                 // Lane-Name wie im Hauptfenster (umbenannt)
            std::function<juce::String (int)> groupName;
            std::function<int (int)> laneNote;                          // Hauptnote im Ziel-Mapping
            std::function<std::pair<int, int>()> signature;             // Taktart der Spur fuer neue Patterns
            std::function<std::vector<bool>()> shownLanes;               // eingeblendete Lanes des Projekts (Fenster Instrumente)
            std::function<std::vector<int>()> laneOrder;                 // Reihenfolge der Lanes und Gruppen wie im Projekt
            std::function<std::vector<int>()> groupOrder;
            std::function<juce::StringArray()> projectKeys;               // Patterns im Projekt (Liste rechts im Hauptfenster), Build 83
        };

        explicit PatternPanel (Callbacks callbacks) : cb (std::move (callbacks))
        {
            setSize (1260, 720);
            setWantsKeyboardFocus (true);
            styleTitle (title, "PATTERNS");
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

            listContent.panel = this;
            cats.panel = this;
            listView.setViewedComponent (&listContent, false);
            catView.setViewedComponent (&cats, false);
            catView.setScrollBarsShown (true, false);
            search.setFont (interFont (13.0f));
            search.setTextToShowWhenEmpty (de ("Suchen \xe2\x80\xa6 (z. B. blast fill)"), dimCol);
            search.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0b1018));
            search.setColour (juce::TextEditor::textColourId, textCol);
            search.setColour (juce::TextEditor::outlineColourId, juce::Colour (0x50ffffff));
            search.setColour (juce::TextEditor::focusedOutlineColourId, accent);
            search.onTextChange = [this] { rebuildList(); listView.setViewPosition (0, 0); };
            search.onEscapeKey = [this] { search.clear(); rebuildList(); };
            countLabel.setFont (interFont (11.0f));
            countLabel.setColour (juce::Label::textColourId, dimCol);
            countLabel.setJustificationType (juce::Justification::centredRight);
            listView.setScrollBarsShown (true, false);
            listView.setScrollBarThickness (6);
            catView.setScrollBarThickness (6);

            if (cb.shownLanes)
            {
                const auto s = cb.shownLanes();
                if (s.size() == layout.shown.size())
                    layout.shown = s;
                if (cb.laneOrder && cb.laneOrder().size() == layout.laneOrder.size())
                    layout.laneOrder = cb.laneOrder();
                if (cb.groupOrder && cb.groupOrder().size() == layout.order.size())
                    layout.order = cb.groupOrder();
                layout.relayout();
            }
            st.layout = &layout;
            st.onNotesChanged = [this] { repaintGrid(); };
            st.onViewChanged  = [this] { keepView(); repaintGrid(); };
            st.onCommit       = [this] (std::vector<Note> before) { undoStack.push_back (std::move (before)); saveNotes(); };
            names.panel = this;

            bBarsMinus.onClick   = [this] { setBars (bars() - 1); };
            bBarsPlus.onClick    = [this] { setBars (bars() + 1); };
            bRasterMinus.onClick = [this] { setRaster (st.raster - 1); };
            bRasterPlus.onClick  = [this] { setRaster (st.raster + 1); };
            bNew.onClick    = [this] { createNew(); };
            bCopy.onClick   = [this]
            {
                if (selected < 0)
                    return;
                const int i = PatternLibrary::get().duplicate (selected);
                if (i >= 0)
                    lockByHand[PatternLibrary::get().at (i).key] = false;       // Kopie ist zum Bearbeiten da
                select (i);
            };
            bDelete.onClick = [this] { askDelete(); };
            bImport.onClick = [this] { importFile(); };
            bImportDir.onClick = [this] { importDir(); };
            bExport.onClick = [this] { exportFile(); };
            bUse.onClick    = [this] { useMarked(); };                 // mehrere markierte ins Projekt (Build 81)
            bLock.onClick   = [this] { setLocked (! isLocked()); };
            bLock.setIcon ([this] (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c) { drawLockIcon (g, r, c, isLocked()); });
            bPlay.onClick   = [this]
            {
                if (selected >= 0 && cb.togglePreview)
                    cb.togglePreview (PatternLibrary::get().at (selected).key);
                updatePlay();
            };

            for (auto* c : std::initializer_list<juce::Component*> { &title, &listView, &catView, &search, &countLabel, &nameEdit, &info, &hint, &names, &grid, &velo,
                                                                      &bBarsMinus, &bBarsPlus, &barsLabel, &bRasterMinus, &bRasterPlus, &rasterLabel,
                                                                      &bNew, &bCopy, &bDelete, &bImport, &bImportDir, &bExport, &bUse, &bPlay, &bLock })
                addAndMakeVisible (c);
            for (auto* l : { &barsLabel, &rasterLabel })
            {
                l->setFont (interFont (13.0f));
                l->setColour (juce::Label::textColourId, textCol);
                l->setJustificationType (juce::Justification::centred);
            }
            setTips();

            auto& lib = PatternLibrary::get();
            const auto key = cb.currentKey ? cb.currentKey() : juce::String();
            selected = key.isNotEmpty() ? lib.indexForKey (key) : -1;
            if (selected < 0)
                for (int i = 0; i < lib.size() && selected < 0; ++i)
                    if (! lib.at (i).hidden)
                        selected = i;
            lib.addChangeListener (this);
            rebuildList();
            load();
            seenState = projectState();
            startTimerHz (30);                                         // Strich der Vorschau, Knopf Abspielen, Aenderungen im Hauptfenster
        }

        ~PatternPanel() override
        {
            PatternLibrary::get().removeChangeListener (this);
            endDrag (false);
            const auto key = previewing();                             // Fenster zu: Vorschau des gezeigten Patterns beenden
            if (key.isNotEmpty() && selected >= 0 && selected < PatternLibrary::get().size()
                && PatternLibrary::get().at (selected).key == key && cb.togglePreview)
                cb.togglePreview (key);
        }

        void resized() override
        {
            auto a = getLocalBounds().reduced (18);
            title.setBounds (a.removeFromTop (30));
            a.removeFromTop (6);

            auto bottom = a.removeFromBottom (36);
            const int bw = (bottom.getWidth() - 6 * 8) / 7;
            for (auto* b : { &bNew, &bCopy, &bDelete, &bImport, &bImportDir, &bExport, &bUse })
            {
                b->setBounds (bottom.removeFromLeft (bw));
                bottom.removeFromLeft (8);
            }
            a.removeFromBottom (10);

            // Browser links (Build 83): Suche oben, darunter Ordner und Liste
            auto left = a.removeFromLeft (400);
            auto sr = left.removeFromTop (28);
            countLabel.setBounds (sr.removeFromRight (84));
            search.setBounds (sr.withTrimmedRight (6));
            left.removeFromTop (6);
            catView.setBounds (left.removeFromLeft (146).reduced (3));
            left.removeFromLeft (8);
            listView.setBounds (left.reduced (3));
            layoutList();
            a.removeFromLeft (16);

            auto top = a.removeFromTop (30);
            bRasterPlus.setBounds (top.removeFromRight (30));
            rasterLabel.setBounds (top.removeFromRight (60));
            bRasterMinus.setBounds (top.removeFromRight (30));
            top.removeFromRight (16);
            bBarsPlus.setBounds (top.removeFromRight (30));
            barsLabel.setBounds (top.removeFromRight (76));
            bBarsMinus.setBounds (top.removeFromRight (30));
            top.removeFromRight (16);
            bLock.setBounds (top.removeFromRight (34));
            top.removeFromRight (6);
            bPlay.setBounds (top.removeFromRight (104));
            top.removeFromRight (8);
            nameEdit.setBounds (top);
            a.removeFromTop (4);
            info.setBounds (a.removeFromTop (18));
            hint.setBounds (a.removeFromBottom (18));
            a.removeFromBottom (4);

            // Grid und Velocity in Entwurfskoordinaten (Hoehe 382 + 8 + 64 wie im Hauptfenster), auf die Flaeche skaliert
            st.scale = (float) a.getHeight() / (382.0f + 8.0f + 64.0f);
            const int namesW = 176;
            auto gridArea = a.removeFromTop (juce::roundToInt (382.0f * st.scale));
            names.setBounds (gridArea.removeFromLeft (namesW));
            gridArea.removeFromLeft (10);
            grid.setBounds (gridArea);
            a.removeFromTop (juce::roundToInt (8.0f * st.scale));
            a.removeFromLeft (namesW + 10);
            velo.setBounds (a);
        }

        void paint (juce::Graphics& g) override
        {
            DialogPanel::paint (g);
            for (auto* c : std::initializer_list<juce::Component*> { &grid, &velo, &names, &listView, &catView })
                drawScreen (g, c->getBounds().toFloat().expanded (2.0f), 8.0f);
            if (selected < 0)
            {
                g.setColour (dimCol);
                g.setFont (interFont (14.0f));
                g.drawText (de ("Noch kein Pattern. \xe2\x80\x9eNeu\xe2\x80\x9c erstellt eines."), grid.getBounds(), juce::Justification::centred);
            }
        }

        bool keyPressed (const juce::KeyPress& key) override
        {
            if (dragging)                                              // Pattern wird gezogen: Esc bricht ab, sonst keine Tasten
            {
                if (key == juce::KeyPress::escapeKey)
                    endDrag (false);
                return true;
            }
            if (selected < 0 || nameEdit.hasKeyboardFocus (false))
                return false;
            const auto mods = key.getModifiers();
            const int code = key.getKeyCode();
            const bool cmd = mods.isCommandDown() || mods.isCtrlDown();
            if (isLocked())                                            // gesperrt: nur der Cursor bewegt sich
            {
                if (code == juce::KeyPress::upKey)   { st.moveCursor (-1, 0); return true; }
                if (code == juce::KeyPress::downKey) { st.moveCursor (1, 0);  return true; }
                return false;
            }
            if (cmd && code == 'Z')  { undo(); return true; }
            if (cmd && code == 'C')  { st.copySelection(); return true; }
            if (cmd && code == 'X')  { st.cutSelection(); return true; }
            if (cmd && code == 'V')  { st.paste(); return true; }
            if (cmd && code == 'A')  { st.selectAll(); return true; }
            if (code == juce::KeyPress::leftKey)  { st.moveCursor (0, -1); return true; }
            if (code == juce::KeyPress::rightKey) { st.moveCursor (0, 1);  return true; }
            if (code == juce::KeyPress::upKey)    { st.moveCursor (-1, 0); return true; }
            if (code == juce::KeyPress::downKey)  { st.moveCursor (1, 0);  return true; }
            if (code == juce::KeyPress::returnKey) { st.setAtCursor (mods.isShiftDown()); return true; }
            if (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey) { st.deleteSelectionOrCursor(); return true; }
            return false;
        }

    private:
        // ---------- Listen wie die Instrumente im Hauptfenster (Wunsch Housi 01.01.2027, Build 97) ----------
        static constexpr int rowH = 23, headH = 19;
        static constexpr float listFont = 12.5f;

        static juce::Rectangle<float> boxIn (juce::Rectangle<float> row, float w)
        {
            return { row.getRight() - w - 4.0f, row.getCentreY() - 8.0f, w, 16.0f };
        }

        // Lane-Namen links vom Grid (Zeilen wie im Grid): Klick = Lane waehlen (Velocity) und vorhoeren, Klick auf den Kopf klappt die Gruppe
        class LaneNames : public juce::Component, public juce::SettableTooltipClient
        {
        public:
            PatternPanel* panel = nullptr;
            void paint (juce::Graphics& g) override
            {
                const float s = panel->st.scale;
                g.addTransform (juce::AffineTransform::scale (s));
                const float W = (float) getWidth() / s;
                const auto& lay = panel->layout;
                for (const auto& r : lay.rows)
                {
                    if (r.y + r.h < 0.0f || r.y > lay.viewH)
                        continue;
                    const juce::Rectangle<float> row (0.0f, r.y, W, r.h);
                    if (r.header)
                    {
                        const bool closed = lay.collapsed[(size_t) r.group];
                        auto name = panel->cb.groupName ? panel->cb.groupName (r.group)
                                                        : juce::String::fromUTF8 (groupDefs()[(size_t) r.group].name);
                        if (closed)
                            name << "  (" << lay.shownInGroup (r.group) << ")";
                        drawListHeader (g, row, name, groupColour (r.group), closed);
                        continue;
                    }
                    const int note = panel->cb.laneNote ? panel->cb.laneNote (r.lane) : -1;
                    drawListRow (g, row, panel->laneName (r.lane), laneColour (r.lane), r.lane == panel->st.selectedLane, 34.0f);
                    drawListBox (g, { W - 32.0f, row.getCentreY() - 7.0f, 28.0f, 14.0f }, note < 0 ? juce::String ("-") : juce::String (note));
                }
                if (lay.maxScroll() > 0.0f)                                  // Bildlauf-Anzeige wie im Hauptfenster
                {
                    const float h = lay.viewH * lay.viewH / lay.contentH;
                    g.setColour (juce::Colour (0x50ffffff));
                    g.fillRoundedRectangle (W - 2.5f, (lay.viewH - h) * lay.scrollY / lay.maxScroll() + 2.0f, 2.5f, h - 4.0f, 1.25f);
                }
            }
            void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
            {
                panel->layout.scrollBy (-(std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY) * 80.0f);
                panel->repaintGrid();
            }
            void mouseDown (const juce::MouseEvent& e) override
            {
                const auto* r = panel->layout.rowAt (e.position.y / panel->st.scale);
                if (r == nullptr)
                    return;
                if (r->header)
                {
                    const auto g = (size_t) r->group;
                    panel->layout.collapsed[g] = ! panel->layout.collapsed[g];
                    panel->layout.relayout();
                }
                else
                {
                    panel->st.selectedLane = panel->st.cursorLane = r->lane;
                    if (panel->cb.previewLane)
                        panel->cb.previewLane (r->lane);
                }
                panel->repaintGrid();
            }
        };

        // ---------- Browser (Build 83): Ordner links, Patterns daneben, gezeichnete Zeilen (auch fuer Hunderte Patterns) ----------
        static juce::String allCat()     { return juce::String::charToString (1) + "alle"; }
        static juce::String projectCat() { return juce::String::charToString (1) + "projekt"; }
        static juce::String catLabel (const juce::String& c) { return c.isEmpty() ? juce::String ("Eigene") : c; }
        static juce::Colour catColour (const juce::String& c)
        {
            return groupColour (juce::jmax (0, PatternLibrary::get().categories().indexOf (c)) % numGroups());
        }

        struct ListRow { bool header; juce::String cat; int index; int y; int h; juce::Colour colour {}; };   // index: Pattern oder Anzahl

        template <typename Rows>
        static int rowIndexAt (const Rows& rows, float y)
        {
            for (int k = 0; k < (int) rows.size(); ++k)
                if (y >= (float) rows[(size_t) k].y && y < (float) (rows[(size_t) k].y + rows[(size_t) k].h))
                    return k;
            return -1;
        }

        // Patterns, nach Ordner gruppiert. Ziehen setzt das Pattern im Hauptfenster ein
        class ListContent : public juce::Component, public juce::SettableTooltipClient
        {
        public:
            PatternPanel* panel = nullptr;
            int hover = -1, pressed = -1;
            void paint (juce::Graphics& g) override
            {
                auto& lib = PatternLibrary::get();
                const auto proj = panel->projectKeys();
                const auto clip = g.getClipBounds();
                if (panel->listRows.empty())
                {
                    g.setColour (dimCol);
                    g.setFont (interFont (12.0f));
                    g.drawFittedText (panel->search.getText().isNotEmpty() ? de ("Nichts gefunden.") : de ("Keine Patterns in diesem Ordner."),
                                      getLocalBounds().reduced (8).withHeight (40), juce::Justification::centredLeft, 2);
                    return;
                }
                juce::Colour c = accent;
                for (int k = 0; k < (int) panel->listRows.size(); ++k)
                {
                    const auto& lr = panel->listRows[(size_t) k];
                    if (lr.header)
                        c = lr.colour;
                    if (lr.y + lr.h < clip.getY() || lr.y > clip.getBottom())
                        continue;
                    const juce::Rectangle<float> row (0.0f, (float) lr.y, (float) getWidth(), (float) lr.h);
                    if (lr.header)
                    {
                        drawListHeader (g, row, catLabel (lr.cat) + "  (" + juce::String (lr.index) + ")", c, panel->isClosed (lr.cat));
                        continue;
                    }
                    const auto& p = lib.at (lr.index);
                    const bool sel = lr.index == panel->selected, mark = panel->marked.count (lr.index) > 0;
                    if (mark || k == hover)
                    {
                        g.setColour ((mark ? accent : juce::Colours::white).withAlpha (mark ? 0.16f : 0.05f));
                        g.fillRoundedRectangle (row.reduced (2.0f, 1.0f), 4.0f);
                    }
                    juce::String right = juce::String (p.bars()) + " T";
                    if (p.sigNum != 4 || p.sigDen != 4)
                        right = juce::String (p.sigNum) + "/" + juce::String (p.sigDen) + " " + right;
                    const float bw = right.length() > 4 ? 48.0f : 30.0f;
                    drawListRow (g, row, p.name, c, sel, bw + 10.0f, listFont);
                    drawListBox (g, boxIn (row, bw), right, proj.contains (p.key));      // Amber = im Projekt
                }
            }
            void mouseMove (const juce::MouseEvent& e) override
            {
                const int h = rowIndexAt (panel->listRows, e.position.y);
                if (h != hover) { hover = h; repaint(); }
            }
            void mouseExit (const juce::MouseEvent&) override  { hover = -1; repaint(); }
            void mouseDown (const juce::MouseEvent& e) override
            {
                pressed = -1;
                const int k = rowIndexAt (panel->listRows, e.position.y);
                if (k < 0)
                    return;
                const auto lr = panel->listRows[(size_t) k];
                if (lr.header)
                {
                    panel->toggleClosed (lr.cat);
                    return;
                }
                if (! e.mods.isPopupMenu() && ! e.mods.isShiftDown() && ! e.mods.isCommandDown())
                    pressed = lr.index;
                panel->clickList (lr.index, e.mods);
            }
            void mouseDrag (const juce::MouseEvent& e) override
            {
                if (! panel->dragging && pressed >= 0 && e.getDistanceFromDragStart() > 6)
                    panel->beginDrag (pressed);
                if (panel->dragging && panel->cb.dragMove)
                    panel->cb.dragMove (e.getScreenPosition(), e.mods.isShiftDown());
            }
            void mouseUp (const juce::MouseEvent&) override
            {
                pressed = -1;
                panel->endDrag (true);
            }
            void mouseDoubleClick (const juce::MouseEvent& e) override     // Doppelklick: ins Projekt holen
            {
                const int k = rowIndexAt (panel->listRows, e.position.y);
                if (k >= 0 && ! panel->listRows[(size_t) k].header)
                    panel->useMarked();
            }
        };

        // Ordner links: Auswahl (Alle, Im Projekt) und die Ordner mit Anzahl, beide Abschnitte klappbar
        class CategoryList : public juce::Component, public juce::SettableTooltipClient
        {
        public:
            PatternPanel* panel = nullptr;
            std::vector<ListRow> rows;
            bool closed[2] = { false, false };
            int hover = -1;
            void update()
            {
                auto& lib = PatternLibrary::get();
                const auto proj = panel->projectKeys();
                const auto folders = lib.categories();
                int total = 0, inProject = 0;
                std::vector<int> counts ((size_t) folders.size(), 0);
                for (int i = 0; i < lib.size(); ++i)
                {
                    const auto& p = lib.at (i);
                    if (p.hidden)
                        continue;
                    ++total;
                    inProject += proj.contains (p.key) ? 1 : 0;
                    const int c = folders.indexOf (p.category);
                    if (c >= 0)
                        ++counts[(size_t) c];
                }
                rows.clear();
                int y = 2;
                auto add = [&] (bool header, const juce::String& cat, int n)
                {
                    rows.push_back ({ header, cat, n, y, header ? headH : rowH });
                    y += rows.back().h;
                };
                add (true, "Auswahl", 0);
                if (! closed[0])
                {
                    add (false, allCat(), total);
                    add (false, projectCat(), inProject);
                }
                add (true, "Ordner", 1);
                if (! closed[1])
                    for (int c = 0; c < folders.size(); ++c)
                        add (false, folders[c], counts[(size_t) c]);
                setSize (getWidth(), y + 2);
                repaint();
            }
            void paint (juce::Graphics& g) override
            {
                for (int k = 0; k < (int) rows.size(); ++k)
                {
                    const auto& r = rows[(size_t) k];
                    const juce::Rectangle<float> row (0.0f, (float) r.y, (float) getWidth(), (float) r.h);
                    if (r.header)
                    {
                        drawListHeader (g, row, r.cat, r.index == 0 ? accent : colInfo, closed[r.index]);
                        continue;
                    }
                    if (k == hover)
                    {
                        g.setColour (juce::Colours::white.withAlpha (0.05f));
                        g.fillRoundedRectangle (row.reduced (2.0f, 1.0f), 4.0f);
                    }
                    const bool fixed = r.cat == allCat() || r.cat == projectCat();
                    const auto name = r.cat == allCat() ? juce::String ("Alle") : r.cat == projectCat() ? juce::String ("Im Projekt") : catLabel (r.cat);
                    drawListRow (g, row, name, fixed ? accent : catColour (r.cat), r.cat == panel->category, 40.0f, listFont);
                    drawListBox (g, boxIn (row, 30.0f), juce::String (r.index));
                }
            }
            void mouseMove (const juce::MouseEvent& e) override { const int h = rowIndexAt (rows, e.position.y); if (h != hover) { hover = h; repaint(); } }
            void mouseExit (const juce::MouseEvent&) override  { hover = -1; repaint(); }
            void mouseDown (const juce::MouseEvent& e) override
            {
                const int k = rowIndexAt (rows, e.position.y);
                if (k < 0)
                    return;
                const auto r = rows[(size_t) k];
                if (r.header)
                {
                    closed[r.index] = ! closed[r.index];
                    update();
                    return;
                }
                if (e.mods.isPopupMenu() && r.cat != allCat() && r.cat != projectCat())
                {
                    panel->askRenameCategory (r.cat);
                    return;
                }
                panel->category = r.cat;
                panel->rebuildList();
                panel->listView.setViewPosition (0, 0);
            }
        };

        // Pattern aus der Liste ins Hauptfenster ziehen (Wunsch Housi 01.01.2027, Build 97)
        void beginDrag (int i)
        {
            if (! cb.dragBegin || i < 0 || i >= PatternLibrary::get().size())
                return;
            dragging = true;
            listContent.setMouseCursor (juce::MouseCursor::DraggingHandCursor);
            cb.dragBegin (PatternLibrary::get().at (i).key);
        }

        void endDrag (bool drop)
        {
            if (! dragging)
                return;
            dragging = false;
            listContent.pressed = -1;
            listContent.setMouseCursor (juce::MouseCursor::NormalCursor);
            if (cb.dragEnd)
                cb.dragEnd (drop);
        }

        // Ordner in der Pattern-Liste zugeklappt (beim Suchen sind alle offen)
        bool isClosed (const juce::String& cat) const { return closedCats.contains (cat) && search.getText().trim().isEmpty(); }
        void toggleClosed (const juce::String& cat)
        {
            if (closedCats.contains (cat)) closedCats.removeString (cat);
            else                           closedCats.add (cat);
            marked.clear();                                                  // nichts markiert lassen, was man nicht sieht
            updateDeleteTip();
            rebuildList();
        }

        // ---------- Bearbeiten sperren (Wunsch Housi 01.01.2027, Build 97) ----------
        // Patterns in einem Ordner (mitgeliefert, importiert) sind gesperrt, eigene offen. Von Hand umgeschaltet gilt, solange das Fenster offen ist
        bool isLocked() const
        {
            if (selected < 0)
                return true;
            const auto& p = PatternLibrary::get().at (selected);
            const auto it = lockByHand.find (p.key);
            return it != lockByHand.end() ? it->second : p.category.isNotEmpty();
        }

        void setLocked (bool on)
        {
            if (selected < 0)
                return;
            commitName();
            lockByHand[PatternLibrary::get().at (selected).key] = on;
            st.selection.clear();
            refresh();
        }

        juce::StringArray projectKeys() const { return cb.projectKeys ? cb.projectKeys() : juce::StringArray(); }

        bool matches (const DrumPattern& p, const juce::StringArray& proj) const
        {
            if (p.hidden)
                return false;
            if (category == projectCat() && ! proj.contains (p.key))
                return false;
            if (category != allCat() && category != projectCat() && p.category != category)
                return false;
            const auto q = search.getText().trim();
            if (q.isEmpty())
                return true;
            for (auto& w : juce::StringArray::fromTokens (q, " ", ""))       // alle Woerter muessen vorkommen (Name oder Ordner)
                if (w.isNotEmpty() && ! p.name.containsIgnoreCase (w) && ! p.category.containsIgnoreCase (w))
                    return false;
            return true;
        }

        // Ordner umbenennen (Rechtsklick): alle Patterns darin bekommen den neuen Namen
        void askRenameCategory (const juce::String& cat)
        {
            auto* w = new juce::AlertWindow (de ("Ordner umbenennen"), de ("Neuer Name f\xc3\xbcr \xe2\x80\x9e") + catLabel (cat) + de ("\xe2\x80\x9c (leer = Eigene):"),
                                             juce::MessageBoxIconType::NoIcon, this);
            w->addTextEditor ("name", cat);
            w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
            w->addButton ("Abbrechen", 0, juce::KeyPress (juce::KeyPress::escapeKey));
            juce::Component::SafePointer<PatternPanel> safe (this);
            w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w, cat] (int r)
            {
                const auto name = w->getTextEditorContents ("name").trim();
                if (safe == nullptr || r != 1 || name == cat)
                    return;
                auto& lib = PatternLibrary::get();
                for (int i = 0; i < lib.size(); ++i)
                    if (! lib.at (i).hidden && lib.at (i).category == cat)
                        lib.setCategory (i, name);
                safe->category = name;
                safe->rebuildList();
            }), true);
        }


        juce::String laneName (int lane) const
        {
            return cb.laneName ? cb.laneName (lane) : juce::String::fromUTF8 (laneDefs()[(size_t) lane].name);
        }

        juce::String previewing() const { return cb.previewKey ? cb.previewKey() : juce::String(); }

        void updatePlay()
        {
            const bool on = selected >= 0 && previewing().isNotEmpty() && previewing() == PatternLibrary::get().at (selected).key;
            bPlay.setMarked (on);
            if (bPlay.getButtonText() != (on ? "Stop" : "Abspielen"))
                bPlay.setButtonText (on ? "Stop" : "Abspielen");

            // Strich wie im Grid-Editor (Wunsch Housi 01.01.2027, Build 97): nur die Streifen neu zeichnen
            const double pos = on && cb.previewPos ? cb.previewPos() : -1.0;
            if (pos != st.playheadPpq)
            {
                auto strip = [this] (double p)
                {
                    if (p >= 0.0)
                        grid.repaint ((int) ((p - st.startPpq) / st.viewPpq() * (double) grid.getWidth()) - 8, 0, 16, grid.getHeight());
                };
                strip (st.playheadPpq);
                st.playheadPpq = pos;
                strip (pos);
            }
        }

        // Im Hauptfenster gewaehlt, geholt oder entfernt: Das Fenster bleibt offen und fuehrt Liste und Knopf nach (Build 97)
        juce::String projectState() const { return projectKeys().joinIntoString ("|") + "#" + (cb.currentKey ? cb.currentKey() : juce::String()); }

        void timerCallback() override
        {
            updatePlay();
            if (++tick % 8 != 0)
                return;
            const auto now = projectState();
            if (now == seenState)
                return;
            seenState = now;
            rebuildList();
            updateUse();
        }

        void updateUse()
        {
            const bool active = selected >= 0 && cb.currentKey && PatternLibrary::get().at (selected).key == cb.currentKey();
            bUse.setMarked (active);
            bUse.setButtonText (active ? de ("In der Liste gew\xc3\xa4hlt") : "Ins Projekt");
        }

        int bars() const { return selected >= 0 ? PatternLibrary::get().at (selected).bars() : 1; }

        void rebuildList()
        {
            listIndex.clear();
            listRows.clear();
            auto& lib = PatternLibrary::get();
            const auto proj = projectKeys();
            std::map<juce::String, std::vector<int>> byCat;
            int count = 0, y = 2;
            for (int i = 0; i < lib.size(); ++i)
                if (matches (lib.at (i), proj))
                {
                    byCat[lib.at (i).category].push_back (i);
                    ++count;
                }
            for (const auto& c : lib.categories())                     // nach Ordner gruppiert, jeder klappbar (Build 97)
            {
                const auto it = byCat.find (c);
                if (it == byCat.end())
                    continue;
                listRows.push_back ({ true, c, (int) it->second.size(), y, headH, catColour (c) });
                y += headH;
                if (isClosed (c))
                    continue;
                for (int i : it->second)
                {
                    listRows.push_back ({ false, c, i, y, rowH });
                    listIndex.push_back (i);
                    y += rowH;
                }
            }
            listHeight = y + 2;
            cats.update();
            layoutList();
            listContent.repaint();
            countLabel.setText (juce::String (count) + " Patterns", juce::dontSendNotification);
        }

        void layoutList()
        {
            const int w = listView.getWidth() - listView.getScrollBarThickness() - 2;
            listContent.setSize (juce::jmax (100, w), juce::jmax (listView.getHeight(), listHeight));
            cats.setSize (catView.getWidth() - catView.getScrollBarThickness() - 2, cats.getHeight());
        }

        // Gewaehltes in der Liste sichtbar machen
        void scrollToSelected()
        {
            const auto it = std::find_if (listRows.begin(), listRows.end(), [this] (const ListRow& r) { return ! r.header && r.index == selected; });
            if (it == listRows.end())
                return;
            const int y = it->y, top = listView.getViewPositionY();
            if (y < top || y + rowH > top + listView.getHeight())
                listView.setViewPosition (0, juce::jmax (0, y - listView.getHeight() / 2));
        }

        // Klick in die Liste: einfach = waehlen; Strg = weitere dazu/weg; Shift = Bereich bis zum gewaehlten (Build 81, Wunsch Housi)
        void clickList (int i, juce::ModifierKeys mods)
        {
            if (selected < 0 || ! (mods.isCommandDown() || mods.isShiftDown()))
            {
                select (i);
                return;
            }
            if (mods.isShiftDown())
            {
                const auto a = std::find (listIndex.begin(), listIndex.end(), selected);
                const auto b = std::find (listIndex.begin(), listIndex.end(), i);
                if (a != listIndex.end() && b != listIndex.end())
                {
                    marked.clear();
                    for (auto it = std::min (a, b); it <= std::max (a, b); ++it)
                        if (*it != selected)
                            marked.insert (*it);
                }
            }
            else if (i != selected)
            {
                if (marked.count (i) > 0)
                    marked.erase (i);
                else
                    marked.insert (i);
            }
            rebuildList();
            updateDeleteTip();
        }

        // Alle markierten (gewaehltes zuerst)
        std::vector<int> markedAll() const
        {
            std::vector<int> v;
            if (selected >= 0)
                v.push_back (selected);
            for (int k : marked)
                if (k != selected && k < PatternLibrary::get().size() && ! PatternLibrary::get().at (k).hidden)
                    v.push_back (k);
            return v;
        }

        // Verwenden: alle markierten kommen ins Projekt (Liste rechts im Hauptfenster), das gewaehlte wird im Grid gewaehlt
        void useMarked()
        {
            const auto all = markedAll();
            if (all.empty() || ! cb.use)
                return;
            for (size_t k = all.size(); k-- > 0;)               // gewaehltes (all[0]) zuletzt, damit es gewaehlt bleibt
                cb.use (PatternLibrary::get().at (all[k]).key);
            rebuildList();                                         // Feld "im Projekt" nachfuehren
            refresh();
        }

        void updateDeleteTip()
        {
            const int n = (int) markedAll().size();
            bDelete.setTooltip (n > 1 ? de ("Die ") + juce::String (n) + de (" markierten Patterns l\xc3\xb6schen (mit Nachfrage).")
                                      : de ("Gew\xc3\xa4hltes Pattern l\xc3\xb6schen (mit Nachfrage). Mehrere: Strg- oder Shift-Klick in der Liste."));
        }

        void select (int i)
        {
            if (i < 0 || i >= PatternLibrary::get().size() || PatternLibrary::get().at (i).hidden)
                return;
            commitName();
            const bool listening = previewing().isNotEmpty() && i != selected;
            selected = i;
            marked.clear();
            if (listening && cb.togglePreview)                         // laeuft die Vorschau, spielt gleich das neu gewaehlte
                cb.togglePreview (PatternLibrary::get().at (i).key);
            updateDeleteTip();
            undoStack.clear();
            rebuildList();
            load();
            scrollToSelected();
        }

        // Gewaehltes Pattern ins Grid laden
        void load()
        {
            if (selected >= 0)
            {
                const auto& p = PatternLibrary::get().at (selected);
                st.notes = p.toNotes();
                st.sigNum = p.sigNum;
                st.sigDen = p.sigDen;
            }
            else
            {
                st.notes.clear();
            }
            st.selection.clear();
            st.cursorPpq = 0.0;
            layout.showLanesWithNotes (st.notes);                       // Lanes des Patterns immer sichtbar
            keepView();
            refresh();
        }

        void refresh()
        {
            const bool has = selected >= 0;
            const auto& lib = PatternLibrary::get();
            nameEdit.setText (has ? lib.at (selected).name : juce::String(), juce::dontSendNotification);
            for (auto* c : std::initializer_list<juce::Component*> { &grid, &velo, &bCopy, &bDelete, &bExport, &bUse, &bPlay, &bLock })
                c->setEnabled (has);
            const bool locked = isLocked();
            st.locked = locked;
            grid.updateCursor();
            nameEdit.setReadOnly (locked);
            bBarsMinus.setEnabled (! locked);
            bBarsPlus.setEnabled (! locked);
            bLock.setMarked (has && locked);
            bLock.repaint();
            bLock.setTooltip (locked ? de ("Bearbeiten ist gesperrt, damit sich nichts aus Versehen \xc3\xa4ndert. Klick entsperrt dieses Pattern.")
                                     : de ("Bearbeiten ist offen. Klick sperrt dieses Pattern."));
            hint.setText (locked ? de ("Bearbeiten gesperrt: Das Schloss oben entsperrt dieses Pattern. Aus der Liste ins Hauptfenster ziehen geht trotzdem. "
                                       "Umschalt + Mausrad scrollt die Lanes.")
                                 : de ("Klick setzt oder l\xc3\xb6scht eine Note, Ziehen malt, Rechtsklick l\xc3\xb6scht. Velocity unten ziehen. "
                                       "Umschalt + Mausrad scrollt die Lanes. Strg+Z macht r\xc3\xbc" "ckg\xc3\xa4ngig. Wird sofort gespeichert."),
                          juce::dontSendNotification);
            updatePlay();
            barsLabel.setText (juce::String (bars()) + (bars() == 1 ? " Takt" : " Takte"), juce::dontSendNotification);
            rasterLabel.setText (rasters()[(size_t) st.raster].label, juce::dontSendNotification);
            if (has)
            {
                const auto& p = lib.at (selected);
                info.setText ("Taktart " + juce::String (p.sigNum) + "/" + juce::String (p.sigDen) + juce::String::fromUTF8 (" \xc2\xb7 ")
                                  + juce::String ((int) p.notes.size()) + " Noten" + juce::String::fromUTF8 (" \xc2\xb7 ")
                                  + de ("gespeichert in %APPDATA%\\Drummed\\Patterns"), juce::dontSendNotification);
            }
            else
            {
                info.setText ({}, juce::dontSendNotification);
            }
            updateUse();
            repaintGrid();
            repaint();
        }

        // Ansicht im Fenster: immer das ganze Pattern (kein Bildlauf, kein Zoom)
        void keepView()
        {
            st.startPpq = 0.0;
            st.bars = (double) bars();
        }

        void repaintGrid()
        {
            grid.repaint();
            velo.repaint();
            names.repaint();
        }

        void saveNotes()
        {
            if (selected < 0)
                return;
            auto p = PatternLibrary::get().at (selected);
            p.setNotes (st.notes);
            PatternLibrary::get().update (selected, p);
            ownVersion = PatternLibrary::get().getVersion();
            refresh();
        }

        void undo()
        {
            if (undoStack.empty())
                return;
            st.notes = undoStack.back();
            undoStack.pop_back();
            st.selection.clear();
            saveNotes();
        }

        void setBars (int n)
        {
            if (selected < 0)
                return;
            n = juce::jlimit (1, 16, n);
            auto p = PatternLibrary::get().at (selected);
            if (n == p.bars())
                return;
            undoStack.push_back (st.notes);
            p.lengthPpq = (double) n * p.ppqPerBar();
            p.setNotes (st.notes);                                       // Noten hinter dem neuen Ende fallen weg (Strg+Z holt sie zurueck)
            PatternLibrary::get().update (selected, p);
            ownVersion = PatternLibrary::get().getVersion();
            st.notes = PatternLibrary::get().at (selected).toNotes();
            keepView();
            refresh();
        }

        void setRaster (int r)
        {
            st.raster = juce::jlimit (0, (int) rasters().size() - 1, r);
            refresh();
        }

        void createNew()
        {
            commitName();
            DrumPattern p;
            const auto sig = cb.signature ? cb.signature() : std::pair<int, int> { 4, 4 };
            p.sigNum = juce::jmax (1, sig.first);
            p.sigDen = juce::jmax (1, sig.second);
            p.lengthPpq = p.ppqPerBar();
            p.name = PatternLibrary::get().uniqueName ("Neues Pattern");
            select (PatternLibrary::get().add (std::move (p)));
        }

        void commitName()
        {
            if (selected < 0 || PatternLibrary::get().at (selected).hidden)
                return;
            const auto n = nameEdit.getText().trim();
            if (n.isEmpty())
                nameEdit.setText (PatternLibrary::get().at (selected).name, juce::dontSendNotification);
            else if (n != PatternLibrary::get().at (selected).name)
            {
                PatternLibrary::get().rename (selected, n);
                ownVersion = PatternLibrary::get().getVersion();
            }
        }

        void askDelete()
        {
            const auto all = markedAll();                       // mehrere seit Build 81
            if (all.empty())
                return;
            auto& lib = PatternLibrary::get();
            juce::String what;
            if (all.size() == 1)
                what = de ("\xe2\x80\x9e") + lib.at (all[0]).name + de ("\xe2\x80\x9c in den Papierkorb legen? Die Datei");
            else
            {
                what = juce::String ((int) all.size()) + de (" Patterns in den Papierkorb legen?\n");
                for (size_t k = 0; k < all.size() && k < 12; ++k)
                    what << "\n- " << lib.at (all[k]).name;
                if (all.size() > 12)
                    what << "\n- " << de ("\xe2\x80\xa6 und ") << juce::String ((int) all.size() - 12) << " weitere";
                what << "\n\nDie Dateien";
            }
            auto opts = juce::MessageBoxOptions()
                            .withIconType (juce::MessageBoxIconType::WarningIcon)
                            .withTitle (de (all.size() == 1 ? "Pattern l\xc3\xb6schen" : "Patterns l\xc3\xb6schen"))
                            .withMessage (what + de (" in %APPDATA%\\Drummed\\Patterns ") + (all.size() == 1 ? "wird" : "werden")
                                          + de (" verschoben. Bereits eingesetzte Noten bleiben im Grid."))
                            .withButton (de ("L\xc3\xb6schen"))
                            .withButton ("Abbrechen")
                            .withAssociatedComponent (this);
            juce::AlertWindow::showAsync (opts, [safe = juce::Component::SafePointer<PatternPanel> (this), all] (int result)
            {
                if (safe == nullptr || result != 1)
                    return;
                int failed = 0;
                for (int i : all)
                    failed += PatternLibrary::get().remove (i) ? 0 : 1;
                if (failed > 0)
                    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::WarningIcon)
                                                      .withTitle (de ("L\xc3\xb6schen"))
                                                      .withMessage (juce::String (failed) + de (failed == 1 ? " Datei liess" : " Dateien liessen")
                                                                    + de (" sich nicht in den Papierkorb legen und bleibt erhalten."))
                                                      .withButton ("OK"), nullptr);
                safe->marked.clear();
                safe->selected = -1;
                for (int k = 0; k < PatternLibrary::get().size() && safe->selected < 0; ++k)
                    if (! PatternLibrary::get().at (k).hidden)
                        safe->selected = k;
                safe->undoStack.clear();
                safe->rebuildList();
                safe->load();
            });
        }

        void importFile()
        {
            chooser = std::make_unique<juce::FileChooser> ("Pattern importieren", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                                                           "*.drummedpattern");
            // mehrere Dateien auf einmal (Strg/Shift im Dialog, Wunsch Housi 25.12.2026, Build 80)
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                                      | juce::FileBrowserComponent::canSelectMultipleItems,
                                  [safe = juce::Component::SafePointer<PatternPanel> (this)] (const juce::FileChooser& fc)
            {
                if (safe == nullptr || fc.getResults().isEmpty())
                    return;
                auto& lib = PatternLibrary::get();
                juce::String lastKey;
                juce::StringArray bad;
                for (const auto& f : fc.getResults())
                {
                    const int i = lib.importFrom (f);
                    if (i < 0)
                        bad.add (f.getFileName());
                    else
                        lastKey = lib.at (i).key;
                }
                if (lastKey.isNotEmpty())
                    safe->select (lib.indexForKey (lastKey));
                if (! bad.isEmpty())
                    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::WarningIcon)
                                                      .withTitle ("Import")
                                                      .withMessage (de (bad.size() == 1 ? "Diese Datei ist kein Drummed-Pattern (.drummedpattern):\n"
                                                                                        : "Diese Dateien sind keine Drummed-Patterns (.drummedpattern):\n")
                                                                    + bad.joinIntoString ("\n"))
                                                      .withButton ("OK"), nullptr);
            });
        }

        // Ganzen Ordner importieren (mit Unterordnern), Ordnername = Kategorie (Build 83)
        void importDir()
        {
            chooser = std::make_unique<juce::FileChooser> ("Ordner mit Patterns importieren",
                                                           juce::File::getSpecialLocation (juce::File::userDocumentsDirectory));
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                                  [safe = juce::Component::SafePointer<PatternPanel> (this)] (const juce::FileChooser& fc)
            {
                const auto dir = fc.getResult();
                if (safe == nullptr || ! dir.isDirectory())
                    return;
                juce::StringArray bad;
                const int n = PatternLibrary::get().importFolder (dir, bad);
                safe->category = allCat();
                safe->rebuildList();
                juce::String msg = juce::String (n) + (n == 1 ? " Pattern importiert." : " Patterns importiert.");
                if (n > 0)
                    msg << de (" Jeder Unterordner ist links ein eigener Ordner.");
                if (! bad.isEmpty())
                    msg << de ("\n\nKeine Drummed-Patterns: ") << bad.size() << " Dateien";
                if (n == 0 && bad.isEmpty())
                    msg = de ("In diesem Ordner liegen keine .drummedpattern-Dateien.");
                juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::InfoIcon)
                                                  .withTitle ("Import").withMessage (msg).withButton ("OK"), nullptr);
            });
        }

        void exportFile()
        {
            if (selected < 0)
                return;
            const auto name = juce::File::createLegalFileName (PatternLibrary::get().at (selected).name);
            chooser = std::make_unique<juce::FileChooser> ("Pattern exportieren",
                                                           juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (name + ".drummedpattern"),
                                                           "*.drummedpattern");
            const int i = selected;
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                      | juce::FileBrowserComponent::warnAboutOverwriting,
                                  [i] (const juce::FileChooser& fc)
            {
                auto f = fc.getResult();
                if (f == juce::File())
                    return;
                if (! f.hasFileExtension ("drummedpattern"))
                    f = f.withFileExtension ("drummedpattern");
                PatternLibrary::get().exportTo (i, f);
            });
        }

        // Bibliothek von aussen geaendert (Hauptfenster: aus Auswahl gespeichert, anderes Drummed-Fenster)
        void changeListenerCallback (juce::ChangeBroadcaster*) override
        {
            // Eigene Aenderungen (die Nachricht kommt spaeter, waehrend vielleicht schon weiter gemalt wird) nicht neu laden
            if (PatternLibrary::get().getVersion() == ownVersion)
            {
                rebuildList();
                return;
            }
            if (selected >= PatternLibrary::get().size() || (selected >= 0 && PatternLibrary::get().at (selected).hidden))
                selected = -1;
            rebuildList();
            if (selected >= 0 && st.notes != PatternLibrary::get().at (selected).toNotes())
                load();
            else
                refresh();
        }

        void setTips()
        {
            bNew.setTooltip (de ("Neues leeres Pattern, 1 Takt in der Taktart der Spur. Danach Noten setzen."));
            bCopy.setTooltip (de ("Kopie des gew\xc3\xa4hlten Patterns, danach bearbeitbar."));
            updateDeleteTip();
            bImport.setTooltip (de ("Drummed-Patterns (.drummedpattern) laden, auch mehrere auf einmal (Strg oder Shift im Dialog). Jedes kommt als neues Pattern dazu."));
            bImportDir.setTooltip (de ("Ganzen Ordner mit Unterordnern importieren. Jeder Ordner wird links ein eigener Ordner (Kategorie)."));
            search.setTooltip (de ("Sucht in Name und Ordner. Mehrere W\xc3\xb6rter: alle m\xc3\xbcssen vorkommen. Esc leert."));
            cats.setTooltip (de ("Ordner: Klick zeigt nur dessen Patterns, Rechtsklick benennt ihn um. Im Projekt = Liste rechts im Hauptfenster."));
            listContent.setTooltip (de ("Klick w\xc3\xa4hlt und zeigt das Pattern rechts, Strg-Klick oder Shift-Klick markiert mehrere, Doppelklick holt es ins Projekt. "
                                     "Ziehen setzt es im Hauptfenster ein (Grid oder Song-Spur). Klick auf einen Ordner klappt ihn. Feld rechts in Amber = im Projekt."));
            names.setTooltip (de ("Klick auf ein Instrument w\xc3\xa4hlt und spielt es, Klick auf eine Gruppe klappt sie auf oder zu. Rechts die Note im Ziel-Mapping."));
            bExport.setTooltip (de ("Gew\xc3\xa4hltes Pattern als .drummedpattern speichern (zum Sichern oder Weitergeben)."));
            bUse.setTooltip (de ("Pattern ins Projekt holen (Liste rechts im Hauptfenster) und dort w\xc3\xa4hlen, auch per Doppelklick. Mehrere markiert (Strg/Shift-Klick): alle kommen ins Projekt. "
                                 "Danach aus der Liste ins Grid oder in die Song-Spur ziehen."));
            bPlay.setTooltip (de ("Spielt das Pattern als Schleife im Tempo von Reaper, nochmals Klick stoppt. Den Ton macht das Drum-Plugin nach Drummed. "
                                  "Geht nur, solange Reaper steht, und endet, sobald Reaper startet."));
            bBarsMinus.setTooltip (de ("Pattern k\xc3\xbcrzer (ganze Takte). Noten dahinter fallen weg, Strg+Z holt sie zur\xc3\xbc" "ck."));
            bBarsPlus.setTooltip (de ("Pattern l\xc3\xa4nger (ganze Takte, bis 16)."));
            bRasterMinus.setTooltip (de ("Raster gr\xc3\xb6" "ber (nur Ansicht und Setzen)"));
            bRasterPlus.setTooltip (de ("Raster feiner (nur Ansicht und Setzen)"));
            nameEdit.setTooltip (de ("Name des Patterns, Enter speichert."));
        }

        Callbacks cb;
        int selected = -1;
        std::set<int> marked;                                      // weitere markierte Patterns (Strg/Shift-Klick, Build 81), ohne selected
        int ownVersion = -1;                                       // Stand der Bibliothek nach der letzten eigenen Aenderung
        std::vector<std::vector<Note>> undoStack;

        LaneLayout layout;
        GridState st;
        GridComponent grid { st };
        VelocityComponent velo { st };
        LaneNames names;

        juce::Label title, info, hint, barsLabel, rasterLabel;
        juce::TextEditor nameEdit;
        juce::Viewport listView;
        ListContent listContent;
        CategoryList cats;
        juce::Viewport catView;
        juce::TextEditor search;
        juce::Label countLabel;
        juce::String category = allCat();                         // gewaehlter Ordner im Browser
        std::vector<int> listIndex;                               // sichtbare Patterns in der Reihenfolge der Liste
        std::vector<ListRow> listRows;
        int listHeight = 0;
        juce::StringArray closedCats;
        std::map<juce::String, bool> lockByHand;
        bool dragging = false;
        int tick = 0;
        juce::String seenState;
        std::unique_ptr<juce::FileChooser> chooser;

        DisplayButton bBarsMinus { "-", colPinsel }, bBarsPlus { "+", colPinsel }, bRasterMinus { "-", colAnsicht }, bRasterPlus { "+", colAnsicht };
        DisplayButton bNew { "Neu", colAusgabe }, bCopy { "Kopieren", colAusgabe }, bDelete { de ("L\xc3\xb6schen"), colPinsel },
                      bImport { "Importieren", colInfo }, bImportDir { "Ordner importieren", colInfo }, bExport { "Exportieren", colInfo },
                      bUse { "Ins Projekt", colPinsel }, bPlay { "Abspielen", colTransport }, bLock { "", colHuman };
    };

    inline void openPatternWindow (PatternPanel::Callbacks cb)
    {
        static juce::Component::SafePointer<PanelWindow> window;
        if (reusePanel (window))
            return;
        openDialog (window, new PatternPanel (std::move (cb)), "Patterns", false);
    }
}
