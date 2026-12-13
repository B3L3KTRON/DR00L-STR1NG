#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

namespace
{
juce::String vid (int v, const char* name) { return "v" + juce::String (v + 1) + "_" + name; }
}

const juce::StringArray& DroolProcessor::rateNames()
{
    static const juce::StringArray names { "1/32", "1/16T", "1/16", "1/8T", "1/8", "1/4", "1/2", "1/1" };
    return names;
}

double DroolProcessor::rateToPpq (int index)
{
    static constexpr double ppq[] { 0.125, 1.0 / 6.0, 0.25, 1.0 / 3.0, 0.5, 1.0, 2.0, 4.0 };
    return ppq[juce::jlimit (0, 7, index)];
}

APVTS::ParameterLayout DroolProcessor::createLayout()
{
    using namespace juce;
    APVTS::ParameterLayout l;

    auto pct = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; });

    l.add (std::make_unique<AudioParameterBool>  (ParameterID { "play", 1 }, "Play", true));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "bpm", 1 }, "Tempo", NormalisableRange<float> (40.0f, 240.0f, 0.1f), 120.0f));
    l.add (std::make_unique<AudioParameterInt>   (ParameterID { "seed", 1 }, "Seed", 0, 99999, 2537));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "density", 1 }, "Density", NormalisableRange<float> (0.0f, 1.0f), 1.0f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "range", 1 }, "Range", NormalisableRange<float> (0.0f, 1.0f), 1.0f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "master", 1 }, "Master",
                                                  NormalisableRange<float> (-60.0f, 6.0f, 0.1f, 2.0f), -6.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB")));

    static const int defaultLoops[kNumVoices] { 16, 12, 7, 9, 16, 5, 11, 13 };

    for (int v = 0; v < kNumVoices; ++v)
    {
        const String n = "M" + String (v + 1) + " ";
        auto group = std::make_unique<AudioProcessorParameterGroup> ("voice" + String (v + 1), "Modul " + String (v + 1), "|");
        group->addChild (std::make_unique<AudioParameterInt>   (ParameterID { vid (v, "loop"), 1 }, n + "Loop", 1, kMaxSteps, defaultLoops[v]));
        group->addChild (std::make_unique<AudioParameterChoice>(ParameterID { vid (v, "rate"), 1 }, n + "Rate", rateNames(), 2));
        group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { vid (v, "density"), 1 }, n + "Density", NormalisableRange<float> (0.0f, 1.0f), 0.35f, pct));
        group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { vid (v, "range"), 1 }, n + "Range", NormalisableRange<float> (0.0f, 1.0f), 0.3f, pct));
        group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { vid (v, "pitch"), 1 }, n + "Pitch", NormalisableRange<float> (-24.0f, 24.0f, 1.0f), 0.0f,
                                                                AudioParameterFloatAttributes().withLabel ("st")));
        group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { vid (v, "decay"), 1 }, n + "Decay", NormalisableRange<float> (10.0f, 4000.0f, 1.0f, 0.35f), 400.0f,
                                                                AudioParameterFloatAttributes().withLabel ("ms")));
        group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { vid (v, "level"), 1 }, n + "Level", NormalisableRange<float> (0.0f, 1.0f), 0.7f, pct));
        group->addChild (std::make_unique<AudioParameterBool>  (ParameterID { vid (v, "mute"), 1 }, n + "Mute", false));
        l.add (std::move (group));
    }

    StringArray targets { "Off" };
    for (int v = 0; v < kNumVoices; ++v) targets.add ("M" + String (v + 1));

    for (int s = 0; s < 2; ++s)
    {
        const String id = s == 0 ? "seqA" : "seqB";
        const String nm = s == 0 ? "Seq A " : "Seq B ";
        l.add (std::make_unique<AudioParameterInt>    (ParameterID { id + "_len", 1 }, nm + "Length", 1, kMaxSteps, 16));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { id + "_target", 1 }, nm + "Target", targets, 0));
    }

    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "fft_mode", 1 }, "FFT Mode", StringArray { "Gate", "Freeze" }, 0));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "fft_thresh", 1 }, "FFT Threshold", NormalisableRange<float> (-90.0f, 0.0f, 0.1f), -45.0f,
                                                   AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "fft_jitter", 1 }, "FFT Jitter", NormalisableRange<float> (0.0f, 1.0f), 0.2f, pct));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "fft_mix", 1 }, "FFT Mix", NormalisableRange<float> (0.0f, 1.0f), 0.0f, pct));

    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "dly_time", 1 }, "Delay Time", NormalisableRange<float> (1.0f, 16.0f, 1.0f), 3.0f,
                                                   AudioParameterFloatAttributes().withLabel ("/16")));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "dly_fb", 1 }, "Delay Feedback", NormalisableRange<float> (0.0f, 0.97f), 0.45f, pct));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "dly_tone", 1 }, "Delay Tone", NormalisableRange<float> (300.0f, 18000.0f, 1.0f, 0.3f), 4500.0f,
                                                   AudioParameterFloatAttributes().withLabel ("Hz")));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "dly_seq", 1 }, "Delay Seq", NormalisableRange<float> (0.0f, 1.0f), 0.3f, pct));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "dly_mix", 1 }, "Delay Mix", NormalisableRange<float> (0.0f, 1.0f), 0.25f, pct));

    return l;
}

DroolProcessor::DroolProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "DROOL", createLayout())
{
    formatManager.registerBasicFormats();

    for (int v = 0; v < kNumVoices; ++v)
    {
        voiceStep[(size_t) v].store (-1);
        voiceHit[(size_t) v].store (0);
        auto& p = vp[(size_t) v];
        p.loop    = apvts.getRawParameterValue (vid (v, "loop"));
        p.rate    = apvts.getRawParameterValue (vid (v, "rate"));
        p.density = apvts.getRawParameterValue (vid (v, "density"));
        p.range   = apvts.getRawParameterValue (vid (v, "range"));
        p.pitch   = apvts.getRawParameterValue (vid (v, "pitch"));
        p.decay   = apvts.getRawParameterValue (vid (v, "decay"));
        p.level   = apvts.getRawParameterValue (vid (v, "level"));
        p.mute    = apvts.getRawParameterValue (vid (v, "mute"));
    }

    pPlay    = apvts.getRawParameterValue ("play");
    pBpm     = apvts.getRawParameterValue ("bpm");
    pSeed    = apvts.getRawParameterValue ("seed");
    pDensity = apvts.getRawParameterValue ("density");
    pRange   = apvts.getRawParameterValue ("range");
    pMaster  = apvts.getRawParameterValue ("master");
    pSeqLen[0]    = apvts.getRawParameterValue ("seqA_len");
    pSeqTarget[0] = apvts.getRawParameterValue ("seqA_target");
    pSeqLen[1]    = apvts.getRawParameterValue ("seqB_len");
    pSeqTarget[1] = apvts.getRawParameterValue ("seqB_target");
    pFftMode   = apvts.getRawParameterValue ("fft_mode");
    pFftThresh = apvts.getRawParameterValue ("fft_thresh");
    pFftJitter = apvts.getRawParameterValue ("fft_jitter");
    pFftMix    = apvts.getRawParameterValue ("fft_mix");
    pDlyTime = apvts.getRawParameterValue ("dly_time");
    pDlyFb   = apvts.getRawParameterValue ("dly_fb");
    pDlyTone = apvts.getRawParameterValue ("dly_tone");
    pDlySeq  = apvts.getRawParameterValue ("dly_seq");
    pDlyMix  = apvts.getRawParameterValue ("dly_mix");

    setLatencySamples (drool::SpectralFilter::getLatency());
    startTimer (500);
}

DroolProcessor::~DroolProcessor() { stopTimer(); }

bool DroolProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void DroolProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    for (auto& v : voices) v.prepare (sr);
    spectral.prepare (2);
    delay.prepare (sr);
    masterGain.reset (sr, 0.03);
    masterGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pMaster->load()));
    lastSeed = -1;
}

void DroolProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int ns = buffer.getNumSamples();
    buffer.clear();
    if (buffer.getNumChannels() < 2 || ns == 0) return;

    // 1) Neu geladene Samples übernehmen (lock-frei für den Audio-Thread: nur try-lock)
    for (int v = 0; v < kNumVoices; ++v)
    {
        auto& s = slots[(size_t) v];
        const juce::SpinLock::ScopedTryLockType tl (s.lock);
        if (tl.isLocked() && s.pending != nullptr)
        {
            if (auto old = voices[(size_t) v].swapSample (s.pending))
                s.retired.add (old); // Freigabe später im Timer (Message-Thread)
            s.pending = nullptr;
        }
    }

    // 2) Seed -> Zufallstabellen (64 x 8 Schritte, allokationsfrei)
    const int seed = (int) pSeed->load();
    if (seed != lastSeed)
    {
        for (int v = 0; v < kNumVoices; ++v)
            tables[(size_t) v].generate (drool::voiceSeed (seed, v));
        delay.setSeed (seed);
        lastSeed = seed;
    }

    // 3) Transport: Host-Sync, falls vorhanden, sonst interne Clock
    double bpm = pBpm->load();
    double ppq = internalPpq;
    bool running = pPlay->load() > 0.5f;
    bool hostTransport = false;

    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto hb = pos->getBpm()) bpm = *hb;
            if (auto hp = pos->getPpqPosition(); hp.hasValue() && wrapperType != wrapperType_Standalone)
            {
                hostTransport = true;
                ppq = *hp;
                running = pos->getIsPlaying();
            }
        }
    }

    const double ppqPerSample = bpm / (60.0 * sr);
    const double ppqEnd = ppq + ppqPerSample * ns;
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);

    const float gDensity = pDensity->load();
    const float gRange = pRange->load();

    // Welche Module werden von Seq A/B gesteuert? (A hat Vorrang)
    std::array<int, kNumVoices> seqFor;
    seqFor.fill (-1);
    for (int s = 1; s >= 0; --s)
    {
        const int t = (int) pSeqTarget[(size_t) s]->load();
        if (t > 0) seqFor[(size_t) (t - 1)] = s;
    }

    // 4) Module: sample-genaue Step-Grenzen aus der PPQ-Position ableiten.
    //    Zustandslos -> springt beim Loopen/Scrubben im Host sauber mit.
    for (int v = 0; v < kNumVoices; ++v)
    {
        auto& voice = voices[(size_t) v];
        const auto& p = vp[(size_t) v];
        const int sIdx = seqFor[(size_t) v];
        const int loopLen = juce::jlimit (1, kMaxSteps, sIdx >= 0 ? (int) pSeqLen[(size_t) sIdx]->load() : (int) p.loop->load());
        const double stepLen = rateToPpq ((int) p.rate->load());
        const float density = p.density->load() * gDensity;
        const float range = p.range->load() * gRange;
        const bool muted = p.mute->load() > 0.5f;

        int rendered = 0;

        if (running)
        {
            auto n = (long long) std::ceil (ppq / stepLen - 1.0e-9);
            while ((double) n * stepLen < ppqEnd)
            {
                const int offset = juce::jlimit (0, ns - 1, (int) (((double) n * stepLen - ppq) / ppqPerSample));
                voice.render (L, R, rendered, offset - rendered);
                rendered = offset;

                const int stepIdx = (int) (((n % loopLen) + loopLen) % loopLen);
                voiceStep[(size_t) v].store (stepIdx, std::memory_order_relaxed);
                if (sIdx >= 0) seqs[(size_t) sIdx].playPos.store (stepIdx, std::memory_order_relaxed);

                const auto& st = tables[(size_t) v].steps[(size_t) stepIdx];
                const bool fire = sIdx >= 0 ? seqs[(size_t) sIdx].steps[(size_t) stepIdx].load (std::memory_order_relaxed)
                                            : st.trig < density;
                if (fire && ! muted && voice.hasSample())
                {
                    voice.trigger (st, range, p.pitch->load(), p.decay->load(), p.level->load());
                    voiceHit[(size_t) v].fetch_add (1, std::memory_order_relaxed);
                }
                ++n;
            }
        }

        voice.render (L, R, rendered, ns - rendered);
    }

    if (running && ! hostTransport)
        internalPpq = ppqEnd;

    // 5) FX-Kette: FFT-Filter -> Seq-Delay -> Master
    spectral.process (buffer, (int) pFftMode->load(), pFftThresh->load(), pFftJitter->load(), pFftMix->load());
    delay.process (buffer, ppq, bpm, pDlyTime->load(), pDlyFb->load(), pDlyTone->load(), pDlySeq->load(), pDlyMix->load());

    masterGain.setTargetValue (juce::Decibels::decibelsToGain (pMaster->load(), -60.0f));
    float peak = 0.0f;
    for (int i = 0; i < ns; ++i)
    {
        const float g = masterGain.getNextValue();
        L[i] *= g;
        R[i] *= g;
        peak = juce::jmax (peak, std::abs (L[i]), std::abs (R[i]));
    }

    // UI-Telemetrie (relaxed, nur Anzeige)
    const float prevPeak = uiOutLevel.load (std::memory_order_relaxed);
    uiOutLevel.store (juce::jmax (peak, prevPeak * 0.9f), std::memory_order_relaxed);
    uiPpq.store (ppq, std::memory_order_relaxed);
    uiRunning.store (running, std::memory_order_relaxed);
}

// --- Samples ----------------------------------------------------------------

bool DroolProcessor::loadSample (int voice, const juce::File& file)
{
    if (! juce::isPositiveAndBelow (voice, kNumVoices)) return false;

    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (reader == nullptr) return false;

    const auto maxLen = (juce::int64) (reader->sampleRate * 60.0); // max. 60 s pro Slot
    const int len = (int) juce::jmin (reader->lengthInSamples, maxLen);
    if (len < 8) return false;

    drool::SampleData::Ptr data (new drool::SampleData());
    data->buffer.setSize ((int) juce::jmin (2u, reader->numChannels), len);
    reader->read (&data->buffer, 0, len, 0, true, data->buffer.getNumChannels() > 1);
    data->sampleRate = reader->sampleRate;
    data->name = file.getFileNameWithoutExtension();
    data->file = file;

    auto& s = slots[(size_t) voice];
    {
        const juce::SpinLock::ScopedLockType sl (s.lock);
        s.pending = data;
    }
    s.file = file;
    s.name = data->name;
    return true;
}

juce::String DroolProcessor::getSampleName (int voice) const
{
    return juce::isPositiveAndBelow (voice, kNumVoices) ? slots[(size_t) voice].name : juce::String();
}

void DroolProcessor::timerCallback()
{
    for (auto& s : slots)
    {
        const juce::SpinLock::ScopedLockType sl (s.lock);
        s.retired.clear();
    }
}

// --- Sequencer-Werkzeuge -----------------------------------------------------

void DroolProcessor::freezeToSeq (int seqIndex)
{
    if (! juce::isPositiveAndBelow (seqIndex, 2)) return;
    const juce::String id = seqIndex == 0 ? "seqA" : "seqB";
    const int target = (int) pSeqTarget[(size_t) seqIndex]->load();
    if (target <= 0) return;
    const int v = target - 1;

    drool::RandomTable t;
    t.generate (drool::voiceSeed ((int) pSeed->load(), v));
    const float density = vp[(size_t) v].density->load() * pDensity->load();
    const int loopLen = (int) vp[(size_t) v].loop->load();

    for (int i = 0; i < kMaxSteps; ++i)
        seqs[(size_t) seqIndex].steps[(size_t) i].store (i < loopLen && t.steps[(size_t) i].trig < density);

    if (auto* p = apvts.getParameter (id + "_len"))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) loopLen));
}

void DroolProcessor::randomiseSeed()
{
    if (auto* p = apvts.getParameter ("seed"))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) juce::Random::getSystemRandom().nextInt (100000)));
}

// --- State --------------------------------------------------------------------

void DroolProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();

    juce::ValueTree samples ("SAMPLES");
    for (int v = 0; v < kNumVoices; ++v)
        samples.setProperty ("v" + juce::String (v), slots[(size_t) v].file.getFullPathName(), nullptr);
    state.removeChild (state.getChildWithName ("SAMPLES"), nullptr);
    state.appendChild (samples, nullptr);

    juce::ValueTree seqTree ("SEQ");
    for (int s = 0; s < 2; ++s)
    {
        juce::String bits;
        for (auto& b : seqs[(size_t) s].steps) bits << (b.load() ? '1' : '0');
        seqTree.setProperty (s == 0 ? "A" : "B", bits, nullptr);
    }
    state.removeChild (state.getChildWithName ("SEQ"), nullptr);
    state.appendChild (seqTree, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void DroolProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;

    auto state = juce::ValueTree::fromXml (*xml);

    if (auto samples = state.getChildWithName ("SAMPLES"); samples.isValid())
        for (int v = 0; v < kNumVoices; ++v)
        {
            const juce::File f (samples.getProperty ("v" + juce::String (v)).toString());
            if (f.existsAsFile()) loadSample (v, f);
        }

    if (auto seqTree = state.getChildWithName ("SEQ"); seqTree.isValid())
        for (int s = 0; s < 2; ++s)
        {
            const auto bits = seqTree.getProperty (s == 0 ? "A" : "B").toString();
            for (int i = 0; i < kMaxSteps; ++i)
                seqs[(size_t) s].steps[(size_t) i].store (i < bits.length() && bits[i] == '1');
        }

    apvts.replaceState (state);
}

juce::AudioProcessorEditor* DroolProcessor::createEditor() { return new DroolEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DroolProcessor(); }
