// Drummed v0.0.15.0 · Build 97 · 2027-01-01 · Pre-Alpha
// Carbon: Schrift Inter (wie StageMate/Shuttered/RoutedMidi), eingebettet, Lizenz siehe ..\Fonts\Inter-LICENSE.txt
// Display-Schrift Russo One (SIL Open Font License, ..\Fonts\RussoOne-OFL.txt)
// Menue (Knopf oben rechts) im Carbon-Stil: Kartenfarbe mit Akzent-Streifen, gewaehlter Eintrag als Glasflaeche in Amber.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

namespace Drummed
{
    // Grossschrift mit Umlauten: toUpperCase laesst ae oe ue (je nach Laufzeit-Locale) klein, darum von Hand (fix Build 40)
    inline juce::String upperDe (const juce::String& s)
    {
        return s.toUpperCase().replaceCharacter ((juce::juce_wchar) 0xe4, (juce::juce_wchar) 0xc4)
                              .replaceCharacter ((juce::juce_wchar) 0xf6, (juce::juce_wchar) 0xd6)
                              .replaceCharacter ((juce::juce_wchar) 0xfc, (juce::juce_wchar) 0xdc);
    }
    // Inter direkt aus den eingebetteten Dateien, damit JUCE nicht auf eine Systemschrift (Segoe UI) zurueckfaellt
    inline juce::Typeface::Ptr interTypeface (bool bold)
    {
        static const juce::Typeface::Ptr regularFace = juce::Typeface::createSystemTypefaceFor (BinaryData::InterRegular_ttf, BinaryData::InterRegular_ttfSize);
        static const juce::Typeface::Ptr boldFace    = juce::Typeface::createSystemTypefaceFor (BinaryData::InterBold_ttf, BinaryData::InterBold_ttfSize);
        return bold ? boldFace : regularFace;
    }

    inline juce::Typeface::Ptr displayTypeface()
    {
        static const juce::Typeface::Ptr face = juce::Typeface::createSystemTypefaceFor (BinaryData::RussoOneRegular_ttf,
                                                                                         BinaryData::RussoOneRegular_ttfSize);
        return face;
    }

    inline juce::Font displayFont (float height)
    {
        return juce::Font (juce::FontOptions (displayTypeface()).withHeight (height));
    }

    inline juce::Font interFont (float height, bool bold = false)
    {
        return juce::Font (juce::FontOptions (interTypeface (bold)).withHeight (height));
    }

    // Glas der Knoepfe, steht in DisplayStyle.h (hier nur fuer die Infofenster gebraucht)
    inline void drawGlass (juce::Graphics&, juce::Rectangle<float>, float corner, juce::Colour glow);
    inline void drawGloss (juce::Graphics&, juce::Rectangle<float>, float corner, float sweepX, float bandW);

    class CarbonLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        CarbonLookAndFeel()
            : regular (interTypeface (false)), bold (interTypeface (true))
        {
            setDefaultSansSerifTypeface (regular);
            setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff131a26));
            setColour (juce::TooltipWindow::textColourId, juce::Colour (0xffeef1f6));
            setColour (juce::TooltipWindow::outlineColourId, juce::Colour (0x40ffffff));
            setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff131a26));
            setColour (juce::PopupMenu::textColourId, juce::Colour (0xffeef1f6));
            setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xffff9a1f).withAlpha (0.25f));
            setColour (juce::PopupMenu::highlightedTextColourId, juce::Colour (0xffff9a1f));
        }

        juce::Typeface::Ptr getTypefaceForFont (const juce::Font& f) override
        {
            return f.isBold() ? bold : regular;
        }

        // ---------- Infofenster beim Darueberschweben: Glas wie die Knoepfe (Wunsch Housi 01.01.2027, Build 97) ----------
        static juce::TextLayout tipLayout (const juce::String& text)
        {
            juce::AttributedString s;
            s.setJustification (juce::Justification::centredLeft);
            s.setLineSpacing (2.0f);
            s.append (text, interFont (13.5f), juce::Colour (0xffeef1f6));
            juce::TextLayout l;
            l.createLayoutWithBalancedLineLengths (s, 360.0f);
            return l;
        }

        juce::Rectangle<int> getTooltipBounds (const juce::String& text, juce::Point<int> pos, juce::Rectangle<int> area) override
        {
            const auto l = tipLayout (text);
            const int w = (int) std::ceil (l.getWidth()) + 30, h = (int) std::ceil (l.getHeight()) + 22;
            return juce::Rectangle<int> (pos.x > area.getCentreX() ? pos.x - (w + 12) : pos.x + 20,
                                         pos.y > area.getCentreY() ? pos.y - (h + 6) : pos.y + 8, w, h).constrainedWithin (area);
        }

        void drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height) override
        {
            const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (3.0f);
            drawGlass (g, r, 8.0f, juce::Colour (0xff1ba3a8));                          // Petrol wie die Info-Knoepfe
            drawGloss (g, r, 8.0f, r.getX() + r.getWidth() * 0.62f, 70.0f);             // stehendes Lichtband
            tipLayout (text).draw (g, r.reduced (12.0f, 8.0f));
        }

        // ---------- Menue ----------
        juce::Font getPopupMenuFont() override { return interFont (15.0f); }
        int getPopupMenuBorderSize() override  { return 6; }

        void drawPopupMenuBackground (juce::Graphics& g, int width, int height) override
        {
            const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height);
            juce::ColourGradient card (juce::Colour (0xff162034), 0.0f, 0.0f, juce::Colour (0xff0c111b), 0.0f, (float) height, false);
            g.setGradientFill (card);
            g.fillRect (r);
            g.setColour (amber);
            g.fillRect (0.0f, 0.0f, (float) width, 3.0f);
            g.setColour (juce::Colour (0x30ffffff));
            g.drawRect (r, 1.0f);
        }

        void drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& name) override
        {
            g.setColour (amber);
            g.fillRoundedRectangle ((float) area.getX() + 10.0f, (float) area.getY() + 6.0f, 3.0f, (float) area.getHeight() - 10.0f, 1.5f);
            g.setColour (juce::Colour (0xffb8bdc6));
            g.setFont (juce::Font (juce::FontOptions (displayTypeface()).withHeight (13.0f)));
            g.drawText (upperDe (name), area.withTrimmedLeft (20).withTrimmedTop (2), juce::Justification::centredLeft, true);
        }

        void drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive, bool isHighlighted,
                                bool isTicked, bool hasSubMenu, const juce::String& text, const juce::String& shortcutKeyText,
                                const juce::Drawable* icon, const juce::Colour* textColour) override
        {
            juce::ignoreUnused (hasSubMenu, shortcutKeyText, icon, textColour);
            if (isSeparator)
            {
                g.setColour (juce::Colour (0x20ffffff));
                g.fillRect (area.reduced (10, 0).withHeight (1).withY (area.getCentreY()));
                return;
            }

            auto r = area.toFloat().reduced (4.0f, 2.0f);
            if (isHighlighted && isActive)
            {
                // Glasflaeche in Amber wie bei den Display-Knoepfen
                juce::ColourGradient glass (amber.withMultipliedBrightness (0.40f), 0.0f, r.getY(),
                                            amber.withMultipliedBrightness (0.09f), 0.0f, r.getBottom(), false);
                g.setGradientFill (glass);
                g.fillRoundedRectangle (r, 6.0f);
                g.setColour (amber.withAlpha (0.8f));
                g.drawRoundedRectangle (r, 6.0f, 1.2f);
                g.setColour (juce::Colour (0x30ffffff));
                g.drawLine (r.getX() + 6.0f, r.getY() + 1.2f, r.getRight() - 6.0f, r.getY() + 1.2f, 1.0f);
            }

            if (isTicked)
            {
                g.setColour (amber);
                g.fillEllipse (r.getX() + 8.0f, r.getCentreY() - 3.5f, 7.0f, 7.0f);
            }

            g.setColour (! isActive ? juce::Colour (0xff6b6e7c) : isHighlighted ? amber : juce::Colour (0xffeef1f6));
            g.setFont (getPopupMenuFont());
            g.drawText (text, r.withTrimmedLeft (22.0f).withTrimmedRight (10.0f), juce::Justification::centredLeft, true);
        }

        void getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardMenuItemHeight,
                                        int& idealWidth, int& idealHeight) override
        {
            juce::ignoreUnused (standardMenuItemHeight);
            if (isSeparator)
            {
                idealWidth = 50;
                idealHeight = 9;
                return;
            }
            idealHeight = 32;
            idealWidth = (int) juce::GlyphArrangement::getStringWidth (getPopupMenuFont(), text) + 50;
        }

    private:
        const juce::Colour amber { 0xffff9a1f };       // Produktakzent (DisplayStyle.h: accent)
        juce::Typeface::Ptr regular, bold;
    };
}
