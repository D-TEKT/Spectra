#pragma once
#include "Theme.h"

// Short-term + integrated LUFS (big), momentary, true peak max, clip counter, reset and freeze.
class LoudnessView : public juce::Component
{
public:
    std::function<void()> onReset;
    std::function<void (bool)> onFreeze;

    LoudnessView()
    {
        styleButton (resetButton);
        styleButton (freezeButton);
        freezeButton.setClickingTogglesState (true);
        resetButton.onClick  = [this] { if (onReset) onReset(); };
        freezeButton.onClick = [this] { if (onFreeze) onFreeze (freezeButton.getToggleState()); };
        addAndMakeVisible (resetButton);
        addAndMakeVisible (freezeButton);
    }

    void setValues (float m, float st, float in, float tp, int clips)
    {
        momentary = m; shortTerm = st; integrated = in; truePeak = tp; clipCount = clips;
        repaint();
    }

    bool isFrozen() const { return freezeButton.getToggleState(); }

    void resized() override
    {
        auto r = getLocalBounds().reduced (10, 8).removeFromBottom (22);
        resetButton.setBounds (r.removeFromLeft (r.getWidth() / 2 - 3));
        r.removeFromLeft (6);
        freezeButton.setBounds (r);
    }

    void paint (juce::Graphics& g) override
    {
        using namespace spectra::theme;
        drawPanel (g, getLocalBounds().toFloat());

        auto r = getLocalBounds().reduced (10, 6);
        r.removeFromBottom (26);

        auto statsRow = r.removeFromBottom (16);
        auto big = r;
        auto left = big.removeFromLeft (big.getWidth() / 2);

        bigReadout (g, left,  "SHORT-TERM", shortTerm,  text);
        bigReadout (g, big,   "INTEGRATED", integrated, violet.brighter (0.4f));

        // small stats
        g.setFont (numberFont (11.0f));
        const int w = statsRow.getWidth() / 3;
        g.setColour (textDim);
        g.drawText ("M " + formatDb (momentary), statsRow.removeFromLeft (w), juce::Justification::centredLeft);
        g.setColour (truePeak > -1.0f ? gold : textDim);
        g.drawText ("TP " + formatDb (truePeak), statsRow.removeFromLeft (w), juce::Justification::centred);
        g.setColour (clipCount > 0 ? gold : textDim);
        g.drawText ("CLIPS " + juce::String (clipCount), statsRow, juce::Justification::centredRight);

        if (isFrozen())
        {
            g.setColour (gold.withAlpha (0.8f));
            g.setFont (labelFont (10.0f));
            g.drawText ("FROZEN", getLocalBounds().reduced (10, 6).removeFromTop (14), juce::Justification::topRight);
        }
    }

private:
    void bigReadout (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& label, float value, juce::Colour c)
    {
        using namespace spectra::theme;
        g.setColour (textDim);
        g.setFont (labelFont());
        g.drawText (label, area.removeFromTop (14), juce::Justification::topLeft);

        const float h = juce::jlimit (18.0f, 40.0f, area.getHeight() * 0.62f);
        auto valueArea = area.removeFromTop ((int) (h + 4));
        g.setColour (c);
        g.setFont (numberFont (h));
        g.drawText (formatDb (value), valueArea, juce::Justification::bottomLeft);

        g.setColour (textDim);
        g.setFont (labelFont (10.0f));
        g.drawText ("LUFS", area.removeFromTop (12), juce::Justification::topLeft);
    }

    static void styleButton (juce::TextButton& b)
    {
        using namespace spectra::theme;
        b.setColour (juce::TextButton::buttonColourId,   bg);
        b.setColour (juce::TextButton::buttonOnColourId, gold.withAlpha (0.85f));
        b.setColour (juce::TextButton::textColourOffId,  text);
        b.setColour (juce::TextButton::textColourOnId,   bg);
        b.setColour (juce::ComboBox::outlineColourId,    panelEdge);
    }

    juce::TextButton resetButton { "RESET" }, freezeButton { "FREEZE" };
    float momentary = -INFINITY, shortTerm = -INFINITY, integrated = -INFINITY, truePeak = -INFINITY;
    int clipCount = 0;
};
