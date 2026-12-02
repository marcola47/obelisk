// obelisk_render - standalone offline renderer for the Obelisk amp (no JUCE, no DAW, no dependencies).
//
//   obelisk_render in.wav out.wav [--preset N|name] [--set id=value ...] [--ir cab.wav] [--no-cab]
//                                 [--tail sec] [--normalize]
//   obelisk_render --demo outdir          render a synthetic Drop-A riff through every factory preset
//   obelisk_render --synth out.wav        write the synthetic dry guitar riff only
//   obelisk_render --export-cab out.wav [--rate 48000] [--set cabSize=2 --set cabSpeaker=1]   save a built-in cab as a WAV IR
//   obelisk_render --list                 list presets and parameter ids
//
// --set uses the same units as the plugin: knobs 0..10, dB, ms, switches 0/1, choices by index.
#include "../Source/DSP/ObeliskDsp.h"
#include "../Source/Presets.h"

#include <algorithm>
#include <cctype>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace obelisk;
using cd = std::complex<double>;

//==============================================================================
struct Audio
{
    int rate = 44100;
    int channels = 1;
    std::vector<std::vector<float>> d;   // d[channel][sample]
    size_t frames() const { return d.empty() ? 0 : d[0].size(); }
};

static bool readWav (const std::string& path, Audio& a, std::string& err)
{
    std::ifstream f (path, std::ios::binary);
    if (! f) { err = "cannot open " + path; return false; }
    std::vector<uint8_t> b ((std::istreambuf_iterator<char> (f)), std::istreambuf_iterator<char>());
    auto u16 = [&] (size_t o) { return (unsigned) (b[o] | (b[o + 1] << 8)); };
    auto u32 = [&] (size_t o) { return (uint32_t) b[o] | ((uint32_t) b[o + 1] << 8) | ((uint32_t) b[o + 2] << 16) | ((uint32_t) b[o + 3] << 24); };
    if (b.size() < 12 || std::memcmp (&b[0], "RIFF", 4) != 0 || std::memcmp (&b[8], "WAVE", 4) != 0) { err = path + ": not a RIFF/WAVE file"; return false; }

    unsigned tag = 0, ch = 0, bits = 0; uint32_t rate = 0; size_t dataOff = 0, dataLen = 0;
    for (size_t pos = 12; pos + 8 <= b.size();)
    {
        const uint32_t sz = u32 (pos + 4);
        const size_t body = pos + 8;
        if (std::memcmp (&b[pos], "fmt ", 4) == 0 && body + 16 <= b.size())
        {
            tag = u16 (body); ch = u16 (body + 2); rate = u32 (body + 4); bits = u16 (body + 14);
            if (tag == 0xFFFE && sz >= 26 && body + 26 <= b.size()) tag = u16 (body + 24);  // WAVE_FORMAT_EXTENSIBLE
        }
        else if (std::memcmp (&b[pos], "data", 4) == 0)
        {
            dataOff = body; dataLen = std::min<size_t> (sz, b.size() - body); break;
        }
        pos = body + sz + (sz & 1u);
    }
    if (ch < 1 || ch > 2 || rate == 0 || dataOff == 0) { err = path + ": unsupported or damaged WAV (need mono/stereo PCM or float)"; return false; }
    const bool isFloat = (tag == 3), isPcm = (tag == 1);
    if (! ((isPcm && (bits == 16 || bits == 24 || bits == 32)) || (isFloat && bits == 32))) { err = path + ": unsupported sample format (" + std::to_string (bits) + "-bit, tag " + std::to_string (tag) + ")"; return false; }

    const size_t bytes = bits / 8, frames = dataLen / (bytes * ch);
    a.rate = (int) rate; a.channels = (int) ch; a.d.assign (ch, std::vector<float> (frames));
    for (size_t i = 0; i < frames; ++i)
        for (unsigned c = 0; c < ch; ++c)
        {
            const uint8_t* p = &b[dataOff + (i * ch + c) * bytes];
            float v;
            if (isFloat) { std::memcpy (&v, p, 4); }
            else if (bits == 16) v = (float) (int16_t) (p[0] | (p[1] << 8)) / 32768.0f;
            else if (bits == 24) { int32_t s = (p[0] << 8) | (p[1] << 16) | ((uint32_t) p[2] << 24); v = (float) (s >> 8) / 8388608.0f; }
            else { int32_t s = (int32_t) ((uint32_t) p[0] | ((uint32_t) p[1] << 8) | ((uint32_t) p[2] << 16) | ((uint32_t) p[3] << 24)); v = (float) ((double) s / 2147483648.0); }
            a.d[c][i] = v;
        }
    return true;
}

static bool writeWav24 (const std::string& path, const Audio& a)
{
    std::ofstream f (path, std::ios::binary);
    if (! f) return false;
    const uint32_t frames = (uint32_t) a.frames(), ch = (uint32_t) a.channels, dataBytes = frames * ch * 3;
    auto w32 = [&] (uint32_t v) { for (int i = 0; i < 4; ++i) f.put ((char) ((v >> (8 * i)) & 0xff)); };
    auto w16 = [&] (uint32_t v) { for (int i = 0; i < 2; ++i) f.put ((char) ((v >> (8 * i)) & 0xff)); };
    f.write ("RIFF", 4); w32 (36 + dataBytes); f.write ("WAVEfmt ", 8); w32 (16); w16 (1); w16 (ch);
    w32 ((uint32_t) a.rate); w32 ((uint32_t) a.rate * ch * 3); w16 (ch * 3); w16 (24);
    f.write ("data", 4); w32 (dataBytes);
    for (uint32_t i = 0; i < frames; ++i)
        for (uint32_t c = 0; c < ch; ++c)
        {
            const int32_t v = (int32_t) std::lround (clampd ((double) a.d[c][i], -1.0, 1.0) * 8388607.0);
            f.put ((char) (v & 0xff)); f.put ((char) ((v >> 8) & 0xff)); f.put ((char) ((v >> 16) & 0xff));
        }
    return (bool) f;
}

//==============================================================================
static void fftInPlace (std::vector<cd>& a, bool inverse)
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
        const double ang = 2.0 * kPi / (double) len * (inverse ? 1.0 : -1.0);
        const cd wl (std::cos (ang), std::sin (ang));
        for (size_t i = 0; i < n; i += len)
        {
            cd w (1.0, 0.0);
            for (size_t k = 0; k < len / 2; ++k, w *= wl)
            {
                const cd u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v; a[i + k + len / 2] = u - v;
            }
        }
    }
    if (inverse) for (auto& v : a) v /= (double) n;
}

// FFT overlap-add convolution; output length = x.size() + h.size() - 1
static std::vector<float> convolve (const std::vector<float>& x, const std::vector<float>& h)
{
    const size_t M = h.size();
    size_t nfft = 8192; while (nfft < 2 * M) nfft <<= 1;
    const size_t B = nfft - M + 1;
    std::vector<cd> H (nfft, cd (0, 0));
    for (size_t i = 0; i < M; ++i) H[i] = h[i];
    fftInPlace (H, false);
    std::vector<double> y (x.size() + M - 1, 0.0);
    std::vector<cd> buf (nfft);
    for (size_t pos = 0; pos < x.size(); pos += B)
    {
        const size_t blk = std::min (B, x.size() - pos);
        std::fill (buf.begin(), buf.end(), cd (0, 0));
        for (size_t i = 0; i < blk; ++i) buf[i] = x[pos + i];
        fftInPlace (buf, false);
        for (size_t i = 0; i < nfft; ++i) buf[i] *= H[i];
        fftInPlace (buf, true);
        for (size_t i = 0; i < blk + M - 1; ++i) y[pos + i] += buf[i].real();
    }
    std::vector<float> result (y.size());
    std::transform (y.begin(), y.end(), result.begin(), [] (double v) { return static_cast<float> (v); });
    return result;
}

// windowed-sinc resampler for user IRs whose sample rate differs from the file being rendered
static std::vector<float> resample (const std::vector<float>& x, double from, double to)
{
    if (from == to) return x;
    const double ratio = to / from, cutoff = std::min (1.0, ratio);
    const int half = 24;
    std::vector<float> y ((size_t) std::ceil ((double) x.size() * ratio));
    for (size_t n = 0; n < y.size(); ++n)
    {
        const double t = (double) n / ratio;
        const long c = (long) std::floor (t);
        double acc = 0;
        for (long k = c - half + 1; k <= c + half; ++k)
        {
            if (k < 0 || k >= (long) x.size()) continue;
            const double d = t - (double) k, a = kPi * d * cutoff;
            const double s = std::fabs (d) < 1e-9 ? 1.0 : std::sin (a) / a;
            const double w = 0.5 + 0.5 * std::cos (kPi * d / (double) half);
            acc += x[(size_t) k] * s * w * cutoff;
        }
        y[n] = (float) acc;
    }
    return y;
}

static double magnitudeAt (const std::vector<float>& ir, double fs, double f)
{
    double re = 0, im = 0; const double w = 2 * kPi * f / fs;
    for (size_t i = 0; i < ir.size(); ++i) { re += ir[i] * std::cos (w * (double) i); im -= ir[i] * std::sin (w * (double) i); }
    return std::sqrt (re * re + im * im);
}

//==============================================================================
struct Settings
{
    AmpParams amp;
    bool cabOn = true;
    int cabSize = 2, cabSpeaker = 0;
    double outDb = 0.0;

    Settings() { setDefaults(); }

    void setDefaults()   // same defaults as the plugin
    {
        const double trim = amp.inputTrimDb, out = outDb;
        amp = AmpParams();
        amp.tight = 0.4; amp.boostDrive = 0.4;
        amp.inputTrimDb = trim; outDb = out;
        cabOn = true; cabSize = 2; cabSpeaker = 0;
    }

    bool set (const std::string& id, double v)
    {
        auto k = [&] { return clampd (v, 0.0, 10.0) * 0.1; };
        if (id == "modern") amp.modern = v > 0.5;
        else if (id == "gain") amp.gain = k();             else if (id == "master") amp.master = k();
        else if (id == "bass") amp.bass = k();             else if (id == "middle") amp.mid = k();
        else if (id == "treble") amp.treble = k();         else if (id == "presence") amp.presence = k();
        else if (id == "depth") amp.depth = k();           else if (id == "tight") amp.tight = k();
        else if (id == "voice") amp.voice = k();
        else if (id == "boostOn") amp.boostOn = v > 0.5;   else if (id == "boostDrive") amp.boostDrive = k();
        else if (id == "boostTone") amp.boostTone = k();   else if (id == "boostLevel") amp.boostLevel = k();
        else if (id == "gateOn") amp.gateOn = v > 0.5;     else if (id == "gateThresh") amp.gateThreshDb = clampd (v, -80.0, -20.0);
        else if (id == "gateRelease") amp.gateReleaseMs = clampd (v, 10.0, 500.0);
        else if (id == "cabOn") cabOn = v > 0.5;           else if (id == "cabSize") cabSize = (int) clampd (std::round (v), 0, 2);
        else if (id == "cabSpeaker") cabSpeaker = (int) clampd (std::round (v), 0, 1);
        else if (id == "cabSource") { /* chosen by --ir */ }
        else if (id == "eqOn") amp.eqOn = v > 0.5;
        else if (id == "eq1") amp.eqDb[0] = clampd (v, -12, 12); else if (id == "eq2") amp.eqDb[1] = clampd (v, -12, 12);
        else if (id == "eq3") amp.eqDb[2] = clampd (v, -12, 12); else if (id == "eq4") amp.eqDb[3] = clampd (v, -12, 12);
        else if (id == "eq5") amp.eqDb[4] = clampd (v, -12, 12);
        else if (id == "inputTrim") amp.inputTrimDb = clampd (v, -12, 12);
        else if (id == "outputLevel") outDb = clampd (v, -24, 12);
        else return false;
        return true;
    }

    void applyPreset (size_t index)   // identical behaviour to the plugin: defaults, then the preset's values; I/O untouched
    {
        setDefaults();
        for (auto& kv : factoryPresets()[index].values) set (kv.first, (double) kv.second);
    }
};

static std::string lower (std::string s) { for (auto& c : s) c = (char) std::tolower ((unsigned char) c); return s; }

static int findPreset (const std::string& q)
{
    const auto& p = factoryPresets();
    char* end = nullptr;
    const long n = std::strtol (q.c_str(), &end, 10);
    if (end && *end == 0 && n >= 1 && n <= (long) p.size()) return (int) n - 1;
    for (size_t i = 0; i < p.size(); ++i)
        if (lower (p[i].name).find (lower (q)) != std::string::npos) return (int) i;
    return -1;
}

//==============================================================================
static Audio render (const Audio& in, const Settings& s, const std::string& irFile, double tailSec, std::string& err)
{
    Audio out; out.rate = in.rate; out.channels = in.channels;
    const double fs = (double) in.rate;
    const size_t n = in.frames(), tail = (size_t) (tailSec * fs);

    // cabinet IR(s)
    std::vector<std::vector<float>> ir;
    if (s.cabOn)
    {
        if (irFile.empty())
            ir.push_back (makeCabIr (fs, s.cabSize, s.cabSpeaker));
        else
        {
            Audio ia;
            if (! readWav (irFile, ia, err)) return {};
            for (auto& ch : ia.d)
            {
                auto r = resample (ch, (double) ia.rate, fs);
                const double mag = magnitudeAt (r, fs, 800.0);
                if (mag > 1e-9) for (auto& v : r) v = (float) (v / mag);   // 0 dB at 800 Hz, like the built-in cabs
                ir.push_back (std::move (r));
            }
        }
    }

    AmpChannel probe; probe.prepare (fs);
    const size_t latency = (size_t) probe.getLatencySamples();

    for (int c = 0; c < in.channels; ++c)
    {
        AmpChannel amp; amp.prepare (fs);
        std::vector<float> x (in.d[(size_t) c]); x.resize (n + latency + tail, 0.0f);
        std::vector<float> y (x.size());
        for (size_t i = 0; i < x.size(); i += 512)
            amp.process (x.data() + i, y.data() + i, (int) std::min<size_t> (512, x.size() - i), s.amp);
        y.erase (y.begin(), y.begin() + (long) latency);   // latency compensation

        if (! ir.empty()) y = convolve (y, ir[(size_t) c % ir.size()]);
        const float g = (float) dbToLin (s.outDb);
        for (auto& v : y) v *= g;
        out.d.push_back (std::move (y));
    }
    return out;
}

static void stats (const Audio& a, double& peakOut, double& rmsDbOut)
{
    double pk = 0, ss = 0; size_t cnt = 0;
    for (auto& ch : a.d) for (float v : ch) { pk = std::max (pk, (double) std::fabs (v)); ss += (double) v * v; ++cnt; }
    peakOut = pk; rmsDbOut = 10.0 * std::log10 (ss / (double) std::max<size_t> (1, cnt) + 1e-20);
}

static void scaleTo (Audio& a, double peakTarget)
{
    double pk, r; stats (a, pk, r);
    if (pk <= 1e-9) return;
    const float g = (float) (peakTarget / pk);
    for (auto& ch : a.d) for (auto& v : ch) v *= g;
}

//==============================================================================
// Synthetic dry guitar (Karplus-Strong plucks) so the amp can be auditioned without a guitar.
static void addPluck (std::vector<float>& out, double fs, double t, double dur, double f0, double vel, bool palmMuted)
{
    // Karplus-Strong string, plucked as a triangle (pluck point 17% along the string). A magnetic pickup responds to
    // string *velocity*, so the output is differentiated: harmonic n then falls as ~1/n with a strong fundamental.
    const int N = std::max (2, (int) std::lround (fs / f0 - 0.5));
    std::vector<double> d ((size_t) N);
    const double p = 0.17;
    double mean = 0;
    for (int i = 0; i < N; ++i) { const double x = (double) i / N; d[(size_t) i] = x < p ? x / p : (1.0 - x) / (1.0 - p); mean += d[(size_t) i]; }
    for (auto& v : d) v -= mean / N;
    const double g = std::exp (-1.0 / ((palmMuted ? 0.07 : 3.5) * fs));
    const double pickupScale = fs / (2.0 * kPi * f0) * 0.5;
    const size_t i0 = (size_t) (t * fs), len = (size_t) (dur * fs), rel = (size_t) ((palmMuted ? 0.004 : 0.02) * fs);
    int idx = 0;
    double prev = d[0];
    for (size_t n = 0; n < len && i0 + n < out.size(); ++n)
    {
        const double y = d[(size_t) idx];
        const double env = n + rel > len ? (double) (len - n) / (double) rel : 1.0;
        out[i0 + n] += (float) ((y - prev) * pickupScale * vel * env);
        prev = y;
        const int nx = (idx + 1) % N;
        d[(size_t) idx] = 0.5 * (d[(size_t) idx] + d[(size_t) nx]) * g;
        idx = nx;
    }
}

static Audio synthRiff (int rate)
{
    const double fs = rate, s16 = 60.0 / 120.0 / 4.0;   // 120 bpm sixteenths
    Audio a; a.rate = rate; a.channels = 1;
    std::vector<float> x ((size_t) (fs * 12.5), 0.0f);
    auto power = [&] (double t, double dur, double root, bool pm, double vel)
    {
        addPluck (x, fs, t, dur, root, vel, pm);
        addPluck (x, fs, t, dur, root * 1.4983, vel * 0.85, pm);
        if (! pm) addPluck (x, fs, t, dur, root * 2.0, vel * 0.8, pm);
    };
    const double A1 = 55.0, C2 = 65.41, D2 = 73.42;   // Drop A: low string A1
    const int pat[16] = { 1, 0, 1, 1, 0, 1, 0, 0, 1, 0, 1, 1, 0, 0, 1, 0 };
    double t = 0.3;
    for (int bar = 0; bar < 2; ++bar)                  // 4 s of palm-muted chugs
        for (int i = 0; i < 16; ++i)
            if (pat[i]) power (t + (bar * 16 + i) * s16, 0.11, (bar == 1 && i >= 12) ? C2 : A1, true, i % 8 == 0 ? 1.0 : 0.8);
    t += 32 * s16;
    power (t, 2.0, A1, false, 1.0);  t += 2.0;         // sustained doom chords
    power (t, 1.5, C2, false, 1.0);  t += 1.5;
    power (t, 1.5, D2, false, 1.0);  t += 1.5;
    power (t, 3.0, A1, false, 1.0);
    a.d.push_back (std::move (x));
    scaleTo (a, 0.35);                                  // realistic DI level
    return a;
}

//==============================================================================
static void usage()
{
    std::puts ("obelisk_render - offline renderer for the Obelisk amp\n\n"
               "  obelisk_render in.wav out.wav [--preset N|name] [--set id=value ...] [--ir cab.wav] [--no-cab]\n"
               "                                [--tail sec] [--normalize]\n"
               "  obelisk_render --demo outdir        synthetic Drop-A riff through every factory preset\n"
               "  obelisk_render --synth out.wav      write the synthetic dry riff only\n"
               "  obelisk_render --export-cab out.wav [--rate 48000] [--set cabSize=2 --set cabSpeaker=1]\n"
               "  obelisk_render --list               presets and parameter ids\n\n"
               "Input: 16/24/32-bit PCM or 32-bit float WAV, mono or stereo. Output: 24-bit WAV.");
}

static void listAll()
{
    std::puts ("Factory presets:");
    int i = 1; for (auto& p : factoryPresets()) std::printf ("  %d  %s\n", i++, p.name);
    std::puts ("\nParameter ids for --set (units as in the plugin):\n"
               "  modern gain master bass middle treble presence depth tight voice        (modern 0/1, knobs 0..10)\n"
               "  boostOn boostDrive boostTone boostLevel                                  (0/1, 0..10)\n"
               "  gateOn gateThresh(-80..-20 dB) gateRelease(10..500 ms)\n"
               "  cabOn cabSize(0=1x12 1=2x12 2=4x12) cabSpeaker(0=vintage 1=modern)\n"
               "  eqOn eq1(90Hz) eq2(250Hz) eq3(800Hz) eq4(2.5k) eq5(6k)                   (dB, +-12)\n"
               "  inputTrim(+-12 dB) outputLevel(-24..+12 dB)");
}

static std::string slug (std::string s)
{
    for (auto& c : s) if (! std::isalnum ((unsigned char) c)) c = '_';
    return s;
}

int main (int argc, char** argv)
{
    std::vector<std::string> pos, sets;
    std::string presetArg, irFile, demoDir, synthOut, exportCab;
    double tail = 1.0; int exportRate = 48000; bool noCab = false, normalize = false, list = false;
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        auto next = [&] () -> std::string { return i + 1 < argc ? std::string (argv[++i]) : std::string(); };
        if (a == "--preset") presetArg = next();
        else if (a == "--set") sets.push_back (next());
        else if (a == "--ir") irFile = next();
        else if (a == "--no-cab") noCab = true;
        else if (a == "--tail") tail = std::atof (next().c_str());
        else if (a == "--normalize") normalize = true;
        else if (a == "--demo") demoDir = next();
        else if (a == "--synth") synthOut = next();
        else if (a == "--export-cab") exportCab = next();
        else if (a == "--rate") exportRate = std::max (8000, std::atoi (next().c_str()));
        else if (a == "--list") list = true;
        else if (a == "--help" || a == "-h") { usage(); return 0; }
        else pos.push_back (a);
    }
    if (list) { listAll(); return 0; }

    Settings st;
    auto applySets = [&] (Settings& s) -> bool
    {
        for (auto& kv : sets)
        {
            const auto eq = kv.find ('=');
            if (eq == std::string::npos || ! s.set (kv.substr (0, eq), std::atof (kv.c_str() + eq + 1)))
            { std::fprintf (stderr, "bad --set '%s' (see --list)\n", kv.c_str()); return false; }
        }
        return true;
    };

    if (! exportCab.empty())
    {
        if (! applySets (st)) return 1;
        const int rate = exportRate;
        Audio a; a.rate = rate; a.channels = 1; a.d.push_back (makeCabIr (rate, st.cabSize, st.cabSpeaker));
        if (! writeWav24 (exportCab, a)) { std::fprintf (stderr, "cannot write %s\n", exportCab.c_str()); return 1; }
        std::printf ("wrote %s (%s %s cab, %d Hz, %zu samples)\n", exportCab.c_str(), st.cabSize == 0 ? "1x12" : (st.cabSize == 1 ? "2x12" : "4x12"), st.cabSpeaker ? "modern" : "vintage", rate, a.frames());
        return 0;
    }

    if (! synthOut.empty())
    {
        if (! writeWav24 (synthOut, synthRiff (44100))) { std::fprintf (stderr, "cannot write %s\n", synthOut.c_str()); return 1; }
        std::printf ("wrote %s\n", synthOut.c_str());
        return 0;
    }

    if (! demoDir.empty())
    {
        const Audio dry = synthRiff (44100);
        const std::string dir = demoDir + "/";
        if (! writeWav24 (dir + "00_dry_DI.wav", dry)) { std::fprintf (stderr, "cannot write into %s (does the folder exist?)\n", demoDir.c_str()); return 1; }
        { double dp, dr; stats (dry, dp, dr); std::printf ("%-32s  peak %.2f   RMS %.1f dBFS   (dry synthetic DI)\n", "00_dry_DI.wav", dp, dr); }
        std::string err;
        for (size_t i = 0; i < factoryPresets().size(); ++i)
        {
            Settings s; s.applyPreset (i);
            Audio r = render (dry, s, "", 2.0, err);
            double pk, rms; stats (r, pk, rms);
            scaleTo (r, 0.891);   // -1 dBFS for easy auditioning
            double pk2, rms2; stats (r, pk2, rms2);
            const std::string name = slug (factoryPresets()[i].name) + ".wav";
            if (! writeWav24 (dir + name, r)) { std::fprintf (stderr, "write failed: %s\n", name.c_str()); return 1; }
            std::printf ("%-32s  raw peak %.2f   normalised RMS %.1f dBFS\n", name.c_str(), pk, rms2);
        }
        return 0;
    }

    if (pos.size() != 2) { usage(); return 1; }
    if (! presetArg.empty())
    {
        const int p = findPreset (presetArg);
        if (p < 0) { std::fprintf (stderr, "unknown preset '%s' (see --list)\n", presetArg.c_str()); return 1; }
        st.applyPreset ((size_t) p);
        std::printf ("preset: %s\n", factoryPresets()[(size_t) p].name);
    }
    if (! applySets (st)) return 1;
    if (noCab) st.cabOn = false;

    Audio in; std::string err;
    if (! readWav (pos[0], in, err)) { std::fprintf (stderr, "%s\n", err.c_str()); return 1; }
    Audio out = render (in, st, irFile, tail, err);
    if (out.d.empty()) { std::fprintf (stderr, "%s\n", err.c_str()); return 1; }

    double pk, rms; stats (out, pk, rms);
    if (normalize) scaleTo (out, 0.891);
    else if (pk > 0.999)
    {
        std::printf ("note: output peaked at %.1f dBFS, scaled down by %.1f dB to avoid clipping (use --set outputLevel=-N)\n", 20 * std::log10 (pk), 20 * std::log10 (pk / 0.999));
        scaleTo (out, 0.999);
    }
    if (! writeWav24 (pos[1], out)) { std::fprintf (stderr, "cannot write %s\n", pos[1].c_str()); return 1; }
    stats (out, pk, rms);
    std::printf ("wrote %s  (%d ch, %d Hz, %.1f s, peak %.2f, RMS %.1f dBFS)\n", pos[1].c_str(), out.channels, out.rate, (double) out.frames() / out.rate, pk, rms);
    return 0;
}
