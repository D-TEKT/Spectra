#pragma once
#include "Theme.h"

// Scrolling waveform: newest audio enters on the right and slides to the left.
// Colour shows where the energy sits: violet = lows, blue = mids, gold = highs.
class WaveformView : public juce::Component
{
public:
    std::function<void (int)> onSecondsChanged;

    void setSeconds (int s) { seconds = s; clearColumns(); }
    int getSeconds() const { return seconds; }

    void push (const float* L, const float* R, int n, double fs)
    {
        if (cols.empty()) return;
        if (std::abs (fs - lastFs) > 0.5) { lastFs = fs; aLow = coef (200.0, fs); aHigh = coef (2500.0, fs); }

        const double samplesPerCol = seconds * fs / (double) cols.size();

        for (int i = 0; i < n; ++i)
        {
            const float l = L[i], r = R[i];
            const float m = 0.5f * (l + r);
            lpLow  += aLow  * (m - lpLow);
            lpHigh += aHigh * (m - lpHigh);
            const float low = lpLow, high = m - lpHigh, mid = lpHigh - lpLow;

            cur.peak = juce::jmax (cur.peak, std::abs (l), std::abs (r));
            cur.sq  += 0.5f * (l * l + r * r);
            cur.low += low * low;  cur.mid += mid * mid;  cur.high += high * high;
            ++cur.count;

            sampleAcc += 1.0;
            if (sampleAcc >= samplesPerCol)
            {
                sampleAcc -= samplesPerCol;
                cols[(size_t) writePos] = cur;
                writePos = (writePos + 1) % (int) cols.size();
                cur = {};
            }
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat();
        spectra::theme::drawPanel (g, bounds);

        auto area = plotArea();
        const float midY = (float) area.getCentreY();
        const float half = area.getHeight() * 0.5f;

        g.setColour (spectra::theme::grid);
        g.drawHorizontalLine ((int) midY, (float) area.getX(), (float) area.getRight());

        const int w = (int) cols.size();
        for (int x = 0; x < w; ++x)
        {
            const auto& c = cols[(size_t) ((writePos + x) % w)];
            if (c.count == 0 || c.peak <= 0.0001f) continue;

            const float rms = std::sqrt (c.sq / (float) c.count);
            const juce::Colour col = colourFor (c);
            const float px = (float) area.getX() + (float) x;

            const float hp = juce::jmin (1.0f, c.peak) * half;
            g.setColour (col.withAlpha (0.55f));
            g.drawVerticalLine ((int) px, midY - hp, midY + hp);

            const float hr = juce::jmin (1.0f, rms) * half;
            g.setColour (col.brighter (0.35f));
            g.drawVerticalLine ((int) px, midY - hr, midY + hr);

            if (c.peak > 1.0f) // clipped column
            {
                g.setColour (spectra::theme::gold);
                g.fillRect (px, (float) area.getY(), 1.0f, 2.0f);
                g.fillRect (px, (float) area.getBottom() - 2.0f, 1.0f, 2.0f);
            }
        }

        spectra::theme::drawTitle (g, getLocalBounds(), "WAVEFORM");
        g.setColour (spectra::theme::textDim);
        g.setFont (spectra::theme::labelFont());
        g.drawText (juce::String (seconds) + " S", secondsButtonArea(), juce::Justification::centredRight);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! secondsButtonArea().contains (e.getPosition())) return;
        static const int options[] = { 2, 4, 8, 16 };
        int next = 2;
        for (int i = 0; i < 4; ++i) if (options[i] == seconds) next = options[(i + 1) % 4];
        setSeconds (next);
        if (onSecondsChanged) onSecondsChanged (next);
        repaint();
    }

    void resized() override { clearColumns(); }

private:
    struct Col { float peak = 0, sq = 0, low = 0, mid = 0, high = 0; int count = 0; };

    juce::Rectangle<int> plotArea() const { return getLocalBounds().reduced (8).withTrimmedTop (16); }
    juce::Rectangle<int> secondsButtonArea() const { return getLocalBounds().reduced (10, 6).removeFromTop (14).removeFromRight (50); }

    void clearColumns()
    {
        cols.assign ((size_t) juce::jmax (1, plotArea().getWidth()), Col {});
        writePos = 0; sampleAcc = 0; cur = {};
    }

    static float coef (double fc, double fs) { return (float) (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * fc / fs)); }

    static juce::Colour colourFor (const Col& c)
    {
        // highs carry less energy, so weight them up to make the colour meaningful
        float wl = c.low, wm = c.mid * 2.5f, wh = c.high * 7.0f;
        const float s = wl + wm + wh;
        if (s <= 0) return spectra::theme::violet;
        wl /= s; wm /= s; wh /= s;
        auto mix = [&] (juce::uint8 (juce::Colour::*get)() const)
        {
            return (juce::uint8) juce::jlimit (0.0f, 255.0f,
                wl * (float) (spectra::theme::violet.*get)() + wm * (float) (spectra::theme::blue.*get)() + wh * (float) (spectra::theme::gold.*get)());
        };
        return juce::Colour (mix (&juce::Colour::getRed), mix (&juce::Colour::getGreen), mix (&juce::Colour::getBlue));
    }

    std::vector<Col> cols;
    int writePos = 0;
    double sampleAcc = 0, lastFs = 0;
    Col cur;
    float lpLow = 0, lpHigh = 0, aLow = 0.03f, aHigh = 0.3f;
    int seconds = 4;
};
