// Rendert eine kurze Animations-Sequenz des Editors als PNG-Frames (25 fps):
// Play läuft, ab 1.2 s wird DENSITY gedreht (Regler-Tropfen), bei 3.4 s Reseed (Pop-in).
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"

static juce::File makeTestSample (int i)
{
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("drool_vid_" + juce::String (i) + ".wav");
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
    const juce::File outDir (argc > 1 ? juce::String (argv[1]) : juce::String ("frames"));
    const double seconds = argc > 2 ? juce::String (argv[2]).getDoubleValue() : 6.0;
    outDir.createDirectory();

    DroolProcessor p;
    for (int v = 0; v < 8; ++v) p.loadSample (v, makeTestSample (v));
    if (auto* t = p.apvts.getParameter ("seqA_target")) t->setValueNotifyingHost (t->convertTo0to1 (3.0f));
    if (auto* fm = p.apvts.getParameter ("fft_mix")) fm->setValueNotifyingHost (0.3f);
    p.freezeToSeq (0);

    const double sr = 48000.0;
    const int bs = 1920; // 40 ms = 1 Frame @ 25 fps
    p.setPlayConfigDetails (0, 2, sr, bs);
    p.prepareToPlay (sr, bs);

    std::unique_ptr<DroolEditor> ed (dynamic_cast<DroolEditor*> (p.createEditor()));
    auto* dens = ed->findKnob ("DENSITY");
    juce::AudioBuffer<float> blk (2, bs);
    juce::MidiBuffer midi;
    juce::PNGImageFormat png;

    const int frames = (int) (seconds * 25.0);
    for (int f = 0; f < frames; ++f)
    {
        const double t = f / 25.0;
        if (dens != nullptr && t >= 1.2 && t <= 2.8)
            dens->setValue (1.0 - 0.6 * std::sin ((t - 1.2) / 1.6 * juce::MathConstants<double>::pi), juce::sendNotificationSync);
        if (f == (int) (3.4 * 25.0))
            if (auto* sp = p.apvts.getParameter ("seed")) sp->setValueNotifyingHost (sp->convertTo0to1 (4242.0f));

        p.processBlock (blk, midi);
        ed->advanceAnimation (0.04f);

        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto file = outDir.getChildFile (juce::String::formatted ("f%04d.png", f));
        file.deleteFile();
        if (auto os = file.createOutputStream()) png.writeImageToStream (img, *os);
    }
    ed.reset();
    return 0;
}
