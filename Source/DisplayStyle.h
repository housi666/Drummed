// Drummed v0.0.15.0 · Build 97 · 2027-01-01 · Pre-Alpha
// Gemeinsamer Display-Stil (aus RoutedMidi uebernommen): dunkel leuchtendes Glas, schraeges Glanzband,
// Kohlefaser-Gewebe und DisplayButton (Knopf als animiertes Display). Farben Drummed siehe unten.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <cmath>
#include "CarbonLookAndFeel.h"

namespace Drummed
{
    // Produktakzent Amber (F12, 28.11.2026)
    inline const juce::Colour accent      (0xffff9a1f);

    // Knopffarben je Aufgabe (gleiche Funktionsgruppe = gleiche Farbe), aus der Layout-Skizze
    inline const juce::Colour colTransport (0xff22b04a);   // Gruen
    inline const juce::Colour colAnsicht   (0xff2a6bff);   // Blau
    inline const juce::Colour colHuman     (0xff9040f0);   // Violett
    inline const juce::Colour colPinsel    (0xff8a1538);   // Wein
    inline const juce::Colour colAusgabe   (0xffff9a1f);   // Amber
    inline const juce::Colour colInfo      (0xff1ba3a8);   // Petrol
    inline const juce::Colour colZiel      (0xff4b3fd0);   // Indigo

    // Instrumentgruppen im Grid
    inline const juce::Colour grpFuss   (0xffff4a4a);
    inline const juce::Colour grpSnare  (0xffffd23a);
    inline const juce::Colour grpBecken (0xffb466ff);

    // Carbon-Basis (Carbon-Theme.md)
    inline const juce::Colour textCol   (0xffeef1f6);
    inline const juce::Colour dimCol    (0xff9aa3b2);
    inline const juce::Colour silkCol   (0xffb8bdc6);
    inline const juce::Colour mutedCol  (0xff6b6e7c);

    // Glanzband: gleicher Winkel ueberall (Steigung = seitlicher Versatz je Hoehe 1)
    inline constexpr float glossSlope = 0.7f, glossBandW = 150.0f;

    // Glasflaeche: dunkles Glas in der Farbe des Displays, mit weichem Leuchten in der Mitte
    inline void drawGlass (juce::Graphics& g, juce::Rectangle<float> r, float corner, juce::Colour glow)
    {
        g.setColour (juce::Colour (0xff050608));
        g.fillRoundedRectangle (r.expanded (2.0f), corner + 2.0f);

        juce::ColourGradient glass (glow.withMultipliedBrightness (0.40f), 0.0f, r.getY(),
                                    glow.withMultipliedBrightness (0.09f), 0.0f, r.getBottom(), false);
        g.setGradientFill (glass);
        g.fillRoundedRectangle (r, corner);

        const float rad = juce::jmax (r.getHeight() * 1.2f, r.getWidth() * 0.3f);
        juce::ColourGradient halo (glow.withAlpha (0.20f), r.getCentreX(), r.getY() + r.getHeight() * 0.4f,
                                   glow.withAlpha (0.0f), r.getCentreX() + rad, r.getY() + r.getHeight() * 0.4f, true);
        g.setGradientFill (halo);
        g.fillRoundedRectangle (r, corner);

        g.setColour (glow.withAlpha (0.45f));
        g.drawRoundedRectangle (r, corner, 1.0f);
    }

    // Glanz: festes Licht oben, dazu ein schraeges Lichtband bei sweepX (Lage des Bandes auf Hoehe 0)
    inline void drawGloss (juce::Graphics& g, juce::Rectangle<float> r, float corner, float sweepX, float bandW)
    {
        juce::Graphics::ScopedSaveState state (g);
        juce::Path clip;
        clip.addRoundedRectangle (r, corner);
        g.reduceClipRegion (clip);

        const auto e = juce::Rectangle<float> (r.getX() - r.getWidth() * 0.25f, r.getY() - r.getHeight() * 0.85f,
                                               r.getWidth() * 1.5f, r.getHeight() * 1.35f);
        juce::ColourGradient top (juce::Colour (0x1cffffff), 0.0f, r.getY(),
                                  juce::Colour (0x03ffffff), 0.0f, r.getY() + r.getHeight() * 0.5f, false);
        g.setGradientFill (top);
        g.fillEllipse (e);

        const float bw = bandW, sl = glossSlope;
        const float xTop = sweepX - sl * r.getY(), xBot = sweepX - sl * r.getBottom();
        if (xBot < r.getRight() && xTop + bw > r.getX())
        {
            juce::Path band;
            band.startNewSubPath (xTop, r.getY());
            band.lineTo (xTop + bw, r.getY());
            band.lineTo (xBot + bw, r.getBottom());
            band.lineTo (xBot, r.getBottom());
            band.closeSubPath();

            const float cy = r.getCentreY();
            const juce::Point<float> p1 (sweepX - sl * cy, cy);
            const juce::Point<float> p2 = p1 + juce::Point<float> (1.0f, sl) * (bw / (1.0f + sl * sl));
            juce::ColourGradient beam (juce::Colour (0x00ffffff), p1, juce::Colour (0x00ffffff), p2, false);
            beam.addColour (0.5, juce::Colour (0x3cffffff));
            g.setGradientFill (beam);
            g.fillPath (band);
        }

        g.setColour (juce::Colour (0x30ffffff));
        g.drawLine (r.getX() + corner, r.getY() + 1.2f, r.getRight() - corner, r.getY() + 1.2f, 1.0f);
    }

    inline void drawGloss (juce::Graphics& g, juce::Rectangle<float> r, float corner, float sweepX)
    {
        drawGloss (g, r, corner, sweepX, glossBandW);
    }

    // Gemeinsames Glanzband des Hauptfensters (Entwurfskoordinaten): ca. 11 Sekunden pro Durchgang, danach kurze Pause.
    // Displays und Knoepfe benutzen dieselbe Funktion, so laeuft das Band ueberall als eine Linie.
    inline float globalSweep (float designW, float designH)
    {
        const double t = std::fmod ((double) juce::Time::getMillisecondCounter() / 11000.0, 1.25);
        return -glossBandW + (float) juce::jmin (1.0, t) * (designW + glossSlope * designH + glossBandW);
    }

    // Glanzband im gemeinsamen Takt fuer Knoepfe in eigenen Fenstern (Update, Tipps, Mappings, Instrumente ...):
    // Das Band laeuft im selben Takt wie im Hauptfenster einmal ueber das ganze Fenster, alle Knoepfe als eine Linie.
    // Rueckgabe: Lage des Bandes in den Koordinaten von c (seit Build 72; vorher lief jeder Knopf mit eigenem Tempo)
    inline float windowSweep (const juce::Component& c)
    {
        const auto* top = c.getTopLevelComponent();
        if (top == nullptr)
            return -1.0e6f;
        const auto o = top->getLocalPoint (&c, juce::Point<int>()).toFloat();
        return globalSweep ((float) top->getWidth(), (float) top->getHeight()) - glossSlope * o.y - o.x;
    }

    // Band beruehrt die Flaeche w x h (lokale Koordinaten)? Fuer gezieltes Neuzeichnen
    inline bool sweepTouches (float sweepX, float w, float h, float bandW = glossBandW)
    {
        return sweepX - glossSlope * h < w + 2.0f && sweepX + bandW > -2.0f;
    }

    // Kohlefasergewebe: Kachel 12 x 12, Faeden wechselnd waagerecht und senkrecht
    inline juce::Image makeWeaveTile()
    {
        juce::Image tile (juce::Image::ARGB, 12, 12, true);
        juce::Image::BitmapData bd (tile, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < 12; ++y)
            for (int x = 0; x < 12; ++x)
            {
                const bool horizontal = ((x / 6) + (y / 6)) % 2 == 0;
                const float k = horizontal ? (float) (y % 6) : (float) (x % 6);
                const float bump = std::sin (juce::MathConstants<float>::pi * (k + 0.5f) / 6.0f);
                const int l = horizontal ? 0x22 + (int) (16.0f * bump) : 0x15 + (int) (10.0f * bump);
                bd.setPixelColour (x, y, juce::Colour::fromRGB ((juce::uint8) l, (juce::uint8) l, (juce::uint8) (l + 2)));
            }
        return tile;
    }

    inline void drawCarbonPanel (juce::Graphics& g, const juce::Image& tile, juce::Rectangle<float> r, float corner)
    {
        g.setColour (juce::Colour (0xff1d1e21));
        g.fillRoundedRectangle (r, corner);
        g.setTiledImageFill (tile, 0, 0, 1.0f);
        g.fillRoundedRectangle (r, corner);

        juce::ColourGradient shade (juce::Colour (0x00000000), r.getCentreX(), r.getCentreY(),
                                    juce::Colour (0x50000000), r.getX(), r.getY(), true);
        g.setGradientFill (shade);
        g.fillRoundedRectangle (r, corner);

        g.setColour (juce::Colour (0x14ffffff));
        g.drawRoundedRectangle (r, corner, 1.0f);
    }

    // Bildschirmflaeche (Lanes, Grid, Velocity): dunkler Anzeige-Verlauf mit Rahmen
    inline void drawScreen (juce::Graphics& g, juce::Rectangle<float> r, float corner)
    {
        g.setColour (juce::Colour (0xff050608));
        g.fillRoundedRectangle (r.expanded (2.0f), corner + 2.0f);
        juce::ColourGradient screen (juce::Colour (0xff0e1522), 0.0f, r.getY(), juce::Colour (0xff070a10), 0.0f, r.getBottom(), false);
        g.setGradientFill (screen);
        g.fillRoundedRectangle (r, corner);
    }

    // Abschnitts-Ueberschrift: Grossbuchstaben mit farbigem Balken links (Carbon-Layoutregel)
    inline void drawSection (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, juce::Colour bar)
    {
        g.setColour (bar);
        g.fillRoundedRectangle (r.getX(), r.getY() + 1.0f, 3.0f, r.getHeight() - 2.0f, 1.5f);
        g.setColour (silkCol);
        g.setFont (interFont (r.getHeight() * 0.8f, true));
        g.drawText (upperDe (text), r.withTrimmedLeft (9.0f), juce::Justification::centredLeft, true);
    }

    // ---------- Listen wie die Instrumente links im Hauptfenster (gemeinsam mit dem Fenster Patterns seit Build 97) ----------
    // Kopf einer Gruppe: Balken und Name, rechts ein Pfeil (unten = offen, rechts = zugeklappt)
    inline void drawListHeader (juce::Graphics& g, juce::Rectangle<float> row, const juce::String& name, juce::Colour c, bool closed)
    {
        drawSection (g, row.reduced (0.0f, 2.0f).withTrimmedRight (20.0f), name, c);
        juce::Path arrow;
        const float ax = row.getRight() - 12.0f, ay = row.getCentreY();
        if (closed) arrow.addTriangle (ax - 2.5f, ay - 4.0f, ax - 2.5f, ay + 4.0f, ax + 3.5f, ay);
        else        arrow.addTriangle (ax - 4.0f, ay - 2.5f, ax + 4.0f, ay - 2.5f, ax, ay + 3.5f);
        g.setColour (c);
        g.fillPath (arrow);
    }

    // Zeile: Punkt, Name; gewaehlt = Flaeche und Punkt in der Farbe der Gruppe, Name in Akzentfarbe. right = Platz fuer das Feld rechts
    inline void drawListRow (juce::Graphics& g, juce::Rectangle<float> row, const juce::String& name, juce::Colour c, bool selected,
                             float right = 38.0f, float fontSize = 11.5f)
    {
        if (selected)
        {
            g.setColour (c.withAlpha (0.10f));
            g.fillRoundedRectangle (row.reduced (2.0f, 1.0f), 4.0f);
        }
        g.setColour (selected ? c : dimCol);
        g.fillEllipse (row.getX() + 5.0f, row.getCentreY() - 4.5f, 9.0f, 9.0f);
        g.setColour (selected ? accent : textCol);
        g.setFont (interFont (fontSize, selected));
        g.drawText (name, row.withTrimmedLeft (20.0f).withTrimmedRight (right), juce::Justification::centredLeft, true);
    }

    // Kleines Feld rechts in der Zeile (Note, Anzahl, Takte); changed = Amber
    inline void drawListBox (juce::Graphics& g, juce::Rectangle<float> box, const juce::String& text, bool changed = false)
    {
        g.setColour (juce::Colour (0x14ffffff));
        g.fillRoundedRectangle (box, 4.0f);
        g.setColour (changed ? accent : juce::Colour (0x30ffffff));
        g.drawRoundedRectangle (box, 4.0f, 1.0f);
        g.setColour (changed ? accent : mutedCol.brighter (0.3f));
        g.setFont (interFont (9.5f, changed));
        g.drawText (text, box, juce::Justification::centred, false);
    }

    // Schloss: offen = Buegel angehoben (Humanizer und Fenster Patterns)
    inline void drawLockIcon (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, bool locked)
    {
        const float s = juce::jmin (r.getWidth(), r.getHeight());
        const float cx = r.getCentreX();
        const auto body = juce::Rectangle<float> (s * 0.8f, s * 0.55f).withCentre ({ cx, r.getCentreY() + s * 0.2f });
        const float rad = body.getWidth() * 0.3f;
        const float archY = body.getY() - s * 0.15f - (locked ? 0.0f : s * 0.15f);
        juce::Path shackle;
        shackle.startNewSubPath (cx - rad, body.getY());
        shackle.lineTo (cx - rad, archY);
        shackle.addCentredArc (cx, archY, rad, rad, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, false);
        shackle.lineTo (cx + rad, locked ? body.getY() : archY + s * 0.1f);
        g.setColour (c);
        g.strokePath (shackle, juce::PathStrokeType (s * 0.12f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.fillRoundedRectangle (body, s * 0.1f);
    }

    // Knopf als animiertes Display: Glas in einer Farbe, Text oder Symbol, laufender Glanz.
    // Klick-Animation nach Regelwerk: Rand und Text in Akzentfarbe, Text 1 px tiefer, Ausloesen beim Loslassen (juce::Button-Standard).
    class DisplayButton : public juce::Button, private juce::Timer
    {
    public:
        using IconFn = std::function<void (juce::Graphics&, juce::Rectangle<float>, juce::Colour)>;

        DisplayButton (const juce::String& text, juce::Colour glowColour)
            : juce::Button (text), glow (glowColour)
        {
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
        }

        void setGlow (juce::Colour c) { glow = c; repaint(); }
        void setIcon (IconFn f) { icon = std::move (f); }
        void setMarked (bool m) { if (marked != m) { marked = m; repaint(); } }   // gewaehlt: Akzent-Rand
        void setFontScale (float f) { fontScale = f; repaint(); }
        void setRound (bool r) { round = r; repaint(); }                          // runder Knopf (Symbol statt Text)

        // Hauptfenster: Der Knopf wird in Entwurfskoordinaten gezeichnet, genau wie die Displays.
        // scale = Faktor Entwurf -> Pixel, visual = sichtbare Flaeche, origin = linke obere Ecke der Komponente (beides Entwurf),
        // sweep = Lage des gemeinsamen Glanzbandes.
        void setDesignMap (float scale, juce::Rectangle<float> visual, juce::Point<float> origin, std::function<float()> sweep)
        {
            mapScale = scale;
            mapRect = visual;
            mapOrigin = origin;
            sweepFn = std::move (sweep);
            stopTimer();                                // Hauptfenster: dessen Timer zeichnet das Band neu
        }

        // Eigene Fenster: Band im gemeinsamen Takt laufen lassen (nur neu zeichnen, solange es den Knopf beruehrt)
        void visibilityChanged() override        { updateGlossTimer(); }
        void parentHierarchyChanged() override   { updateGlossTimer(); }

        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const bool mapped = mapScale > 0.0f && sweepFn != nullptr;
            juce::Graphics::ScopedSaveState mapState (g);
            juce::Rectangle<float> r;
            if (mapped)
            {
                g.addTransform (juce::AffineTransform::translation (-mapOrigin.x, -mapOrigin.y).scaled (mapScale));
                r = mapRect;
            }
            else
            {
                r = getLocalBounds().toFloat().reduced (2.0f);
            }
            if (round)
                r = r.withSizeKeepingCentre (juce::jmin (r.getWidth(), r.getHeight()), juce::jmin (r.getWidth(), r.getHeight()));
            const float corner = round ? r.getWidth() * 0.5f : juce::jmin (8.0f, r.getHeight() * 0.3f);
            const bool on = isEnabled();

            auto col = glow;
            if (! on)
                col = col.withMultipliedBrightness (0.35f).withMultipliedSaturation (0.5f);
            else if (getClickingTogglesState() && ! getToggleState())
                col = col.withMultipliedBrightness (0.5f);

            drawGlass (g, r, corner, col);
            if (down && on)
            {
                g.setColour (accent.withAlpha (0.8f));
                g.drawRoundedRectangle (r, corner, 1.5f);
            }
            if (marked || (getClickingTogglesState() && getToggleState()))
            {
                g.setColour (accent);
                g.drawRoundedRectangle (r.reduced (0.5f), corner, 2.0f);
            }

            const auto tc = ! on ? mutedCol : (over || down) ? accent : textCol;
            if (icon)
            {
                juce::Graphics::ScopedSaveState iconState (g);
                if (down && on)
                    g.addTransform (juce::AffineTransform::translation (0.0f, 1.0f));
                icon (g, r.reduced (juce::jmin (r.getWidth(), r.getHeight()) * 0.22f), tc);
            }
            else
            {
                // Schrift verkleinern, bis der Text in den Knopf passt (keine abgeschnittenen Texte)
                const auto caption = upperDe (getButtonText());
                const auto area = r.reduced (6.0f, 0.0f);
                float fh = juce::jlimit (8.0f, 40.0f, r.getHeight() * 0.42f * fontScale);
                const float tw = juce::GlyphArrangement::getStringWidth (displayFont (fh), caption);
                if (tw > area.getWidth() && tw > 0.0f)
                    fh = juce::jmax (6.0f, fh * area.getWidth() / tw);
                g.setColour (tc);
                g.setFont (displayFont (fh));
                g.drawText (caption, area.translated (0.0f, down ? 1.0f : 0.0f), juce::Justification::centred, false);
            }

            if (on)
                drawGloss (g, r, corner, mapped ? sweepFn() : windowSweep (*this));
        }

    private:
        void updateGlossTimer()
        {
            if (mapScale <= 0.0f && isShowing())
            {
                if (! isTimerRunning())
                    startTimerHz (30);
            }
            else
                stopTimer();
        }

        void timerCallback() override
        {
            if (! isShowing())
            {
                stopTimer();
                return;
            }
            const bool touch = isEnabled() && sweepTouches (windowSweep (*this), (float) getWidth(), (float) getHeight());
            if (touch || wasTouched)
                repaint();
            wasTouched = touch;
        }

        bool wasTouched = false;
        juce::Colour glow;
        IconFn icon;
        bool marked = false, round = false;
        float fontScale = 1.0f;
        float mapScale = 0.0f;                      // 0 = normal zeichnen, > 0 = Entwurfskoordinaten (Hauptfenster)
        juce::Rectangle<float> mapRect;
        juce::Point<float> mapOrigin;
        std::function<float()> sweepFn;
    };
}
