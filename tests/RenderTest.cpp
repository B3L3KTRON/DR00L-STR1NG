// Offline-Render-Test: 8 Module mit synthetischen Samples, 8 s @ 120 BPM.
// Prüft: keine NaN/Inf, Pegel im Rahmen, Seed-Determinismus, Trigger pro Modul.
#include "../Source/PluginProcessor.h"
#include <cstdio>

static juce::File makeTestSample (int i)
{
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("drool_test_" + juce::String (i) + ".wav");
    const double sr = 44100.0;
    const int n = (int) (sr * 0.6);
    juce::AudioBuffer<float> b (1, n);
    const double freq = 110.0 * std::pow (2.0, i * 5 / 12.0);
    for (int s = 0; s < n; ++s)
    {
        const double t = s / sr;
        // gezupfter Saiten-Ton: Grundton + Obertöne, exponentiell abklingend
        b.setSample (0, s, (float) (0.6 * std::exp (-t * 6.0) * (std::sin (2 * juce::MathConstants<double>::pi * freq * t)
                                    + 0.4 * std::sin (4 * juce::MathConstants<double>::pi * freq * t))));
    }
    juce::WavAudioFormat wav;
    f.deleteFile();
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), sr, 1, 24, {}, 0));
    if (w) { os.release(); w->writeFromAudioSampleBuffer (b, 0, n); }
    return f;
}

static bool stress = false;
static juce::AudioBuffer<float> render (int seed, std::array<int, 8>& hits, const juce::File& out)
{
    DroolProcessor p;
    if (stress)
        for (auto [id, v] : { std::pair<const char*, float> { "fft_mode", 1.0f }, { "fft_mix", 1.0f }, { "fft_jitter", 1.0f },
                              { "dly_fb", 1.0f }, { "dly_seq", 1.0f }, { "dly_mix", 1.0f }, { "density", 1.0f }, { "master", 1.0f } })
            p.apvts.getParameter (id)->setValueNotifyingHost (v);
    for (int v = 0; v < 8; ++v) p.loadSample (v, makeTestSample (v));
    auto* sp = p.apvts.getParameter ("seed");
    sp->setValueNotifyingHost (sp->convertTo0to1 ((float) seed));
    auto* fm = p.apvts.getParameter ("fft_mix");
    if (! stress) fm->setValueNotifyingHost (0.3f);

    const double sr = 48000.0;
    const int bs = 256;
    p.setPlayConfigDetails (0, 2, sr, bs);
    p.prepareToPlay (sr, bs);
    const int total = (int) (sr * 8.0);
    juce::AudioBuffer<float> all (2, total), blk (2, bs);
    juce::MidiBuffer midi;
    for (int pos = 0; pos < total; pos += bs)
    {
        p.processBlock (blk, midi);
        for (int c = 0; c < 2; ++c) all.copyFrom (c, pos, blk, c, 0, juce::jmin (bs, total - pos));
    }
    for (int v = 0; v < 8; ++v) hits[(size_t) v] = p.voiceHit[(size_t) v].load();

    if (out != juce::File())
    {
        juce::WavAudioFormat wav;
        out.deleteFile();
        std::unique_ptr<juce::OutputStream> os (out.createOutputStream().release());
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), sr, 2, 24, {}, 0));
        if (w) { os.release(); w->writeFromAudioSampleBuffer (all, 0, total); }
    }
    return all;
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    std::array<int, 8> h1 {}, h2 {}, h3 {};
    auto a = render (2537, h1, juce::File ("/home/claude/drool_render.wav"));
    auto b = render (2537, h2, {});
    auto c = render (4242, h3, {});

    bool finite = true;
    float peak = 0, sumSq = 0;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < a.getNumSamples(); ++i)
        {
            const float x = a.getSample (ch, i);
            if (! std::isfinite (x)) finite = false;
            peak = std::max (peak, std::abs (x));
            sumSq += x * x;
        }
    float diffAB = 0, diffAC = 0;
    for (int i = 0; i < a.getNumSamples(); ++i)
    {
        diffAB = std::max (diffAB, std::abs (a.getSample (0, i) - b.getSample (0, i)));
        diffAC = std::max (diffAC, std::abs (a.getSample (0, i) - c.getSample (0, i)));
    }
    std::printf ("finite=%d peak=%.3f (%.1f dBFS) rms=%.1f dBFS\n", finite, peak, 20 * std::log10 (peak),
                 10 * std::log10 (sumSq / (2.0f * a.getNumSamples())));
    std::printf ("hits seed2537:"); for (int x : h1) std::printf (" %d", x);
    std::printf ("\nhits seed4242:"); for (int x : h3) std::printf (" %d", x);
    std::printf ("\nsame seed max diff=%g (soll ~0, FFT-Freeze-Jitter ausgenommen)  other seed diff=%g\n", diffAB, diffAC);
    stress = true;
    std::array<int, 8> h4 {};
    auto d = render (99, h4, {});
    float peakS = 0; bool finS = true;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < d.getNumSamples(); ++i) { const float x = d.getSample (ch, i); if (! std::isfinite (x)) finS = false; peakS = std::max (peakS, std::abs (x)); }
    std::printf ("stress (Freeze 100%%, Feedback max, Master +6 dB): finite=%d peak=%.2f\n", finS, peakS);
    return finS && finite && peak < 1.5f && diffAB < 1e-4f && diffAC > 1e-3f ? 0 : 1;
}
