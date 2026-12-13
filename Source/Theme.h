#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// "Deep space" palette
namespace spectra::theme
{
    const juce::Colour bg       { 0xff08050f };
    const juce::Colour panel    { 0xff120c1f };
    const juce::Colour panelEdge{ 0xff231a38 };
    const juce::Colour violet   { 0xffa35bff };
    const juce::Colour blue     { 0xff5b8cff };
    const juce::Colour gold     { 0xffffc447 };
    const juce::Colour text     { 0xfff3edff };
    const juce::Colour textDim  { 0xff8a7fa8 };
    const juce::Colour grid     { 0x1affffff };

    inline juce::Font labelFont (float h = 11.0f)
    {
        return juce::Font (juce::FontOptions (h, juce::Font::bold)).withExtraKerningFactor (0.12f);
    }

    inline juce::Font numberFont (float h)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h, juce::Font::plain));
    }

    inline void drawPanel (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (panel);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (panelEdge);
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
    }

    inline void drawTitle (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& t)
    {
        g.setColour (textDim);
        g.setFont (labelFont());
        g.drawText (t, area.reduced (10, 6).removeFromTop (14), juce::Justification::topLeft);
    }

    inline juce::String formatDb (float v, int decimals = 1)
    {
        if (! std::isfinite (v) || v < -99.0f) return "-inf";
        return juce::String (v, decimals);
    }
}
