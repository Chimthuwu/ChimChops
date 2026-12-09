#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

// Per-pad channel strip: a 5-band parametric EQ followed by drive, bitcrush, chorus, delay and
// reverb, then routed to one of the plug-in's output buses. Everything here is allocation-free on
// the audio thread: PadStrip::prepare() sizes the delay lines up front.
namespace chop
{
constexpr int kEqBands = 5;
constexpr int kMaxOutputBuses = 16; // bus 0 is the main output; 1..15 are the optional extra stereo outs

struct PadFx
{
    int out = 0; // output bus 0 .. kMaxOutputBuses-1

    // EQ: band 0 is a low shelf, 1..3 are peaks, 4 is a high shelf. A band with 0 dB gain is off.
    std::array<float, kEqBands> eqFreq { 80.0f, 250.0f, 1000.0f, 4000.0f, 10000.0f };
    std::array<float, kEqBands> eqGain { 0, 0, 0, 0, 0 }; // dB
    std::array<float, kEqBands> eqQ { 0.7f, 1.0f, 1.0f, 1.0f, 0.7f };

    float drive = 0.0f;       // 0..1
    float crush = 0.0f;       // 0..1: fewer bits and a lower sample rate
    float chorus = 0.0f;      // 0..1 mix
    float delayMix = 0.0f;    // 0..1
    float delayMs = 250.0f;   // 20 .. 1000
    float delayFeedback = 0.35f; // 0 .. 0.9
    float reverbMix = 0.0f;   // 0..1
    float reverbSize = 0.5f;  // 0..1

    static constexpr float eqMinHz = 20.0f, eqMaxHz = 20000.0f, eqMaxGain = 18.0f, eqMinQ = 0.3f, eqMaxQ = 10.0f;
    static constexpr float delayMinMs = 20.0f, delayMaxMs = 1000.0f;

    bool eqActive() const
    {
        for (float g : eqGain)
            if (std::abs (g) > 0.05f)
                return true;
        return false;
    }
    bool fxActive() const
    {
        return drive > 0.001f || crush > 0.001f || chorus > 0.001f || delayMix > 0.001f || reverbMix > 0.001f;
    }
    bool hasTail() const { return delayMix > 0.001f || reverbMix > 0.001f; }
    bool active() const { return eqActive() || fxActive(); }

    bool operator== (const PadFx& o) const
    {
        return out == o.out && eqFreq == o.eqFreq && eqGain == o.eqGain && eqQ == o.eqQ && drive == o.drive
               && crush == o.crush && chorus == o.chorus && delayMix == o.delayMix && delayMs == o.delayMs
               && delayFeedback == o.delayFeedback && reverbMix == o.reverbMix && reverbSize == o.reverbSize;
    }
    bool operator!= (const PadFx& o) const { return ! (*this == o); }

    // Anything out of range, NaN or inf becomes the nearest valid value (or the default).
    void sanitise()
    {
        const PadFx defaults;
        auto fix = [] (float v, float lo, float hi, float def) { return std::isfinite (v) ? std::clamp (v, lo, hi) : def; };
        out = std::clamp (out, 0, kMaxOutputBuses - 1);
        for (int i = 0; i < kEqBands; ++i)
        {
            eqFreq[(size_t) i] = fix (eqFreq[(size_t) i], eqMinHz, eqMaxHz, defaults.eqFreq[(size_t) i]);
            eqGain[(size_t) i] = fix (eqGain[(size_t) i], -eqMaxGain, eqMaxGain, 0.0f);
            eqQ[(size_t) i] = fix (eqQ[(size_t) i], eqMinQ, eqMaxQ, defaults.eqQ[(size_t) i]);
        }
        drive = fix (drive, 0.0f, 1.0f, 0.0f);
        crush = fix (crush, 0.0f, 1.0f, 0.0f);
        chorus = fix (chorus, 0.0f, 1.0f, 0.0f);
        delayMix = fix (delayMix, 0.0f, 1.0f, 0.0f);
        delayMs = fix (delayMs, delayMinMs, delayMaxMs, 250.0f);
        delayFeedback = fix (delayFeedback, 0.0f, 0.9f, 0.35f);
        reverbMix = fix (reverbMix, 0.0f, 1.0f, 0.0f);
        reverbSize = fix (reverbSize, 0.0f, 1.0f, 0.5f);
    }

    // One compact string, so a project stores a pad's whole strip in a single property.
    std::string toString() const
    {
        char buf[512];
        std::snprintf (buf, sizeof buf,
                       "%d;%g,%g,%g,%g,%g;%g,%g,%g,%g,%g;%g,%g,%g,%g,%g;%g,%g,%g,%g,%g,%g,%g,%g",
                       out, eqFreq[0], eqFreq[1], eqFreq[2], eqFreq[3], eqFreq[4], eqGain[0], eqGain[1], eqGain[2],
                       eqGain[3], eqGain[4], eqQ[0], eqQ[1], eqQ[2], eqQ[3], eqQ[4], drive, crush, chorus, delayMix,
                       delayMs, delayFeedback, reverbMix, reverbSize);
        return buf;
    }

    static PadFx fromString (const std::string& s)
    {
        PadFx fx;
        if (s.empty() || s.size() > 400)
            return fx;
        // Every field is optional: whatever does not parse stays at its default.
        std::vector<float> v;
        v.reserve (24);
        const char* p = s.c_str();
        while (*p != 0 && v.size() < 24)
        {
            char* end = nullptr;
            const double d = std::strtod (p, &end);
            if (end == p)
                break;
            v.push_back ((float) d);
            p = end;
            while (*p == ',' || *p == ';' || *p == ' ')
                ++p;
        }
        if (v.size() < 24)
            return PadFx {};
        fx.out = (int) v[0];
        for (int i = 0; i < kEqBands; ++i)
        {
            fx.eqFreq[(size_t) i] = v[(size_t) (1 + i)];
            fx.eqGain[(size_t) i] = v[(size_t) (6 + i)];
            fx.eqQ[(size_t) i] = v[(size_t) (11 + i)];
        }
        fx.drive = v[16]; fx.crush = v[17]; fx.chorus = v[18]; fx.delayMix = v[19];
        fx.delayMs = v[20]; fx.delayFeedback = v[21]; fx.reverbMix = v[22]; fx.reverbSize = v[23];
        fx.sanitise();
        return fx;
    }
};

namespace fxdetail
{
struct BiquadCoeffs
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
};

// RBJ cookbook: band 0 low shelf, 4 high shelf, the rest peaking.
inline BiquadCoeffs eqCoeffs (int band, float freq, float gainDb, float q, double sr)
{
    BiquadCoeffs c;
    const double f = std::min ((double) freq, sr * 0.45);
    const double A = std::pow (10.0, (double) gainDb / 40.0);
    const double w0 = 2.0 * 3.14159265358979323846 * f / sr;
    const double cw = std::cos (w0), sw = std::sin (w0);
    const double alpha = sw / (2.0 * (double) q);
    double b0, b1, b2, a0, a1, a2;
    if (band == 0 || band == kEqBands - 1)
    {
        const double beta = 2.0 * std::sqrt (A) * alpha;
        if (band == 0)
        {
            b0 = A * ((A + 1) - (A - 1) * cw + beta);
            b1 = 2 * A * ((A - 1) - (A + 1) * cw);
            b2 = A * ((A + 1) - (A - 1) * cw - beta);
            a0 = (A + 1) + (A - 1) * cw + beta;
            a1 = -2 * ((A - 1) + (A + 1) * cw);
            a2 = (A + 1) + (A - 1) * cw - beta;
        }
        else
        {
            b0 = A * ((A + 1) + (A - 1) * cw + beta);
            b1 = -2 * A * ((A - 1) + (A + 1) * cw);
            b2 = A * ((A + 1) + (A - 1) * cw - beta);
            a0 = (A + 1) - (A - 1) * cw + beta;
            a1 = 2 * ((A - 1) - (A + 1) * cw);
            a2 = (A + 1) - (A - 1) * cw - beta;
        }
    }
    else
    {
        b0 = 1 + alpha * A;
        b1 = -2 * cw;
        b2 = 1 - alpha * A;
        a0 = 1 + alpha / A;
        a1 = -2 * cw;
        a2 = 1 - alpha / A;
    }
    c.b0 = (float) (b0 / a0);
    c.b1 = (float) (b1 / a0);
    c.b2 = (float) (b2 / a0);
    c.a1 = (float) (a1 / a0);
    c.a2 = (float) (a2 / a0);
    return c;
}

// |H| in dB of one band at a frequency (for drawing the EQ curve).
inline double bandResponseDb (const BiquadCoeffs& c, double freq, double sr)
{
    const double w = 2.0 * 3.14159265358979323846 * freq / sr;
    const double cw = std::cos (w), sw = std::sin (w), c2 = std::cos (2 * w), s2 = std::sin (2 * w);
    const double nr = c.b0 + c.b1 * cw + c.b2 * c2, ni = -(c.b1 * sw + c.b2 * s2);
    const double dr = 1.0 + c.a1 * cw + c.a2 * c2, di = -(c.a1 * sw + c.a2 * s2);
    const double num = nr * nr + ni * ni, den = dr * dr + di * di;
    return 10.0 * std::log10 (std::max (1e-20, num / std::max (1e-20, den)));
}

struct Biquad
{
    float z1 = 0, z2 = 0;
    inline float tick (float x, const BiquadCoeffs& c)
    {
        const float y = c.b0 * x + z1;
        z1 = c.b1 * x - c.a1 * y + z2;
        z2 = c.b2 * x - c.a2 * y;
        return y;
    }
};

struct Delay
{
    std::vector<float> data;
    int pos = 0;
    void resize (int n) { data.assign ((size_t) std::max (4, n), 0.0f); pos = 0; }
    void clear() { std::fill (data.begin(), data.end(), 0.0f); pos = 0; }
    inline void write (float x) { data[(size_t) pos] = x; if (++pos >= (int) data.size()) pos = 0; }
    // Linear-interpolated read, `delay` samples behind the write head.
    inline float read (float delay) const
    {
        const int size = (int) data.size();
        float p = (float) pos - delay;
        while (p < 0.0f) p += (float) size;
        const int i = (int) p;
        const float f = p - (float) i;
        const float a = data[(size_t) (i % size)], b = data[(size_t) ((i + 1) % size)];
        return a + f * (b - a);
    }
};

struct Comb
{
    std::vector<float> data;
    int pos = 0;
    float store = 0.0f;
    void resize (int n) { data.assign ((size_t) std::max (4, n), 0.0f); pos = 0; store = 0.0f; }
    void clear() { std::fill (data.begin(), data.end(), 0.0f); pos = 0; store = 0.0f; }
    inline float tick (float x, float feedback, float damp)
    {
        const float y = data[(size_t) pos];
        store = y * (1.0f - damp) + store * damp;
        data[(size_t) pos] = x + store * feedback;
        if (++pos >= (int) data.size()) pos = 0;
        return y;
    }
};

struct Allpass
{
    std::vector<float> data;
    int pos = 0;
    void resize (int n) { data.assign ((size_t) std::max (4, n), 0.0f); pos = 0; }
    void clear() { std::fill (data.begin(), data.end(), 0.0f); pos = 0; }
    inline float tick (float x)
    {
        const float buf = data[(size_t) pos];
        const float y = buf - x;
        data[(size_t) pos] = x + buf * 0.5f;
        if (++pos >= (int) data.size()) pos = 0;
        return y;
    }
};
} // namespace fxdetail

// EQ response of a whole pad strip at one frequency, in dB.
inline double eqResponseDb (const PadFx& fx, double freq, double sr)
{
    double db = 0.0;
    for (int b = 0; b < kEqBands; ++b)
        if (std::abs (fx.eqGain[(size_t) b]) > 0.05f)
            db += fxdetail::bandResponseDb (fxdetail::eqCoeffs (b, fx.eqFreq[(size_t) b], fx.eqGain[(size_t) b], fx.eqQ[(size_t) b], sr),
                                            freq, sr);
    return db;
}

class PadStrip
{
public:
    // Message / prepare thread only: sizes every buffer for the sample rate.
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const int maxDelay = (int) (sr * (PadFx::delayMaxMs * 0.001 + 0.05)) + 8;
        for (auto& d : delay)
            d.resize (maxDelay);
        for (auto& d : chorusLine)
            d.resize ((int) (sr * 0.06) + 8);
        static const int combLen[8] = { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 };
        static const int apLen[4] = { 556, 441, 341, 225 };
        const double scale = sr / 44100.0;
        for (int c = 0; c < 2; ++c)
        {
            for (int i = 0; i < 8; ++i)
                comb[(size_t) c][(size_t) i].resize ((int) (combLen[i] * scale) + c * 23);
            for (int i = 0; i < 4; ++i)
                allpass[(size_t) c][(size_t) i].resize ((int) (apLen[i] * scale) + c * 23);
        }
        reset();
    }

    void reset()
    {
        for (auto& c : eq)
            for (auto& b : c)
                b = {};
        for (auto& d : delay) d.clear();
        for (auto& d : chorusLine) d.clear();
        for (auto& c : comb) for (auto& x : c) x.clear();
        for (auto& c : allpass) for (auto& x : c) x.clear();
        dampL = dampR = 0.0f;
        holdL = holdR = 0.0f;
        holdCount = 0;
        chorusPhase = 0.0f;
        delaySmoothed = -1.0f;
        coeffsFor = PadFx {};
        coeffsValid = false;
    }

    // In place. Returns the block's peak, so the caller can tell when a tail has died away.
    float process (float* l, float* r, int n, const PadFx& fx)
    {
        if (sr <= 0.0)
            return 0.0f;
        updateCoeffs (fx);

        const bool useEq = fx.eqActive();
        const float drive = fx.drive, crush = fx.crush;
        const float preGain = 1.0f + drive * 24.0f;
        const float postGain = drive > 0.001f ? 1.0f / std::sqrt (preGain) : 1.0f;
        const int holdN = 1 + (int) std::floor (crush * crush * 15.0f);
        const float levels = std::pow (2.0f, 15.0f - crush * 11.0f); // 16 down to 4 bits
        const float chorusMix = fx.chorus;
        const float dMix = fx.delayMix, fb = fx.delayFeedback;
        const float rMix = fx.reverbMix;
        const float roomFb = 0.70f + 0.27f * fx.reverbSize;
        const float damp = 0.35f;
        const float targetDelay = (float) (fx.delayMs * 0.001 * sr);
        if (delaySmoothed < 0.0f)
            delaySmoothed = targetDelay;
        const float lfoInc = (float) (0.6 / sr);
        float peak = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            float x[2] = { l[i], r[i] };

            if (useEq)
                for (int c = 0; c < 2; ++c)
                    for (int b = 0; b < kEqBands; ++b)
                        if (bandOn[(size_t) b])
                            x[c] = eq[(size_t) c][(size_t) b].tick (x[c], coeffs[(size_t) b]);

            if (drive > 0.001f)
                for (auto& s : x)
                    s = std::tanh (s * preGain) * postGain;

            if (crush > 0.001f)
            {
                if (holdCount <= 0)
                {
                    holdL = std::round (x[0] * levels) / levels;
                    holdR = std::round (x[1] * levels) / levels;
                    holdCount = holdN;
                }
                --holdCount;
                x[0] = holdL;
                x[1] = holdR;
            }

            if (chorusMix > 0.001f)
            {
                chorusPhase += lfoInc;
                if (chorusPhase >= 1.0f)
                    chorusPhase -= 1.0f;
                for (int c = 0; c < 2; ++c)
                {
                    const float ph = chorusPhase + (c == 0 ? 0.0f : 0.5f);
                    const float lfo = std::sin (6.2831853f * (ph >= 1.0f ? ph - 1.0f : ph));
                    const float dly = (float) (sr * (0.012 + 0.004 * lfo)); // 8 .. 16 ms
                    chorusLine[(size_t) c].write (x[c]);
                    x[c] += chorusMix * 0.7f * chorusLine[(size_t) c].read (dly);
                }
            }

            if (dMix > 0.001f)
            {
                delaySmoothed += 0.0005f * (targetDelay - delaySmoothed);
                const float d = std::max (1.0f, delaySmoothed);
                const float wetL = delay[0].read (d), wetR = delay[1].read (d);
                // A one-pole low-pass in the feedback path, so repeats darken like tape.
                dampL += 0.45f * (wetL - dampL);
                dampR += 0.45f * (wetR - dampR);
                delay[0].write (x[0] + dampR * fb); // cross-fed: the repeats ping-pong
                delay[1].write (x[1] + dampL * fb);
                x[0] += dMix * wetL;
                x[1] += dMix * wetR;
            }

            if (rMix > 0.001f)
            {
                const float in = (x[0] + x[1]) * 0.015f;
                float outs[2] = { 0, 0 };
                for (int c = 0; c < 2; ++c)
                {
                    float acc = 0.0f;
                    for (auto& cb : comb[(size_t) c])
                        acc += cb.tick (in, roomFb, damp);
                    for (auto& ap : allpass[(size_t) c])
                        acc = ap.tick (acc);
                    outs[c] = acc;
                }
                x[0] += rMix * outs[0] * 3.0f;
                x[1] += rMix * outs[1] * 3.0f;
            }

            if (! std::isfinite (x[0]) || ! std::isfinite (x[1]))
            {
                reset(); // a blown-up feedback path must never reach the host
                x[0] = x[1] = 0.0f;
            }
            l[i] = x[0];
            r[i] = x[1];
            peak = std::max (peak, std::max (std::abs (x[0]), std::abs (x[1])));
        }
        return peak;
    }

private:
    void updateCoeffs (const PadFx& fx)
    {
        if (coeffsValid && fx.eqFreq == coeffsFor.eqFreq && fx.eqGain == coeffsFor.eqGain && fx.eqQ == coeffsFor.eqQ)
            return;
        for (int b = 0; b < kEqBands; ++b)
        {
            bandOn[(size_t) b] = std::abs (fx.eqGain[(size_t) b]) > 0.05f;
            coeffs[(size_t) b] = fxdetail::eqCoeffs (b, fx.eqFreq[(size_t) b], fx.eqGain[(size_t) b], fx.eqQ[(size_t) b], sr);
        }
        coeffsFor.eqFreq = fx.eqFreq;
        coeffsFor.eqGain = fx.eqGain;
        coeffsFor.eqQ = fx.eqQ;
        coeffsValid = true;
    }

    double sr = 0.0;
    std::array<std::array<fxdetail::Biquad, kEqBands>, 2> eq {};
    std::array<fxdetail::BiquadCoeffs, kEqBands> coeffs {};
    std::array<bool, kEqBands> bandOn {};
    PadFx coeffsFor;
    bool coeffsValid = false;
    std::array<fxdetail::Delay, 2> delay, chorusLine;
    std::array<std::array<fxdetail::Comb, 8>, 2> comb;
    std::array<std::array<fxdetail::Allpass, 4>, 2> allpass;
    float dampL = 0.0f, dampR = 0.0f, holdL = 0.0f, holdR = 0.0f, chorusPhase = 0.0f, delaySmoothed = -1.0f;
    int holdCount = 0;
};
} // namespace chop
