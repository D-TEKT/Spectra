#pragma once
#include "Theme.h"
#include <juce_dsp/juce_dsp.h>

// Frequency spectrum with peak hold, note readout on hover and an automatic "low note" readout.
class SpectrumView : public juce::Component
{
public:
    SpectrumView()
    {
        window.resize (fftSize);
        juce::dsp::WindowingFunction<float>::fillWindowingTables (window.data(), fftSize,
            juce::dsp::WindowingFunction<float>::hann, false);
        windowSum = 0;
        for (float w : window) windowSum += w;

        history.assign (fftSize, 0.0f);
        lowHistory.assign (fftSize, 0.0f);
        lowSmooth.assign (numBins, -120.0f);
        fftData.assign (fftSize * 2, 0.0f);
        smooth.assign (numBins, -120.0f);
        hold.assign (numBins, -120.0f);
    }

    void push (const float* L, const float* R, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const float m = 0.5f * (L[i] + R[i]);
            history[(size_t) histPos] = m;
            histPos = (histPos + 1) % fftSize;

            // 4x decimated copy (two low-pass poles first) for a finer low-note analysis
            lp1 += lpCoef * (m - lp1);
            lp2 += lpCoef * (lp1 - lp2);
            if (++decimCount >= decim)
            {
                decimCount = 0;
                lowHistory[(size_t) lowPos] = lp2;
                lowPos = (lowPos + 1) % fftSize;
            }
        }
    }

    // called once per frame
    void update (double sampleRate)
    {
        if (std::abs (sampleRate - lastFs) > 0.5) { lastFs = sampleRate; lpCoef = (float) (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * 400.0 / sampleRate)); }
        fs = sampleRate;
        for (int i = 0; i < fftSize; ++i)
            fftData[(size_t) i] = history[(size_t) ((histPos + i) % fftSize)] * window[(size_t) i];
        std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);
        fft.performFrequencyOnlyForwardTransform (fftData.data(), true);

        for (int b = 0; b < numBins; ++b)
        {
            const float amp = 2.0f * fftData[(size_t) b] / windowSum;
            const float db = juce::Decibels::gainToDecibels (amp, -120.0f);
            float& s = smooth[(size_t) b];
            s = db > s ? s + 0.7f * (db - s) : s + 0.12f * (db - s);   // fast up, slow down
            float& h = hold[(size_t) b];
            h = juce::jmax (s, h - 0.25f);                              // peak hold falls slowly
        }
        findLowNote();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace spectra::theme;
        drawPanel (g, getLocalBounds().toFloat());
        auto area = plotArea().toFloat();

        // grid
        g.setFont (labelFont (10.0f));
        for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        {
            const float x = xForFreq (f, area);
            g.setColour (grid);
            g.drawVerticalLine ((int) x, area.getY(), area.getBottom());
            g.setColour (textDim.withAlpha (0.7f));
            g.drawText (f >= 1000 ? juce::String ((int) (f / 1000)) + "k" : juce::String ((int) f),
                        juce::Rectangle<float> (x + 2, area.getBottom() - 12, 30, 12), juce::Justification::left);
        }
        for (float db = -12; db > minDb; db -= 12)
        {
            g.setColour (grid);
            g.drawHorizontalLine ((int) yForDb (db, area), area.getX(), area.getRight());
        }

        // curves
        auto curve = [&] (const std::vector<float>& data) -> juce::Path
        {
            juce::Path p;
            const int w = (int) area.getWidth();
            for (int px = 0; px <= w; ++px)
            {
                const float f0 = freqForX (area.getX() + px - 0.5f, area), f1 = freqForX (area.getX() + px + 0.5f, area);
                float db = valueBetween (data, f0, f1);
                db += tiltDb (0.5f * (f0 + f1));
                const float y = yForDb (db, area);
                if (px == 0) p.startNewSubPath (area.getX(), y); else p.lineTo (area.getX() + px, y);
            }
            return p;
        };

        auto main = curve (smooth);
        juce::Path fill (main);
        fill.lineTo (area.getRight(), area.getBottom());
        fill.lineTo (area.getX(), area.getBottom());
        fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (violet.withAlpha (0.35f), area.getX(), area.getY(),
                                                 blue.withAlpha (0.05f), area.getX(), area.getBottom(), false));
        g.fillPath (fill);
        g.setColour (violet);
        g.strokePath (main, juce::PathStrokeType (1.5f));

        g.setColour (blue.withAlpha (0.5f));
        g.strokePath (curve (hold), juce::PathStrokeType (1.0f));

        drawTitle (g, getLocalBounds(), "SPECTRUM");

        // low note readout (top right)
        if (lowNoteFreq > 0)
        {
            g.setFont (numberFont (12.0f));
            g.setColour (gold);
            g.drawText ("LOW  " + noteName (lowNoteFreq) + "  " + juce::String (lowNoteFreq, 1) + " Hz",
                        getLocalBounds().reduced (10, 5).removeFromTop (16), juce::Justification::topRight);
        }

        // hover readout
        if (hoverX >= 0 && area.contains ((float) hoverX, area.getCentreY()))
        {
            const float f = freqForX ((float) hoverX, area);
            const float db = valueBetween (smooth, f, f);
            g.setColour (text.withAlpha (0.35f));
            g.drawVerticalLine (hoverX, area.getY(), area.getBottom());

            const juce::String s = juce::String (f, f < 100 ? 1 : 0) + " Hz  " + noteName (f) + "  " + formatDb (db) + " dB";
            g.setFont (numberFont (12.0f));
            const int tw = juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), s) + 12;
            auto box = juce::Rectangle<int> (hoverX + 8, (int) area.getY() + 4, tw, 18);
            if (box.getRight() > (int) area.getRight()) box.setX (hoverX - 8 - tw);
            g.setColour (bg.withAlpha (0.85f));
            g.fillRoundedRectangle (box.toFloat(), 4.0f);
            g.setColour (text);
            g.drawText (s, box, juce::Justification::centred);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { hoverX = e.x; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hoverX = -1; repaint(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { std::fill (hold.begin(), hold.end(), -120.0f); }

    static juce::String noteName (float f)
    {
        if (f <= 0) return {};
        static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const double midi = 69.0 + 12.0 * std::log2 (f / 440.0);
        const int nearest = (int) std::lround (midi);
        const int cents = (int) std::lround ((midi - nearest) * 100.0);
        const int idx = ((nearest % 12) + 12) % 12;
        juce::String s = juce::String (names[idx]) + juce::String (nearest / 12 - 1);
        if (cents != 0) s << (cents > 0 ? " +" : " ") << cents << "c";
        return s;
    }

private:
    static constexpr int fftOrder = 13, fftSize = 1 << fftOrder, numBins = fftSize / 2;
    static constexpr float minDb = -90.0f, maxDb = 6.0f;

    juce::Rectangle<int> plotArea() const { return getLocalBounds().reduced (8).withTrimmedTop (16); }

    static float tiltDb (float f) { return 4.5f * std::log2 (juce::jmax (1.0f, f) / 1000.0f); } // display tilt, 4.5 dB/oct

    float xForFreq (float f, juce::Rectangle<float> a) const
    {
        return a.getX() + a.getWidth() * std::log (f / 20.0f) / std::log (20000.0f / 20.0f);
    }
    float freqForX (float x, juce::Rectangle<float> a) const
    {
        return 20.0f * std::pow (1000.0f, (x - a.getX()) / a.getWidth());
    }
    float yForDb (float db, juce::Rectangle<float> a) const
    {
        return juce::jmap (juce::jlimit (minDb, maxDb, db), minDb, maxDb, a.getBottom(), a.getY());
    }

    // max over the bins in [f0, f1], or interpolated when the range is narrower than one bin
    float valueBetween (const std::vector<float>& data, float f0, float f1) const
    {
        const float binHz = (float) fs / fftSize;
        const float b0 = f0 / binHz, b1 = f1 / binHz;
        if (b1 - b0 < 1.0f)
        {
            const float b = juce::jlimit (0.0f, (float) numBins - 2.0f, 0.5f * (b0 + b1));
            const int i = (int) b;
            const float t = b - (float) i;
            return data[(size_t) i] * (1 - t) + data[(size_t) i + 1] * t;
        }
        float m = -120.0f;
        for (int i = juce::jmax (0, (int) b0); i <= juce::jmin (numBins - 1, (int) b1); ++i)
            m = juce::jmax (m, data[(size_t) i]);
        return m;
    }

    void findLowNote()
    {
        // FFT of the decimated signal: same size, 4x finer frequency steps
        const double lowFs = fs / decim;
        for (int i = 0; i < fftSize; ++i)
            fftData[(size_t) i] = lowHistory[(size_t) ((lowPos + i) % fftSize)] * window[(size_t) i];
        std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);
        fft.performFrequencyOnlyForwardTransform (fftData.data(), true);

        const float binHz = (float) lowFs / fftSize;
        const int lo = juce::jmax (2, (int) (25.0f / binHz)), hi = juce::jmin (numBins - 2, (int) (250.0f / binHz));
        for (int b = lo - 1; b <= hi + 1; ++b)
        {
            const float db = juce::Decibels::gainToDecibels (2.0f * fftData[(size_t) b] / windowSum, -120.0f);
            float& s = lowSmooth[(size_t) b];
            s += 0.5f * (db - s);
        }

        int best = -1; float bestDb = -55.0f;
        for (int b = lo; b <= hi; ++b)
            if (lowSmooth[(size_t) b] > bestDb && lowSmooth[(size_t) b] >= lowSmooth[(size_t) b - 1] && lowSmooth[(size_t) b] >= lowSmooth[(size_t) b + 1])
                { bestDb = lowSmooth[(size_t) b]; best = b; }

        if (best < 0) { if (++silentFrames > 20) lowNoteFreq = 0; return; }
        silentFrames = 0;
        const float a = lowSmooth[(size_t) best - 1], c = lowSmooth[(size_t) best], d = lowSmooth[(size_t) best + 1];
        const float denom = a - 2 * c + d;
        const float delta = std::abs (denom) > 1e-6f ? 0.5f * (a - d) / denom : 0.0f;
        const float f = ((float) best + juce::jlimit (-0.5f, 0.5f, delta)) * binHz;
        if (lowNoteFreq <= 0 || std::abs (f - lowNoteFreq) > 4.0f) lowNoteFreq = f;   // new note: jump
        else lowNoteFreq += 0.25f * (f - lowNoteFreq);                                // same note: steady
    }

    juce::dsp::FFT fft { fftOrder };
    std::vector<float> window, history, fftData, smooth, hold, lowHistory, lowSmooth;
    static constexpr int decim = 4;
    int lowPos = 0, decimCount = 0, silentFrames = 0;
    float lp1 = 0, lp2 = 0, lpCoef = 0.05f;
    float windowSum = 1;
    int histPos = 0;
    double fs = 44100.0, lastFs = 0.0;
    int hoverX = -1;
    float lowNoteFreq = 0;
};
