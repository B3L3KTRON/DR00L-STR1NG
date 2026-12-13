#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include "Rng.h"

namespace drool
{

// Tempo-synchrones Stereo-Delay, dessen Zeit pro 16tel aus einer Seed-Tabelle
// sequenziert wird. Zeitwechsel werden über 80 ms geglättet -> Tape-Pitch-Glide.
// Feedback-Pfad: One-Pole-Lowpass + tanh-Sättigung (läuft nie weg, klingt nach Band).
class SeqDelay
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        size = (int) (sr * 6.0) + 4;
        buf.setSize (2, size);
        buf.clear();
        wp = 0;
        delaySmoothed.reset (sr, 0.08);
        delaySmoothed.setCurrentAndTargetValue (sr * 0.25);
        lp[0] = lp[1] = 0.0f;
    }

    void setSeed (int seed) noexcept
    {
        Rng r (mixSeed ((std::uint64_t) seed, 777ull));
        for (auto& s : seq) { s.choice = r.uniform(); s.pick = r.uniform(); }
    }

    void process (juce::AudioBuffer<float>& b, double ppq, double bpm,
                  float timeSteps, float feedback, float toneHz, float seqAmount, float mix) noexcept
    {
        if (size <= 4) return;

        static constexpr float mults[] = { 0.5f, 0.75f, 1.5f, 2.0f, 0.25f, 3.0f };

        const long long step16 = (long long) std::floor (ppq * 4.0);
        const auto& s = seq[(size_t) (((step16 % 16) + 16) % 16)];
        const float mult = s.pick < seqAmount ? mults[juce::jlimit (0, 5, (int) (s.choice * 6.0f))] : 1.0f;

        const double sixteenth = 60.0 / juce::jmax (20.0, bpm) / 4.0 * sr;
        const double target = juce::jlimit (16.0, (double) size - 4.0, sixteenth * timeSteps * mult);
        delaySmoothed.setTargetValue (target);

        const float a = std::exp (-juce::MathConstants<float>::twoPi * toneHz / (float) sr);
        const float fb = juce::jlimit (0.0f, 0.97f, feedback);
        const int numCh = juce::jmin (2, b.getNumChannels());
        const int ns = b.getNumSamples();

        for (int i = 0; i < ns; ++i)
        {
            const double d = delaySmoothed.getNextValue();
            double rpos = (double) wp - d;
            while (rpos < 0.0) rpos += (double) size;
            const int i0 = (int) rpos;
            const int i1 = (i0 + 1) % size;
            const float frac = (float) (rpos - (double) i0);

            for (int ch = 0; ch < numCh; ++ch)
            {
                float* line = buf.getWritePointer (ch);
                float* io = b.getWritePointer (ch);
                const float x = io[i];
                const float wet = line[i0] + frac * (line[i1] - line[i0]);
                lp[ch] = (1.0f - a) * wet + a * lp[ch];
                line[wp] = x + std::tanh (lp[ch] * fb);
                io[i] = x + mix * (wet - x);
            }

            if (++wp >= size) wp = 0;
        }
    }

private:
    struct SeqStep { float choice = 0.5f, pick = 1.0f; };
    std::array<SeqStep, 16> seq {};
    juce::AudioBuffer<float> buf;
    juce::SmoothedValue<double, juce::ValueSmoothingTypes::Linear> delaySmoothed;
    double sr = 44100.0;
    int size = 0, wp = 0;
    float lp[2] { 0.0f, 0.0f };
};

} // namespace drool
