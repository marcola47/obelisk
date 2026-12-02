// ObeliskDsp.h  -  amp, boost, gate, EQ and cabinet synthesis. Pure C++17, no JUCE.
//
// Signal flow (per channel):
//   trim -> gate -> [ 4x/2x oversampled: TS-style boost -> tight/dynamic HPF -> V1 -> V2 -> (V2b)
//   -> tone stack -> V3 -> power amp with frequency-dependent NFB, sag, OT saturation ] -> 5-band EQ
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace obelisk
{
constexpr double kPi = 3.14159265358979323846;

inline double clampd (double x, double lo, double hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline double lerp (double a, double b, double t) { return a + (b - a) * t; }
inline double dbToLin (double db) { return std::pow (10.0, db * 0.05); }
inline double expMap (double lo, double hi, double t) { return lo * std::pow (hi / lo, t); }
inline double smoothstep (double e0, double e1, double x)
{
    const double t = clampd ((x - e0) / (e1 - e0), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}
inline double tcCoef (double ms, double fs) { return 1.0 - std::exp (-1.0 / (0.001 * ms * fs)); }

// Lambert continued-fraction tanh, |error| < 1e-4, bounded to +-1.
inline double fastTanh (double x)
{
    if (x > 4.97) return 1.0;
    if (x < -4.97) return -1.0;
    const double x2 = x * x;
    return x * (135135.0 + x2 * (17325.0 + x2 * (378.0 + x2)))
             / (135135.0 + x2 * (62370.0 + x2 * (3150.0 + x2 * 28.0)));
}
// tan(x) for small x (< ~0.4)
inline double fastTan (double x)
{
    const double x2 = x * x;
    return x * (1.0 + x2 * (1.0 / 3.0 + x2 * (2.0 / 15.0 + x2 * (17.0 / 315.0))));
}

//==============================================================================
struct Biquad  // RBJ cookbook, transposed direct form II, double precision
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0; }
    inline double process (double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void set (double B0, double B1, double B2, double A0, double A1, double A2)
    {
        const double i = 1.0 / A0;
        b0 = B0 * i; b1 = B1 * i; b2 = B2 * i; a1 = A1 * i; a2 = A2 * i;
    }
    static double clampF (double fs, double f) { return clampd (f, 5.0, fs * 0.45); }
    void setLowpass (double fs, double f, double Q)
    {
        const double w = 2 * kPi * clampF (fs, f) / fs, c = std::cos (w), al = std::sin (w) / (2 * Q);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void setHighpass (double fs, double f, double Q)
    {
        const double w = 2 * kPi * clampF (fs, f) / fs, c = std::cos (w), al = std::sin (w) / (2 * Q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void setPeaking (double fs, double f, double Q, double dB)
    {
        const double A = std::pow (10.0, dB / 40), w = 2 * kPi * clampF (fs, f) / fs, c = std::cos (w), al = std::sin (w) / (2 * Q);
        set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void setLowShelf (double fs, double f, double dB, double Q = 0.7071)
    {
        const double A = std::pow (10.0, dB / 40), w = 2 * kPi * clampF (fs, f) / fs, c = std::cos (w);
        const double s = 2 * std::sqrt (A) * (std::sin (w) / (2 * Q));
        set (A * ((A + 1) - (A - 1) * c + s), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - s),
             (A + 1) + (A - 1) * c + s, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - s);
    }
    void setHighShelf (double fs, double f, double dB, double Q = 0.7071)
    {
        const double A = std::pow (10.0, dB / 40), w = 2 * kPi * clampF (fs, f) / fs, c = std::cos (w);
        const double s = 2 * std::sqrt (A) * (std::sin (w) / (2 * Q));
        set (A * ((A + 1) + (A - 1) * c + s), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - s),
             (A + 1) - (A - 1) * c + s, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - s);
    }
};

struct OnePole  // TPT one-pole, stable under modulation
{
    double G = 0.1, s = 0;
    void set (double fs, double f)
    {
        const double g = std::tan (kPi * clampd (f, 1.0, fs * 0.45) / fs);
        G = g / (1.0 + g);
    }
    void reset() { s = 0; }
    inline double lp (double x) { const double v = (x - s) * G, y = v + s; s = y + v; return y; }
    inline double hp (double x) { return x - lp (x); }
};

struct Svf  // Simper/Zavalishin TPT state-variable filter; coefficients may be changed per sample
{
    double g = 0.1, k = 1.41421356, a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;
    void setG (double gg, double kk)
    {
        g = gg; k = kk; a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    void set (double fs, double f, double Q) { setG (std::tan (kPi * clampd (f, 1.0, fs * 0.45) / fs), 1.0 / Q); }
    void reset() { ic1 = ic2 = 0; }
    inline void tick (double x, double& lp, double& bp, double& hp)
    {
        const double v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
        lp = v2; bp = v1; hp = x - k * v1 - v2;
    }
};

struct Lp2  // 2nd-order Butterworth low-pass (inter-stage band-limiting; keeps harmonics from folding back)
{
    Svf s;
    void set (double fs, double f) { s.set (fs, f, 0.70710678); }
    void reset() { s.reset(); }
    inline double process (double x) { double l, b, h; s.tick (x, l, b, h); return l; }
};

//==============================================================================
// Linear-phase half-band FIR resampler (polyphase, 2x). Two stages give 4x.
inline double besselI0 (double x)
{
    double sum = 1, term = 1;
    for (int k = 1; k < 60; ++k) { const double q = x / (2.0 * k); term *= q * q; sum += term; if (term < 1e-15 * sum) break; }
    return sum;
}

struct HalfbandStage
{
    static constexpr int kMax = 64;
    int L = 0;
    std::vector<std::pair<int, double>> even, odd; // (history index, coefficient)
    std::array<double, 2 * kMax> upH {}, evH {}, odH {};
    int upPos = 0, evPos = 0, odPos = 0;

    void design (int length, double beta)
    {
        L = length;
        const int c = (L - 1) / 2;
        std::vector<double> h (L);
        double sum = 0;
        for (int k = 0; k < L; ++k)
        {
            const int m = k - c;
            const double v = (m == 0) ? 0.5 : std::sin (kPi * m / 2.0) / (kPi * m);
            const double r = (double) m / (double) c;
            h[k] = v * besselI0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / besselI0 (beta);
            sum += h[k];
        }
        even.clear(); odd.clear();
        for (int k = 0; k < L; ++k)
        {
            h[k] /= sum;
            if (std::fabs (h[k]) < 1e-13) continue;
            if ((k & 1) == 0) even.push_back ({ k / 2, h[k] }); else odd.push_back ({ (k - 1) / 2, h[k] });
        }
        reset();
    }
    void reset() { upH.fill (0); evH.fill (0); odH.fill (0); upPos = evPos = odPos = 0; }

    inline void up (double x, double& y0, double& y1)
    {
        upPos = (upPos == 0) ? L - 1 : upPos - 1;
        upH[upPos] = upH[upPos + L] = x;
        double a = 0, b = 0;
        for (auto& t : even) a += t.second * upH[upPos + t.first];
        for (auto& t : odd)  b += t.second * upH[upPos + t.first];
        y0 = 2.0 * a; y1 = 2.0 * b;
    }
    inline double down (double v0, double v1)
    {
        evPos = (evPos == 0) ? L - 1 : evPos - 1;
        evH[evPos] = evH[evPos + L] = v0;
        double a = 0;
        for (auto& t : even) a += t.second * evH[evPos + t.first];
        for (auto& t : odd)  a += t.second * odH[odPos + t.first];
        odPos = (odPos == 0) ? L - 1 : odPos - 1;
        odH[odPos] = odH[odPos + L] = v1;
        return a;
    }
};

class Oversampler
{
public:
    void prepare (int factor)
    {
        f = factor;
        A.design (47, 7.5);   // base -> 2x : transition 0.41..0.59 fs
        B.design (17, 7.5);   // 2x   -> 4x : wide transition, short
    }
    void reset() { A.reset(); B.reset(); }
    int factor() const { return f; }
    int latency() const { return f == 1 ? 0 : (f == 2 ? 23 : 27); } // in base-rate samples

    template <class Fn>
    inline double process (double x, Fn&& fn)
    {
        if (f == 1) return fn (x);
        double a0, a1;
        A.up (x, a0, a1);
        if (f == 2) { a0 = fn (a0); a1 = fn (a1); return A.down (a0, a1); }
        double b0, b1;
        B.up (a0, b0, b1); b0 = fn (b0); b1 = fn (b1); const double d0 = B.down (b0, b1);
        B.up (a1, b0, b1); b0 = fn (b0); b1 = fn (b1); const double d1 = B.down (b0, b1);
        return A.down (d0, d1);
    }
private:
    int f = 4;
    HalfbandStage A, B;
};

//==============================================================================
// First-order antiderivative anti-aliasing (ADAA) for the tanh-type clippers.
inline double asymShape (double u, double a)  // asymmetric soft clip, unity slope at 0, limits +(1+a) / -(1-a)
{
    return u >= 0.0 ? (1.0 + a) * fastTanh (u / (1.0 + a)) : -(1.0 - a) * fastTanh (-u / (1.0 - a));
}
struct Adaa
{
    double xp = 0, Fp = 0, ap = -1.0;
    static inline double lnCosh (double x)
    {
        x = std::fabs (x);
        return x > 20.0 ? x - 0.6931471805599453 : x - 0.6931471805599453 + std::log1p (std::exp (-2.0 * x));
    }
    static inline double asymF (double u, double a)
    {
        return u >= 0.0 ? (1.0 + a) * (1.0 + a) * lnCosh (u / (1.0 + a)) : (1.0 - a) * (1.0 - a) * lnCosh (u / (1.0 - a));
    }
    void reset() { xp = Fp = 0; ap = -1.0; }
    inline double tanhStep (double u)
    {
        const double F = lnCosh (u), d = u - xp;
        const double y = std::fabs (d) > 1e-6 ? (F - Fp) / d : fastTanh (0.5 * (u + xp));
        xp = u; Fp = F;
        return y;
    }
    inline double asymStep (double u, double a)
    {
        if (a != ap) { Fp = asymF (xp, a); ap = a; }   // shape parameter moved: re-evaluate the stored antiderivative
        const double F = asymF (u, a), d = u - xp;
        const double y = std::fabs (d) > 1e-6 ? (F - Fp) / d : asymShape (0.5 * (u + xp), a);
        xp = u; Fp = F;
        return y;
    }
};

//==============================================================================
struct AmpParams
{
    bool   modern = false;
    double gain = .5, master = .5, bass = .5, mid = .5, treble = .5, presence = .5, depth = .5, tight = .5, voice = .5; // 0..1
    bool   boostOn = false;
    double boostDrive = .5, boostTone = .5, boostLevel = .5;                                                         // 0..1
    bool   gateOn = true;
    double gateThreshDb = -56.0, gateReleaseMs = 120.0;
    bool   eqOn = true;
    double eqDb[5] = { 0, 0, 0, 0, 0 };
    double inputTrimDb = 0.0;
};

class AmpChannel
{
public:
    void prepare (double sampleRate, int forceOversample = 0)
    {
        fs = sampleRate;
        osFactor = forceOversample > 0 ? forceOversample : (fs <= 50000.0 ? 4 : (fs <= 100000.0 ? 2 : 1));
        fsO = fs * osFactor;
        os.prepare (osFactor);

        inLfLp.set (fsO, 140.0);   lfAtk = tcCoef (3.0, fsO);  lfRel = tcCoef (70.0, fsO);
        inLp.set (fsO, std::min (14000.0, fs * 0.4));
        bHp.set (fsO, 720.5);      bOutHp.set (fsO, 45.0);     bMixCoef = tcCoef (8.0, fsO);
        dcHp.set (fsO, 10.0);
        otLf.set (fsO, 85.0);
        fbHp.set (fsO, 2000.0);    fbLpT.set (fsO, 110.0);
        gDetRel = tcCoef (25.0, fs); gOpen = tcCoef (0.5, fs);
        for (auto* sm : { &sGain, &sMaster, &sBass, &sMid, &sTreble, &sPres, &sDepth, &sTight, &sMorph, &sBDrive, &sBTone, &sBLevel, &sTrim }) sm->resetInit();
        for (auto& sm : sEq) sm.resetInit();
        for (auto& l : eqLast) l = 0.0;
        for (auto& b : eqBq) b.setPeaking (fs, 1000.0, 1.0, 0.0);
        reset();
    }

    void reset()
    {
        os.reset();
        for (auto* o : { &inLfLp, &bHp, &bFbLp, &bToneLp, &bOutHp, &c1Hp, &c2Hp, &fbHp, &fbLpT, &otLf, &dcHp })
            o->reset();
        for (auto* o : { &inLp, &millerLp, &plateLp, &otHf }) o->reset();
        inSvf.reset(); fbSvf.reset();
        for (auto* a : { &adB, &adV1, &adV2, &adV2b, &adV3, &adP }) a->reset();
        for (auto* b : { &tsBody, &tsBass, &tsMid, &tsTreble, &tsScoop, &tsPush, &postDepth, &postPres }) b->reset();
        for (auto& b : eqBq) b.reset();
        lfEnv = env1 = env2 = sagS = yPrev = 0; bMix = 0; gEnv = 0; gGain = 1;
    }

    int getLatencySamples() const { return os.latency(); }
    int getOversampleFactor() const { return osFactor; }

    // in and out may alias
    void process (const float* in, float* out, int n, const AmpParams& p)
    {
        int pos = 0;
        while (pos < n)
        {
            const int len = std::min (kSub, n - pos);
            updateControls (p, len);
            const bool eqActive = p.eqOn && eqAny;
            for (int i = 0; i < len; ++i)
            {
                double x = (double) in[pos + i] * trimLin;
                x = gateStep (x, p.gateOn);
                double y = os.process (x, [this] (double v) { return core (v); });
                if (eqActive) for (auto& b : eqBq) y = b.process (y);
                if (! (std::fabs (y) < 1.0e4)) { reset(); y = 0.0; }
                out[pos + i] = (float) y;
            }
            pos += len;
        }
    }

private:
    static constexpr int    kSub = 32;
    static constexpr double kIn = 1.6, kVd = 0.55, kL1 = 1.0, kL2 = 1.0, kL3 = 1.5, kG1 = 3.2, kG3 = 1.8;

    struct Smooth
    {
        double v = 0; bool init = false;
        void upd (double t, double a) { if (! init) { v = t; init = true; } else v += (t - v) * a; }
        void resetInit() { init = false; }
    };

    // One triode-style gain stage: small-signal gain g, nominal swing L, asymmetry a, dynamic bias shift
    static inline double stage (Adaa& ad, double x, double g, double L, double a, double bias)
    {
        return L * (ad.asymStep (g * x / L + bias, a) - asymShape (bias, a));
    }

    //---------------------------------------------------------------- per-sample amp core (runs oversampled)
    inline double core (double x)
    {
        // ---- Tube-Screamer-style boost: linear below ~720 Hz, diode-clipped gain above
        bMix += (bMixT - bMix) * bMixCoef;
        if (bMix > 1e-5)
        {
            const double hp = bHp.hp (x);
            const double clipped = kVd * adB.tanhStep (bGm1 * hp / kVd);
            double y = x + bFbLp.lp (clipped);
            y = bToneLp.lp (y);
            y = bOutHp.hp (y) * bLevel;
            x += (y - x) * bMix;
        }

        // ---- input network: dynamic "tight" high-pass (cut-off rises with low-frequency energy)
        x *= kIn;
        const double lf = std::fabs (inLfLp.lp (x));
        lfEnv += (lf > lfEnv ? lfAtk : lfRel) * (lf - lfEnv);
        const double fc = inHpBase * (1.0 + dynAmt * std::min (lfEnv * 2.2, 2.0));
        inSvf.setG (fastTan (kPi * fc / fsO), 1.41421356);
        double l, b, h;
        inSvf.tick (x, l, b, h);
        x = inLp.process (h);

        // ---- V1 (asymmetric, grid-leak bias shift) -> coupling cap -> Miller LP -> gain pot
        env1 += (std::fabs (x) - env1) * env1Coef;
        double v = stage (adV1, x, kG1, kL1, a1, -kb1 * env1);
        v = millerLp.process (c1Hp.hp (v)) * gG;

        // ---- V2 (supply sags with power-stage current) -> coupling cap
        env2 += (std::fabs (v) - env2) * env2Coef;
        v = stage (adV2, v, g2 * (1.0 - 0.12 * sagAmt * sagS), kL2, a2, -kb2 * env2);
        v = c2Hp.hp (v);

        // ---- V2b (modern voicing only) -> tone stack (inside the preamp so it shapes the distortion)
        v = stage (adV2b, v, gC, Lc, 0.08, 0.0);
        v = tsBody.process (v);
        v = tsBass.process (v);
        v = tsMid.process (v);
        v = tsTreble.process (v);
        v = tsScoop.process (v);
        v = tsPush.process (v) * tsLoss;

        // ---- V3 recovery stage
        v = stage (adV3, v, kG3, kL3, 0.12, 0.0);
        v = plateLp.process (v);

        // ---- push-pull power stage with frequency-dependent negative feedback inside the loop
        const double rail = 1.0 - 0.8 * sagAmt * clampd (sagS, 0.0, 1.0);
        double fl, fbp, fh;
        fbSvf.tick (yPrev, fl, fbp, fh);
        const double F = yPrev - presK * fbHp.hp (yPrev) - depK * fl + tauK * fbLpT.lp (yPrev);
        const double Lp = rail;
        const double yp = Lp * adP.tanhStep ((v * drive - beta * F) / Lp);
        yPrev = yp;
        const double e = yp * yp;
        sagS += (e > sagS ? sagAtk : sagRel) * (e - sagS);

        // ---- output transformer: low-frequency core saturation, HF roll-off, speaker-load resonance & presence
        const double lfo = otLf.lp (yp);
        double y = (yp - lfo) + fastTanh (otK * lfo) / otK;
        y = otHf.process (y);
        y = postPres.process (postDepth.process (y)) * outComp;
        return dcHp.hp (y);
    }

    //---------------------------------------------------------------- gate (expander-style, follows decays)
    inline double gateStep (double x, bool on)
    {
        if (! on) { gGain += (1.0 - gGain) * 0.01; return x * gGain; }
        const double a = std::fabs (x);
        gEnv = a > gEnv ? a : gEnv + (a - gEnv) * gDetRel;
        double target = 1.0;
        if (gEnv < gThrLin) target = std::max (gMinGain, std::pow (gEnv / gThrLin, gRatioM1));
        gGain += (target - gGain) * (target > gGain ? gOpen : gClose);
        return x * gGain;
    }

    //---------------------------------------------------------------- control-rate update (every 32 samples)
    void updateControls (const AmpParams& p, int len)
    {
        const double sa = 1.0 - std::exp (-len / (0.012 * fs));
        const double sm = 1.0 - std::exp (-len / (0.040 * fs));
        sGain.upd (p.gain, sa);   sMaster.upd (p.master, sa);  sBass.upd (p.bass, sa);  sMid.upd (p.mid, sa);
        sTreble.upd (p.treble, sa); sPres.upd (p.presence, sa); sDepth.upd (p.depth, sa); sTight.upd (p.tight, sa);
        sBDrive.upd (p.boostDrive, sa); sBTone.upd (p.boostTone, sa); sBLevel.upd (p.boostLevel, sa);
        sTrim.upd (p.inputTrimDb, sa);
        const double mT = (p.modern ? 0.8 : 0.2) + (clampd (p.voice, 0, 1) - 0.5) * 0.4;
        sMorph.upd (mT, sm);

        const double m = sMorph.v, G = sGain.v, T = sTight.v, Ms = sMaster.v;
        trimLin = dbToLin (sTrim.v);

        // gate
        gThrLin = dbToLin (p.gateThreshDb);  gMinGain = dbToLin (-60.0);  gRatioM1 = 1.5;
        gClose = tcCoef (clampd (p.gateReleaseMs, 5.0, 2000.0), fs);

        // boost
        bMixT = p.boostOn ? 1.0 : 0.0;
        const double Rf = 51e3 + sBDrive.v * 500e3;
        bGm1 = Rf / 4700.0;
        bFbLp.set (fsO, std::min (1.0 / (2 * kPi * Rf * 51e-12), fsO * 0.4));
        bToneLp.set (fsO, expMap (800.0, 6500.0, sBTone.v));
        bLevel = dbToLin (lerp (-18.0, 18.0, sBLevel.v));

        // input network / tightness
        // The input high-pass does the tightening; coupling-cap corners below move only a little, so that
        // moderate Tight settings stay usable in Drop A / Drop B (stacked high-passes thinned the low end before).
        const double tightEff = 0.60 * T + 0.18 * m;
        inHpBase = expMap (22.0, 380.0, tightEff);
        dynAmt = lerp (0.25, 0.60, m) * (0.25 + 0.75 * T);

        // preamp stages
        a1 = lerp (0.38, 0.12, m);  kb1 = lerp (0.30, 0.08, m);  env1Coef = tcCoef (lerp (40.0, 10.0, m), fsO);
        c1Hp.set (fsO, lerp (25.0, 45.0, m) * (1.0 + 0.8 * T));
        millerLp.set (fsO, lerp (7500.0, 11000.0, m));
        gG = expMap (0.12, 14.0, G);
        g2 = lerp (3.4, 4.4, m);    a2 = lerp (0.30, 0.10, m);   kb2 = lerp (0.42, 0.10, m);  env2Coef = tcCoef (lerp (35.0, 9.0, m), fsO);
        c2Hp.set (fsO, lerp (22.0, 40.0, m) * (1.0 + 0.6 * T));
        const double wm = smoothstep (0.25, 0.8, m);
        gC = lerp (1.0, 2.6, wm);   Lc = lerp (6.0, 1.2, wm);

        // tone stack (user controls + voicing-dependent fixed shaping)
        tsBody.setLowShelf (fsO, 85.0, lerp (2.0, -1.0, m), 0.7);
        tsBass.setLowShelf (fsO, lerp (95.0, 120.0, m), (sBass.v - 0.5) * 26.0, 0.7);
        tsMid.setPeaking (fsO, expMap (380.0, 900.0, m), 0.75, (sMid.v - 0.5) * 20.0);
        tsTreble.setHighShelf (fsO, lerp (2000.0, 3000.0, m), (sTreble.v - 0.5) * 24.0, 0.7);
        tsScoop.setPeaking (fsO, 500.0, 0.8, lerp (-3.0, -0.5, m));
        tsPush.setPeaking (fsO, lerp (1900.0, 1450.0, m), 1.0, lerp (0.0, 4.0, m));
        tsLoss = 0.6;
        plateLp.set (fsO, 9000.0);

        // power amp
        drive  = expMap (0.25, 5.0, Ms);
        beta   = lerp (0.42, 0.72, m);
        presK  = 0.9 * sPres.v;
        depK   = 0.65 * sDepth.v;
        tauK   = 0.30 * T;
        sagAmt = lerp (0.60, 0.12, m);
        sagAtk = tcCoef (lerp (14.0, 5.0, m), fsO);  sagRel = tcCoef (lerp (160.0, 60.0, m), fsO);
        otK    = lerp (1.7, 0.8, m);
        otHf.set (fsO, lerp (8000.0, 11000.0, m));
        fbSvf.set (fsO, lerp (78.0, 92.0, m), 1.1);
        postDepth.setPeaking (fsO, lerp (78.0, 92.0, m), 0.9, (sDepth.v - 0.5) * 7.0);
        postPres.setHighShelf (fsO, 3000.0, (sPres.v - 0.5) * 6.0, 0.7);
        outComp = kOut * std::pow (drive, -0.25);

        // graphic EQ (base rate)
        static constexpr double fc[5] = { 90.0, 250.0, 800.0, 2500.0, 6000.0 };
        static constexpr double qq[5] = { 0.8, 0.9, 1.0, 1.0, 0.8 };
        eqAny = false;
        for (int i = 0; i < 5; ++i)
        {
            sEq[i].upd (p.eqDb[i], sa);
            if (std::fabs (sEq[i].v - eqLast[i]) > 0.01) { eqBq[i].setPeaking (fs, fc[i], qq[i], sEq[i].v); eqLast[i] = sEq[i].v; }
            if (std::fabs (sEq[i].v) > 0.02) eqAny = true;
        }
    }

public:
    double kOut = 0.50; // calibrated output scale (exposed for tests)

private:
    double fs = 48000, fsO = 192000;
    int osFactor = 4;
    Oversampler os;

    Smooth sGain, sMaster, sBass, sMid, sTreble, sPres, sDepth, sTight, sMorph, sBDrive, sBTone, sBLevel, sTrim;
    std::array<Smooth, 5> sEq;
    double trimLin = 1.0;

    // gate
    double gEnv = 0, gGain = 1, gDetRel = 0.001, gOpen = 0.05, gClose = 0.001, gThrLin = 0.001, gMinGain = 0.001, gRatioM1 = 1.5;
    // boost
    OnePole bHp, bFbLp, bToneLp, bOutHp;
    double bGm1 = 10, bLevel = 1, bMix = 0, bMixT = 0, bMixCoef = 0.001;
    // preamp
    Adaa adB, adV1, adV2, adV2b, adV3, adP;
    Svf inSvf; OnePole inLfLp, c1Hp, c2Hp; Lp2 inLp, millerLp, plateLp;
    double lfEnv = 0, lfAtk = 0.01, lfRel = 0.0001, inHpBase = 60, dynAmt = 1;
    double env1 = 0, env2 = 0, env1Coef = 0.001, env2Coef = 0.001;
    double a1 = .3, kb1 = .2, gG = 1, g2 = 3.4, a2 = .2, kb2 = .3, gC = 1, Lc = 6;
    Biquad tsBody, tsBass, tsMid, tsTreble, tsScoop, tsPush;
    double tsLoss = 0.6;
    // power amp
    Svf fbSvf; OnePole fbHp, fbLpT, otLf, dcHp; Lp2 otHf;
    Biquad postDepth, postPres;
    double drive = 1, beta = .5, presK = 0, depK = 0, tauK = 0, sagAmt = .3, sagAtk = .001, sagRel = .0001, sagS = 0, yPrev = 0, otK = 1, outComp = 0.3;
    // EQ
    std::array<Biquad, 5> eqBq;
    double eqLast[5] = { 0, 0, 0, 0, 0 };
    bool eqAny = false;
};

//==============================================================================
// Procedural cabinet impulse responses (used when no user IR is loaded).
// size: 0 = 1x12, 1 = 2x12, 2 = 4x12      speaker: 0 = vintage, 1 = modern
inline std::vector<float> makeCabIr (double fs, int size, int speaker)
{
    size = std::max (0, std::min (2, size));
    const bool modern = speaker == 1;
    const int len = (int) std::ceil (0.05 * fs);
    std::vector<double> h ((size_t) len, 0.0);
    h[0] = 1.0;

    std::vector<Biquad> f;
    auto add = [&] (auto fn) { Biquad b; fn (b); f.push_back (b); };
    static const double hpF[3] = { 105.0, 88.0, 70.0 }, resF[3] = { 105.0, 90.0, 76.0 }, boxF[3] = { 260.0, 230.0, 200.0 };
    const double hpMul = modern ? 1.15 : 1.0;
    add ([&] (Biquad& b) { b.setHighpass (fs, hpF[size] * hpMul, 0.7); });
    add ([&] (Biquad& b) { b.setPeaking (fs, resF[size], modern ? 1.3 : 0.9, (modern ? 2.0 : 3.5) + (size == 2 ? 1.0 : 0.0)); });
    add ([&] (Biquad& b) { b.setPeaking (fs, boxF[size], 0.9, modern ? -1.5 : 1.0); });
    if (size == 0) add ([&] (Biquad& b) { b.setPeaking (fs, 1100.0, 1.0, 2.0); });
    add ([&] (Biquad& b) { b.setPeaking (fs, modern ? 3300.0 : 2300.0, 1.1, modern ? 6.5 : 4.5); });
    if (modern) add ([&] (Biquad& b) { b.setPeaking (fs, 1600.0, 1.0, 2.0); });
    add ([&] (Biquad& b) { b.setPeaking (fs, 7200.0, 1.5, modern ? -6.0 : -3.0); });
    add ([&] (Biquad& b) { b.setLowpass (fs, modern ? 5600.0 : 4700.0, 0.5412); });
    add ([&] (Biquad& b) { b.setLowpass (fs, modern ? 5600.0 : 4700.0, 1.3066); });
    for (auto& b : f) for (auto& s : h) s = b.process (s);

    // multi-speaker comb / mic spill
    std::vector<double> o = h;
    auto tap = [&] (double ms, double c) { const int d = (int) std::round (ms * 0.001 * fs); for (int i = d; i < len; ++i) o[(size_t) i] += c * h[(size_t) (i - d)]; };
    if (size == 1) tap (0.27, 0.22);
    if (size == 2) { tap (0.20, 0.22); tap (0.45, -0.16); }

    // normalise to 0 dB at 800 Hz, fade the tail
    double re = 0, im = 0; const double w = 2 * kPi * 800.0 / fs;
    for (int i = 0; i < len; ++i) { re += o[(size_t) i] * std::cos (w * i); im -= o[(size_t) i] * std::sin (w * i); }
    const double norm = 1.0 / std::max (1e-9, std::sqrt (re * re + im * im));
    std::vector<float> ir ((size_t) len);
    const int fade = len / 6;
    for (int i = 0; i < len; ++i)
    {
        double win = 1.0;
        if (i > len - fade) win = 0.5 * (1.0 + std::cos (kPi * (double) (i - (len - fade)) / (double) fade));
        ir[(size_t) i] = (float) (o[(size_t) i] * norm * win);
    }
    return ir;
}

} // namespace obelisk
