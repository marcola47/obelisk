// Build:  g++ -std=c++17 -O2 -I../Source/DSP dsp_test.cpp -o dsp_test && ./dsp_test
#include "ObeliskDsp.h"
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <random>

using namespace obelisk;
using cd = std::complex<double>;

static void fft (std::vector<cd>& a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap (a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = -2 * kPi / (double) len;
        const cd wl (std::cos (ang), std::sin (ang));
        for (size_t i = 0; i < n; i += len)
        {
            cd w (1);
            for (size_t k = 0; k < len / 2; ++k, w *= wl)
            {
                cd u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v; a[i + k + len / 2] = u - v;
            }
        }
    }
}

static std::vector<float> run (AmpChannel& ch, const std::vector<float>& in, const AmpParams& p)
{
    std::vector<float> out (in.size());
    for (size_t i = 0; i < in.size(); i += 512)
        ch.process (in.data() + i, out.data() + i, (int) std::min<size_t> (512, in.size() - i), p);
    return out;
}
static double rmsDb (const std::vector<float>& x, size_t from)
{
    double s = 0; for (size_t i = from; i < x.size(); ++i) s += (double) x[i] * x[i];
    return 10 * std::log10 (s / (double) (x.size() - from) + 1e-20);
}
static double peak (const std::vector<float>& x) { double m = 0; for (float v : x) m = std::max (m, (double) std::fabs (v)); return m; }

// pluck-like signal: harmonic series with decay
static std::vector<float> pluck (double fs, double f0, double amp, double secs)
{
    std::vector<float> x ((size_t) (fs * secs));
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double t = (double) i / fs;
        double s = 0;
        for (int h = 1; h <= 8; ++h) s += std::sin (2 * kPi * f0 * h * t) / (double) h * std::exp (-t * (0.8 + 0.35 * h));
        x[i] = (float) (amp * s * std::min (1.0, t * 400.0) * 1.5);
    }
    return x;
}
static std::vector<float> sine (double fs, double f, double amp, double secs)
{
    std::vector<float> x ((size_t) (fs * secs));
    for (size_t i = 0; i < x.size(); ++i) x[i] = (float) (amp * std::sin (2 * kPi * f * (double) i / fs));
    return x;
}
static double toneAmp (const std::vector<float>& x, double fs, double f)
{
    const size_t from = x.size() / 2; double re = 0, im = 0;
    for (size_t i = from; i < x.size(); ++i) { const double w = 2 * kPi * f * (double) i / fs; re += x[i] * std::cos (w); im += x[i] * std::sin (w); }
    return 2.0 * std::sqrt (re * re + im * im) / (double) (x.size() - from);
}

static AmpParams preset (bool modern, double gain = .5, double tight = .5, double voice = .5)
{
    AmpParams p; p.modern = modern; p.gain = gain; p.tight = tight; p.voice = voice; p.gateOn = false; return p;
}

int main()
{
    const double fs = 48000;
    int fails = 0;
    auto check = [&] (bool ok, const char* what) { std::printf ("  [%s] %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++fails; };

    //----------------------------------------------------------------------------------------------
    std::printf ("\n1. Oversampler: latency + passband flatness\n");
    for (int factor : { 2, 4 })
    {
        Oversampler os; os.prepare (factor);
        std::vector<double> imp (400, 0.0); imp[10] = 1.0;
        int idx = -1; double mx = 0;
        for (size_t i = 0; i < imp.size(); ++i) { const double y = os.process (imp[i], [] (double v) { return v; }); if (std::fabs (y) > mx) { mx = std::fabs (y); idx = (int) i; } }
        std::printf ("  %dx: impulse peak at +%d samples (reported %d), peak %.4f\n", factor, idx - 10, os.latency(), mx);
        check (idx - 10 == os.latency(), "measured latency == reported latency");
        for (double f : { 1000.0, 10000.0, 16000.0 })
        {
            Oversampler o2; o2.prepare (factor);
            std::vector<float> s = sine (fs, f, 0.5, 0.5), y (s.size());
            for (size_t i = 0; i < s.size(); ++i) y[i] = (float) o2.process (s[i], [] (double v) { return v; });
            const double g = 20 * std::log10 (toneAmp (y, fs, f) / 0.5);
            std::printf ("     %5.0f Hz: %+.2f dB\n", f, g);
            if (f <= 10000) check (std::fabs (g) < 0.1, "passband flat < 0.1 dB up to 10 kHz");
        }
    }

    //----------------------------------------------------------------------------------------------
    std::printf ("\n2. Stability fuzz (random params, loud noise + full-scale tones, 44.1/48/96 kHz)\n");
    {
        std::mt19937 rng (1234);
        std::uniform_real_distribution<double> U (0, 1);
        bool allFinite = true; double worst = 0;
        for (double sr : { 44100.0, 48000.0, 96000.0 })
            for (int t = 0; t < 12; ++t)
            {
                AmpChannel ch; ch.prepare (sr);
                AmpParams p; p.modern = U (rng) > .5; p.gain = U (rng); p.master = U (rng); p.bass = U (rng); p.mid = U (rng); p.treble = U (rng);
                p.presence = U (rng); p.depth = U (rng); p.tight = U (rng); p.voice = U (rng);
                p.boostOn = U (rng) > .5; p.boostDrive = U (rng); p.boostTone = U (rng); p.boostLevel = U (rng);
                for (int i = 0; i < 5; ++i) p.eqDb[i] = (U (rng) - .5) * 24;
                p.gateThreshDb = -80 + 60 * U (rng);
                std::vector<float> x ((size_t) (sr * 1.5));
                for (size_t i = 0; i < x.size(); ++i)
                {
                    const double tt = (double) i / sr;
                    x[i] = (float) ((U (rng) - .5) * 2.0 * (tt < .5 ? 1.0 : 0.1) + (tt > .8 ? std::sin (2 * kPi * 55.0 * tt) : 0.0));
                }
                auto y = run (ch, x, p);
                for (float v : y) if (! std::isfinite (v)) allFinite = false;
                worst = std::max (worst, peak (y));
            }
        check (allFinite, "all outputs finite");
        std::printf ("  worst-case peak across fuzz: %.2f (pre-cab, pre-output-gain)\n", worst);
        check (worst < 8.0, "no runaway levels");
    }

    //----------------------------------------------------------------------------------------------
    std::printf ("\n3. Small-signal frequency response (gain 0, master 5, -60 dBFS sine), dB re 1 kHz\n");
    std::printf ("  %-9s", "Hz");
    const double fr[] = { 40, 60, 80, 120, 200, 350, 500, 800, 1000, 1600, 2500, 4000, 6500, 9000 };
    for (double f : fr) std::printf ("%6.0f", f);
    std::printf ("\n");
    for (int mode = 0; mode < 2; ++mode)
    {
        AmpParams p = preset (mode == 1, 0.0, 0.0); // tight 0 so the HPF does not dominate
        double ref = 0;
        std::vector<double> g;
        for (double f : fr)
        {
            AmpChannel ch; ch.prepare (fs);
            auto y = run (ch, sine (fs, f, 0.001, 1.5), p);
            g.push_back (20 * std::log10 (toneAmp (y, fs, f) / 0.001));
            if (f == 1000.0) ref = g.back();
        }
        std::printf ("  %-9s", mode ? "MODERN" : "VINTAGE");
        for (double v : g) std::printf ("%6.1f", v - ref);
        std::printf ("   (1k abs %+.1f dB)\n", ref);
    }

    //----------------------------------------------------------------------------------------------
    std::printf ("\n4. Dynamics: THD-like measure vs picking level (gain .45, master .5), 110 Hz tone\n");
    for (int mode = 0; mode < 2; ++mode)
    {
        std::printf ("  %-8s", mode ? "MODERN" : "VINTAGE");
        AmpParams p = preset (mode == 1, 0.45, 0.5);
        for (double db : { -40.0, -30.0, -20.0, -12.0, -6.0 })
        {
            AmpChannel ch; ch.prepare (fs);
            const double a = std::pow (10.0, db / 20);
            auto y = run (ch, sine (fs, 110.0, a, 1.5), p);
            double tot = 0; for (size_t i = y.size() / 2; i < y.size(); ++i) tot += (double) y[i] * y[i];
            tot = std::sqrt (2.0 * tot / (double) (y.size() / 2));
            const double fund = toneAmp (y, fs, 110.0);
            const double dist = std::sqrt (std::max (0.0, tot * tot - fund * fund));
            std::printf ("  in %4.0f dB: out %6.1f dBFS, distortion %5.1f%%", db, 20 * std::log10 (tot + 1e-12), 100 * dist / tot);
        }
        std::printf ("\n");
    }

    std::printf ("\n   Gain knob sweep (pluck on Drop-C low string 65.4 Hz, peak 0.25): output RMS dBFS and crest factor\n");
    for (int mode = 0; mode < 2; ++mode)
        for (double gain : { 0.1, 0.3, 0.5, 0.7, 0.9 })
        {
            AmpChannel ch; ch.prepare (fs);
            auto y = run (ch, pluck (fs, 65.41, 0.25, 1.5), preset (mode == 1, gain));
            std::printf ("  %-8s gain %.1f  RMS %6.1f dBFS  peak %.2f\n", mode ? "MODERN" : "VINTAGE", gain, rmsDb (y, 2400), peak (y));
        }

    //----------------------------------------------------------------------------------------------
    std::printf ("\n5. Tight control: fraction of energy below 120 Hz after the amp (Drop A low string, 55 Hz, gain .7)\n");
    auto lowFrac = [&] (const std::vector<float>& y)
    {
        std::vector<cd> a (32768); const size_t off = 4800;
        for (size_t i = 0; i < a.size(); ++i) a[i] = (double) y[off + i] * (0.5 - 0.5 * std::cos (2 * kPi * (double) i / (double) a.size()));
        fft (a); double lo = 0, all = 0;
        for (size_t k = 1; k < a.size() / 2; ++k) { const double f = (double) k * fs / (double) a.size(); const double e = std::norm (a[k]); all += e; if (f < 120) lo += e; }
        return lo / all;
    };
    for (int mode = 0; mode < 2; ++mode)
    {
        std::printf ("  %-8s", mode ? "MODERN" : "VINTAGE");
        for (double t : { 0.0, 0.5, 1.0 })
        {
            AmpChannel ch; ch.prepare (fs);
            auto y = run (ch, pluck (fs, 55.0, 0.25, 2.0), preset (mode == 1, 0.7, t));
            std::printf ("  tight %.1f: %5.1f%% LF", t, 100 * lowFrac (y));
        }
        std::printf ("\n");
    }
    {
        // Voice sweep in VINTAGE mode
        std::printf ("  Voice sweep (vintage mode, tight .5):");
        for (double v : { 0.0, 0.5, 1.0 })
        {
            AmpChannel ch; ch.prepare (fs);
            auto y = run (ch, pluck (fs, 55.0, 0.25, 2.0), preset (false, 0.7, 0.5, v));
            std::printf ("  voice %.1f: %5.1f%% LF", v, 100 * lowFrac (y));
        }
        std::printf ("\n");
    }

    //----------------------------------------------------------------------------------------------
    std::printf ("\n6. Aliasing: 1.234 kHz sine, high gain; energy NOT on harmonics, dB re. fundamental (lower is better)\n");
    for (int mode = 0; mode < 2; ++mode)
        for (int of : { 1, 2, 4 })
        {
            AmpChannel ch; ch.prepare (fs, of);
            AmpParams p = preset (mode == 1, 0.9, 0.5); p.boostOn = true; p.boostDrive = 0.8;
            auto y = run (ch, sine (fs, 1234.0, 0.2, 2.0), p);
            const size_t N = 65536, off = 20000;
            std::vector<cd> a (N);
            for (size_t i = 0; i < N; ++i) a[i] = (double) y[off + i] * (0.5 - 0.5 * std::cos (2 * kPi * (double) i / (double) N));
            fft (a);
            const double binHz = fs / (double) N, f0 = 1234.0 * (double) N / fs * 1.0; (void) f0;
            double fund = 0, alias = 0, total = 0, aliasLo = 0;
            for (size_t k = 1; k < N / 2; ++k)
            {
                const double f = (double) k * binHz, e = std::norm (a[k]);
                total += e;
                const double hr = f / 1234.0, nearest = std::round (hr);
                if (std::fabs (f - 1234.0) < 40) fund += e;
                else if (std::fabs (hr - nearest) * 1234.0 > 60.0 && f > 150.0) { alias += e; if (f < 7000.0) aliasLo += e; } // away from every harmonic
            }
            std::printf ("  %-8s OS x%d : inharmonic energy %6.1f dB re fundamental, %6.1f dB re total; below 7 kHz only: %6.1f dB re total\n", mode ? "MODERN" : "VINTAGE", of, 10 * std::log10 (alias / fund + 1e-30), 10 * std::log10 (alias / total + 1e-30), 10 * std::log10 (aliasLo / total + 1e-30));
        }

    //----------------------------------------------------------------------------------------------
    std::printf ("\n7. Gate: decay following (pluck 82 Hz, gate -45 dB, release 120 ms) and silence\n");
    {
        AmpChannel ch; ch.prepare (fs);
        AmpParams p = preset (true, 0.5); p.gateOn = true; p.gateThreshDb = -45; p.gateReleaseMs = 120;
        std::vector<float> x = pluck (fs, 82.4, 0.3, 3.0);
        for (size_t i = (size_t) (fs * 2.2); i < x.size(); ++i) x[i] = (float) ((((i * 7919) % 1000) / 1000.0 - .5) * 2e-4); // noise floor ~ -80 dB
        auto y = run (ch, x, p);
        auto seg = [&] (double a, double b) { std::vector<float> s (y.begin() + (long) (fs * a), y.begin() + (long) (fs * b)); return rmsDb (s, 0); };
        std::printf ("  output RMS: 0.1-0.3 s %.1f dB | 1.0-1.2 s %.1f dB | 1.8-2.0 s %.1f dB | noise floor (2.5-2.9 s) %.1f dB\n", seg (.1, .3), seg (1.0, 1.2), seg (1.8, 2.0), seg (2.5, 2.9));
        check (seg (2.5, 2.9) < seg (1.8, 2.0) - 20.0, "gate closes on noise floor");
    }

    //----------------------------------------------------------------------------------------------
    std::printf ("\n8. Procedural cabinet IRs: magnitude (dB re 800 Hz)\n");
    {
        std::printf ("  %-14s", "Hz");
        const double cf[] = { 60, 80, 100, 150, 250, 500, 800, 1500, 2500, 3500, 5000, 7000, 10000 };
        for (double f : cf) std::printf ("%6.0f", f);
        std::printf ("\n");
        for (int size = 0; size < 3; ++size)
            for (int spk = 0; spk < 2; ++spk)
            {
                auto ir = makeCabIr (fs, size, spk);
                std::printf ("  %dx12 %-8s ", size == 0 ? 1 : (size == 1 ? 2 : 4), spk ? "modern" : "vintage");
                for (double f : cf)
                {
                    double re = 0, im = 0; for (size_t i = 0; i < ir.size(); ++i) { const double w = 2 * kPi * f * (double) i / fs; re += ir[i] * std::cos (w); im -= ir[i] * std::sin (w); }
                    std::printf ("%6.1f", 20 * std::log10 (std::sqrt (re * re + im * im) + 1e-12));
                }
                std::printf ("\n");
            }
    }

    std::printf ("\n%s (%d failure%s)\n", fails ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED", fails, fails == 1 ? "" : "s");
    return fails ? 1 : 0;
}
