// Drummed v0.0.4.3 · Build 32 · 2026-11-28 · Pre-Alpha
// Knopf-Tafel im Carbon-Stil (statt Windows-Menue): Karte mit Amber-Streifen, Titel, Abschnitte und Glas-Knoepfe
// (DisplayButton, gleicher Glanz wie im Hauptfenster). Liegt als Ebene ueber dem Hauptfenster.
// Schliesst bei Klick daneben, mit Esc oder nach der Wahl eines Knopfs.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <vector>
#include "DisplayStyle.h"

namespace Drummed
{
    class ButtonPopup : public juce::Component
    {
    public:
        struct Item
        {
            juce::String text;
            juce::Colour colour;
            std::function<void()> action;
            bool marked = false;          // aktuelle Wahl: Rand in Akzentfarbe
            juce::String section;         // neuer Abschnitt beginnt, wenn sich der Text aendert (leer = kein Titel)
            bool enabled = true;          // false: Knopf gesperrt (z. B. Velocity Style bei geschlossenem Schloss)
        };

        // anchor = Knopf, unter dem die Tafel erscheint (Entwurfskoordinaten); designW/H = Groesse des Fensters im Entwurf
        ButtonPopup (const juce::String& titleText, std::vector<Item> itemList, int numColumns, float buttonW, float buttonH,
                     juce::Rectangle<float> anchor, float designW, float designH, float uiScale, std::function<float()> sweepFn)
            : title (titleText), items (std::move (itemList)), cols (juce::jmax (1, numColumns)), scale (uiScale), sweep (std::move (sweepFn))
        {
            setWantsKeyboardFocus (true);

            // Aufbau in Entwurfskoordinaten
            const float pad = 12.0f, gap = 6.0f, titleH = 24.0f, sectionH = 18.0f;
            const float w = pad * 2.0f + (float) cols * buttonW + (float) (cols - 1) * gap;
            float y = pad + titleH;
            juce::String currentSection;
            int col = 0;
            for (size_t i = 0; i < items.size(); ++i)
            {
                if (i == 0 || items[i].section != currentSection)
                {
                    if (col != 0)
                    {
                        y += buttonH + gap;
                        col = 0;
                    }
                    currentSection = items[i].section;
                    if (currentSection.isNotEmpty())
                    {
                        sections.push_back ({ currentSection, y });
                        y += sectionH;
                    }
                }
                rects.push_back ({ pad + (float) col * (buttonW + gap), y, buttonW, buttonH });
                if (++col == cols)
                {
                    col = 0;
                    y += buttonH + gap;
                }
            }
            if (col != 0)
                y += buttonH + gap;
            const float h = y - gap + pad;

            // Unter dem Knopf, rechtsbuendig; im Fenster halten
            const float x = juce::jlimit (8.0f, juce::jmax (8.0f, designW - w - 8.0f), anchor.getRight() - w);
            const float top = juce::jlimit (8.0f, juce::jmax (8.0f, designH - h - 8.0f), anchor.getBottom() + 6.0f);
            panel = { x, top, w, h };

            for (size_t i = 0; i < items.size(); ++i)
            {
                auto* b = buttons.add (new DisplayButton (items[i].text, items[i].colour));
                b->setMarked (items[i].marked);
                b->setEnabled (items[i].enabled);
                b->onClick = [this, i]
                {
                    auto action = items[i].action;
                    dismiss();
                    if (action)
                        action();
                };
                addAndMakeVisible (b);
            }
        }

        std::function<void()> onDismiss;    // Besitzer entfernt die Tafel (asynchron)

        void resized() override
        {
            for (int i = 0; i < buttons.size(); ++i)
            {
                const auto r = rects[(size_t) i].translated (panel.getX(), panel.getY());
                const auto outer = r.expanded (3.0f);
                const int x = (int) std::floor (outer.getX() * scale), y = (int) std::floor (outer.getY() * scale);
                const int w = (int) std::ceil (outer.getRight() * scale) - x, h = (int) std::ceil (outer.getBottom() * scale) - y;
                buttons[i]->setBounds (x, y, w, h);
                buttons[i]->setDesignMap (scale, r, { (float) x / scale, (float) y / scale }, sweep);
            }
        }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (juce::Colour (0x40000000));                   // Hauptfenster leicht abdunkeln
            g.addTransform (juce::AffineTransform::scale (scale));

            // Schatten und Karte wie die Fenster der App
            g.setColour (juce::Colour (0x80000000));
            g.fillRoundedRectangle (panel.translated (0.0f, 4.0f).expanded (2.0f), 12.0f);
            juce::ColourGradient card (juce::Colour (0xff162034), 0.0f, panel.getY(), juce::Colour (0xff0c111b), 0.0f, panel.getBottom(), false);
            g.setGradientFill (card);
            g.fillRoundedRectangle (panel, 10.0f);
            {
                juce::Graphics::ScopedSaveState s (g);
                juce::Path clip;
                clip.addRoundedRectangle (panel, 10.0f);
                g.reduceClipRegion (clip);
                g.setColour (accent);
                g.fillRect (panel.getX(), panel.getY(), panel.getWidth(), 3.0f);
            }
            g.setColour (juce::Colour (0x30ffffff));
            g.drawRoundedRectangle (panel, 10.0f, 1.0f);

            g.setColour (textCol);
            g.setFont (displayFont (14.0f));
            g.drawText (title.toUpperCase(), juce::Rectangle<float> (panel.getX() + 12.0f, panel.getY() + 10.0f, panel.getWidth() - 24.0f, 18.0f),
                        juce::Justification::centredLeft, true);

            for (const auto& s : sections)
                drawSection (g, { panel.getX() + 12.0f, panel.getY() + s.y + 2.0f, panel.getWidth() - 24.0f, 11.0f }, s.text, accent);
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            if (! panel.contains (e.position / scale))
                dismiss();                                           // Klick daneben schliesst
        }

        // Mausrad nicht ans Hauptfenster weitergeben (Fenster-Zoom wuerde die offene Tafel schliessen)
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override {}

        bool keyPressed (const juce::KeyPress& k) override
        {
            if (k == juce::KeyPress::escapeKey)
            {
                dismiss();
                return true;
            }
            return false;
        }

    private:
        void dismiss()
        {
            setVisible (false);
            auto cb = onDismiss;
            juce::MessageManager::callAsync ([cb] { if (cb) cb(); });
        }

        struct Section { juce::String text; float y; };

        juce::String title;
        std::vector<Item> items;
        int cols;
        float scale;
        std::function<float()> sweep;
        juce::Rectangle<float> panel;
        std::vector<juce::Rectangle<float>> rects;
        std::vector<Section> sections;
        juce::OwnedArray<DisplayButton> buttons;
    };
}
