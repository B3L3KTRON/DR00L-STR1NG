#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include "Rng.h"

namespace drool
{

class SampleData : public juce::ReferenceCountedObject
{
public:
    using Ptr = juce::ReferenceCountedObjectPtr<SampleData>;
    juce::AudioBuffer<float> buffer;
    double sampleRate = 44100.0;
    juce::String name;
    juce::File file;
};

// Ein Sampler/Sequencer-Modul. Monophon mit Declick-Tail: bei Retrigger wird
// die laufende Stimme über ~3 ms ausgeblendet, statt hart abzuschneiden.
class Voice
{
public:
    void prepare (double sr) noexcept
    {
        hostSr = sr;
        declickStep = 1.0f / juce::jmax (1.0f, (float) (0.003 * sr));
        main.active = tail.active = false;
    }

    // Nur im Audio-Thread aufrufen. Gibt das alte Sample zurück,
    // damit es außerhalb des Audio-Threads freigegeben wird.
    SampleData::Ptr swapSample (SampleData::Ptr s) noexcept
    {
        auto old = sample;
        sample = s;
        main.active = tail.active = false;
        return old;
    }

    bool hasSample() const noexcept { return sample != nullptr; }

    void trigger (const StepData& st, float range, float basePitchSemis, float decayMs, float level) noexcept
    {
        if (sample == nullptr || sample->buffer.getNumSamples() < 8)
            return;

        if (main.active)
        {
            tail = main;
            tail.fading = true;
            tail.fadeGain = 1.0f;
        }

        const int n = sample->buffer.getNumSamples();
        Player p;

        const float semis = basePitchSemis + std::round (st.pitch * range * 12.0f);
        const double ratio = (sample->sampleRate / hostSr) * std::pow (2.0, (double) semis / 12.0);

        const bool rev = st.revRand < range * 0.35f;
        const double startOffset = (double) st.start * range * 0.9 * (double) (n - 1);

        p.pos = rev ? (double) (n - 2) - startOffset : startOffset;
        p.inc = rev ? -ratio : ratio;

        const float pan = juce::jlimit (-1.0f, 1.0f, st.pan * range);
        const float angle = (pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        p.gL = std::cos (angle) * juce::MathConstants<float>::sqrt2;
        p.gR = std::sin (angle) * juce::MathConstants<float>::sqrt2;

        p.gain = level * (1.0f - st.gain * range * 0.6f);
        p.env = 0.0f;
        p.atkInc = 1.0f / juce::jmax (1.0f, (float) (0.002 * hostSr));                       // 2 ms Attack
        p.decCoef = std::exp (-6.9078f / juce::jmax (1.0f, decayMs * 0.001f * (float) hostSr)); // -60 dB nach decayMs
        p.stage = 0;
        p.fading = false;
        p.active = true;

        main = p;
    }

    void render (float* L, float* R, int start, int num) noexcept
    {
        if (sample == nullptr || num <= 0)
            return;

        if (tail.active) renderPlayer (tail, L, R, start, num);
        if (main.active) renderPlayer (main, L, R, start, num);
    }

private:
    struct Player
    {
        double pos = 0.0, inc = 1.0;
        float gL = 1.0f, gR = 1.0f, gain = 1.0f;
        float env = 0.0f, atkInc = 0.0f, decCoef = 0.0f;
        float fadeGain = 1.0f;
        int stage = 0;
        bool fading = false, active = false;
    };

    // 4-Punkt-Hermite (Laurent de Soras): deutlich weniger Aliasing/Dumpfheit
    // als linear, bei vernachlässigbarer CPU.
    static inline float hermite (const float* d, int n, double pos) noexcept
    {
        const int i = (int) std::floor (pos);
        const float f = (float) (pos - (double) i);
        auto at = [d, n] (int k) noexcept { return (k >= 0 && k < n) ? d[k] : 0.0f; };
        const float xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
        const float c = (x1 - xm1) * 0.5f;
        const float v = x0 - x1;
        const float w = c + v;
        const float a = w + v + (x2 - x0) * 0.5f;
        const float b = w + a;
        return (((a * f) - b) * f + c) * f + x0;
    }

    void renderPlayer (Player& p, float* L, float* R, int start, int num) noexcept
    {
        const auto& b = sample->buffer;
        const int n = b.getNumSamples();
        const float* dL = b.getReadPointer (0);
        const float* dR = b.getReadPointer (b.getNumChannels() > 1 ? 1 : 0);
        const double edge = (double) n - 2.0;

        for (int i = start; i < start + num; ++i)
        {
            if (p.pos < 0.0 || p.pos >= edge) { p.active = false; return; }

            if (p.stage == 0)
            {
                p.env += p.atkInc;
                if (p.env >= 1.0f) { p.env = 1.0f; p.stage = 1; }
            }
            else
            {
                p.env *= p.decCoef;
                if (p.env < 1.0e-4f) { p.active = false; return; }
            }

            float g = p.env * p.gain;

            if (p.fading)
            {
                g *= p.fadeGain;
                p.fadeGain -= declickStep;
                if (p.fadeGain <= 0.0f) { p.active = false; return; }
            }

            // kurzer Fade an den Sample-Enden gegen Klicks
            const double remain = p.inc > 0.0 ? edge - p.pos : p.pos;
            const double fadeLen = 0.002 * hostSr * std::abs (p.inc);
            if (remain < fadeLen) g *= (float) (remain / fadeLen);

            L[i] += hermite (dL, n, p.pos) * g * p.gL;
            R[i] += hermite (dR, n, p.pos) * g * p.gR;
            p.pos += p.inc;
        }
    }

    SampleData::Ptr sample;
    Player main, tail;
    double hostSr = 44100.0;
    float declickStep = 0.01f;
};

} // namespace drool
