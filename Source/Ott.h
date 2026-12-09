#pragma once

#include <algorithm>
#include <array>
#include <cmath>

// "OTT"-style multiband upward / downward compression on the master, behind a single Mix amount.
// Written from the general technique (split into low / mid / high, compress loud signal down and
// quiet signal up with fast envelopes), not from any existing plug-in's code.
//
// Defaults follow the brief: the downward thresholds are high, so loud material is touched little and
// the effect is mostly upward lift of what is quiet; the mid band's upward threshold sits lower
// than the lows' and highs', so it lifts less and the result is a "smile" (lows and highs come up
// more than the mids). Mix 0 is a true bypass.
namespace chop
{
class Ott
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate > 0.0 ? sampleRate : 48000.0;
        setCrossovers();
        for (int b = 0; b < 3; ++b)
        {
            const auto& t = times[(size_t) b];
            attack[(size_t) b] = (float) std::exp (-1.0 / (0.001 * t.attackMs * sr));
            release[(size_t) b] = (float) std::exp (-1.0 / (0.001 * t.releaseMs * sr));
        }
        reset();
    }

    void reset()
    {
        for (auto& c : lows) { c.lp1.clear(); c.lp2.clear(); c.hp1.clear(); c.hp2.clear(); }
        for (auto& c : highs) { c.lp1.clear(); c.lp2.clear(); c.hp1.clear(); c.hp2.clear(); }
        for (auto& c : lowAlign) { c.ap1.clear(); c.ap2.clear(); }
        env.fill (-90.0f);
        gainSmoothed.fill (0.0f);
        mixSmoothed = 0.0f;
    }

    // In place. mix 0..1; mix 0 (once settled) costs nothing.
    void process (float* l, float* r, int n, float mix)
    {
        if (! std::isfinite (mix))
            mix = 0.0f;
        mix = std::clamp (mix, 0.0f, 1.0f);
        if (mix <= 0.0005f && mixSmoothed <= 0.0005f)
        {
            mixSmoothed = 0.0f;
            return;
        }
        for (int i = 0; i < n; ++i)
        {
            mixSmoothed += 0.002f * (mix - mixSmoothed);
            const float in[2] = { l[i], r[i] };
            float out[2] = { 0, 0 };
            // Band levels are measured on the linked stereo pair, so the image does not wander.
            float band[3][2];
            for (int c = 0; c < 2; ++c)
                split (c, in[c], band[0][c], band[1][c], band[2][c]);
            for (int b = 0; b < 3; ++b)
            {
                const float level = std::max (std::abs (band[b][0]), std::abs (band[b][1]));
                const float db = 20.0f * std::log10 (std::max (level, 1e-6f));
                auto& e = env[(size_t) b];
                const float k = db > e ? attack[(size_t) b] : release[(size_t) b];
                e = k * e + (1.0f - k) * db;
                const float gainDb = gainFor (b, e);
                // The gain itself is slewed a little so the fast detector never zippers.
                auto& g = gainSmoothed[(size_t) b];
                g += 0.05f * (gainDb - g);
                const float lin = std::pow (10.0f, g / 20.0f);
                out[0] += band[b][0] * lin;
                out[1] += band[b][1] * lin;
            }
            for (int c = 0; c < 2; ++c)
            {
                const float wet = softLimit (out[c]);
                const float dry = in[c];
                const float y = dry + mixSmoothed * (wet - dry);
                (c == 0 ? l : r)[i] = std::isfinite (y) ? y : 0.0f;
            }
        }
    }

    // The static curve of one band, for tests and tuning: input level in dB -> gain in dB.
    static float gainFor (int band, float levelDb)
    {
        const auto& s = settings[(size_t) band];
        float gain = 0.0f;
        if (levelDb > s.downThreshold)
            gain -= (levelDb - s.downThreshold) * (1.0f - 1.0f / s.downRatio);
        if (levelDb < s.upThreshold)
        {
            // Below the floor the lift fades out, so silence and hiss are not boosted without limit.
            const float below = s.upThreshold - std::max (levelDb, s.floorDb);
            const float fade = std::clamp ((levelDb - (s.floorDb - 18.0f)) / 18.0f, 0.0f, 1.0f);
            gain += std::min (below * (1.0f - 1.0f / s.upRatio), s.maxBoostDb) * fade;
        }
        return gain;
    }

private:
    struct Settings
    {
        float downThreshold, downRatio, upThreshold, upRatio, floorDb, maxBoostDb;
    };
    struct Times
    {
        double attackMs, releaseMs;
    };
    //                                  down th, ratio, up th, ratio, floor, max boost
    static constexpr std::array<Settings, 3> settings { {
        { -3.0f, 4.0f, -26.0f, 3.5f, -60.0f, 14.0f }, // low
        { -4.5f, 4.0f, -34.0f, 3.0f, -62.0f, 11.0f }, // mid: lower threshold, so it lifts less (the smile)
        { -3.0f, 4.0f, -28.0f, 3.5f, -64.0f, 14.0f }, // high
    } };
    static constexpr std::array<Times, 3> times { { { 12.0, 140.0 }, { 5.0, 100.0 }, { 2.0, 70.0 } } };

    // A Linkwitz-Riley 4th-order split (two cascaded Butterworth 2nd-order sections per leg).
    struct Biquad
    {
        float b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void clear() { z1 = z2 = 0.0f; }
        float tick (float x)
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };
    struct Cross
    {
        Biquad lp1, lp2, hp1, hp2;
        Cross() = default;
    };
    struct Align // the low band's phase-matching all-pass pair for the upper crossover
    {
        Biquad ap1, ap2;
    };

    static void butter (Biquad& q, double fc, double sr, bool high)
    {
        const double w0 = 2.0 * 3.14159265358979323846 * std::min (fc, sr * 0.45) / sr;
        const double cw = std::cos (w0), sw = std::sin (w0);
        const double alpha = sw / (2.0 * 0.70710678118654752440);
        const double a0 = 1.0 + alpha;
        double b0, b1, b2;
        if (high) { b0 = (1 + cw) / 2; b1 = -(1 + cw); b2 = (1 + cw) / 2; }
        else      { b0 = (1 - cw) / 2; b1 =  (1 - cw); b2 = (1 - cw) / 2; }
        q.b0 = (float) (b0 / a0); q.b1 = (float) (b1 / a0); q.b2 = (float) (b2 / a0);
        q.a1 = (float) (-2.0 * cw / a0); q.a2 = (float) ((1.0 - alpha) / a0);
    }
    static void allpass (Biquad& q, double fc, double sr)
    {
        const double w0 = 2.0 * 3.14159265358979323846 * std::min (fc, sr * 0.45) / sr;
        const double cw = std::cos (w0), sw = std::sin (w0);
        const double alpha = sw / (2.0 * 0.70710678118654752440);
        const double a0 = 1.0 + alpha;
        q.b0 = (float) ((1 - alpha) / a0); q.b1 = (float) (-2.0 * cw / a0); q.b2 = (float) ((1 + alpha) / a0);
        q.a1 = q.b1; q.a2 = q.b0;
    }

    void setCrossovers()
    {
        const double lowHz = 120.0, highHz = 2500.0;
        for (int c = 0; c < 2; ++c)
        {
            butter (lows[(size_t) c].lp1, lowHz, sr, false);  butter (lows[(size_t) c].lp2, lowHz, sr, false);
            butter (lows[(size_t) c].hp1, lowHz, sr, true);   butter (lows[(size_t) c].hp2, lowHz, sr, true);
            butter (highs[(size_t) c].lp1, highHz, sr, false); butter (highs[(size_t) c].lp2, highHz, sr, false);
            butter (highs[(size_t) c].hp1, highHz, sr, true);  butter (highs[(size_t) c].hp2, highHz, sr, true);
            allpass (lowAlign[(size_t) c].ap1, highHz, sr);   allpass (lowAlign[(size_t) c].ap2, highHz, sr);
        }
    }

    void split (int c, float x, float& low, float& mid, float& high)
    {
        auto& lo = lows[(size_t) c];
        auto& hi = highs[(size_t) c];
        auto& al = lowAlign[(size_t) c];
        const float lowRaw = lo.lp2.tick (lo.lp1.tick (x));
        const float rest = lo.hp2.tick (lo.hp1.tick (x));
        mid = hi.lp2.tick (hi.lp1.tick (rest));
        high = hi.hp2.tick (hi.hp1.tick (rest));
        // The low band passes the upper crossover's phase response too, so the three sum flat.
        low = al.ap2.tick (al.ap1.tick (lowRaw));
    }

    static float softLimit (float x)
    {
        const float a = std::abs (x);
        if (a <= 0.9f)
            return x;
        const float over = a - 0.9f;
        return std::copysign (0.9f + 0.1f * std::tanh (over / 0.1f), x); // never beyond 1.0
    }

    double sr = 48000.0;
    std::array<Cross, 2> lows, highs;
    std::array<Align, 2> lowAlign;
    std::array<float, 3> attack {}, release {}, env {}, gainSmoothed {};
    float mixSmoothed = 0.0f;
};
} // namespace chop
