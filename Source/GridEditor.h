// Drummed v0.0.3.3 · Build 27 · 2026-11-28 · Pre-Alpha
// Grid-Editor und Velocity-Lane. Beide zeichnen in Entwurfskoordinaten (gleiche Skalierung wie das Hauptfenster).
// Bedienung: Klick setzt bzw. loescht eine Note, Ziehen malt bzw. loescht mehrere, Rechtsklick loescht.
// Mausrad = waagrecht scrollen, Strg + Mausrad = Grid zoomen (F15, Abweichung vom Regelwerk, siehe RoadMap).
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <vector>
#include "DrumModel.h"
#include "DisplayStyle.h"

namespace Drummed
{
    // Gemeinsamer Zustand von Grid, Velocity-Lane und Hauptfenster
    struct GridState
    {
        std::vector<Note> notes;          // Arbeitskopie des Editors (wird nach jeder Aenderung ans Pattern gegeben)
        double startPpq = 0.0;            // linker Rand in Vierteln
        double bars = 4.0;                // sichtbare Takte (Zoom)
        int raster = defaultRaster;       // Index in rasters(), Standard 1/16
        int selectedLane = 0;             // Lane fuer die Velocity-Lane
        int sigNum = 4, sigDen = 4;       // Taktart vom Host
        float scale = 1.0f;               // Entwurf -> Pixel
        double playheadPpq = -1.0;        // < 0: keine Abspielposition

        std::function<void()> onNotesChanged;                         // Noten ans Pattern geben und neu zeichnen
        std::function<void (std::vector<Note> before)> onCommit;      // Schritt fuer Rueckgaengig abschliessen
        std::function<void()> onViewChanged;                          // nur neu zeichnen

        double ppqPerBar() const  { return (double) sigNum * 4.0 / (double) sigDen; }
        double ppqPerBeat() const { return 4.0 / (double) sigDen; }
        double viewPpq() const    { return bars * ppqPerBar(); }
        double rasterPpq() const  { return rasters()[(size_t) juce::jlimit (0, (int) rasters().size() - 1, raster)].ppq; }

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

        // Mausrad: scrollen, mit Strg zoomen (Ankerpunkt = Mausposition, relX 0..1)
        void wheel (const juce::MouseEvent& e, const juce::MouseWheelDetails& w, float relX)
        {
            const float d = std::abs (w.deltaX) > std::abs (w.deltaY) ? -w.deltaX : w.deltaY;
            if (d == 0.0f)
                return;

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
            if (onViewChanged)
                onViewChanged();
        }
    };

    // ---------- Grid ----------
    class GridComponent : public juce::Component
    {
    public:
        explicit GridComponent (GridState& s) : st (s)
        {
            setMouseCursor (juce::MouseCursor::CrosshairCursor);
        }

        void paint (juce::Graphics& g) override
        {
            const float s = st.scale;
            g.addTransform (juce::AffineTransform::scale (s));
            const float W = (float) getWidth() / s, H = (float) getHeight() / s;
            const double view = st.viewPpq();
            auto xOf = [&] (double ppq) { return (float) ((ppq - st.startPpq) / view) * W; };

            // Gruppenbaender, ausgewaehlte Lane, Trennlinien
            for (int gi = 0; gi < (int) groupDefs().size(); ++gi)
            {
                g.setColour (juce::Colour (0x06ffffff));
                g.fillRect (0.0f, groupHeaderY (gi), W, groupHeaderH);
            }
            for (int i = 0; i < numLanes(); ++i)
            {
                const float y = laneRowY (i);
                if (i == st.selectedLane)
                {
                    g.setColour (laneColour (i).withAlpha (0.07f));
                    g.fillRect (0.0f, y, W, laneRowH);
                }
                g.setColour (juce::Colour (0x1cffffff));
                g.fillRect (0.0f, y + laneRowH - 1.0f, W, 1.0f);
            }

            // Senkrechte Linien: Takt, Schlag, Raster (Rasterlinien nur, wenn sie nicht zu dicht stehen).
            // Etwas kraeftiger als im ersten Entwurf (Wunsch Housi, 28.11.2026).
            const double r = st.rasterPpq(), bar = st.ppqPerBar(), beat = st.ppqPerBeat();
            const bool showRaster = (r / view) * W >= 4.0;
            const double first = std::floor (st.startPpq / r) * r;
            for (double p = first; p <= st.startPpq + view + 1e-9; p += r)
            {
                const float x = xOf (p);
                const bool isBar = std::abs (std::fmod (p + 1e-7, bar)) < 1e-6;
                const bool isBeat = std::abs (std::fmod (p + 1e-7, beat)) < 1e-6;
                if (! isBar && ! isBeat && ! showRaster)
                    continue;
                g.setColour (juce::Colours::white.withAlpha (isBar ? 0.32f : isBeat ? 0.15f : 0.07f));
                g.fillRect (x, 0.0f, isBar ? 1.5f : 1.0f, H);
            }

            // Taktnummern oben
            g.setFont (interFont (9.0f, true));
            for (double p = std::ceil (st.startPpq / bar - 1e-9) * bar; p <= st.startPpq + view; p += bar)
            {
                g.setColour (dimCol);
                g.drawText (juce::String ((int) std::round (p / bar) + 1), juce::Rectangle<float> (xOf (p) + 3.0f, 2.0f, 30.0f, 12.0f),
                            juce::Justification::centredLeft, false);
            }

            // Noten: Gruppenfarbe, Helligkeit = Velocity
            const float noteW = juce::jlimit (3.0f, 14.0f, (float) (r / view) * W - 2.0f);
            for (const auto& n : st.notes)
            {
                if (n.ppq < st.startPpq - r || n.ppq > st.startPpq + view)
                    continue;
                const auto c = laneColour (n.lane);
                const auto rect = juce::Rectangle<float> (xOf (n.ppq) + 1.0f, laneRowY (n.lane) + 3.0f, noteW, laneRowH - 6.0f);
                g.setColour (c.withAlpha (0.25f));
                g.fillRoundedRectangle (rect.expanded (1.5f), 4.0f);
                g.setColour (c.withAlpha (0.35f + 0.65f * (float) n.velocity / 127.0f));
                g.fillRoundedRectangle (rect, 3.0f);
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
                p->grabKeyboardFocus();                          // fuer Strg+Z / Strg+Y

            before = st.notes;
            const auto d = e.position / st.scale;
            const int lane = laneAtY (d.y);
            if (lane < 0)
            {
                mode = Mode::none;
                return;
            }
            const double cell = st.cellAt (ppqAt (d.x));
            mode = (e.mods.isRightButtonDown() || st.findNote (lane, cell) >= 0) ? Mode::erase : Mode::paint;
            apply (d);
        }

        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (mode != Mode::none)
                apply (e.position / st.scale);
        }

        void mouseUp (const juce::MouseEvent&) override
        {
            if (mode != Mode::none && st.notes != before && st.onCommit)
                st.onCommit (before);
            mode = Mode::none;
        }

        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
        {
            st.wheel (e, w, juce::jlimit (0.0f, 1.0f, e.position.x / (float) juce::jmax (1, getWidth())));
        }

    private:
        enum class Mode { none, paint, erase };

        double ppqAt (float designX) const
        {
            const float W = (float) getWidth() / st.scale;
            return st.startPpq + (double) (designX / W) * st.viewPpq();
        }

        void apply (juce::Point<float> d)
        {
            const int lane = laneAtY (d.y);
            if (lane < 0)
                return;
            const double cell = st.cellAt (ppqAt (d.x));
            if (cell < 0.0)
                return;

            st.selectedLane = lane;
            const int idx = st.findNote (lane, cell);
            bool changed = false;
            if (mode == Mode::paint && idx < 0)
            {
                st.notes.push_back ({ lane, cell, 100 });
                sortNotes (st.notes);
                changed = true;
            }
            else if (mode == Mode::erase && idx >= 0)
            {
                st.notes.erase (st.notes.begin() + idx);
                changed = true;
            }

            if (changed && st.onNotesChanged)
                st.onNotesChanged();
            else if (st.onViewChanged)
                st.onViewChanged();
        }

        GridState& st;
        Mode mode = Mode::none;
        std::vector<Note> before;
    };

    // ---------- Velocity-Lane ----------
    // Zeigt die Velocity der Noten in der gewaehlten Lane. Ziehen setzt die Hoehe (1 bis 127) der Noten unter der Maus.
    class VelocityComponent : public juce::Component
    {
    public:
        explicit VelocityComponent (GridState& s) : st (s)
        {
            setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        }

        void paint (juce::Graphics& g) override
        {
            const float s = st.scale;
            g.addTransform (juce::AffineTransform::scale (s));
            const float W = (float) getWidth() / s, H = (float) getHeight() / s;
            const double view = st.viewPpq();
            const auto c = laneColour (st.selectedLane);

            g.setColour (juce::Colour (0x1cffffff));
            for (int i = 1; i < 4; ++i)
                g.fillRect (0.0f, H * (float) i / 4.0f, W, 1.0f);

            for (const auto& n : st.notes)
            {
                if (n.lane != st.selectedLane || n.ppq < st.startPpq || n.ppq > st.startPpq + view)
                    continue;
                const float x = (float) ((n.ppq - st.startPpq) / view) * W;
                const float h = (H - 8.0f) * (float) n.velocity / 127.0f;
                g.setColour (c.withAlpha (0.85f));
                g.fillRoundedRectangle (x + 1.0f, H - 4.0f - h, 4.0f, h, 2.0f);
                g.setColour (juce::Colours::white.withAlpha (0.8f));
                g.fillRoundedRectangle (x - 1.0f, H - 6.0f - h, 8.0f, 4.0f, 2.0f);
            }
        }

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
            const int idx = st.findNote (st.selectedLane, st.cellAt (ppq));
            if (idx < 0)
                return;
            const int v = juce::jlimit (1, 127, juce::roundToInt ((1.0f - (d.y - 4.0f) / (H - 8.0f)) * 127.0f));
            if (st.notes[(size_t) idx].velocity != v)
            {
                st.notes[(size_t) idx].velocity = v;
                if (st.onNotesChanged)
                    st.onNotesChanged();
            }
        }

        GridState& st;
        std::vector<Note> before;
    };
}
