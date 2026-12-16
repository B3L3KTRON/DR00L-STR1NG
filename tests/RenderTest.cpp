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

// Looper: 1 Takt MIX aufnehmen, dann alle Module stumm -> der Looper muss allein weiterspielen.
// File-Player: Datei an, Module stumm -> Signal vorhanden.  Tabellen: gezeichneter Wert wirkt sofort.
static bool featureTests()
{
    bool ok = true;
    const double sr = 48000.0;
    const int bs = 480;
    juce::MidiBuffer midi;

    auto rms = [] (const juce::AudioBuffer<float>& b)
    {
        double s = 0; for (int c = 0; c < 2; ++c) for (int i = 0; i < b.getNumSamples(); ++i) s += b.getSample (c, i) * b.getSample (c, i);
        return 10.0 * std::log10 (s / (2.0 * b.getNumSamples()) + 1e-20);
    };
    auto run = [&] (DroolProcessor& p, double seconds)
    {
        const int total = (int) (sr * seconds);
        juce::AudioBuffer<float> all (2, total), blk (2, bs);
        for (int pos = 0; pos < total; pos += bs)
        {
            p.processBlock (blk, midi);
            for (int c = 0; c < 2; ++c) all.copyFrom (c, pos, blk, c, 0, juce::jmin (bs, total - pos));
        }
        return all;
    };
    auto set = [] (DroolProcessor& p, const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };

    {   // Looper
        DroolProcessor p;
        for (int v = 0; v < 8; ++v) p.loadSample (v, makeTestSample (v));
        set (p, "lpA_bars", 0.0f); // 1 Takt
        p.setPlayConfigDetails (0, 2, sr, bs);
        p.prepareToPlay (sr, bs);
        run (p, 0.2);
        p.looperRecord (0);                       // wartet auf die nächste 1 (Takt 2 bei 120 BPM = 2 s)
        run (p, 0.3);
        const int armed = p.looperState (0);
        run (p, 3.8);                             // nimmt Takt 2 auf (2–4 s), danach Wiedergabe
        const int playing = p.looperState (0);
        for (int v = 0; v < 8; ++v) set (p, ("v" + juce::String (v + 1) + "_mute").toRawUTF8(), 1.0f);
        set (p, "dly_mix", 0.0f);
        run (p, 3.0);                             // Delay-/Release-Reste ausklingen lassen
        const auto out = run (p, 2.0);
        const double level = rms (out);
        p.looperClear (0);
        run (p, 3.0);
        const double after = rms (run (p, 1.0));
        std::printf ("looper: armed=%d playing=%d  loop-only=%.1f dB  after clear=%.1f dB\n", armed, playing, level, after);
        ok = ok && armed == 1 && playing == 3 && level > -45.0 && after < -90.0;
    }
    {   // File-Player
        DroolProcessor p;
        p.loadFile (0, makeTestSample (3));
        set (p, "fpA_on", 1.0f);
        for (int v = 0; v < 8; ++v) set (p, ("v" + juce::String (v + 1) + "_mute").toRawUTF8(), 1.0f);
        p.setPlayConfigDetails (0, 2, sr, bs);
        p.prepareToPlay (sr, bs);
        run (p, 0.3);
        const double level = rms (run (p, 1.0));
        std::printf ("file player: %.1f dB, pos=%.3f\n", level, p.filePos (0));
        ok = ok && level > -40.0 && p.filePos (0) >= 0.0f;
    }
    {   // Tabellen
        DroolProcessor p;
        p.setLane (0, DroolProcessor::LaneChance, 5, 1.0f);
        p.setLane (0, DroolProcessor::LanePitch, 5, -0.5f);
        const auto st = p.tables[0].step (5);
        std::printf ("lanes: trig=%.2f pitch=%.2f\n", st.trig, st.pitch);
        ok = ok && st.trig == 0.0f && st.pitch == -0.5f;

        juce::MemoryBlock state;            // gezeichnete Werte überleben Speichern/Laden
        p.getStateInformation (state);
        DroolProcessor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        ok = ok && q.getLane (0, DroolProcessor::LanePitch, 5) == -0.5f;
        std::printf ("lanes after state reload: pitch=%.2f\n", q.getLane (0, DroolProcessor::LanePitch, 5));
    }
    {   // Loop-Export (1 Takt, Stems, nahtlos) + Master-Aufnahme
        DroolProcessor p;
        for (int v = 0; v < 8; ++v) p.loadSample (v, makeTestSample (v));
        set (p, "exp_bars", 0.0f);
        set (p, "exp_stems", 1.0f);
        set (p, "exp_seamless", 1.0f);
        p.setPlayConfigDetails (0, 2, sr, bs);
        p.prepareToPlay (sr, bs);
        run (p, 0.5);
        const double tailSec = p.estimateTailSeconds();
        p.armLoopExport();
        const int armed = p.exportState();
        p.startMasterRecording();
        run (p, 9.0);                                   // wartet bis Takt 2 (2 s), 1 Takt + Fahne (max. 2 Takte) + Latenz
        p.stopMasterRecording();
        const juce::File recFile = p.lastRecording;
        const int st = p.exportState();
        const bool wrote = p.finishExportNow();
        const auto files = p.lastExportFiles;
        std::printf ("export: armed=%d state=%d wrote=%d files=%d tail=%.2fs  msg=%s\n", armed, st, (int) wrote, files.size(),
                     tailSec, p.exportMessage.toRawUTF8());

        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        bool exportOk = wrote && files.size() >= 9; // Master + 8 Module (FILES/LOOPERS still -> weggelassen)
        if (exportOk)
        {
            std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (juce::File (files[0])));
            const juce::int64 expected = (juce::int64) std::round (4.0 * 60.0 / 120.0 * sr);
            const auto tempo = r->metadataValues.getValue (juce::WavAudioFormat::acidTempo, "?");
            const auto beats = r->metadataValues.getValue (juce::WavAudioFormat::acidBeats, "?");
            const auto loopEnd = r->metadataValues.getValue ("Loop0End", "?");
            juce::AudioBuffer<float> b (2, (int) r->lengthInSamples);
            r->read (&b, 0, (int) r->lengthInSamples, 0, true, true);
            const float startLevel = b.getRMSLevel (0, 0, 2400); // erste 50 ms: hier liegt die eingefaltete Fahne
            std::printf ("  master: %s  len=%lld (soll %lld)  acid tempo=%s beats=%s loopEnd=%s  RMS Anfang=%.1f dB\n",
                         juce::File (files[0]).getFileName().toRawUTF8(), (long long) r->lengthInSamples, (long long) expected,
                         tempo.toRawUTF8(), beats.toRawUTF8(), loopEnd.toRawUTF8(), juce::Decibels::gainToDecibels (startLevel));
            exportOk = r->lengthInSamples == expected && tempo.getDoubleValue() > 119.9 && beats == "4";
        }
        std::unique_ptr<juce::AudioFormatReader> rr (fm.createReaderFor (recFile));
        const double recSec = rr != nullptr ? (double) rr->lengthInSamples / sr : 0.0;
        std::printf ("  master recording: %s  %.2f s (soll ~9.0)\n", recFile.getFileName().toRawUTF8(), recSec);
        ok = ok && armed == DroolProcessor::ExpArmed && exportOk && std::abs (recSec - 9.0) < 0.05;
    }
    {   // Würfeln: Sperre respektiert, Pitch nur in Intervallen, Undo stellt exakt wieder her
        DroolProcessor p;
        auto val = [&] (const juce::String& id) { return p.apvts.getRawParameterValue (id)->load(); };
        p.setLane (2, DroolProcessor::LanePitch, 3, 0.77f);          // "gezeichnet"
        p.setVoiceLocked (5, true);
        const float lockedLoop = val ("v6_loop"), lockedLane = p.getLane (5, DroolProcessor::LaneChance, 7);
        const float beforeLoop = val ("v1_loop"), beforeLane = p.getLane (2, DroolProcessor::LanePitch, 3);

        bool intervalsOk = true, changed = false;
        for (int k = 0; k < 20; ++k)
        {
            p.randomiseAll();
            for (int v = 0; v < 8; ++v)
            {
                const int pitch = (int) val ("v" + juce::String (v + 1) + "_pitch");
                intervalsOk = intervalsOk && juce::Array<int> { -24, -12, -7, -5, 0, 5, 7, 12, 19, 24 }.contains (pitch);
            }
            changed = changed || val ("v1_loop") != beforeLoop || p.getLane (2, DroolProcessor::LanePitch, 3) != beforeLane;
        }
        const bool lockOk = val ("v6_loop") == lockedLoop && p.getLane (5, DroolProcessor::LaneChance, 7) == lockedLane;
        for (int k = 0; k < 20; ++k) p.undo();
        const bool undoOk = val ("v1_loop") == beforeLoop && p.getLane (2, DroolProcessor::LanePitch, 3) == 0.77f && ! p.canUndo();
        std::printf ("random: changed=%d intervals=%d locked-untouched=%d undo-exact=%d\n", changed, intervalsOk, lockOk, undoOk);
        ok = ok && changed && intervalsOk && lockOk && undoOk;
    }
    return ok;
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
    const bool feat = featureTests();
    std::printf ("feature tests: %s\n", feat ? "OK" : "FAILED");
    return feat && finS && finite && peak < 1.5f && diffAB < 1e-4f && diffAC > 1e-3f ? 0 : 1;
}
