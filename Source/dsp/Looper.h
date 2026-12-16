#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>

namespace drool
{

// Takt-synchroner Stereo-Looper.
//  - REC: scharf schalten -> Aufnahme startet sample-genau auf der nächsten "1",
//    läuft exakt N Takte und geht dann nahtlos in die Wiedergabe über.
//  - Wiedergabe-Phase wird aus der PPQ-Position abgeleitet -> bleibt beim Loopen,
//    Scrubben und bei Tempowechseln im Host synchron (Tempo ändert = Varispeed).
//  - DUB: schreibt den Eingang taktgenau dazu (altes Material * 0.9 -> baut nicht endlos auf).
class Looper
{
public:
    enum State { Empty = 0, Armed = 1, Recording = 2, Playing = 3 };

    void prepare (double sampleRate, double maxSeconds)
    {
        sr = sampleRate;
        maxLen = juce::jmax (1024, (int) (sr * maxSeconds));
        buf.setSize (2, maxLen);
        buf.clear();
        len = 0;
        gain = 0.0f;
        state.store (Empty);
        uiLen.store (0);
    }

    void requestRecord() noexcept { recReq.store (true); }
    void requestClear() noexcept  { clearReq.store (true); }

    std::atomic<int> state { Empty };
    std::atomic<float> uiPhase { 0.0f };
    std::atomic<int> uiLen { 0 };
    const juce::AudioBuffer<float>& getBuffer() const noexcept { return buf; }

    void process (const float* inL, const float* inR, float* outL, float* outR, int ns,
                  double ppq, double ppqPerSample, bool running, double bpm,
                  int bars, float level, float speed, bool reverse, bool dub) noexcept
    {
        if (maxLen <= 0) return;

        if (clearReq.exchange (false))
        {
            state.store (Empty);
            len = 0;
            uiLen.store (0);
        }

        if (recReq.exchange (false))
        {
            const int s = state.load();
            if (s == Armed)            state.store (len > 0 ? Playing : Empty); // erneut drücken = abbrechen
            else if (s != Recording)
            {
                armTarget = std::ceil (ppq / 4.0 - 1.0e-9) * 4.0;               // nächste "1"
                state.store (Armed);
            }
        }

        const float rate = 1.0f / (float) (0.01 * sr); // 10-ms-Fades
        float* bL = buf.getWritePointer (0);
        float* bR = buf.getWritePointer (1);
        int s = state.load (std::memory_order_relaxed);

        for (int i = 0; i < ns; ++i)
        {
            const double p = ppq + (double) i * ppqPerSample;

            if (running && s == Armed && p >= armTarget)
            {
                startPpq = armTarget;
                lenBeats = 4.0 * juce::jlimit (1, 64, bars);
                len = juce::jlimit (64, maxLen, (int) std::round (lenBeats * 60.0 / juce::jmax (20.0, bpm) * sr));
                recCount = 0;
                s = Recording;
                state.store (s);
            }

            if (running && s == Recording)
            {
                if (p < startPpq) { s = Empty; state.store (s); len = 0; }        // Host ist zurückgesprungen
                else if (recCount < len && p < startPpq + lenBeats)
                {
                    bL[recCount] = inL[i];
                    bR[recCount] = inR[i];
                    ++recCount;
                }
                else
                {
                    len = juce::jmax (64, recCount);
                    uiLen.store (len);
                    s = Playing;
                    state.store (s);
                }
            }

            const float target = (running && s == Playing) ? level : 0.0f;
            gain += juce::jlimit (-rate, rate, target - gain);

            if (s == Playing && len > 0 && running)
            {
                double phase = std::fmod (p - startPpq, lenBeats) / lenBeats;
                if (phase < 0.0) phase += 1.0;

                double rp = phase * (double) speed;
                rp -= std::floor (rp);
                if (reverse) rp = 1.0 - rp;

                const double fi = rp * (double) (len - 1);
                const int i0 = (int) fi;
                const int i1 = (i0 + 1) % len;
                const float fr = (float) (fi - (double) i0);

                if (gain > 1.0e-5f)
                {
                    outL[i] += (bL[i0] + fr * (bL[i1] - bL[i0])) * gain;
                    outR[i] += (bR[i0] + fr * (bR[i1] - bR[i0])) * gain;
                }

                if (dub)
                {
                    const int w = juce::jlimit (0, len - 1, (int) (phase * (double) len));
                    bL[w] = bL[w] * 0.9f + inL[i];
                    bR[w] = bR[w] * 0.9f + inR[i];
                }

                if (i == ns - 1) uiPhase.store ((float) phase, std::memory_order_relaxed);
            }
            else if (s == Recording && i == ns - 1)
            {
                uiPhase.store ((float) juce::jlimit (0.0, 1.0, (p - startPpq) / lenBeats), std::memory_order_relaxed);
            }
        }

        if (s == Recording) uiLen.store (recCount, std::memory_order_relaxed);
    }

private:
    juce::AudioBuffer<float> buf;
    double sr = 44100.0, startPpq = 0.0, lenBeats = 4.0, armTarget = 0.0;
    int maxLen = 0, len = 0, recCount = 0;
    float gain = 0.0f;
    std::atomic<bool> recReq { false }, clearReq { false };
};

} // namespace drool
