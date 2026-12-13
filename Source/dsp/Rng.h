#pragma once
#include <array>
#include <cstdint>

namespace drool
{

// Deterministischer Zufall (splitmix64): gleicher Seed => exakt gleiches Pattern,
// auf jeder Maschine, in jedem Host. Wichtig für speicher-/teilbare Seeds.
struct Rng
{
    std::uint64_t s;

    explicit Rng (std::uint64_t seed) noexcept : s (seed != 0 ? seed : 0x9E3779B97F4A7C15ull) {}

    std::uint64_t next() noexcept
    {
        std::uint64_t z = (s += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }

    float uniform() noexcept { return (float) ((double) (next() >> 40) * (1.0 / 16777216.0)); } // [0,1)
    float bipolar() noexcept { return uniform() * 2.0f - 1.0f; }                                 // [-1,1)
};

inline std::uint64_t mixSeed (std::uint64_t a, std::uint64_t b) noexcept
{
    Rng r ((a + 1) * 0x100000001B3ull ^ (b + 1) * 0xC2B2AE3D27D4EB4Full);
    return r.next();
}

// Ein Schritt der Zufallstabelle eines Moduls. Alle Werte sind "roh";
// Density/Range skalieren sie erst beim Abspielen. So bleibt das Pattern
// beim Drehen an Density/Range stabil und morpht nur – wie im Original.
struct StepData
{
    float trig    = 0.0f; // Trigger-Schwelle 0..1 (feuert, wenn trig < density)
    float pitch   = 0.0f; // -1..1
    float start   = 0.0f; //  0..1  Startposition im Sample
    float pan     = 0.0f; // -1..1
    float gain    = 0.0f; //  0..1  Abschwächung
    float revRand = 1.0f; //  0..1  Reverse-Wahrscheinlichkeit
};

struct RandomTable
{
    static constexpr int kSteps = 64;
    std::array<StepData, kSteps> steps {};

    void generate (std::uint64_t seed) noexcept
    {
        Rng r (seed);
        for (auto& st : steps)
        {
            st.trig    = r.uniform();
            st.pitch   = r.bipolar();
            st.start   = r.uniform();
            st.pan     = r.bipolar();
            st.gain    = r.uniform();
            st.revRand = r.uniform();
        }
    }
};

inline std::uint64_t voiceSeed (int globalSeed, int voiceIndex) noexcept
{
    return mixSeed ((std::uint64_t) globalSeed, static_cast<std::uint64_t> (voiceIndex + 1) * std::uint64_t { 7919 });
}

} // namespace drool
