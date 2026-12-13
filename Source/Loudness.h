#pragma once
// EBU R128 / ITU-R BS.1770-4 loudness meter.
// Plain C++ (no JUCE) so it can be unit-tested on its own.
// process() runs on the audio thread; results are read from the GUI through atomics.

#include <array>
#include <atomic>
#include <cmath>
#include <limits>

namespace spectra
{

constexpr double pi = 3.14159265358979323846; // M_PI is missing on Windows (MSVC)

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1 = 0, z2 = 0;

    inline double process (double x) noexcept
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() noexcept { z1 = z2 = 0; }
};

class LoudnessMeter
{
public:
    static constexpr float minusInf = -std::numeric_limits<float>::infinity();

    std::atomic<float> momentary  { minusInf };  // 400 ms
    std::atomic<float> shortTerm  { minusInf };  // 3 s
    std::atomic<float> integrated { minusInf };  // gated, since last reset

    void prepare (double sampleRate)
    {
        fs = sampleRate > 0 ? sampleRate : 44100.0;

        // Stage 1: high shelf (head effect)
        {
            const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
            const double K  = std::tan (spectra::pi * f0 / fs);
            const double Vh = std::pow (10.0, G / 20.0);
            const double Vb = std::pow (Vh, 0.4996667741545416);
            const double a0 = 1.0 + K / Q + K * K;
            Biquad s;
            s.b0 = (Vh + Vb * K / Q + K * K) / a0;
            s.b1 = 2.0 * (K * K - Vh) / a0;
            s.b2 = (Vh - Vb * K / Q + K * K) / a0;
            s.a1 = 2.0 * (K * K - 1.0) / a0;
            s.a2 = (1.0 - K / Q + K * K) / a0;
            for (auto& ch : shelf) ch = s;
        }
        // Stage 2: high pass (RLB)
        {
            const double f0 = 38.13547087602444, Q = 0.5003270373238773;
            const double K  = std::tan (spectra::pi * f0 / fs);
            const double a0 = 1.0 + K / Q + K * K;
            Biquad h;
            h.b0 = 1.0; h.b1 = -2.0; h.b2 = 1.0;
            h.a1 = 2.0 * (K * K - 1.0) / a0;
            h.a2 = (1.0 - K / Q + K * K) / a0;
            for (auto& ch : highpass) ch = h;
        }

        subblockLen = (int) std::lround (fs * 0.1); // 100 ms steps (75 % overlap for 400 ms blocks)
        resetAll();
    }

    void resetAll() noexcept
    {
        for (auto& f : shelf)    f.reset();
        for (auto& f : highpass) f.reset();
        acc = 0; accCount = 0;
        ring.fill (0.0); ringPos = 0; ringFilled = 0;
        momentary.store (minusInf);
        shortTerm.store (minusInf);
        resetIntegrated();
    }

    void resetIntegrated() noexcept
    {
        histCount.fill (0);
        histEnergy.fill (0.0);
        integrated.store (minusInf);
        skipBlocks = 3; // the next 400 ms blocks still overlap audio from before the reset
    }

    // left/right may be the same pointer for mono input
    void process (const float* left, const float* right, int numSamples) noexcept
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const double l = highpass[0].process (shelf[0].process (left[i]));
            const double r = highpass[1].process (shelf[1].process (right[i]));
            acc += l * l + r * r;

            if (++accCount >= subblockLen)
            {
                pushSubblock (acc / (double) subblockLen);
                acc = 0; accCount = 0;
            }
        }
    }

    static double toLufs (double meanSquare) noexcept
    {
        return meanSquare > 0 ? -0.691 + 10.0 * std::log10 (meanSquare) : -std::numeric_limits<double>::infinity();
    }

private:
    static constexpr int ringSize   = 30;   // 30 x 100 ms = 3 s
    static constexpr int numBins    = 800;  // -70 .. +10 LUFS in 0.1 LU steps
    static constexpr double histLow = -70.0;

    void pushSubblock (double ms) noexcept
    {
        ring[(size_t) ringPos] = ms;
        ringPos = (ringPos + 1) % ringSize;
        if (ringFilled < ringSize) ++ringFilled;
        if (ringFilled < 4) return;

        const double m = meanOfLast (4);
        momentary.store ((float) toLufs (m));
        shortTerm.store ((float) toLufs (meanOfLast (ringFilled))); // shows a value before the full 3 s are in

        // gating block for integrated loudness
        const double lm = toLufs (m);
        if (skipBlocks > 0) { --skipBlocks; return; }
        if (lm > histLow)
        {
            int bin = (int) ((lm - histLow) * 10.0);
            bin = bin < 0 ? 0 : (bin >= numBins ? numBins - 1 : bin);
            histCount[(size_t) bin] += 1;
            histEnergy[(size_t) bin] += m;
            updateIntegrated();
        }
    }

    double meanOfLast (int n) const noexcept
    {
        double s = 0;
        for (int k = 1; k <= n; ++k)
            s += ring[(size_t) ((ringPos - k + ringSize) % ringSize)];
        return s / n;
    }

    void updateIntegrated() noexcept
    {
        double e = 0; long long c = 0;
        for (int b = 0; b < numBins; ++b) { e += histEnergy[(size_t) b]; c += histCount[(size_t) b]; }
        if (c == 0) return;

        const double relativeGate = toLufs (e / (double) c) - 10.0;

        double e2 = 0; long long c2 = 0;
        for (int b = 0; b < numBins; ++b)
        {
            const double binLoudness = histLow + (b + 0.5) * 0.1;
            if (binLoudness > relativeGate) { e2 += histEnergy[(size_t) b]; c2 += histCount[(size_t) b]; }
        }
        if (c2 > 0) integrated.store ((float) toLufs (e2 / (double) c2));
    }

    double fs = 44100.0;
    std::array<Biquad, 2> shelf, highpass;

    double acc = 0;
    int accCount = 0, subblockLen = 4410;

    std::array<double, ringSize> ring {};
    int ringPos = 0, ringFilled = 0, skipBlocks = 0;

    std::array<long long, numBins> histCount {};
    std::array<double, numBins> histEnergy {};
};

} // namespace spectra
