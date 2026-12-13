#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <vector>
#include "Rng.h"

namespace drool
{

// STFT-Filter: N = 2048, Hop = N/4, Hann-Analyse + -Synthese, Overlap-Add.
// Modi: 0 = Spectral Gate (Bins unter Threshold fallen weg)
//       1 = Spectral Freeze (Betragsspektrum wird gehalten, Phasen laufen weiter + Jitter)
// Latenz konstant N Samples (auch bei Mix 0), damit Host-PDC stimmt.
class SpectralFilter
{
public:
    static constexpr int order = 11;
    static constexpr int N = 1 << order;
    static constexpr int hop = N / 4;
    static constexpr int numBins = N / 2 + 1;

    SpectralFilter() : fft (order)
    {
        window.resize (N);
        for (int i = 0; i < N; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * (float) i / (float) N);
    }

    static constexpr int getLatency() noexcept { return N; }

    // Für die UI: 24 log-verteilte Bänder (Eingangsspektrum, Kanal L), in dBFS
    static constexpr int kBands = 24;
    float getBandDb (int b) const noexcept { return bandDb[(size_t) juce::jlimit (0, kBands - 1, b)].load (std::memory_order_relaxed); }

    void prepare (int numChannels)
    {
        chans.assign ((size_t) numChannels, Channel{});
        for (auto& c : chans)
        {
            c.in.assign (N, 0.0f);
            c.out.assign (N, 0.0f);
            c.gains.assign (numBins, 1.0f);
            c.frozenMag.assign (numBins, 0.0f);
            c.phase.assign (numBins, 0.0f);
        }
        fftData.assign (2 * N, 0.0f);
        wp = rp = hopCount = 0;
        wasFrozen = false;
    }

    void process (juce::AudioBuffer<float>& buf, int mode, float thresholdDb, float jitter, float mix) noexcept
    {
        const int numCh = juce::jmin ((int) chans.size(), buf.getNumChannels());
        const int ns = buf.getNumSamples();

        curMode = mode;
        curThresh = thresholdDb;
        curJitter = jitter;

        if (mode == 1 && ! wasFrozen) captureFreeze = true;
        wasFrozen = (mode == 1);

        for (int i = 0; i < ns; ++i)
        {
            for (int ch = 0; ch < numCh; ++ch)
            {
                auto& c = chans[(size_t) ch];
                float* d = buf.getWritePointer (ch);
                const float x = d[i];
                const float dry = c.in[(size_t) wp]; // genau N Samples alt -> latenzgleich zum Wet
                c.in[(size_t) wp] = x;
                const float wet = c.out[(size_t) rp];
                c.out[(size_t) rp] = 0.0f;
                d[i] = dry + mix * (wet - dry);
            }

            wp = (wp + 1) % N;
            rp = (rp + 1) % N;

            if (++hopCount == hop)
            {
                hopCount = 0;
                for (int ch = 0; ch < numCh; ++ch)
                    processFrame (chans[(size_t) ch], (std::uint64_t) ch);
                captureFreeze = false;
            }
        }
    }

private:
    struct Channel
    {
        std::vector<float> in, out, gains, frozenMag, phase;
    };

    void processFrame (Channel& c, std::uint64_t chSalt) noexcept
    {
        for (int i = 0; i < N; ++i)
            fftData[(size_t) i] = c.in[(size_t) ((wp + i) % N)] * window[(size_t) i];
        std::fill (fftData.begin() + N, fftData.end(), 0.0f);

        fft.performRealOnlyForwardTransform (fftData.data(), true);

        const float norm = 1.0f / ((float) N * 0.25f); // Sinus mit Amplitude A -> |X| = A

        if (chSalt == 0)
        {
            for (int b = 0; b < kBands; ++b)
            {
                const int k0 = juce::jmax (1, (int) std::round (2.0 * std::pow (512.0, (double) b / kBands)));
                const int k1 = juce::jmin (numBins - 1, juce::jmax (k0 + 1, (int) std::round (2.0 * std::pow (512.0, (double) (b + 1) / kBands))));
                float peak = 0.0f;
                for (int k = k0; k < k1; ++k)
                {
                    const float re = fftData[(size_t) (2 * k)], im = fftData[(size_t) (2 * k + 1)];
                    peak = juce::jmax (peak, re * re + im * im);
                }
                bandDb[(size_t) b].store (juce::Decibels::gainToDecibels (std::sqrt (peak) * norm, -100.0f), std::memory_order_relaxed);
            }
        }
        const float twoPi = juce::MathConstants<float>::twoPi;

        if (curMode == 0)
        {
            const float thrLin = juce::Decibels::decibelsToGain (curThresh);
            for (int k = 0; k < numBins; ++k)
            {
                float& re = fftData[(size_t) (2 * k)];
                float& im = fftData[(size_t) (2 * k + 1)];
                const float mag = std::sqrt (re * re + im * im) * norm;
                const float target = mag >= thrLin ? 1.0f : 0.0f;
                float& g = c.gains[(size_t) k];
                g += (target - g) * 0.5f; // leichte Glättung gegen "musical noise"-Gezwitscher
                re *= g;
                im *= g;
            }
        }
        else
        {
            if (captureFreeze)
            {
                for (int k = 0; k < numBins; ++k)
                {
                    const float re = fftData[(size_t) (2 * k)], im = fftData[(size_t) (2 * k + 1)];
                    c.frozenMag[(size_t) k] = std::sqrt (re * re + im * im);
                    c.phase[(size_t) k] = std::atan2 (im, re);
                }
            }

            Rng r (mixSeed (++frameCounter, chSalt));
            for (int k = 0; k < numBins; ++k)
            {
                float& ph = c.phase[(size_t) k];
                ph += twoPi * (float) k * (float) hop / (float) N + curJitter * juce::MathConstants<float>::pi * r.bipolar();
                ph = std::fmod (ph, twoPi);
                const float m = c.frozenMag[(size_t) k];
                fftData[(size_t) (2 * k)] = m * std::cos (ph);
                fftData[(size_t) (2 * k + 1)] = m * std::sin (ph);
            }
        }

        fft.performRealOnlyInverseTransform (fftData.data());

        // Hann^2 bei 75 % Overlap summiert sich auf 1.5
        constexpr float olaGain = 1.0f / 1.5f;
        for (int i = 0; i < N; ++i)
            c.out[(size_t) ((rp + i) % N)] += fftData[(size_t) i] * window[(size_t) i] * olaGain;
    }

    juce::dsp::FFT fft;
    std::vector<float> window, fftData;
    std::vector<Channel> chans;
    int wp = 0, rp = 0, hopCount = 0;
    int curMode = 0;
    float curThresh = -40.0f, curJitter = 0.0f;
    bool captureFreeze = false, wasFrozen = false;
    std::uint64_t frameCounter = 0;
    std::array<std::atomic<float>, kBands> bandDb {};
};

} // namespace drool
