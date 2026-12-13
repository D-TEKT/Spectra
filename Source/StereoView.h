#pragma once
#include "Theme.h"

// Stereo field (goniometer, auto-scaled with fading trail) plus a correlation bar.
class StereoView : public juce::Component
{
public:
    void push (const float* L, const float* R, int n, double fs)
    {
        const float k = (float) std::exp (-1.0 / (0.3 * fs)); // ~300 ms correlation window
        for (int i = 0; i < n; ++i)
        {
            const float l = L[i], r = R[i];
            sLR = sLR * k + l * r;
            sLL = sLL * k + l * l;
            sRR = sRR * k + r * r;
        }
        const int keep = juce::jmin (n, maxPoints);
        pts.clear();
        for (int i = n - keep; i < n; ++i)
            pts.push_back ({ (R[i] - L[i]) * 0.7071f, (L[i] + R[i]) * 0.7071f });
    }

    void update()
    {
        const float denom = std::sqrt (sLL * sRR);
        correlation = denom > 1e-9f ? juce::jlimit (-1.0f, 1.0f, sLR / denom) : 0.0f;

        float peak = 0;
        for (auto& p : pts) peak = juce::jmax (peak, std::abs (p.x), std::abs (p.y));
        const float target = peak > 1e-4f ? juce::jlimit (1.0f, 30.0f, 0.85f / peak) : gain;
        gain += (target < gain ? 0.3f : 0.03f) * (target - gain);   // shrink fast, grow slowly

        drawTrail();
        repaint();
    }

    void resized() override
    {
        auto sq = scopeArea();
        trail = juce::Image (juce::Image::ARGB, juce::jmax (1, sq.getWidth()), juce::jmax (1, sq.getHeight()), true);
    }

    void paint (juce::Graphics& g) override
    {
        using namespace spectra::theme;
        drawPanel (g, getLocalBounds().toFloat());

        auto sq = scopeArea().toFloat();
        const auto c = sq.getCentre();
        const float rad = sq.getWidth() * 0.5f;

        // guide diamond + axes
        juce::Path diamond;
        diamond.addQuadrilateral (c.x, c.y - rad, c.x + rad, c.y, c.x, c.y + rad, c.x - rad, c.y);
        g.setColour (grid);
        g.strokePath (diamond, juce::PathStrokeType (1.0f));
        g.drawLine (c.x, c.y - rad, c.x, c.y + rad);
        g.drawLine (c.x - rad * 0.7071f, c.y - rad * 0.7071f, c.x + rad * 0.7071f, c.y + rad * 0.7071f);
        g.drawLine (c.x + rad * 0.7071f, c.y - rad * 0.7071f, c.x - rad * 0.7071f, c.y + rad * 0.7071f);
        g.setFont (labelFont (10.0f));
        g.setColour (textDim);
        g.drawText ("L", juce::Rectangle<float> (c.x - rad * 0.75f - 10, c.y - rad * 0.75f - 10, 12, 12), juce::Justification::centred);
        g.drawText ("R", juce::Rectangle<float> (c.x + rad * 0.75f - 2,  c.y - rad * 0.75f - 10, 12, 12), juce::Justification::centred);

        g.drawImageAt (trail, (int) sq.getX(), (int) sq.getY());

        drawTitle (g, getLocalBounds(), "STEREO");

        // correlation bar
        auto barRow = corrArea().toFloat();
        auto bar = barRow.reduced (20, 0);
        g.setColour (bg);
        g.fillRoundedRectangle (bar, 3.0f);
        const float mid = bar.getCentreX();
        const float pos = mid + correlation * bar.getWidth() * 0.5f;
        g.setColour (correlation >= 0 ? blue : gold);
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (mid, pos), bar.getY() + 2, juce::jmax (mid, pos), bar.getBottom() - 2));
        g.setColour (text);
        g.fillRect (pos - 1.0f, bar.getY(), 2.0f, bar.getHeight());
        g.setColour (grid);
        g.drawVerticalLine ((int) mid, bar.getY(), bar.getBottom());

        g.setFont (numberFont (11.0f));
        g.setColour (correlation < 0 ? gold : textDim);
        g.setColour (textDim);
        g.drawText ("-1", barRow.withWidth (18), juce::Justification::centredLeft);
        g.drawText ("+1", barRow.withTrimmedLeft (barRow.getWidth() - 18), juce::Justification::centredRight);
        g.setColour (correlation < 0 ? gold : textDim);
        g.drawText ((correlation >= 0 ? "+" : "") + juce::String (correlation, 2),
                    getLocalBounds().reduced (10, 6).removeFromTop (14), juce::Justification::topRight);
    }

private:
    juce::Rectangle<int> scopeArea() const
    {
        auto a = getLocalBounds().reduced (8).withTrimmedTop (16).withTrimmedBottom (20);
        const int s = juce::jmin (a.getWidth(), a.getHeight());
        return a.withSizeKeepingCentre (s, s);
    }
    juce::Rectangle<int> corrArea() const { return getLocalBounds().reduced (10, 8).removeFromBottom (12); }

    void drawTrail()
    {
        if (! trail.isValid()) return;
        juce::Graphics tg (trail);

        // fade previous frames
        tg.setColour (juce::Colours::black);
        juce::Image::BitmapData bd (trail, juce::Image::BitmapData::readWrite);
        for (int y = 0; y < bd.height; ++y)
            for (int x = 0; x < bd.width; ++x)
            {
                auto* p = bd.getPixelPointer (x, y);
                for (int ch = 0; ch < 4; ++ch) p[ch] = (juce::uint8) ((p[ch] * 200) >> 8);
            }

        const float half = (float) trail.getWidth() * 0.5f;
        const float rad = half;
        const float scale = rad * gain;
        const auto col = spectra::theme::violet.withAlpha (0.55f);
        const auto hot = spectra::theme::blue.withAlpha (0.7f);

        for (size_t i = 0; i < pts.size(); ++i)
        {
            const float x = half + juce::jlimit (-rad, rad, pts[i].x * scale);
            const float y = half - juce::jlimit (-rad, rad, pts[i].y * scale);
            tg.setColour (i % 3 == 0 ? hot : col);
            tg.fillRect (x, y, 1.6f, 1.6f);
        }
    }

    static constexpr int maxPoints = 2048;
    std::vector<juce::Point<float>> pts;
    juce::Image trail;
    float sLR = 0, sLL = 0, sRR = 0, correlation = 0, gain = 1;
};
