// Rendert den Editor (beide Looks) als PNG, nachdem 3 s Audio gelaufen sind –
// so sind Tropfen, Saiten, Spektrum und Wellenringe in Bewegung zu sehen.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"

static juce::File makeTestSample (int i)
{
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("drool_snap_" + juce::String (i) + ".wav");
    const double sr = 44100.0;
    const int n = (int) (sr * 0.5);
    juce::AudioBuffer<float> b (1, n);
    const double freq = 196.0 * std::pow (2.0, i * 4 / 12.0);
    for (int s = 0; s < n; ++s)
    {
        const double t = s / sr;
        double v = 0;
        for (int h = 1; h <= 6; ++h) v += std::sin (2 * juce::MathConstants<double>::pi * freq * h * t) / h;
        b.setSample (0, s, (float) (0.4 * std::exp (-t * 7.0) * v));
    }
    juce::WavAudioFormat wav;
    f.deleteFile();
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), sr, 1, 24, {}, 0));
    if (w) { os.release(); w->writeFromAudioSampleBuffer (b, 0, n); }
    return f;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());

    DroolProcessor p;
    for (int v = 0; v < 7; ++v) p.loadSample (v, makeTestSample (v));
    if (auto* m = p.apvts.getParameter ("v7_mute")) m->setValueNotifyingHost (1.0f);
    if (auto* t = p.apvts.getParameter ("seqA_target")) t->setValueNotifyingHost (t->convertTo0to1 (3.0f));
    if (auto* fm = p.apvts.getParameter ("fft_mix")) fm->setValueNotifyingHost (0.3f);
    p.freezeToSeq (0);
    p.loadFile (0, makeTestSample (2));
    if (auto* on = p.apvts.getParameter ("fpA_on")) on->setValueNotifyingHost (1.0f);
    if (auto* st = p.apvts.getParameter ("fpA_start")) st->setValueNotifyingHost (0.15f);
    if (auto* ln = p.apvts.getParameter ("fpA_len")) ln->setValueNotifyingHost (0.5f);
    if (auto* b = p.apvts.getParameter ("lpA_bars")) b->setValueNotifyingHost (0.0f);

    const double sr = 48000.0;
    const int bs = 960; // 20 ms
    p.setPlayConfigDetails (0, 2, sr, bs);
    p.prepareToPlay (sr, bs);

    std::unique_ptr<DroolEditor> ed (dynamic_cast<DroolEditor*> (p.createEditor()));
    juce::AudioBuffer<float> blk (2, bs);
    juce::MidiBuffer midi;

    auto runFor = [&] (double seconds)
    {
        for (int i = 0; i < (int) (seconds / 0.02); ++i)
        {
            p.processBlock (blk, midi);
            ed->advanceAnimation (0.02f);
        }
    };

    runFor (0.1);
    p.looperRecord (0);
    p.looperRecord (1);
    runFor (2.73);
    p.setVoiceLocked (6, true);
    p.randomiseVoice (1, DroolProcessor::RandAll);
    runFor (0.2);
    for (int i = 0; i < 2; ++i)
    {
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::PNGImageFormat png;
        auto f = outDir.getChildFile (i == 0 ? "drip_experimental.png" : "drip_classic.png");
        f.deleteFile();
        if (auto os = f.createOutputStream()) png.writeImageToStream (img, *os);

        for (auto* c : ed->getChildren())
            if (auto* b = dynamic_cast<juce::TextButton*> (c); b != nullptr && b->getButtonText().contains (juce::String::fromUTF8 ("⇄")))
                { b->onClick(); break; }
        runFor (0.41);
    }
    // Seite 2 (Looper A spielt schon, Looper B nimmt gerade auf) und Tabellen-Ansicht
    runFor (1.2);
    ed->showPage (1);
    runFor (0.3);
    auto shot = [&] (const char* name)
    {
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::PNGImageFormat png;
        auto f = outDir.getChildFile (name);
        f.deleteFile();
        if (auto os = f.createOutputStream()) png.writeImageToStream (img, *os);
    };
    shot ("drip_page2.png");
    ed->showPage (0);
    ed->showLane (1); // PITCH
    runFor (0.2);
    shot ("drip_lanes.png");
    ed.reset();
    return 0;
}
