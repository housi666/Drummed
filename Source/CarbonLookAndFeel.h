// Drummed v0.0.2.1 · Build 19 · 2026-11-28 · Pre-Alpha
// Carbon: Schrift Inter (wie StageMate/Shuttered/RoutedMidi), eingebettet, Lizenz siehe ..\Fonts\Inter-LICENSE.txt
// Display-Schrift Russo One (SIL Open Font License, ..\Fonts\RussoOne-OFL.txt)
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

namespace Drummed
{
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
            // Menue (Knopf oben rechts): Kartenfarbe, Auswahl in Akzentfarbe Amber
            setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff131a26));
            setColour (juce::PopupMenu::textColourId, juce::Colour (0xffeef1f6));
            setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xffff9a1f).withAlpha (0.25f));
            setColour (juce::PopupMenu::highlightedTextColourId, juce::Colour (0xffff9a1f));
        }

        juce::Typeface::Ptr getTypefaceForFont (const juce::Font& f) override
        {
            return f.isBold() ? bold : regular;
        }

    private:
        juce::Typeface::Ptr regular, bold;
    };
}
