// Checks the loudness meter against EBU R128 reference values.
// EBU Tech 3341: a 997 Hz sine at X dBFS in both channels reads X LUFS;
// the same sine in only one channel reads 3.01 dB lower.
#include "../Source/Loudness.h"
#include <cstdio>
#include <algorithm>
#include <vector>

static int failures = 0;

static void check (const char* name, double got, double want, double tol)
{
    const bool ok = std::abs (got - want) <= tol;
    std::printf ("%s %-46s got %7.2f  want %7.2f\n", ok ? "PASS" : "FAIL", name, got, want);
    if (! ok) ++failures;
}

static void runSine (spectra::LoudnessMeter& m, double fs, double amp, double seconds, bool leftOnly = false)
{
    const int n = (int) (fs * seconds);
    std::vector<float> buf (512);
    static double phase = 0;
    for (int done = 0; done < n; done += 512)
    {
        const int len = std::min (512, n - done);
        for (int i = 0; i < len; ++i)
        {
            buf[(size_t) i] = (float) (amp * std::sin (phase));
            phase += 2.0 * spectra::pi * 997.0 / fs;
        }
        if (leftOnly) { std::vector<float> z ((size_t) len, 0.0f); m.process (buf.data(), z.data(), len); }
        else          m.process (buf.data(), buf.data(), len);
    }
}

static void runSilence (spectra::LoudnessMeter& m, double fs, double seconds)
{
    std::vector<float> z ((size_t) (fs * seconds), 0.0f);
    m.process (z.data(), z.data(), (int) z.size());
}

int main()
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        char label[80];
        spectra::LoudnessMeter m;
        m.prepare (fs);

        runSine (m, fs, 0.1, 10.0); // -20 dBFS
        std::snprintf (label, sizeof label, "%.0f Hz: short-term, sine -20 dBFS", fs);
        check (label, m.shortTerm.load(), -20.0, 0.1);
        std::snprintf (label, sizeof label, "%.0f Hz: integrated, sine -20 dBFS", fs);
        check (label, m.integrated.load(), -20.0, 0.1);

        runSilence (m, fs, 10.0);
        std::snprintf (label, sizeof label, "%.0f Hz: integrated ignores silence", fs);
        check (label, m.integrated.load(), -20.0, 0.15);

        runSine (m, fs, 1.0, 5.0); // 0 dBFS
        std::snprintf (label, sizeof label, "%.0f Hz: short-term, sine 0 dBFS", fs);
        check (label, m.shortTerm.load(), 0.0, 0.1);

        runSine (m, fs, 1.0, 5.0, true);
        std::snprintf (label, sizeof label, "%.0f Hz: short-term, 0 dBFS left only", fs);
        check (label, m.shortTerm.load(), -3.01, 0.1);

        m.resetIntegrated();
        runSine (m, fs, 0.0316228, 5.0); // -30 dBFS
        std::snprintf (label, sizeof label, "%.0f Hz: integrated after reset (-30)", fs);
        check (label, m.integrated.load(), -30.0, 0.1);
    }

    std::printf (failures == 0 ? "\nAll loudness tests passed\n" : "\n%d loudness test(s) failed\n", failures);
    return failures == 0 ? 0 : 1;
}
