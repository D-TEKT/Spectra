#pragma once
#include "Theme.h"
#include <array>

// Scrolling waveform: newest audio enters on the right and slides to the left.
// Each column is coloured by where its energy sits in the spectrum, using the same
// gradient as FL Studio's waveform colours: deep lows = dark red, then coral, pink,
// cream around 600 Hz, mint around 6 kHz and purple at the very top.
class WaveformView : public juce::Component
{
public:
    std::function<void (int)> onSecondsChanged;

    void setSeconds (int s) { seconds = s; clearColumns(); }
    int getSeconds() const { return seconds; }

    void push (const float* L, const float* R, int n, double fs)
    {
        if (cols.empty()) return;
        if (std::abs (fs - lastFs) > 0.5) setupFilters (fs);

        const double samplesPerCol = seconds * fs / (double) cols.size();

        for (int i = 0; i < n; ++i)
        {
            const float l = L[i], r = R[i];
            const float m = 0.5f * (l + r);

            // split into bands: band k = lowpass(k) - lowpass(k-1)
            float prev = 0.0f;
            for (int b = 0; b < numSplits; ++b)
            {
                const float lp = splits[(size_t) b].process (m);
                const float band = lp - prev;
                cur.energy[(size_t) b] += band * band;
                prev = lp;
            }
            const float top = m - prev;
            cur.energy[numSplits] += top * top;

            cur.peak = juce::jmax (cur.peak, std::abs (l), std::abs (r));
            cur.sq  += 0.5f * (l * l + r * r);
            ++cur.count;

            sampleAcc += 1.0;
            if (sampleAcc >= samplesPerCol)
            {
                sampleAcc -= samplesPerCol;
                cur.colour = colourFor (cur);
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

            const float px = (float) area.getX() + (float) x;
            const float rms = std::sqrt (c.sq / (float) c.count);

            // outer body (peak): solid, slightly darker
            const float hp = juce::jmax (1.0f, juce::jmin (1.0f, c.peak) * half);
            g.setColour (c.colour.darker (0.25f));
            g.fillRect (px, midY - hp, 1.0f, 2.0f * hp);

            // inner core (RMS): full colour, so the body reads as a thick shape
            const float hr = juce::jmin (1.0f, rms * 1.4f) * half;
            g.setColour (c.colour);
            g.fillRect (px, midY - hr, 1.0f, 2.0f * hr);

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

    // Gradient from FL Studio's waveform colour settings (frequency -> colour)
    static juce::Colour colourAtFrequency (float hz)
    {
        struct Stop { float hz; juce::uint32 argb; };
        static const Stop stops[] = {
            {    20.0f, 0xff7a1e48 },   // dark red / maroon
            {   115.0f, 0xffc8705f },   // coral
            {   280.0f, 0xffdf8a88 },   // pink
            {   592.0f, 0xfff2f0c9 },   // cream
            {  5785.0f, 0xff7db59c },   // mint green
            { 20000.0f, 0xff6f6e9b },   // slate purple
        };
        constexpr int n = (int) (sizeof (stops) / sizeof (stops[0]));
        if (hz <= stops[0].hz) return juce::Colour (stops[0].argb);
        for (int i = 1; i < n; ++i)
        {
            if (hz <= stops[i].hz)
            {
                const float t = std::log (hz / stops[i - 1].hz) / std::log (stops[i].hz / stops[i - 1].hz);
                return juce::Colour (stops[i - 1].argb).interpolatedWith (juce::Colour (stops[i].argb), t);
            }
        }
        return juce::Colour (stops[n - 1].argb);
    }

private:
    // 2nd-order Butterworth low-pass (RBJ)
    struct LowPass
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void setup (double fc, double fs)
        {
            const double w = 2.0 * juce::MathConstants<double>::pi * juce::jmin (fc, fs * 0.45) / fs;
            const double cw = std::cos (w), alpha = std::sin (w) / (2.0 * 0.7071067811865476);
            const double a0 = 1.0 + alpha;
            b0 = (float) ((1.0 - cw) * 0.5 / a0); b1 = (float) ((1.0 - cw) / a0); b2 = b0;
            a1 = (float) (-2.0 * cw / a0);        a2 = (float) ((1.0 - alpha) / a0);
            z1 = z2 = 0;
        }
        inline float process (float x) noexcept
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    static constexpr int numSplits = 5, numBands = numSplits + 1;
    // band edges (Hz) and the frequency each band stands for
    static constexpr float splitHz[numSplits]  = { 70.0f, 200.0f, 430.0f, 2000.0f, 10000.0f };
    static constexpr float centreHz[numBands]  = { 40.0f, 115.0f, 280.0f, 900.0f, 5000.0f, 14000.0f };
    // music has much less energy up high; weight those bands up so the colour follows what you hear
    static constexpr float weight[numBands]    = { 1.0f, 1.0f, 1.6f, 3.0f, 9.0f, 20.0f };

    struct Col
    {
        float peak = 0, sq = 0;
        std::array<float, numBands> energy {};
        int count = 0;
        juce::Colour colour;
    };

    juce::Rectangle<int> plotArea() const { return getLocalBounds().reduced (8).withTrimmedTop (16); }
    juce::Rectangle<int> secondsButtonArea() const { return getLocalBounds().reduced (10, 6).removeFromTop (14).removeFromRight (50); }

    void clearColumns()
    {
        cols.assign ((size_t) juce::jmax (1, plotArea().getWidth()), Col {});
        writePos = 0; sampleAcc = 0; cur = {};
    }

    void setupFilters (double fs)
    {
        lastFs = fs;
        for (int b = 0; b < numSplits; ++b)
            splits[(size_t) b].setup (splitHz[b], fs);
    }

    // energy-weighted average of the bands on a log-frequency scale -> gradient colour
    static juce::Colour colourFor (const Col& c)
    {
        float sumW = 0, sumLog = 0;
        for (int b = 0; b < numBands; ++b)
        {
            const float e = c.energy[(size_t) b] * weight[b];
            sumW += e;
            sumLog += e * std::log2 (centreHz[b]);
        }
        if (sumW <= 1e-12f) return colourAtFrequency (115.0f);
        return colourAtFrequency (std::exp2 (sumLog / sumW));
    }

    std::vector<Col> cols;
    std::array<LowPass, numSplits> splits;
    int writePos = 0;
    double sampleAcc = 0, lastFs = 0;
    Col cur;
    int seconds = 4;
};
