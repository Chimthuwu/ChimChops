#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <numeric>
#include <vector>

// Built-in rhythmic patterns that play the pads. A pattern is a loop of 16th-note steps, each with
// events. An event either names a pad slot outright (drum patterns: 0 = first source pad, 1 =
// second, ...) or lets the pattern's motion pick one (arpeggios: up, down, up-down, random).
// "Slots" are resolved against whatever pads the player chose, so the same pattern works for any
// number of pads. Everything here is stateless (a step number in, notes out), which is what lets
// the audio thread follow the host's song position exactly and the exporter write the same notes.
namespace chop
{
enum class Motion : uint8_t { Up, Down, UpDown, Random, Fixed };

struct PatternEvent
{
    uint8_t step = 0;       // 0 .. steps-1
    int8_t slot = -1;       // >= 0: explicit pad slot; -1: chosen by the pattern's motion
    uint8_t velocity = 100; // 1..127
    float length = 1.0f;    // in steps, before the gate setting
    uint8_t motionIndex = 0; // order among the motion events of one loop (filled in by finish())
};

struct Pattern
{
    static constexpr int maxEvents = 48;

    const char* name = "";
    const char* group = "";
    Motion motion = Motion::Up;
    int steps = 16;
    int count = 0;
    int motionCount = 0; // events per loop that follow the motion
    std::array<PatternEvent, maxEvents> events {};

    void add (int step, int slot, int velocity, float length = 1.0f)
    {
        if (count < maxEvents)
            events[(size_t) count++] = { (uint8_t) step, (int8_t) slot, (uint8_t) velocity, length, 0 };
    }

    void finish()
    {
        std::stable_sort (events.begin(), events.begin() + count,
                          [] (const PatternEvent& a, const PatternEvent& b) { return a.step < b.step; });
        motionCount = 0;
        for (int i = 0; i < count; ++i)
            if (events[(size_t) i].slot < 0)
                events[(size_t) i].motionIndex = (uint8_t) motionCount++;
    }
};

// The pad slot for a motion event, given its running count and the number of source pads.
inline int motionSlot (Motion m, int64_t counter, int n)
{
    if (n <= 1)
        return 0;
    switch (m)
    {
        case Motion::Up:     return (int) (counter % n);
        case Motion::Down:   return n - 1 - (int) (counter % n);
        case Motion::UpDown:
        {
            const int period = 2 * n - 2;
            const int k = (int) (counter % period);
            return k < n ? k : period - k;
        }
        case Motion::Random:
        {
            // A fixed hash, so the "random" pattern is the same every loop and in the exported file.
            uint64_t x = (uint64_t) counter * 0x9E3779B97F4A7C15ull + 0x1234567ull;
            x ^= x >> 29; x *= 0xBF58476D1CE4E5B9ull; x ^= x >> 32;
            return (int) (x % (uint64_t) n);
        }
        case Motion::Fixed:  return 0;
    }
    return 0;
}

// The pad slot (0 .. n-1) an event plays on the given absolute step.
inline int eventSlot (const Pattern& p, const PatternEvent& e, int64_t absoluteStep, int n)
{
    if (n <= 0)
        return -1;
    if (e.slot >= 0)
        return e.slot % n;
    const int64_t loop = absoluteStep / p.steps;
    return motionSlot (p.motion, loop * p.motionCount + e.motionIndex, n);
}

// How many loops it takes for the motion to come back to where it started (so an exported clip
// repeats seamlessly): 1 when the pattern doesn't depend on the number of pads.
inline int seamlessLoops (const Pattern& p, int n)
{
    if (p.motionCount == 0 || n <= 1 || p.motion == Motion::Fixed || p.motion == Motion::Random)
        return 1;
    const int period = p.motion == Motion::UpDown ? 2 * n - 2 : n;
    const int per = p.motionCount % period;
    const int loops = period / std::gcd (period, per == 0 ? period : per);
    return std::max (1, std::min (loops, 8));
}

struct PatternRate
{
    const char* name;
    int stepsPerBeat; // a step is 1 / stepsPerBeat of a beat
};

inline const std::array<PatternRate, 4>& patternRates()
{
    static const std::array<PatternRate, 4> rates { { { "1/8", 2 }, { "1/16", 4 }, { "1/32", 8 }, { "1/16 triplet", 6 } } };
    return rates;
}

inline const std::vector<Pattern>& builtInPatterns()
{
    static const std::vector<Pattern> patterns = [] {
        std::vector<Pattern> v;
        v.reserve (32);
        auto make = [&v] (const char* name, const char* group, Motion m) -> Pattern& {
            Pattern p;
            p.name = name;
            p.group = group;
            p.motion = m;
            v.push_back (p);
            return v.back();
        };
        auto accent = [] (int step) { return step % 4 == 0 ? 112 : (step % 2 == 0 ? 96 : 82); };

        // ---- arpeggios: the motion picks the pad
        { auto& p = make ("Up", "ARP", Motion::Up);
          for (int s = 0; s < 16; ++s) p.add (s, -1, accent (s), 0.9f); }
        { auto& p = make ("Down", "ARP", Motion::Down);
          for (int s = 0; s < 16; ++s) p.add (s, -1, accent (s), 0.9f); }
        { auto& p = make ("Up-Down", "ARP", Motion::UpDown);
          for (int s = 0; s < 16; ++s) p.add (s, -1, accent (s), 0.9f); }
        { auto& p = make ("Random", "ARP", Motion::Random);
          for (int s = 0; s < 16; ++s) p.add (s, -1, accent (s), 0.9f); }
        { auto& p = make ("8ths Up", "ARP", Motion::Up);
          for (int s = 0; s < 16; s += 2) p.add (s, -1, accent (s), 1.8f); }
        { auto& p = make ("8ths Down", "ARP", Motion::Down);
          for (int s = 0; s < 16; s += 2) p.add (s, -1, accent (s), 1.8f); }
        { auto& p = make ("Gallop", "ARP", Motion::Up);
          for (int b = 0; b < 4; ++b) { p.add (b * 4, -1, 110, 1.8f); p.add (b * 4 + 2, -1, 88, 0.9f); p.add (b * 4 + 3, -1, 98, 0.9f); } }
        { auto& p = make ("Offbeat", "ARP", Motion::Up);
          for (int s = 2; s < 16; s += 4) p.add (s, -1, 104, 1.8f); }
        { auto& p = make ("3-3-2", "ARP", Motion::Up);
          for (int s : { 0, 3, 6, 8, 11, 14 }) p.add (s, -1, s == 0 ? 112 : 96, 1.4f); }
        { auto& p = make ("Stutter", "ARP", Motion::Fixed);
          for (int s = 0; s < 16; ++s) p.add (s, -1, s % 4 == 0 ? 118 : 70 + (s % 3) * 8, 0.6f); }

        // ---- drum patterns: slot 0 = kick, 1 = snare, 2 = hat (pads taken in order, wrapping)
        { auto& p = make ("Four on Floor", "DRUMS", Motion::Fixed);
          for (int s = 0; s < 16; s += 4) p.add (s, 0, 118);
          for (int s = 4; s < 16; s += 8) p.add (s, 1, 100);
          for (int s = 2; s < 16; s += 4) p.add (s, 2, 84, 0.8f); }
        { auto& p = make ("Boom Bap", "DRUMS", Motion::Fixed);
          for (int s : { 0, 7, 10 }) p.add (s, 0, s == 0 ? 120 : 98);
          for (int s : { 4, 12 }) p.add (s, 1, 112);
          for (int s = 0; s < 16; s += 2) p.add (s, 2, s % 4 == 0 ? 90 : 72, 0.8f); }
        { auto& p = make ("Half-Time", "DRUMS", Motion::Fixed);
          p.add (0, 0, 120); p.add (10, 0, 100); p.add (8, 1, 114);
          for (int s = 0; s < 16; s += 2) p.add (s, 2, s % 4 == 0 ? 90 : 70, 0.8f); }
        { auto& p = make ("Breakbeat", "DRUMS", Motion::Fixed);
          for (int s : { 0, 6, 9 }) p.add (s, 0, 112);
          for (int s : { 4, 12, 15 }) p.add (s, 1, s == 15 ? 76 : 110);
          for (int s = 0; s < 16; s += 2) p.add (s, 2, 80, 0.8f); }
        { auto& p = make ("Trap Hats", "DRUMS", Motion::Fixed);
          p.add (0, 0, 120); p.add (7, 0, 100); p.add (10, 0, 108); p.add (8, 1, 116);
          for (int s = 0; s < 16; ++s) p.add (s, 2, (s >= 12 ? 66 + (s - 12) * 10 : 70 + (s % 2) * 16), s >= 12 ? 0.5f : 0.7f); }
        { auto& p = make ("Shuffle Skip", "DRUMS", Motion::Up);
          for (int s : { 0, 3, 8, 11 }) p.add (s, 0, 112);
          for (int s : { 4, 12 }) p.add (s, 1, 108);
          for (int s : { 2, 6, 10, 14 }) p.add (s, -1, 90, 1.2f); }

        for (auto& p : v)
            p.finish();
        return v;
    }();
    return patterns;
}
} // namespace chop
