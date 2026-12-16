#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

namespace
{
juce::String vid (int v, const char* name) { return "v" + juce::String (v + 1) + "_" + name; }
juce::String lpId (int i, const char* name) { return juce::String (i == 0 ? "lpA_" : "lpB_") + name; }
juce::String fpId (int i, const char* name) { return juce::String (i == 0 ? "fpA_" : "fpB_") + name; }
}

// --- Tabellen -----------------------------------------------------------------------

void DroolProcessor::VoiceTable::fromRandom (const drool::RandomTable& t) noexcept
{
    for (int i = 0; i < kMaxSteps; ++i)
    {
        const auto& s = t.steps[(size_t) i];
        lanes[LaneChance][(size_t) i].store (1.0f - s.trig, std::memory_order_relaxed);
        lanes[LanePitch][(size_t) i].store (s.pitch, std::memory_order_relaxed);
        lanes[LaneStart][(size_t) i].store (s.start, std::memory_order_relaxed);
        lanes[LanePan][(size_t) i].store (s.pan, std::memory_order_relaxed);
        lanes[LaneLevel][(size_t) i].store (1.0f - s.gain, std::memory_order_relaxed);
        lanes[LaneReverse][(size_t) i].store (1.0f - s.revRand, std::memory_order_relaxed);
    }
}

drool::StepData DroolProcessor::VoiceTable::step (int i) const noexcept
{
    drool::StepData s;
    s.trig    = 1.0f - lanes[LaneChance][(size_t) i].load (std::memory_order_relaxed);
    s.pitch   = lanes[LanePitch][(size_t) i].load (std::memory_order_relaxed);
    s.start   = lanes[LaneStart][(size_t) i].load (std::memory_order_relaxed);
    s.pan     = lanes[LanePan][(size_t) i].load (std::memory_order_relaxed);
    s.gain    = 1.0f - lanes[LaneLevel][(size_t) i].load (std::memory_order_relaxed);
    s.revRand = 1.0f - lanes[LaneReverse][(size_t) i].load (std::memory_order_relaxed);
    return s;
}

float DroolProcessor::getLane (int voice, int lane, int step) const noexcept
{
    return tables[(size_t) juce::jlimit (0, kNumVoices - 1, voice)]
               .lanes[(size_t) juce::jlimit (0, kNumLanes - 1, lane)][(size_t) juce::jlimit (0, kMaxSteps - 1, step)].load();
}

void DroolProcessor::setLane (int voice, int lane, int step, float value) noexcept
{
    value = laneIsBipolar (lane) ? juce::jlimit (-1.0f, 1.0f, value) : juce::jlimit (0.0f, 1.0f, value);
    tables[(size_t) juce::jlimit (0, kNumVoices - 1, voice)]
        .lanes[(size_t) juce::jlimit (0, kNumLanes - 1, lane)][(size_t) juce::jlimit (0, kMaxSteps - 1, step)].store (value);
}

// --- Parameter ----------------------------------------------------------------------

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

    StringArray sources { "MIX" };
    for (int v = 0; v < kNumVoices; ++v) sources.add ("M" + String (v + 1));

    for (int i = 0; i < 2; ++i)
    {
        const String nm = i == 0 ? "Looper A " : "Looper B ";
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { lpId (i, "src"), 1 }, nm + "Source", sources, 0));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { lpId (i, "bars"), 1 }, nm + "Bars", StringArray { "1", "2", "4", "8" }, i == 0 ? 1 : 2));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { lpId (i, "speed"), 1 }, nm + "Speed", StringArray { "1/2", "1", "2" }, 1));
        l.add (std::make_unique<AudioParameterBool>   (ParameterID { lpId (i, "rev"), 1 }, nm + "Reverse", false));
        l.add (std::make_unique<AudioParameterBool>   (ParameterID { lpId (i, "dub"), 1 }, nm + "Overdub", false));
        l.add (std::make_unique<AudioParameterFloat>  (ParameterID { lpId (i, "level"), 1 }, nm + "Level", NormalisableRange<float> (0.0f, 1.0f), 0.8f, pct));
    }

    for (int i = 0; i < 2; ++i)
    {
        const String nm = i == 0 ? "File A " : "File B ";
        l.add (std::make_unique<AudioParameterBool>   (ParameterID { fpId (i, "on"), 1 }, nm + "On", false));
        l.add (std::make_unique<AudioParameterFloat>  (ParameterID { fpId (i, "level"), 1 }, nm + "Level", NormalisableRange<float> (0.0f, 1.0f), 0.6f, pct));
        l.add (std::make_unique<AudioParameterFloat>  (ParameterID { fpId (i, "pitch"), 1 }, nm + "Pitch", NormalisableRange<float> (-24.0f, 24.0f, 1.0f), 0.0f,
                                                       AudioParameterFloatAttributes().withLabel ("st")));
        l.add (std::make_unique<AudioParameterFloat>  (ParameterID { fpId (i, "start"), 1 }, nm + "Start", NormalisableRange<float> (0.0f, 1.0f), 0.0f, pct));
        l.add (std::make_unique<AudioParameterFloat>  (ParameterID { fpId (i, "len"), 1 }, nm + "Length", NormalisableRange<float> (0.005f, 1.0f), 1.0f, pct));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { fpId (i, "mode"), 1 }, nm + "Mode", StringArray { "FREE", "BAR" }, 0));
    }

    return l;
}

// --- Lifecycle ----------------------------------------------------------------------

DroolProcessor::DroolProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "DROOL", createLayout())
{
    formatManager.registerBasicFormats();
    pluginFormats.addDefaultFormats();
    if (auto xml = juce::XmlDocument::parse (getPluginListFile()))
        knownPlugins.recreateFromXml (*xml);

    for (auto& s : fx) s.retired.reserve (8);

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

    for (int i = 0; i < 2; ++i)
    {
        lpp[(size_t) i] = { apvts.getRawParameterValue (lpId (i, "src")), apvts.getRawParameterValue (lpId (i, "bars")),
                            apvts.getRawParameterValue (lpId (i, "speed")), apvts.getRawParameterValue (lpId (i, "rev")),
                            apvts.getRawParameterValue (lpId (i, "dub")), apvts.getRawParameterValue (lpId (i, "level")) };
        fpp[(size_t) i] = { apvts.getRawParameterValue (fpId (i, "on")), apvts.getRawParameterValue (fpId (i, "level")),
                            apvts.getRawParameterValue (fpId (i, "pitch")), apvts.getRawParameterValue (fpId (i, "start")),
                            apvts.getRawParameterValue (fpId (i, "len")), apvts.getRawParameterValue (fpId (i, "mode")) };
    }

    // Tabellen sofort füllen, damit die UI auch vor dem ersten Audio-Block etwas zeigt
    const int seed = (int) pSeed->load();
    for (int v = 0; v < kNumVoices; ++v)
    {
        drool::RandomTable t;
        t.generate (drool::voiceSeed (seed, v));
        tables[(size_t) v].fromRandom (t);
    }
    tablesSeed.store (seed);
    delay.setSeed (seed);

    setLatencySamples (drool::SpectralFilter::getLatency());
    startTimer (300);
}

DroolProcessor::~DroolProcessor()
{
    alive->store (false);
    stopTimer();
    for (auto& s : fx)
    {
        const juce::SpinLock::ScopedLockType sl (s.lock);
        s.active.reset();
        s.pending.reset();
        s.retired.clear();
    }
}

bool DroolProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void DroolProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    blockSize = juce::jmax (1, samplesPerBlock);
    for (auto& v : voices) v.prepare (sr);
    for (auto& p : players) p.prepare (sr);
    for (auto& l : loopers) l.prepare (sr, 64.0);
    spectral.prepare (2);
    delay.prepare (sr);
    voiceBufs.setSize (kNumVoices * 2, kChunk);
    mixBuf.setSize (2, kChunk);
    fxScratch.setSize (16, kChunk);
    masterGain.reset (sr, 0.03);
    masterGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pMaster->load()));

    for (auto& s : fx)
    {
        const juce::SpinLock::ScopedLockType sl (s.lock);
        if (s.active != nullptr) s.active->prepareToPlay (sr, kChunk);
        if (s.pending != nullptr) s.pending->prepareToPlay (sr, kChunk);
    }
}

// --- Audio --------------------------------------------------------------------------

void DroolProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int ns = buffer.getNumSamples();
    buffer.clear();
    if (buffer.getNumChannels() < 2 || ns == 0) return;

    // 1) neu geladene Samples/Dateien übernehmen (nur try-lock im Audio-Thread)
    auto takeOver = [] (Slot& s, auto&& swapFn)
    {
        const juce::SpinLock::ScopedTryLockType tl (s.lock);
        if (tl.isLocked() && s.pending != nullptr)
        {
            if (auto old = swapFn (s.pending)) s.retired.add (old);
            s.pending = nullptr;
        }
    };
    for (int v = 0; v < kNumVoices; ++v)
        takeOver (slots[(size_t) v], [&] (drool::SampleData::Ptr p) { return voices[(size_t) v].swapSample (p); });
    for (int i = 0; i < 2; ++i)
        takeOver (files[(size_t) i], [&] (drool::SampleData::Ptr p) { return players[(size_t) i].swapSample (p); });

    // FX-Plugins tauschen
    for (auto& s : fx)
    {
        const juce::SpinLock::ScopedTryLockType tl (s.lock);
        if (tl.isLocked() && s.hasPending)
        {
            if (s.active != nullptr && s.retired.size() < s.retired.capacity())
                s.retired.push_back (std::move (s.active));
            s.active = std::move (s.pending);
            s.hasPending = false;
        }
    }

    // 2) Seed -> Tabellen (überschreibt gezeichnete Werte: neuer Seed = neue Tabellen)
    const int seed = (int) pSeed->load();
    if (seed != tablesSeed.load())
    {
        for (int v = 0; v < kNumVoices; ++v)
        {
            drool::RandomTable t;
            t.generate (drool::voiceSeed (seed, v));
            tables[(size_t) v].fromRandom (t);
        }
        delay.setSeed (seed);
        tablesSeed.store (seed);
    }

    // 3) Transport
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

    // 4) in festen Teilblöcken verarbeiten (beliebige Host-Blockgrößen, keine Allokation)
    for (int start = 0; start < ns; start += kChunk)
    {
        const int num = juce::jmin (kChunk, ns - start);
        processChunk (buffer, start, num, ppq + ppqPerSample * start, ppqPerSample, bpm, running);
    }

    // 5) Master + Telemetrie
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);
    masterGain.setTargetValue (juce::Decibels::decibelsToGain (pMaster->load(), -60.0f));
    float peak = 0.0f;
    for (int i = 0; i < ns; ++i)
    {
        const float g = masterGain.getNextValue();
        L[i] *= g;
        R[i] *= g;
        peak = juce::jmax (peak, std::abs (L[i]), std::abs (R[i]));
    }

    uiOutLevel.store (juce::jmax (peak, uiOutLevel.load (std::memory_order_relaxed) * 0.9f), std::memory_order_relaxed);
    uiPpq.store (ppq, std::memory_order_relaxed);
    uiRunning.store (running, std::memory_order_relaxed);

    if (running && ! hostTransport)
        internalPpq = ppq + ppqPerSample * ns;
}

void DroolProcessor::processChunk (juce::AudioBuffer<float>& buffer, int start, int num, double ppq,
                                   double ppqPerSample, double bpm, bool running)
{
    float* L = buffer.getWritePointer (0) + start;
    float* R = buffer.getWritePointer (1) + start;
    const double ppqEnd = ppq + ppqPerSample * num;

    const float gDensity = pDensity->load();
    const float gRange = pRange->load();

    std::array<int, kNumVoices> seqFor;
    seqFor.fill (-1);
    for (int s = 1; s >= 0; --s)
    {
        const int t = (int) pSeqTarget[(size_t) s]->load();
        if (t > 0) seqFor[(size_t) (t - 1)] = s;
    }

    // Module -> eigene Busse (für Looper-Quellen M1–M8), danach summieren
    for (int c = 0; c < kNumVoices * 2; ++c)
        juce::FloatVectorOperations::clear (voiceBufs.getWritePointer (c), num);

    for (int v = 0; v < kNumVoices; ++v)
    {
        auto& voice = voices[(size_t) v];
        const auto& p = vp[(size_t) v];
        float* vL = voiceBufs.getWritePointer (v * 2);
        float* vR = voiceBufs.getWritePointer (v * 2 + 1);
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
                const int offset = juce::jlimit (0, num - 1, (int) (((double) n * stepLen - ppq) / ppqPerSample));
                voice.render (vL, vR, rendered, offset - rendered);
                rendered = offset;

                const int stepIdx = (int) (((n % loopLen) + loopLen) % loopLen);
                voiceStep[(size_t) v].store (stepIdx, std::memory_order_relaxed);
                if (sIdx >= 0) seqs[(size_t) sIdx].playPos.store (stepIdx, std::memory_order_relaxed);

                const auto st = tables[(size_t) v].step (stepIdx);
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
        voice.render (vL, vR, rendered, num - rendered);

        juce::FloatVectorOperations::add (L, vL, num);
        juce::FloatVectorOperations::add (R, vR, num);
    }

    // File-Player
    for (int i = 0; i < 2; ++i)
    {
        const auto& f = fpp[(size_t) i];
        players[(size_t) i].process (L, R, num, ppq, ppqPerSample, running, f.on->load() > 0.5f, f.level->load(),
                                     f.pitch->load(), f.start->load(), f.len->load(), (int) f.mode->load());
    }

    // Looper: Quelle MIX (Snapshot vor den Loopern) oder ein einzelnes Modul
    juce::FloatVectorOperations::copy (mixBuf.getWritePointer (0), L, num);
    juce::FloatVectorOperations::copy (mixBuf.getWritePointer (1), R, num);
    static constexpr float speeds[] { 0.5f, 1.0f, 2.0f };
    static constexpr int barsTab[] { 1, 2, 4, 8 };
    for (int i = 0; i < 2; ++i)
    {
        const auto& lp = lpp[(size_t) i];
        const int src = (int) lp.src->load();
        const float* inL = src == 0 ? mixBuf.getReadPointer (0) : voiceBufs.getReadPointer ((src - 1) * 2);
        const float* inR = src == 0 ? mixBuf.getReadPointer (1) : voiceBufs.getReadPointer ((src - 1) * 2 + 1);
        loopers[(size_t) i].process (inL, inR, L, R, num, ppq, ppqPerSample, running, bpm,
                                     barsTab[juce::jlimit (0, 3, (int) lp.bars->load())], lp.level->load(),
                                     speeds[juce::jlimit (0, 2, (int) lp.speed->load())], lp.rev->load() > 0.5f, lp.dub->load() > 0.5f);
    }

    // FX-Kette
    juce::AudioBuffer<float> sub (buffer.getArrayOfWritePointers(), 2, start, num);
    spectral.process (sub, (int) pFftMode->load(), pFftThresh->load(), pFftJitter->load(), pFftMix->load());
    delay.process (sub, ppq, bpm, pDlyTime->load(), pDlyFb->load(), pDlyTone->load(), pDlySeq->load(), pDlyMix->load());

    for (auto& s : fx)
    {
        auto* inst = s.active.get();
        if (inst == nullptr || s.bypass.load (std::memory_order_relaxed)) continue;

        const int nCh = juce::jlimit (2, fxScratch.getNumChannels(),
                                      juce::jmax (inst->getTotalNumInputChannels(), inst->getTotalNumOutputChannels()));
        for (int c = 0; c < nCh; ++c)
        {
            if (c < 2) juce::FloatVectorOperations::copy (fxScratch.getWritePointer (c), c == 0 ? L : R, num);
            else       juce::FloatVectorOperations::clear (fxScratch.getWritePointer (c), num);
        }
        juce::AudioBuffer<float> view (fxScratch.getArrayOfWritePointers(), nCh, num);
        fxMidi.clear();
        inst->processBlock (view, fxMidi);
        const bool monoOut = inst->getTotalNumOutputChannels() == 1;
        juce::FloatVectorOperations::copy (L, fxScratch.getReadPointer (0), num);
        juce::FloatVectorOperations::copy (R, fxScratch.getReadPointer (monoOut ? 0 : 1), num);
    }
}

// --- Samples & Dateien ----------------------------------------------------------------

namespace
{
drool::SampleData::Ptr readAudio (juce::AudioFormatManager& fm, const juce::File& file, double maxSeconds)
{
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr) return nullptr;
    const auto maxLen = (juce::int64) (reader->sampleRate * maxSeconds);
    const int len = (int) juce::jmin (reader->lengthInSamples, maxLen);
    if (len < 8) return nullptr;

    drool::SampleData::Ptr data (new drool::SampleData());
    data->buffer.setSize ((int) juce::jmin (2u, reader->numChannels), len);
    reader->read (&data->buffer, 0, len, 0, true, data->buffer.getNumChannels() > 1);
    data->sampleRate = reader->sampleRate;
    data->name = file.getFileNameWithoutExtension();
    data->file = file;
    return data;
}
}

bool DroolProcessor::loadSample (int voice, const juce::File& file)
{
    if (! juce::isPositiveAndBelow (voice, kNumVoices)) return false;
    auto data = readAudio (formatManager, file, 60.0);
    if (data == nullptr) return false;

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

bool DroolProcessor::loadFile (int player, const juce::File& file)
{
    if (! juce::isPositiveAndBelow (player, 2)) return false;
    auto data = readAudio (formatManager, file, 600.0); // bis 10 Minuten
    if (data == nullptr) return false;

    auto& s = files[(size_t) player];
    // Wellenform-Übersicht (400 Peaks) für die UI
    s.peaks.assign (400, 0.0f);
    const int n = data->buffer.getNumSamples();
    for (int b = 0; b < 400; ++b)
    {
        const int a = (int) ((juce::int64) n * b / 400), e = (int) ((juce::int64) n * (b + 1) / 400);
        float m = 0.0f;
        for (int c = 0; c < data->buffer.getNumChannels(); ++c)
            m = juce::jmax (m, data->buffer.getMagnitude (c, a, juce::jmax (1, e - a)));
        s.peaks[(size_t) b] = m;
    }
    {
        const juce::SpinLock::ScopedLockType sl (s.lock);
        s.pending = data;
    }
    s.file = file;
    s.name = data->name;
    return true;
}

juce::String DroolProcessor::getFileName (int player) const
{
    return juce::isPositiveAndBelow (player, 2) ? files[(size_t) player].name : juce::String();
}

void DroolProcessor::looperOverview (int idx, std::vector<float>& peaks, int bins) const
{
    // reine Anzeige: liest den Puffer ohne Lock (schlimmstenfalls ein Frame "alt")
    const auto& lp = loopers[(size_t) idx];
    const int len = lp.uiLen.load();
    peaks.assign ((size_t) bins, 0.0f);
    if (len <= 0) return;
    const auto& b = lp.getBuffer();
    const float* l = b.getReadPointer (0);
    const float* r = b.getReadPointer (1);
    for (int i = 0; i < bins; ++i)
    {
        const int a = (int) ((juce::int64) len * i / bins), e = (int) ((juce::int64) len * (i + 1) / bins);
        const int stride = juce::jmax (1, (e - a) / 48);
        float m = 0.0f;
        for (int k = a; k < e; k += stride) m = juce::jmax (m, std::abs (l[k]), std::abs (r[k]));
        peaks[(size_t) i] = m;
    }
}

void DroolProcessor::timerCallback()
{
    for (auto& s : slots) { const juce::SpinLock::ScopedLockType sl (s.lock); s.retired.clear(); }
    for (auto& s : files) { const juce::SpinLock::ScopedLockType sl (s.lock); s.retired.clear(); }

    bool fxSwapped = false;
    for (auto& s : fx)
    {
        std::vector<std::unique_ptr<juce::AudioPluginInstance>> toDelete;
        {
            const juce::SpinLock::ScopedLockType sl (s.lock);
            if (! s.retired.empty()) { toDelete.swap (s.retired); s.retired.reserve (8); fxSwapped = true; }
        }
        toDelete.clear(); // Plugin-Instanzen außerhalb des Locks und des Audio-Threads löschen
    }
    if (fxSwapped) updateLatency();
}

// --- FX-Bus ---------------------------------------------------------------------------

juce::File DroolProcessor::getPluginListFile() const
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("DR00L STR1NG").getChildFile ("plugins.xml");
}

void DroolProcessor::saveKnownPlugins()
{
    if (auto xml = knownPlugins.createXml())
    {
        getPluginListFile().getParentDirectory().createDirectory();
        xml->writeTo (getPluginListFile());
    }
}

void DroolProcessor::loadFx (int slot, const juce::PluginDescription& desc, const juce::MemoryBlock& state)
{
    if (! juce::isPositiveAndBelow (slot, kNumFxSlots)) return;
    auto isAlive = alive;
    const double rate = sr;

    pluginFormats.createPluginInstanceAsync (desc, rate, kChunk,
        [this, isAlive, slot, desc, state, rate] (std::unique_ptr<juce::AudioPluginInstance> inst, const juce::String& error)
        {
            if (! isAlive->load()) return;
            if (inst == nullptr)
            {
                lastFxError = error.isNotEmpty() ? error : "Plugin konnte nicht geladen werden.";
                if (onFxChanged) onFxChanged();
                return;
            }

            inst->enableAllBuses();
            juce::AudioProcessor::BusesLayout stereo;
            stereo.inputBuses.add (juce::AudioChannelSet::stereo());
            stereo.outputBuses.add (juce::AudioChannelSet::stereo());
            if (inst->checkBusesLayoutSupported (stereo)) inst->setBusesLayout (stereo);
            inst->setRateAndBufferSizeDetails (rate, kChunk);
            inst->prepareToPlay (rate, kChunk);
            if (state.getSize() > 0) inst->setStateInformation (state.getData(), (int) state.getSize());

            auto& s = fx[(size_t) slot];
            s.uiInstance = inst.get();
            s.desc = desc;
            s.name = desc.name;
            {
                const juce::SpinLock::ScopedLockType sl (s.lock);
                if (s.pending != nullptr && s.retired.size() < s.retired.capacity())
                    s.retired.push_back (std::move (s.pending));
                s.pending = std::move (inst);
                s.hasPending = true;
            }
            lastFxError.clear();
            updateLatency();
            if (onFxChanged) onFxChanged();
        });
}

void DroolProcessor::removeFx (int slot)
{
    if (! juce::isPositiveAndBelow (slot, kNumFxSlots)) return;
    auto& s = fx[(size_t) slot];
    s.uiInstance = nullptr;
    s.name.clear();
    s.desc = {};
    {
        const juce::SpinLock::ScopedLockType sl (s.lock);
        if (s.pending != nullptr && s.retired.size() < s.retired.capacity())
            s.retired.push_back (std::move (s.pending));
        s.pending.reset();
        s.hasPending = true; // -> active wird im Audio-Thread durch "nichts" ersetzt
    }
    updateLatency();
    if (onFxChanged) onFxChanged();
}

void DroolProcessor::updateLatency()
{
    int latency = drool::SpectralFilter::getLatency();
    for (auto& s : fx)
        if (s.uiInstance != nullptr) latency += s.uiInstance->getLatencySamples();
    if (latency != getLatencySamples()) setLatencySamples (latency);
}

// --- Sequencer-Werkzeuge ---------------------------------------------------------------

void DroolProcessor::freezeToSeq (int seqIndex)
{
    if (! juce::isPositiveAndBelow (seqIndex, 2)) return;
    const juce::String id = seqIndex == 0 ? "seqA" : "seqB";
    const int target = (int) pSeqTarget[(size_t) seqIndex]->load();
    if (target <= 0) return;
    const int v = target - 1;

    const float density = vp[(size_t) v].density->load() * pDensity->load();
    const int loopLen = (int) vp[(size_t) v].loop->load();
    for (int i = 0; i < kMaxSteps; ++i)
        seqs[(size_t) seqIndex].steps[(size_t) i].store (i < loopLen && tables[(size_t) v].step (i).trig < density);

    if (auto* p = apvts.getParameter (id + "_len"))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) loopLen));
}

void DroolProcessor::randomiseSeed()
{
    if (auto* p = apvts.getParameter ("seed"))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) juce::Random::getSystemRandom().nextInt (100000)));
}

// --- State ------------------------------------------------------------------------------

void DroolProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    for (auto* name : { "SAMPLES", "SEQ", "LANES", "FILES", "FXBUS" })
        state.removeChild (state.getChildWithName (name), nullptr);

    juce::ValueTree samples ("SAMPLES");
    for (int v = 0; v < kNumVoices; ++v)
        samples.setProperty ("v" + juce::String (v), slots[(size_t) v].file.getFullPathName(), nullptr);
    state.appendChild (samples, nullptr);

    juce::ValueTree seqTree ("SEQ");
    for (int s = 0; s < 2; ++s)
    {
        juce::String bits;
        for (auto& b : seqs[(size_t) s].steps) bits << (b.load() ? '1' : '0');
        seqTree.setProperty (s == 0 ? "A" : "B", bits, nullptr);
    }
    state.appendChild (seqTree, nullptr);

    // gezeichnete Tabellen (8 Module x 6 Lanes x 64 Steps)
    juce::MemoryBlock lanesBlock;
    for (auto& t : tables)
        for (auto& l : t.lanes)
            for (auto& v : l) { const float f = v.load(); lanesBlock.append (&f, sizeof (float)); }
    juce::ValueTree lanes ("LANES");
    lanes.setProperty ("seed", tablesSeed.load(), nullptr);
    lanes.setProperty ("data", lanesBlock.toBase64Encoding(), nullptr);
    state.appendChild (lanes, nullptr);

    juce::ValueTree fileTree ("FILES");
    for (int i = 0; i < 2; ++i)
        fileTree.setProperty (i == 0 ? "A" : "B", files[(size_t) i].file.getFullPathName(), nullptr);
    state.appendChild (fileTree, nullptr);

    juce::ValueTree fxTree ("FXBUS");
    for (int i = 0; i < kNumFxSlots; ++i)
    {
        auto& s = fx[(size_t) i];
        juce::ValueTree slot ("SLOT");
        slot.setProperty ("index", i, nullptr);
        slot.setProperty ("bypass", s.bypass.load(), nullptr);
        if (s.uiInstance != nullptr)
        {
            if (auto d = s.desc.createXml()) slot.setProperty ("desc", d->toString(), nullptr);
            juce::MemoryBlock mb;
            s.uiInstance->getStateInformation (mb);
            slot.setProperty ("state", mb.toBase64Encoding(), nullptr);
        }
        fxTree.appendChild (slot, nullptr);
    }
    state.appendChild (fxTree, nullptr);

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

    if (auto lanes = state.getChildWithName ("LANES"); lanes.isValid())
    {
        juce::MemoryBlock mb;
        if (mb.fromBase64Encoding (lanes.getProperty ("data").toString())
            && mb.getSize() == sizeof (float) * kNumVoices * kNumLanes * kMaxSteps)
        {
            const auto* f = static_cast<const float*> (mb.getData());
            for (auto& t : tables)
                for (auto& l : t.lanes)
                    for (auto& v : l) v.store (*f++);
            tablesSeed.store ((int) lanes.getProperty ("seed", (int) pSeed->load())); // gezeichnete Werte behalten
        }
    }

    if (auto fileTree = state.getChildWithName ("FILES"); fileTree.isValid())
        for (int i = 0; i < 2; ++i)
        {
            const juce::File f (fileTree.getProperty (i == 0 ? "A" : "B").toString());
            if (f.existsAsFile()) loadFile (i, f);
        }

    if (auto fxTree = state.getChildWithName ("FXBUS"); fxTree.isValid())
    {
        for (auto slot : fxTree)
        {
            const int i = slot.getProperty ("index", -1);
            if (! juce::isPositiveAndBelow (i, kNumFxSlots)) continue;
            fx[(size_t) i].bypass.store ((bool) slot.getProperty ("bypass", false));
            if (auto descXml = juce::parseXML (slot.getProperty ("desc").toString()))
            {
                juce::PluginDescription d;
                if (d.loadFromXml (*descXml))
                {
                    juce::MemoryBlock mb;
                    mb.fromBase64Encoding (slot.getProperty ("state").toString());
                    auto isAlive = alive;
                    juce::MessageManager::callAsync ([this, isAlive, i, d, mb] { if (isAlive->load()) loadFx (i, d, mb); });
                }
            }
        }
    }
}

juce::AudioProcessorEditor* DroolProcessor::createEditor() { return new DroolEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DroolProcessor(); }
