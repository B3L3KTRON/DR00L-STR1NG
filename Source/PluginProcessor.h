#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <array>
#include <atomic>
#include <memory>
#include <vector>
#include "dsp/Rng.h"
#include "dsp/Voice.h"
#include "dsp/SpectralFilter.h"
#include "dsp/SeqDelay.h"
#include "dsp/Looper.h"
#include "dsp/FilePlayer.h"

// Signalfluss:
//   8 Module ──┐
//   2 File-Player ─┼─> MIX ──> 2 Looper (Quelle: MIX oder Modul 1–8) ──> FFT ──> Seq-Delay ──> FX-Bus (4 Plugins) ──> Master
class DroolProcessor : public juce::AudioProcessor,
                       private juce::Timer
{
public:
    static constexpr int kNumVoices = 8;
    static constexpr int kMaxSteps = 64;
    static constexpr int kNumLanes = 6;     // CHANCE, PITCH, START, PAN, LEVEL, REVERSE
    static constexpr int kNumFxSlots = 4;
    static constexpr int kChunk = 512;      // interne Blockgröße (beliebige Host-Blöcke)

    enum Lane { LaneChance = 0, LanePitch, LaneStart, LanePan, LaneLevel, LaneReverse };
    static bool laneIsBipolar (int lane) noexcept { return lane == LanePitch || lane == LanePan; }

    struct StepSeq
    {
        StepSeq() { for (auto& s : steps) s.store (false); }
        std::array<std::atomic<bool>, kMaxSteps> steps;
        std::atomic<int> playPos { -1 };
    };

    // Die Zufallstabelle eines Moduls, als zeichenbare "Lanes".
    // Werte in Anzeige-Einheiten: unipolar 0..1 (mehr = mehr), bipolar -1..1.
    struct VoiceTable
    {
        VoiceTable() { for (auto& l : lanes) for (auto& v : l) v.store (0.0f); }
        std::array<std::array<std::atomic<float>, kMaxSteps>, kNumLanes> lanes;

        void fromRandom (const drool::RandomTable& t) noexcept;
        drool::StepData step (int i) const noexcept;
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
    void freezeToSeq (int seqIndex);
    void randomiseSeed();
    float getSpectrumBandDb (int band) const noexcept { return spectral.getBandDb (band); }

    float getLane (int voice, int lane, int step) const noexcept;
    void setLane (int voice, int lane, int step, float value) noexcept;

    // Looper
    void looperRecord (int idx) { loopers[(size_t) idx].requestRecord(); }
    void looperClear (int idx)  { loopers[(size_t) idx].requestClear(); }
    int looperState (int idx) const { return loopers[(size_t) idx].state.load(); }
    float looperPhase (int idx) const { return loopers[(size_t) idx].uiPhase.load(); }
    void looperOverview (int idx, std::vector<float>& peaks, int bins) const;

    // File-Player
    bool loadFile (int player, const juce::File& file);
    juce::String getFileName (int player) const;
    const std::vector<float>& getFilePeaks (int player) const { return files[(size_t) player].peaks; }
    float filePos (int player) const { return players[(size_t) player].uiPos.load(); }

    // FX-Bus
    juce::AudioPluginFormatManager pluginFormats;
    juce::KnownPluginList knownPlugins;
    juce::File getPluginListFile() const;
    void saveKnownPlugins();
    void loadFx (int slot, const juce::PluginDescription& desc, const juce::MemoryBlock& state = {});
    void removeFx (int slot);
    juce::AudioPluginInstance* getFxInstance (int slot) const { return fx[(size_t) slot].uiInstance; }
    juce::String getFxName (int slot) const { return fx[(size_t) slot].name; }
    void setFxBypass (int slot, bool b) { fx[(size_t) slot].bypass.store (b); }
    bool getFxBypass (int slot) const { return fx[(size_t) slot].bypass.load(); }
    juce::String lastFxError;
    std::function<void()> onFxChanged; // UI-Hook (Message-Thread)

    // Zufall mit musikalischen Regeln + Undo
    enum RandomWhat { RandPattern = 1, RandSound = 2, RandAll = 3 };
    void randomiseVoice (int v, int what, bool withUndo = true);
    void randomiseLane (int v, int lane);
    void randomiseAll();
    void setVoiceLocked (int v, bool locked) { voiceLocked[(size_t) v].store (locked); }
    bool isVoiceLocked (int v) const { return voiceLocked[(size_t) v].load(); }
    void pushUndo();
    bool undo();
    bool canUndo() const noexcept { return ! undoStack.empty(); }
    std::array<std::atomic<int>, kNumVoices> voiceRandomGen;
    std::atomic<int> randomGeneration { 0 };

    // Master-Aufnahme (frei, direkt auf Platte)
    bool startMasterRecording();
    void stopMasterRecording();
    bool isMasterRecording() const noexcept { return masterRecActive.load(); }
    double masterRecSeconds() const noexcept { return (double) masterRecSamples.load() / sr; }
    juce::File lastRecording;

    // Smarter Loop-Export
    enum ExportState { ExpIdle = 0, ExpArmed, ExpCapturing, ExpDone, ExpWriting };
    bool armLoopExport();
    void cancelLoopExport();
    int exportState() const noexcept { return expState.load(); }
    float exportProgress() const noexcept { return expProgress.load(); }
    juce::StringArray lastExportFiles;   // Message-Thread
    juce::String exportMessage;          // Message-Thread
    std::atomic<int> exportGeneration { 0 };
    juce::File getExportFolder() const;
    double estimateTailSeconds() const;
    bool finishExportNow(); // synchron schreiben (Tests / Offline)

    juce::AudioProcessorValueTreeState apvts;
    juce::AudioFormatManager formatManager;
    std::array<StepSeq, 2> seqs;
    std::array<VoiceTable, kNumVoices> tables;
    std::array<std::atomic<int>, kNumVoices> voiceStep;
    std::array<std::atomic<int>, kNumVoices> voiceHit;
    std::atomic<float> uiOutLevel { 0.0f };
    std::atomic<double> uiPpq { 0.0 };
    std::atomic<bool> uiRunning { false };
    std::atomic<int> tablesSeed { -1 };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray& rateNames();
    static double rateToPpq (int index);

private:
    void timerCallback() override;
    void processChunk (juce::AudioBuffer<float>& buffer, int start, int num, double ppq, double ppqPerSample,
                       double bpm, bool running);
    void updateLatency();
    void captureChunk (const float* L, const float* R, int num, double ppq, double ppqPerSample, bool running);
    std::pair<juce::StringArray, juce::String> writeExport();

    struct Slot
    {
        juce::SpinLock lock;
        drool::SampleData::Ptr pending;
        juce::ReferenceCountedArray<drool::SampleData> retired;
        juce::File file;
        juce::String name;
        std::vector<float> peaks; // nur File-Player
    };

    struct FxSlot
    {
        juce::SpinLock lock;
        std::unique_ptr<juce::AudioPluginInstance> active, pending;
        bool hasPending = false;
        std::vector<std::unique_ptr<juce::AudioPluginInstance>> retired;
        std::atomic<bool> bypass { false };
        juce::AudioPluginInstance* uiInstance = nullptr; // Message-Thread-Sicht
        juce::PluginDescription desc;
        juce::String name;
    };

    std::array<Slot, kNumVoices> slots;
    std::array<Slot, 2> files;
    std::array<FxSlot, kNumFxSlots> fx;
    std::array<drool::Voice, kNumVoices> voices;
    std::array<drool::FilePlayer, 2> players;
    std::array<drool::Looper, 2> loopers;
    drool::SpectralFilter spectral;
    drool::SeqDelay delay;

    juce::AudioBuffer<float> voiceBufs;  // 2 Kanäle pro Modul
    juce::AudioBuffer<float> mixBuf;     // MIX-Snapshot für die Looper
    juce::AudioBuffer<float> fxScratch;  // Plugins mit mehr als 2 Kanälen
    juce::AudioBuffer<float> filesBuf, loopBuf; // für Stems getrennt
    juce::MidiBuffer fxMidi;

    struct VoiceParams
    {
        std::atomic<float>* loop, * rate, * density, * range, * pitch, * decay, * level, * mute;
    };
    std::array<VoiceParams, kNumVoices> vp {};
    std::atomic<float>* pPlay, * pBpm, * pSeed, * pDensity, * pRange, * pMaster;
    std::array<std::atomic<float>*, 2> pSeqLen {}, pSeqTarget {};
    std::atomic<float>* pFftMode, * pFftThresh, * pFftJitter, * pFftMix;
    std::atomic<float>* pDlyTime, * pDlyFb, * pDlyTone, * pDlySeq, * pDlyMix;
    struct LooperParams { std::atomic<float>* src, * bars, * speed, * rev, * dub, * level; };
    struct PlayerParams { std::atomic<float>* on, * level, * pitch, * start, * len, * mode; };
    std::array<LooperParams, 2> lpp {};
    std::array<PlayerParams, 2> fpp {};

    juce::SmoothedValue<float> masterGain;
    float blockPeak = 0.0f;

    // Master-Recorder
    juce::TimeSliceThread writerThread { "DR00L writer" };
    juce::SpinLock writerLock;
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> masterWriter;
    std::atomic<bool> masterRecActive { false };
    std::atomic<juce::int64> masterRecSamples { 0 };

    // Loop-Capture (Puffer wird beim Scharfschalten im Message-Thread angelegt)
    juce::AudioBuffer<float> capture;
    std::atomic<int> expState { ExpIdle };
    std::atomic<float> expProgress { 0.0f };
    int capLen = 0, capTail = 0, capLatency = 0, capBars = 4, capSeed = 0;
    double capBpm = 120.0, capArmTarget = -1.0;
    bool capStems = false, capNorm = false;
    juce::int64 capPos = 0;
    std::atomic<double> uiBpm { 120.0 };
    juce::StringArray capStemNames;
    double sr = 44100.0;
    int blockSize = 512;
    double internalPpq = 0.0;
    void setParam (const juce::String& id, float value);
    std::array<std::atomic<bool>, kNumVoices> voiceLocked;
    struct Snapshot { juce::ValueTree params; std::vector<float> lanes; int seed = 0; std::array<bool, kNumVoices> locks {}; };
    std::vector<Snapshot> undoStack;
    juce::Random rng;

    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
    juce::ThreadPool exportPool { 1 }; // zuletzt deklariert -> wird zuerst beendet

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DroolProcessor)
};
