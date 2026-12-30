// Drummed v0.0.13.9 · Build 88 · 2026-12-30 · Pre-Alpha
// Grid-Editor und Velocity-Lane. Beide zeichnen in Entwurfskoordinaten (gleiche Skalierung wie das Hauptfenster).
// Werkzeug Bearbeiten: Klick setzt bzw. loescht eine Note, Ziehen malt bzw. loescht mehrere, Rechtsklick loescht.
// Werkzeug Waehlen: Klick waehlt eine Note (Strg = dazu/weg), Rahmen ziehen markiert mehrere.
// Tastatur (ueber das Hauptfenster): Pfeile bewegen den Cursor, Enter setzt eine Note (Umschalt+Enter setzt und geht weiter),
// Entf/Ruecktaste loescht, Strg+X/C/V schneidet aus, kopiert, fuegt am Cursor ein, Strg+A waehlt alles, Esc hebt die Auswahl auf.
// Mausrad = waagrecht scrollen, Umschalt + Mausrad = Lanes senkrecht, Strg + Mausrad = Grid zoomen (F15, Abweichung vom Regelwerk, siehe RoadMap).
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <vector>
#include <set>
#include "DrumModel.h"
#include "DisplayStyle.h"

namespace Drummed
{
    // Taktkarte (Build 76, Taktartwechsel wie in Reaper): Abschnitte mit gleicher Taktlaenge. Jeder Abschnitt beginnt an einem
    // Taktstrich (qn) mit dem internen Takt-Index bar (0 = erster Takt) und gilt bis zum naechsten Abschnitt, der letzte endlos.
    // Ohne Reaper: ein Abschnitt mit der Taktart des Hosts (wie bisher).
    struct BarMap
    {
        struct Seg { double qn = 0.0; int bar = 0; int num = 4, den = 4; double len = 4.0;   // len = Taktlaenge in Vierteln
                     bool operator== (const Seg& o) const { return std::abs (qn - o.qn) < 1e-9 && bar == o.bar && num == o.num && den == o.den
                                                                   && std::abs (len - o.len) < 1e-9; } };
        std::vector<Seg> segs { Seg {} };

        static BarMap constant (int num, int den)
        {
            BarMap m;
            m.segs[0].num = juce::jmax (1, num);
            m.segs[0].den = juce::jmax (1, den);
            m.segs[0].len = (double) m.segs[0].num * 4.0 / (double) m.segs[0].den;
            return m;
        }
        bool operator== (const BarMap& o) const { return segs == o.segs; }
        bool operator!= (const BarMap& o) const { return ! (segs == o.segs); }

        const Seg& segAt (double qn) const
        {
            size_t i = 0;
            while (i + 1 < segs.size() && segs[i + 1].qn <= qn + 1e-7)
                ++i;
            return segs[i];
        }
        const Seg& segOfBar (int bar) const
        {
            size_t i = 0;
            while (i + 1 < segs.size() && segs[i + 1].bar <= bar)
                ++i;
            return segs[i];
        }
        int barIndex (double qn) const                    // interner Takt-Index an dieser Stelle (vor 0: 0)
        {
            const auto& s = segAt (qn);
            return s.bar + juce::jmax (0, (int) std::floor ((qn - s.qn) / s.len + 1e-7));
        }
        double barQn (int bar) const                      // Anfang eines Takts in Vierteln
        {
            const auto& s = segOfBar (bar);
            return s.qn + (double) (bar - s.bar) * s.len;
        }
        double barStart (double qn) const { return barQn (barIndex (qn)); }
        double barEnd (double qn) const   { return barQn (barIndex (qn) + 1); }
        double barLen (double qn) const   { return segAt (qn).len; }
        double beatLen (double qn) const  { return 4.0 / (double) segAt (qn).den; }
        bool isBarLine (double qn) const  { return std::abs (barStart (qn + 1e-6) - qn) < 1e-5; }
        bool isBeatLine (double qn) const
        {
            const double b = beatLen (qn), off = qn - barStart (qn + 1e-6);
            return std::abs (off - std::round (off / b) * b) < 1e-5;
        }
        double snapToBar (double qn) const                // naechster Taktstrich
        {
            const double a = barStart (qn), e = barQn (barIndex (qn) + 1);
            return qn - a < e - qn ? a : e;
        }
        double addBars (double qn, int n) const          // qn um n Takte verschieben (ab dem Taktstrich, Rest bleibt)
        {
            const int i = barIndex (qn);
            const double rest = qn - barQn (i);
            return juce::jmax (0.0, barQn (juce::jmax (0, i + n)) + rest);
        }
        int barsBetween (double from, double to) const { return barIndex (to - 1e-6) - barIndex (from) + 1; }
    };

    // Gemeinsamer Zustand von Grid, Velocity-Lane und Hauptfenster
    struct GridState
    {
        enum class Tool { edit, select, pattern };

        std::vector<Note> notes;          // Arbeitskopie des Editors (wird nach jeder Aenderung ans Pattern gegeben)
        LaneLayout* layout = nullptr;     // Reihenfolge und zugeklappte Gruppen (gehoert dem Processor)
        Tool tool = Tool::edit;
        double startPpq = 0.0;            // linker Rand in Vierteln
        double bars = 4.0;                // sichtbare Takte (Zoom)
        int raster = defaultRaster;       // Index in rasters(), Standard 1/16
        int selectedLane = 0;             // Lane fuer die Velocity-Lane
        int sigNum = 4, sigDen = 4;       // Taktart vom Host (an der Abspielposition)
        BarMap barMap;                    // Taktstriche (Build 76: Taktartwechsel aus Reaper)
        float scale = 1.0f;               // Entwurf -> Pixel
        double playheadPpq = -1.0;        // < 0: keine Abspielposition
        double editCursor = 0.0;          // Cursor aus der Taktleiste (Einfuegestelle; in Reaper auch dessen Bearbeitungs-Cursor, Build 59)
        double selStart = 0.0, selEnd = 0.0;   // Zeitauswahl (selEnd <= selStart: keine), in Reaper abgeglichen (Build 64)
        bool hasTimeSel() const { return selEnd > selStart + 1e-9; }
        bool marqueeActive = false;       // Rahmen wird gezogen: Ansicht folgt dann nicht der Abspielposition (Build 88)

        // Auswahl (Lane + Zeit als Schluessel) und Tastatur-Cursor
        std::set<std::pair<int, double>> selection;
        int cursorLane = 0;
        double cursorPpq = 0.0;
        std::vector<Note> clipboard;      // Zeiten relativ zur fruehesten Note
        std::vector<Note> stamp;          // Werkzeug Pattern: Noten des gewaehlten Patterns (Zeit ab Pattern-Anfang)
        double stampLen = 0.0;            // Laenge des Patterns in Vierteln

        std::function<void()> onNotesChanged;                         // Noten ans Pattern geben und neu zeichnen
        std::function<void (std::vector<Note> before)> onCommit;      // Schritt fuer Rueckgaengig abschliessen
        std::function<void()> onViewChanged;                          // nur neu zeichnen
        std::function<void()> onGridPress;                            // Klick ins Grid (Songteil-Auswahl aufheben, Build 61)
        std::function<void()> onMoveBegin;                            // markierte Noten werden gegriffen (Build 84: Songteile wandern mit)
        std::function<void (double dt)> onMoveDelta;                  // Verschiebung seit dem Greifen (Viertel)
        std::function<int (int lane, double ppq)> newVelocity;        // Velocity neuer Noten (Humanizer, Build 79), leer = 100
        int velocityFor (int lane, double ppq) const { return newVelocity ? newVelocity (lane, ppq) : 100; }

        double ppqPerBar() const  { return (double) sigNum * 4.0 / (double) sigDen; }
        double ppqPerBeat() const { return 4.0 / (double) sigDen; }
        double viewPpq() const    { return bars * 4.0; }            // Zoom in 4/4-Takten (Build 76: springt nicht bei Taktartwechseln)
        double rasterPpq() const  { return rasters()[(size_t) juce::jlimit (0, (int) rasters().size() - 1, raster)].ppq; }

        // Breite des Feldes, in dem eine Note ab ihrer Zeit mittig gezeichnet wird (Entwurf): eine Rasterzelle, aber hoechstens 16.
        // Feines Raster: Note mittig in der Zelle (Wunsch Housi Build 37). Grobes Raster (z. B. 1/1): Note bleibt an ihrer
        // echten Zeit statt einen halben Takt weiter rechts (fix Build 44).
        static float noteSlot (float cellW)  { return juce::jmin (cellW, 16.0f); }
        static float noteWidth (float cellW) { return juce::jlimit (3.0f, 14.0f, noteSlot (cellW) - 2.0f); }

        // Platz je Note (Index wie notes): Abstand zur naechsten Note derselben Lane in Pixeln (Entwurf), Build 65
        std::vector<float> noteRoom (float W) const
        {
            std::vector<float> room (notes.size(), 1.0e6f);
            std::vector<int> last ((size_t) maxLanes, -1);
            for (int i = 0; i < (int) notes.size(); ++i)
            {
                const int l = notes[(size_t) i].lane;
                if (l < 0 || l >= maxLanes)
                    continue;
                const int p = last[(size_t) l];
                if (p >= 0)
                {
                    const float gap = (float) ((notes[(size_t) i].ppq - notes[(size_t) p].ppq) / viewPpq()) * W;
                    room[(size_t) i] = juce::jmin (room[(size_t) i], gap);
                    room[(size_t) p] = juce::jmin (room[(size_t) p], gap);
                }
                last[(size_t) l] = i;
            }
            return room;
        }

        static std::pair<int, double> key (const Note& n) { return { n.lane, n.ppq }; }
        bool isSelected (const Note& n) const { return selection.count (key (n)) > 0; }

        // Note in der Lane, deren Start in der Rasterzelle liegt (oder -1)
        int findNote (int lane, double cellStart) const
        {
            const double r = rasterPpq(), eps = 1e-6;
            for (int i = 0; i < (int) notes.size(); ++i)
                if (notes[(size_t) i].lane == lane && notes[(size_t) i].ppq >= cellStart - eps && notes[(size_t) i].ppq < cellStart + r - eps)
                    return i;
            return -1;
        }

        double cellAt (double ppq) const
        {
            const double r = rasterPpq();
            return std::floor (ppq / r + 1e-9) * r;
        }

        void changed (const std::vector<Note>& before)
        {
            if (notes == before)
                return;
            sortNotes (notes);
            if (onNotesChanged) onNotesChanged();
            if (onCommit) onCommit (before);
        }

        void view() { if (onViewChanged) onViewChanged(); }

        // ---------- Cursor ----------
        void ensureCursorVisible()
        {
            const double v = viewPpq();
            if (cursorPpq < startPpq)
                startPpq = barMap.barStart (cursorPpq);
            else if (cursorPpq >= startPpq + v)
                startPpq = barMap.barEnd (cursorPpq) - v;
            startPpq = juce::jmax (0.0, startPpq);
        }

        void moveCursor (int laneSteps, int timeSteps)
        {
            if (laneSteps != 0 && layout != nullptr)
            {
                const auto vis = layout->visibleLanes();
                if (! vis.empty())
                {
                    auto it = std::find (vis.begin(), vis.end(), cursorLane);
                    int idx = it == vis.end() ? 0 : (int) (it - vis.begin());
                    idx = juce::jlimit (0, (int) vis.size() - 1, idx + laneSteps);
                    cursorLane = vis[(size_t) idx];
                    selectedLane = cursorLane;
                    layout->ensureLaneVisible (cursorLane);
                }
            }
            if (timeSteps != 0)
                cursorPpq = juce::jmax (0.0, cellAt (cursorPpq) + (double) timeSteps * rasterPpq());
            ensureCursorVisible();
            view();
        }

        // Enter: Note am Cursor setzen (bleibt, wenn schon eine da ist)
        void setAtCursor (bool advance)
        {
            if (layout != nullptr && ! layout->hasLane (cursorLane))
                return;                                              // Lane zugeklappt
            const auto before = notes;
            const double cell = cellAt (cursorPpq);
            if (findNote (cursorLane, cell) < 0)
                notes.push_back ({ cursorLane, cell, velocityFor (cursorLane, cell) });
            changed (before);
            if (advance)
                moveCursor (0, 1);
        }

        void deleteSelectionOrCursor()
        {
            const auto before = notes;
            if (! selection.empty())
            {
                notes.erase (std::remove_if (notes.begin(), notes.end(), [this] (const Note& n) { return isSelected (n); }), notes.end());
                selection.clear();
            }
            else
            {
                const int idx = findNote (cursorLane, cellAt (cursorPpq));
                if (idx >= 0)
                    notes.erase (notes.begin() + idx);
            }
            changed (before);
            view();
        }

        void copySelection()
        {
            clipboard.clear();
            double first = -1.0;
            for (const auto& n : notes)
                if (isSelected (n))
                {
                    if (first < 0.0) first = n.ppq;
                    clipboard.push_back ({ n.lane, n.ppq - first, n.velocity });
                }
        }

        void cutSelection()
        {
            copySelection();
            if (! clipboard.empty())
                deleteSelectionOrCursor();
        }

        // Einfuegen am Cursor (Zeit), Lanes bleiben; gleiche Lane und Zeit wird ersetzt. Eingefuegtes ist danach gewaehlt.
        void paste()
        {
            if (clipboard.empty())
                return;
            const auto before = notes;
            const double at = cellAt (cursorPpq);
            selection.clear();
            for (const auto& c : clipboard)
            {
                const Note n { c.lane, at + c.ppq, c.velocity };
                notes.erase (std::remove_if (notes.begin(), notes.end(), [&] (const Note& o) { return o.lane == n.lane && std::abs (o.ppq - n.ppq) < 1e-6; }), notes.end());
                notes.push_back (n);
                selection.insert (key (n));
            }
            changed (before);
            view();
        }

        // Werkzeug Pattern: Bereich [from, to) mit dem Pattern fuellen (wiederholt, letzte Wiederholung abgeschnitten).
        // In den Lanes, die das Pattern benutzt, werden die Noten im Bereich ersetzt; andere Lanes bleiben unberuehrt.
        // Eingesetzte Noten sind danach gewaehlt. Velocity wie gespeichert (Entscheid Housi 05.12.2026).
        void fillPattern (double from, double to)
        {
            if (stamp.empty() || stampLen <= 0.0 || to <= from)
                return;
            const auto before = notes;
            const double eps = 1e-6;
            std::set<int> used;
            for (const auto& s : stamp)
                used.insert (s.lane);
            notes.erase (std::remove_if (notes.begin(), notes.end(), [&] (const Note& n)
            {
                return used.count (n.lane) > 0 && n.ppq >= from - eps && n.ppq < to - eps;
            }), notes.end());
            selection.clear();
            for (double p = from; p < to - eps; p += stampLen)
                for (const auto& s : stamp)
                {
                    const double at = p + s.ppq;
                    if (at >= to - eps)
                        continue;
                    notes.push_back ({ s.lane, at, s.velocity });
                    selection.insert ({ s.lane, at });
                }
            changed (before);
            view();
        }

        void selectAll()
        {
            selection.clear();
            for (const auto& n : notes)
                selection.insert (key (n));
            view();
        }

        // Mausrad: scrollen, mit Strg zoomen (Ankerpunkt = Mausposition, relX 0..1)
        void wheel (const juce::MouseEvent& e, const juce::MouseWheelDetails& w, float relX)
        {
            // Seitliches Mausrad (deltaX) ohne Vorzeichenwechsel: nach rechts kippen = nach rechts scrollen (fix Build 35, Housi)
            const float d = std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY;
            if (d == 0.0f)
                return;

            // Alt + Mausrad: Hoehen-Zoom der Lanes, Zeile unter der Maus bleibt stehen (Wunsch Housi 06.12.2026, Build 68)
            if (e.mods.isAltDown() && layout != nullptr)
            {
                layout->zoomHeight (d > 0.0f ? 1.15f : 1.0f / 1.15f, juce::jlimit (0.0f, layout->viewH, e.position.y / scale));
                view();
                return;
            }

            // Umschalt + Mausrad: Lanes senkrecht scrollen (wenn nicht alle Platz haben)
            if (e.mods.isShiftDown() && layout != nullptr)
            {
                layout->scrollBy (-d * 80.0f);
                view();
                return;
            }

            if (e.mods.isCtrlDown() || e.mods.isCommandDown())
            {
                const double anchor = startPpq + (double) relX * viewPpq();
                bars = juce::jlimit (1.0, 32.0, bars * (d > 0.0f ? 1.0 / 1.25 : 1.25));
                startPpq = juce::jmax (0.0, anchor - (double) relX * viewPpq());
            }
            else
            {
                startPpq = juce::jmax (0.0, startPpq - (double) d * viewPpq() * 0.5);
            }
            view();
        }
    };

    // ---------- Grid ----------
    class GridComponent : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
    {
    public:
        explicit GridComponent (GridState& s) : st (s) { updateCursor(); }

        void updateCursor()
        {
            setMouseCursor (st.tool == GridState::Tool::edit ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::NormalCursor);
            setTooltip (st.tool == GridState::Tool::edit
                ? juce::String::fromUTF8 ("Bearbeiten: Klick setzt oder l\xc3\xb6scht eine Note, Ziehen malt, Rechtsklick l\xc3\xb6scht. "
                                          "Auf der Kopfzeile einer Gruppe gilt die oberste Lane. Mausrad scrollt, Strg + Mausrad zoomt.")
                : st.tool == GridState::Tool::pattern
                ? juce::String::fromUTF8 ("Pattern: Bereich im Grid aufziehen, das Pattern wird darin wiederholt. Klick ohne Ziehen setzt es einmal. "
                                          "In den Lanes des Patterns werden die Noten im Bereich ersetzt.")
                : juce::String::fromUTF8 ("W\xc3\xa4hlen: Klick w\xc3\xa4hlt eine Note (Strg = dazu/weg), Rahmen ziehen markiert mehrere. "
                                          "Strg+X/C/V, Entf l\xc3\xb6scht, Pfeile bewegen den Cursor, Enter setzt."));
        }

        void paint (juce::Graphics& g) override
        {
            if (st.layout == nullptr)
                return;
            const auto& lay = *st.layout;
            const float s = st.scale;
            g.addTransform (juce::AffineTransform::scale (s));
            const float W = (float) getWidth() / s, H = (float) getHeight() / s;
            const double view = st.viewPpq();
            auto xOf = [&] (double ppq) { return (float) ((ppq - st.startPpq) / view) * W; };
            // Nur zeichnen, was im neu zu zeichnenden Bereich liegt (z. B. schmaler Streifen um die Abspiellinie)
            const auto clip = g.getClipBounds().toFloat().expanded (3.0f);

            // Zeilen: Gruppenkoepfe (zugeklappt mit eigener Notenzeile), Lanes, ausgewaehlte Lane
            for (const auto& r : lay.rows)
            {
                if (r.y + r.h < clip.getY() || r.y > clip.getBottom())
                    continue;
                if (r.header)
                {
                    g.setColour (lay.collapsed[(size_t) r.group] ? groupColour (r.group).withAlpha (0.06f) : juce::Colour (0x06ffffff));
                    g.fillRect (0.0f, r.y, W, r.h);
                }
                else if (r.lane == st.selectedLane)
                {
                    g.setColour (laneColour (r.lane).withAlpha (0.07f));
                    g.fillRect (0.0f, r.y, W, r.h);
                }
                g.setColour (juce::Colour (0x1cffffff));
                g.fillRect (0.0f, r.y + r.h - 1.0f, W, 1.0f);
            }

            // Senkrechte Linien: Takt, Schlag, Raster (Rasterlinien nur, wenn sie nicht zu dicht stehen)
            const double r = st.rasterPpq();
            const bool showRaster = (r / view) * W >= 4.0;
            const double first = std::floor (st.startPpq / r) * r;
            for (double p = first; p <= st.startPpq + view + 1e-9; p += r)
            {
                const float x = xOf (p);
                if (x < clip.getX() || x > clip.getRight())
                    continue;
                const bool isBar = st.barMap.isBarLine (p);                   // Taktkarte (Build 76), Taktstriche unten
                const bool isBeat = st.barMap.isBeatLine (p);
                if (isBar || (! isBeat && ! showRaster))
                    continue;
                g.setColour (juce::Colours::white.withAlpha (isBeat ? 0.15f : 0.07f));
                g.fillRect (x, 0.0f, 1.0f, H);
            }
            // Taktstriche aus der Taktkarte (auch wenn sie nicht auf dem Raster liegen, z. B. 7/8 mit Raster 1/4)
            for (int b = st.barMap.barIndex (st.startPpq); st.barMap.barQn (b) <= st.startPpq + view + 1e-9; ++b)
            {
                const float x = xOf (st.barMap.barQn (b));
                if (x >= clip.getX() - 2.0f && x <= clip.getRight() + 2.0f)
                {
                    g.setColour (juce::Colours::white.withAlpha (0.32f));
                    g.fillRect (x, 0.0f, 1.5f, H);
                }
            }

            // Taktnummern stehen seit Build 59 in der Taktleiste ueber dem Grid (Hauptfenster)

            // Noten: Gruppenfarbe, Helligkeit = Velocity, gewaehlt = weisser Rand. Zugeklappte Gruppen: kleine Marken im Gruppenkopf.
            // Noten mittig in ihrer Rasterzelle (Wunsch Housi 05.12.2026)
            const float cellW = (float) (r / view) * W;
            const float slotW = GridState::noteSlot (cellW), noteW = GridState::noteWidth (cellW);

            // Platz je Note: Abstand zur naechsten Note derselben Lane in Pixeln. Bei grobem Raster (z. B. 1/4) und dichten
            // Schlaegen (1/16) wird die Note schmaler, damit eine Luecke bleibt (Meldung Housi 06.12.2026, Build 65)
            const auto room = st.noteRoom (W);

            for (int ni = 0; ni < (int) st.notes.size(); ++ni)
            {
                const auto& n = st.notes[(size_t) ni];
                const float space = room[(size_t) ni];
                const float wN = juce::jmin (noteW, juce::jmax (2.0f, space - 2.0f));   // mind. 1 bis 2 Pixel Luecke
                const float sN = juce::jmin (slotW, space);
                if (n.ppq < st.startPpq - r || n.ppq > st.startPpq + view)
                    continue;
                const float nx = xOf (n.ppq);
                if (nx + slotW < clip.getX() || nx > clip.getRight())
                    continue;
                const auto c = laneColour (n.lane);
                const float ly = lay.laneY (n.lane);
                if (! lay.hasLane (n.lane))
                {
                    if (! lay.hasHeader (laneDefs()[(size_t) n.lane].group))
                        continue;
                    const float hy = lay.headerY (laneDefs()[(size_t) n.lane].group);
                    g.setColour (c.withAlpha (0.3f + 0.5f * (float) n.velocity / 127.0f));
                    const float mw = juce::jmin (juce::jmax (2.0f, noteW * 0.6f), wN);
                    const auto mark = juce::Rectangle<float> (xOf (n.ppq) + (sN - mw) * 0.5f, hy + 4.0f, mw, groupHeaderH - 8.0f);
                    g.fillRoundedRectangle (mark, 1.5f);
                    if (st.isSelected (n))                       // gewaehlt auch im eingeklappten Gruppenkopf sichtbar (Build 60)
                    {
                        g.setColour (juce::Colours::white);
                        g.drawRoundedRectangle (mark.expanded (1.0f), 2.0f, 1.2f);
                    }
                    continue;
                }
                const auto rect = juce::Rectangle<float> (xOf (n.ppq) + (sN - wN) * 0.5f, ly + 3.0f, wN, st.layout->laneH - 6.0f);
                const bool tight = space < noteW + 5.0f;                 // eng: kein Schein, der die Luecke fuellt
                if (! tight)
                {
                    g.setColour (c.withAlpha (0.25f));
                    g.fillRoundedRectangle (rect.expanded (1.5f), 4.0f);
                }
                g.setColour (c.withAlpha (0.35f + 0.65f * (float) n.velocity / 127.0f));
                g.fillRoundedRectangle (rect, juce::jmin (3.0f, wN * 0.4f));
                if (st.isSelected (n))
                {
                    g.setColour (juce::Colours::white);
                    if (tight)
                        g.drawRoundedRectangle (rect, juce::jmin (3.0f, wN * 0.4f), 1.0f);
                    else
                        g.drawRoundedRectangle (rect.expanded (1.0f), 3.5f, 1.5f);
                }
            }

            // Tastatur-Cursor: Rasterzelle mit Rand in Akzentfarbe
            const float cy = lay.laneY (st.cursorLane);
            if (lay.hasLane (st.cursorLane) && hasKeyboardContext())
            {
                const double cell = st.cellAt (st.cursorPpq);
                const auto cr = juce::Rectangle<float> (xOf (cell), cy + 1.0f, juce::jmax (4.0f, (float) (r / view) * W), st.layout->laneH - 2.0f);
                g.setColour (accent.withAlpha (0.18f));
                g.fillRect (cr);
                g.setColour (accent);
                g.drawRect (cr, 1.2f);
            }

            // Werkzeug Pattern: aufgezogener Bereich
            if (mode == Mode::range)
            {
                const auto rg = rangePpq();
                const float x1 = xOf (rg.first), x2 = xOf (rg.second);
                g.setColour (accent.withAlpha (0.14f));
                g.fillRect (x1, 0.0f, x2 - x1, H);
                g.setColour (accent);
                g.drawRect (juce::Rectangle<float> (x1, 0.0f, x2 - x1, H), 1.5f);
            }

            // Rahmen beim Markieren
            if (! marquee.isEmpty())
            {
                g.setColour (accent.withAlpha (0.12f));
                g.fillRect (marquee);
                g.setColour (accent);
                g.drawRect (marquee, 1.0f);
            }

            // Zeitauswahl: leicht hinterlegt, Raender als Linien (Build 64)
            if (st.hasTimeSel() && st.selEnd > st.startPpq && st.selStart < st.startPpq + view)
            {
                const float x1 = xOf (st.selStart), x2 = xOf (st.selEnd);
                g.setColour (juce::Colours::white.withAlpha (0.05f));
                g.fillRect (x1, 0.0f, x2 - x1, H);
                g.setColour (juce::Colours::white.withAlpha (0.35f));
                g.fillRect (x1, 0.0f, 1.0f, H);
                g.fillRect (x2 - 1.0f, 0.0f, 1.0f, H);
            }

            // Cursor aus der Taktleiste: feine Linie (die Abspielposition darueber ist breiter)
            if (st.editCursor >= st.startPpq && st.editCursor <= st.startPpq + view)
            {
                g.setColour (accent.withAlpha (0.7f));
                g.fillRect (xOf (st.editCursor) - 0.5f, 0.0f, 1.0f, H);
            }

            // Abspielposition
            if (st.playheadPpq >= st.startPpq && st.playheadPpq <= st.startPpq + view)
            {
                const float px = xOf (st.playheadPpq);
                g.setColour (accent.withAlpha (0.25f));
                g.fillRect (px - 3.0f, 0.0f, 7.0f, H);
                g.setColour (accent);
                g.fillRect (px - 1.0f, 0.0f, 2.0f, H);
            }
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            if (auto* p = getParentComponent())
                p->grabKeyboardFocus();                          // fuer Tastatur-Befehle
            if (st.onGridPress)
                st.onGridPress();

            before = st.notes;
            const auto d = e.position / st.scale;
            dragStart = d;
            mode = Mode::none;
            if (st.layout == nullptr)
                return;

            const int lane = st.layout->editLaneAt (d.y);   // Gruppenkopf = oberste Lane der Gruppe
            const double cell = st.cellAt (ppqAt (d.x));
            if (lane >= 0)
            {
                st.cursorLane = lane;
                st.cursorPpq = juce::jmax (0.0, cell);
                st.selectedLane = lane;
            }

            if (st.tool == GridState::Tool::pattern)
            {
                if (st.stamp.empty())
                    return;
                mode = Mode::range;
                rangeStart = rangeEnd = juce::jmax (0.0, cell);
                st.view();
                return;
            }

            if (st.tool == GridState::Tool::select)
            {
                // Treffer: eine Note der Lane, im eingeklappten Gruppenkopf alle Noten der Gruppe in dieser Zelle (Build 60)
                std::vector<std::pair<int, double>> hits;
                const int grp = collapsedGroupAt (d.y);
                for (const auto& n : st.notes)
                {
                    const bool inCell = n.ppq >= cell - 1e-6 && n.ppq < cell + st.rasterPpq() - 1e-6;
                    if (inCell && (grp >= 0 ? laneDefs()[(size_t) n.lane].group == grp : n.lane == lane))
                        hits.push_back (GridState::key (n));
                }
                if (lane >= 0 && ! hits.empty())
                {
                    bool allSelected = true;
                    for (const auto& k : hits)
                        allSelected = allSelected && st.selection.count (k) > 0;
                    if (e.mods.isCtrlDown() || e.mods.isCommandDown())
                    {
                        for (const auto& k : hits)
                            if (allSelected) st.selection.erase (k);
                            else             st.selection.insert (k);
                    }
                    else if (! allSelected)
                    {
                        st.selection = std::set<std::pair<int, double>> (hits.begin(), hits.end());
                    }
                    // Greifen einer markierten Note: Ziehen verschiebt alle markierten (Wunsch Housi 06.12.2026, Build 66)
                    if (! (e.mods.isCtrlDown() || e.mods.isCommandDown()) || ! allSelected)
                    {
                        mode = Mode::moveSel;
                        moveCell = cell;
                        moveLane = lane;
                        origSel = st.selection;
                        lastDt = 0.0;
                        lastDl = 0;
                        if (st.onMoveBegin)
                            st.onMoveBegin();
                    }
                    st.view();
                    return;
                }
                if (! (e.mods.isCtrlDown() || e.mods.isCommandDown()))
                    st.selection.clear();
                mode = Mode::marquee;
                marqueeBase = st.selection;
                beginMarquee (d);
                st.view();
                return;
            }

            if (lane < 0)
                return;
            mode = (e.mods.isRightButtonDown() || st.findNote (lane, cell) >= 0) ? Mode::erase : Mode::paint;
            apply (d);
        }

        void mouseDrag (const juce::MouseEvent& e) override
        {
            const auto d = e.position / st.scale;
            if (mode == Mode::range)
            {
                rangeEnd = juce::jmax (0.0, st.cellAt (ppqAt (d.x)));
                st.view();
                return;
            }
            if (mode == Mode::marquee)
            {
                lastDrag = d;
                updateMarquee();
                st.view();
            }
            else if (mode == Mode::moveSel)
                moveSelection (d);
            else if (mode != Mode::none)
                apply (d);
        }

        // Markierte Noten verschieben: waagrecht im Raster, senkrecht um so viele sichtbare Lanes wie die Maus (eingeklappte
        // Gruppen bleiben in ihrer Lane). Am Ziel liegende Noten werden ersetzt. Gerechnet immer ab dem Stand beim Greifen.
        void moveSelection (juce::Point<float> d)
        {
            if (st.layout == nullptr)
                return;
            const auto vis = st.layout->visibleLanes();
            auto indexOf = [&vis] (int l) { auto it = std::find (vis.begin(), vis.end(), l); return it == vis.end() ? -1 : (int) (it - vis.begin()); };

            std::vector<Note> sel, rest;
            for (const auto& n : before)
                (origSel.count (GridState::key (n)) > 0 ? sel : rest).push_back (n);
            if (sel.empty())
                return;

            double dt = st.cellAt (ppqAt (d.x)) - moveCell;
            double minPpq = sel.front().ppq;
            for (const auto& n : sel)
                minPpq = juce::jmin (minPpq, n.ppq);
            dt = juce::jmax (dt, -minPpq);

            int dl = 0;
            const int startIdx = indexOf (moveLane), targetIdx = indexOf (st.layout->editLaneAt (d.y));
            if (startIdx >= 0 && targetIdx >= 0)
                dl = targetIdx - startIdx;
            if (std::abs (dt - lastDt) < 1e-9 && dl == lastDl)
                return;
            lastDt = dt;
            lastDl = dl;

            std::set<std::pair<int, double>> newSel;
            std::vector<Note> moved;
            for (const auto& n : sel)
            {
                const int i = indexOf (n.lane);
                const int newLane = (i >= 0 && ! vis.empty()) ? vis[(size_t) juce::jlimit (0, (int) vis.size() - 1, i + dl)] : n.lane;
                moved.push_back ({ newLane, n.ppq + dt, n.velocity });
                newSel.insert ({ newLane, n.ppq + dt });
            }
            rest.erase (std::remove_if (rest.begin(), rest.end(), [&] (const Note& x) { return newSel.count (GridState::key (x)) > 0; }), rest.end());
            for (const auto& n : moved)
                rest.push_back (n);
            sortNotes (rest);
            st.notes = std::move (rest);
            st.selection = std::move (newSel);
            if (st.onMoveDelta)
                st.onMoveDelta (dt);
            if (st.onNotesChanged)
                st.onNotesChanged();
        }

        void mouseUp (const juce::MouseEvent&) override
        {
            if (mode == Mode::range)
            {
                const auto rg = rangePpq();
                mode = Mode::none;
                st.fillPattern (rg.first, rg.second);
                return;
            }
            if ((mode == Mode::paint || mode == Mode::erase || mode == Mode::moveSel) && st.notes != before && st.onCommit)
                st.onCommit (before);
            stopTimer();
            st.marqueeActive = false;
            mode = Mode::none;
            marquee = {};
            st.view();
        }

        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
        {
            st.wheel (e, w, juce::jlimit (0.0f, 1.0f, e.position.x / (float) juce::jmax (1, getWidth())));
            if (mode == Mode::marquee)                               // Rahmen offen: er waechst mit (Build 88)
            {
                lastDrag = e.position / st.scale;
                updateMarquee();
                st.view();
            }
        }

    private:
        enum class Mode { none, paint, erase, marquee, range, moveSel };

        // Bereich des Pattern-Werkzeugs: Start- bis einschliesslich End-Rasterzelle; ohne Ziehen genau eine Pattern-Laenge
        std::pair<double, double> rangePpq() const
        {
            const double a = juce::jmin (rangeStart, rangeEnd), b = juce::jmax (rangeStart, rangeEnd);
            if (std::abs (b - a) < 1e-9)
                return { a, a + st.stampLen };
            return { a, b + st.rasterPpq() };
        }

        bool hasKeyboardContext() const
        {
            auto* p = getParentComponent();
            return p != nullptr && p->hasKeyboardFocus (true);
        }

        double ppqAt (float designX) const
        {
            const float W = (float) getWidth() / st.scale;
            return st.startPpq + (double) (designX / W) * st.viewPpq();
        }

        // Gruppe, deren eingeklappter Kopf an dieser Hoehe liegt (oder -1)
        int collapsedGroupAt (float y) const
        {
            if (st.layout == nullptr)
                return -1;
            for (const auto& r : st.layout->rows)
                if (r.header && y >= r.y && y < r.y + r.h)
                    return st.layout->collapsed[(size_t) r.group] ? r.group : -1;
            return -1;
        }

        // ---------- Rahmen (Build 88, Wunsch Housi 30.12.2026) ----------
        // Der Startpunkt haengt an Zeit und Zeile, nicht am Bildschirm. So bleibt er beim Scrollen und Zoomen stehen.
        void beginMarquee (juce::Point<float> d)
        {
            anchorPpq = ppqAt (d.x);
            anchorContentY = d.y + st.layout->scrollY;
            anchorHasRow = false;
            if (const auto* r = st.layout->rowAt (d.y))
            {
                anchorRow = *r;
                anchorFrac = (d.y - r->y) / juce::jmax (1.0f, r->h);
                anchorHasRow = true;
            }
            lastDrag = d;
            edgeArmed = false;
            lastTick = juce::Time::getMillisecondCounterHiRes();
            st.marqueeActive = true;
            startTimerHz (50);
        }

        float anchorY() const
        {
            if (anchorHasRow)
                for (const auto& r : st.layout->rows)
                    if (r.header == anchorRow.header && r.group == anchorRow.group && r.lane == anchorRow.lane)
                        return r.y + anchorFrac * r.h;
            return anchorContentY - st.layout->scrollY;
        }

        void updateMarquee()
        {
            const float W = (float) getWidth() / st.scale;
            const float ax = (float) ((anchorPpq - st.startPpq) / st.viewPpq()) * W;
            marquee = juce::Rectangle<float> (juce::Point<float> (ax, anchorY()), lastDrag);
            updateMarqueeSelection();
        }

        // Nahe am linken oder rechten Rand (und darueber hinaus) laeuft die Ansicht mit, je naeher desto schneller.
        // Senkrecht erst, wenn die Maus oben oder unten aus dem Grid geht.
        void timerCallback() override
        {
            const double now = juce::Time::getMillisecondCounterHiRes();
            const double dt = juce::jlimit (0.0, 0.1, (now - lastTick) / 1000.0);
            lastTick = now;
            if (mode != Mode::marquee || st.layout == nullptr)
            {
                stopTimer();
                return;
            }
            constexpr float zone = 36.0f;
            const float W = (float) getWidth() / st.scale, H = (float) getHeight() / st.scale;
            const float left = zone - lastDrag.x, right = lastDrag.x - (W - zone);
            if ((left <= 0.0f && right <= 0.0f) || lastDrag.x < 0.0f || lastDrag.x > W
                || std::abs (lastDrag.x - dragStart.x) > 12.0f)
                edgeArmed = true;                                    // Start nahe am Rand: nicht sofort loslaufen

            const double oldStart = st.startPpq;
            const float oldScroll = st.layout->scrollY;
            if (edgeArmed && (left > 0.0f || right > 0.0f))
            {
                const double depth = juce::jmin (3.0, (double) juce::jmax (left, right) / zone);
                const double step = (0.15 + 0.6 * depth) * st.viewPpq() * dt;       // Fensterbreiten pro Sekunde
                if (left > 0.0f)
                    st.startPpq = juce::jmax (0.0, st.startPpq - step);
                else
                {
                    double last = 0.0;
                    for (const auto& n : st.notes)
                        last = juce::jmax (last, n.ppq);
                    const double limit = juce::jmax (st.startPpq, last - st.viewPpq() * 0.5);   // nicht endlos ueber die letzte Note hinaus
                    st.startPpq = juce::jmin (limit, st.startPpq + step);
                }
            }
            if (lastDrag.y < 0.0f)
                st.layout->scrollBy (-(float) (dt * 300.0));
            else if (lastDrag.y > H)
                st.layout->scrollBy ((float) (dt * 300.0));

            if (st.startPpq != oldStart || st.layout->scrollY != oldScroll)
            {
                updateMarquee();
                st.view();
            }
        }

        void updateMarqueeSelection()
        {
            st.selection = marqueeBase;
            const float W = (float) getWidth() / st.scale;
            for (const auto& n : st.notes)
            {
                const float cellW = (float) (st.rasterPpq() / st.viewPpq()) * W;
                const float noteW = GridState::noteWidth (cellW);
                const float x = (float) ((n.ppq - st.startPpq) / st.viewPpq()) * W + (GridState::noteSlot (cellW) - noteW) * 0.5f;
                juce::Rectangle<float> rect;
                if (st.layout->hasLane (n.lane))
                    rect = { x, st.layout->laneY (n.lane) + 3.0f, noteW, st.layout->laneH - 6.0f };
                else if (st.layout->hasHeader (laneDefs()[(size_t) n.lane].group))
                    rect = { x, st.layout->headerY (laneDefs()[(size_t) n.lane].group) + 3.0f, noteW, groupHeaderH - 6.0f };   // eingeklappt: Marke im Gruppenkopf (Build 60)
                else
                    continue;
                if (marquee.intersects (rect))
                    st.selection.insert (GridState::key (n));
            }
        }

        void apply (juce::Point<float> d)
        {
            const int lane = st.layout->editLaneAt (d.y);
            if (lane < 0)
                return;
            const double cell = st.cellAt (ppqAt (d.x));
            if (cell < 0.0)
                return;

            st.selectedLane = lane;
            const int idx = st.findNote (lane, cell);
            bool changedNow = false;
            if (mode == Mode::paint && idx < 0)
            {
                st.notes.push_back ({ lane, cell, st.velocityFor (lane, cell) });
                sortNotes (st.notes);
                changedNow = true;
            }
            else if (mode == Mode::erase && idx >= 0)
            {
                st.selection.erase (GridState::key (st.notes[(size_t) idx]));
                st.notes.erase (st.notes.begin() + idx);
                changedNow = true;
            }

            if (changedNow && st.onNotesChanged)
                st.onNotesChanged();
            else
                st.view();
        }

        GridState& st;
        Mode mode = Mode::none;
        std::vector<Note> before;
        juce::Point<float> dragStart;
        juce::Rectangle<float> marquee;
        double anchorPpq = 0.0, lastTick = 0.0;       // Rahmen: Startpunkt in Zeit und Zeile (Build 88)
        float anchorContentY = 0.0f, anchorFrac = 0.0f;
        LaneLayout::Row anchorRow {};
        bool anchorHasRow = false, edgeArmed = false;
        juce::Point<float> lastDrag;
        std::set<std::pair<int, double>> marqueeBase;
        double rangeStart = 0.0, rangeEnd = 0.0;
        double moveCell = 0.0, lastDt = 0.0;          // Verschieben markierter Noten (Build 66)
        int moveLane = -1, lastDl = 0;
        std::set<std::pair<int, double>> origSel;
    };

    // ---------- Velocity-Lane ----------
    // Zeigt die Velocity der Noten in der gewaehlten Lane. Ziehen setzt die Hoehe (1 bis 127) der Noten unter der Maus.
    class VelocityComponent : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit VelocityComponent (GridState& s) : st (s)
        {
            setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
            setTooltip (juce::String::fromUTF8 ("Velocity der markierten Noten (alle Lanes), ohne Markierung der gew\xc3\xa4hlten Lane: "
                                                "H\xc3\xb6he ziehen \xc3\xa4ndert die Lautst\xc3\xa4rke (1 bis 127)."));
        }

        void paint (juce::Graphics& g) override
        {
            const float s = st.scale;
            g.addTransform (juce::AffineTransform::scale (s));
            const float W = (float) getWidth() / s, H = (float) getHeight() / s;
            const double view = st.viewPpq();
            g.setColour (juce::Colour (0x1cffffff));
            for (int i = 1; i < 4; ++i)
                g.fillRect (0.0f, H * (float) i / 4.0f, W, 1.0f);

            // Sind Noten markiert, zeigt die Lane alle markierten (Farbe je Lane), sonst die gewaehlte Lane (Build 62)
            const bool sel = showsSelection();
            const auto room = st.noteRoom (W);
            const float slotW = GridState::noteSlot ((float) (st.rasterPpq() / view) * W);
            for (int ni = 0; ni < (int) st.notes.size(); ++ni)
            {
                const auto& n = st.notes[(size_t) ni];
                if ((sel ? ! st.isSelected (n) : n.lane != st.selectedLane) || n.ppq < st.startPpq || n.ppq > st.startPpq + view)
                    continue;
                const auto c = laneColour (n.lane);
                // mittig unter der Note im Grid (Platz wie dort, Build 65)
                const float space = room[(size_t) ni];
                const float cx = (float) ((n.ppq - st.startPpq) / view) * W + juce::jmin (slotW, space) * 0.5f;
                const float bw = juce::jlimit (2.0f, 8.0f, space - 2.0f);
                const float h = (H - 8.0f) * (float) n.velocity / 127.0f;
                g.setColour (c.withAlpha (0.85f));
                g.fillRoundedRectangle (cx - juce::jmin (2.0f, bw * 0.5f), H - 4.0f - h, juce::jmin (4.0f, bw), h, 1.0f);
                g.setColour (! sel && st.isSelected (n) ? accent : juce::Colours::white.withAlpha (0.8f));
                g.fillRoundedRectangle (cx - bw * 0.5f, H - 6.0f - h, bw, 4.0f, 1.5f);
            }
        }

        bool showsSelection() const { return ! st.selection.empty(); }

        void mouseDown (const juce::MouseEvent& e) override
        {
            if (auto* p = getParentComponent())
                p->grabKeyboardFocus();
            before = st.notes;
            apply (e.position / st.scale);
        }

        void mouseDrag (const juce::MouseEvent& e) override { apply (e.position / st.scale); }

        void mouseUp (const juce::MouseEvent&) override
        {
            if (st.notes != before && st.onCommit)
                st.onCommit (before);
        }

        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
        {
            st.wheel (e, w, juce::jlimit (0.0f, 1.0f, e.position.x / (float) juce::jmax (1, getWidth())));
        }

    private:
        void apply (juce::Point<float> d)
        {
            const float W = (float) getWidth() / st.scale, H = (float) getHeight() / st.scale;
            const double ppq = st.startPpq + (double) (d.x / W) * st.viewPpq();
            const double cell = st.cellAt (ppq), r = st.rasterPpq();
            const int v = juce::jlimit (1, 127, juce::roundToInt ((1.0f - (d.y - 4.0f) / (H - 8.0f)) * 127.0f));
            bool changedNow = false;
            // Markierte Noten: alle markierten in dieser Rasterzelle (alle Lanes), sonst die Note der gewaehlten Lane (Build 62)
            for (auto& n : st.notes)
            {
                const bool inCell = n.ppq >= cell - 1e-6 && n.ppq < cell + r - 1e-6;
                const bool hit = showsSelection() ? st.isSelected (n) : n.lane == st.selectedLane;
                if (inCell && hit && n.velocity != v)
                {
                    n.velocity = v;
                    changedNow = true;
                }
            }
            if (changedNow && st.onNotesChanged)
                st.onNotesChanged();
        }

        GridState& st;
        std::vector<Note> before;
    };
}
