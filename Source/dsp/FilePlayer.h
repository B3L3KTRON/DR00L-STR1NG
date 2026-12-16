#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include "Voice.h"

namespace drool
{

// Spielt einen Bereich (Start/Länge) einer langen Datei im Loop.
// FREE: läuft durch.  BAR: springt auf jeder "1" an den Bereichsanfang (taktgenau, mit Declick).
class FilePlayer
{
public:
    void prepare (double sampleRate) noexcept
    {
        sr = sampleRate;
        pos = -1.0;
        gain = 0.0f;
        edge = (float) (0.004 * sr);
    }

    SampleData::Ptr swapSample (SampleData::Ptr s) noexcept
    {
        auto old = sample;
        sample = s;
        pos = -1.0;
        return old;
    }

    std::atomic<float> uiPos { -1.0f }; // 0..1 in der Datei, -1 = aus

    void process (float* L, float* R, int ns, double ppq, double ppqPerSample, bool running,
                  bool on, float level, float pitchSemis, float start, float length, int mode) noexcept
    {
        if (sample == nullptr) { uiPos.store (-1.0f); return; }

        const auto& b = sample->buffer;
        const int n = b.getNumSamples();
        if (n < 128) return;
        const float* dL = b.getReadPointer (0);
        const float* dR = b.getReadPointer (b.getNumChannels() > 1 ? 1 : 0);

        const double r0 = (double) juce::jlimit (0.0f, 0.99f, start) * (double) (n - 2);
        const double rLen = juce::jmax (256.0, (double) juce::jlimit (0.005f, 1.0f, length) * ((double) (n - 2) - r0));
        const double r1 = r0 + rLen;
        const double rate = (sample->sampleRate / sr) * std::pow (2.0, (double) pitchSemis / 12.0);
        const bool active = on && running;
        const float target = active ? level : 0.0f;
        const float step = 1.0f / (float) (0.01 * sr);

        if (pos < r0 || pos >= r1) pos = r0;

        for (int i = 0; i < ns; ++i)
        {
            if (active && mode == 1)
            {
                const double p = ppq + (double) i * ppqPerSample;
                if (std::floor (p / 4.0) != std::floor ((p - ppqPerSample) / 4.0)) pos = r0;
            }

            gain += juce::jlimit (-step, step, target - gain);
            if (gain < 1.0e-5f && ! active) continue;

            // Declick an den Bereichsgrenzen und nach Sprüngen
            float g = gain;
            const float distEnd = (float) ((r1 - pos) / rate);
            const float distStart = (float) ((pos - r0) / rate);
            g *= juce::jmin (1.0f, distEnd / edge) * juce::jmin (1.0f, distStart / edge);

            const int i0 = (int) pos;
            const float fr = (float) (pos - (double) i0);
            L[i] += (dL[i0] + fr * (dL[i0 + 1] - dL[i0])) * g;
            R[i] += (dR[i0] + fr * (dR[i0 + 1] - dR[i0])) * g;

            pos += rate;
            if (pos >= r1) pos = r0 + (pos - r1);
        }

        uiPos.store (active ? (float) (pos / (double) n) : -1.0f, std::memory_order_relaxed);
    }

private:
    SampleData::Ptr sample;
    double sr = 44100.0, pos = -1.0;
    float gain = 0.0f, edge = 200.0f;
};

} // namespace drool
