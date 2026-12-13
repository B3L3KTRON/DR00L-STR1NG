#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <array>
#include <atomic>
#include "dsp/Rng.h"
#include "dsp/Voice.h"
#include "dsp/SpectralFilter.h"
#include "dsp/SeqDelay.h"

class DroolProcessor : public juce::AudioProcessor,
                       private juce::Timer
{
public:
    static constexpr int kNumVoices = 8;
    static constexpr int kMaxSteps = 64;

    struct StepSeq
    {
        StepSeq() { for (auto& s : steps) s.store (false); }
        std::array<std::atomic<bool>, kMaxSteps> steps;
        std::atomic<int> playPos { -1 };
    };

    DroolProcessor();
    ~DroolProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "DR00L STR1NG"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // --- Message-Thread-API -------------------------------------------------
    bool loadSample (int voice, const juce::File& file);
    juce::String getSampleName (int voice) const;
    void freezeToSeq (int seqIndex);   // Zufalls-Pattern des Ziel-Moduls in Seq A/B festnageln
    void randomiseSeed();
    float getSpectrumBandDb (int band) const noexcept { return spectral.getBandDb (band); }

    juce::AudioProcessorValueTreeState apvts;
    juce::AudioFormatManager formatManager;
    std::array<StepSeq, 2> seqs;
    std::array<std::atomic<int>, kNumVoices> voiceStep;   // für die UI-Anzeige
    std::array<std::atomic<int>, kNumVoices> voiceHit;    // zählt Trigger hoch (UI-Blitz)
    std::atomic<float> uiOutLevel { 0.0f };               // Peak des Ausgangs (linear), für das OUT-Tropfen-Meter
    std::atomic<double> uiPpq { 0.0 };                    // Beat-Position für Puls-Animationen
    std::atomic<bool> uiRunning { false };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray& rateNames();
    static double rateToPpq (int index);

private:
    void timerCallback() override;

    struct Slot
    {
        juce::SpinLock lock;
        drool::SampleData::Ptr pending;
        juce::ReferenceCountedArray<drool::SampleData> retired;
        juce::File file;      // nur Message-Thread
        juce::String name;    // nur Message-Thread
    };

    std::array<Slot, kNumVoices> slots;
    std::array<drool::Voice, kNumVoices> voices;
    std::array<drool::RandomTable, kNumVoices> tables;
    drool::SpectralFilter spectral;
    drool::SeqDelay delay;

    struct VoiceParams
    {
        std::atomic<float>* loop, * rate, * density, * range, * pitch, * decay, * level, * mute;
    };
    std::array<VoiceParams, kNumVoices> vp {};
    std::atomic<float>* pPlay, * pBpm, * pSeed, * pDensity, * pRange, * pMaster;
    std::array<std::atomic<float>*, 2> pSeqLen {}, pSeqTarget {};
    std::atomic<float>* pFftMode, * pFftThresh, * pFftJitter, * pFftMix;
    std::atomic<float>* pDlyTime, * pDlyFb, * pDlyTone, * pDlySeq, * pDlyMix;

    juce::SmoothedValue<float> masterGain;
    double sr = 44100.0;
    double internalPpq = 0.0;
    int lastSeed = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DroolProcessor)
};
