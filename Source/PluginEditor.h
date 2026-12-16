#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <map>
#include <vector>
#include "PluginProcessor.h"

// ============================================================================
// DRIP-Layout: alles ist Tropfen.
//  - Regler: Tropfen, dessen Spitze auf den Wert zeigt (+ Wertebogen)
//  - Module: Saiten; getriggerte Steps hängen als Tropfen, Treffer fallen ab
//  - Seq A/B: 64 Tropfen; FFT: Stalaktiten; Delay: Tropfen + Wellenringe
// Zwei Looks per Umschalter: EXPERIMENTAL (dunkel) und CLASSIC (Max-Grau).
// ============================================================================

namespace drop
{
// Tropfenform: Körpermittelpunkt (0,0), Radius r, Spitze bei (0, -tip).
juce::Path shape (float r, float tip);
// Gefüllter, glänzender 3D-Tropfen. angle in Radiant (0 = Spitze nach oben).
void fill (juce::Graphics&, juce::Point<float> centre, float r, float tip, float angle, juce::Colour, float gloss = 0.4f);
void outline (juce::Graphics&, juce::Point<float> centre, float r, float tip, float angle, juce::Colour, float thickness);
}

class DroolLook : public juce::LookAndFeel_V4
{
public:
    enum class Theme { Classic, Experimental };
    void setTheme (Theme t);
    Theme getTheme() const noexcept { return theme; }

    juce::Colour bg, panel, ink, dim, track, accent, accent2, alert, liquid2;

    // "Tropfenfarbe": Verlauf Lime -> Cyan (Classic: Blau -> Hellblau), t = 0..1
    juce::Colour liquidAt (float t) const noexcept { return accent.interpolatedWith (liquid2, juce::jlimit (0.0f, 1.0f, t)); }

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getLabelFont (juce::Label&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;

    static juce::Path dropRect (juce::Rectangle<float> r); // Panel/Button: eine Ecke spitz

private:
    Theme theme = Theme::Experimental;
};

// Großer Play-Tropfen im Header
class DropPlayButton : public juce::Button
{
public:
    explicit DropPlayButton (DroolLook& l) : juce::Button ("Play"), look (l) { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
    float pulse = 0.0f;     // 0..1, Beat-Hüllkurve
    float beatFrac = 1.0f;  // 0..1 Position im Beat (für den Ring)
private:
    DroolLook& look;
};

class StepGrid : public juce::Component
{
public:
    StepGrid (DroolProcessor::StepSeq& s, std::atomic<float>* lenParam, DroolLook& l)
        : seq (s), len (lenParam), look (l) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    int cellAt (juce::Point<float>) const;
    DroolProcessor::StepSeq& seq;
    std::atomic<float>* len;
    DroolLook& look;
    bool paintValue = true;
    int lastCell = -1;
    int lastPos = -1;
    double lastPosMs = 0.0;
public:
    double nowMs = 0.0; // vom Editor gesetzt (testbar ohne Echtzeit)
};

// Zeichenfläche über einer Saite: Maus ziehen = Tabellenwerte malen (interpoliert, damit nichts ausgelassen wird)
class LaneEditor : public juce::Component
{
public:
    std::function<void (juce::Point<float>)> onDraw;
    void mouseDown (const juce::MouseEvent& e) override { last = e.position; if (onDraw) onDraw (e.position); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const auto d = e.position - last;
        const int n = juce::jmax (1, (int) (std::abs (d.x) / 3.0f));
        for (int i = 1; i <= n; ++i)
            if (onDraw) onDraw (last + d * ((float) i / (float) n));
        last = e.position;
    }
private:
    juce::Point<float> last;
};

// Fenster für die Oberfläche eines gehosteten Plugins
class PluginWindow : public juce::DocumentWindow
{
public:
    PluginWindow (juce::AudioPluginInstance& inst, std::function<void()> closed)
        : juce::DocumentWindow (inst.getName(), juce::Colours::black, juce::DocumentWindow::closeButton), onClosed (std::move (closed))
    {
        setUsingNativeTitleBar (true);
        if (auto* ed = inst.createEditorIfNeeded()) setContentOwned (ed, true);
        else setContentOwned (new juce::GenericAudioProcessorEditor (inst), true);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
    }
    void closeButtonPressed() override { if (onClosed) onClosed(); }
private:
    std::function<void()> onClosed;
};

// Plugin-Scanner (JUCEs PluginListComponent)
class ScanWindow : public juce::DocumentWindow
{
public:
    ScanWindow (DroolProcessor& p, std::function<void()> closed)
        : juce::DocumentWindow (juce::String::fromUTF8 ("DR00L STR1NG – Plugins scannen"), juce::Colours::black, juce::DocumentWindow::closeButton),
          proc (p), onClosed (std::move (closed))
    {
        setUsingNativeTitleBar (true);
        const auto deadMans = proc.getPluginListFile().getSiblingFile ("scan-crashed.txt");
        setContentOwned (new juce::PluginListComponent (proc.pluginFormats, proc.knownPlugins, deadMans, nullptr, true), true);
        setResizable (true, false);
        centreWithSize (700, 500);
        setVisible (true);
    }
    void closeButtonPressed() override { proc.saveKnownPlugins(); if (onClosed) onClosed(); }
private:
    DroolProcessor& proc;
    std::function<void()> onClosed;
};

// Würfel als klares 3D-Objekt (isometrischer Würfel, Oberseite in Tropfenfarbe).
// Klick = würfeln, Rechtsklick = Menü. Dreht sich beim Würfeln einmal um sich selbst.
class DiceButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit DiceButton (DroolLook& l) : look (l) {}
    std::function<void()> onClick, onMenu;
    bool locked = false;
    float spin = 0.0f;   // 1 -> 0 nach dem Würfeln
    float hue = 0.0f;    // Position im Tropfen-Verlauf
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! getLocalBounds().contains (e.getPosition())) return;
        if (e.mods.isPopupMenu()) { if (onMenu) onMenu(); }
        else if (onClick) onClick();
    }
private:
    DroolLook& look;
    bool hover = false;
};

// Ziehen-Chip: der letzte Export als Tropfen-Pille. Ziehen = Datei(en) in die DAW, Klick = im Finder zeigen.
class DragChip : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit DragChip (DroolLook& l) : look (l) {}
    juce::StringArray files;
    float glow = 0.0f;
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! files.isEmpty() && e.getDistanceFromDragStart() > 4 && ! dragging)
        {
            dragging = true;
            juce::DragAndDropContainer::performExternalDragDropOfFiles (files, false, this, [this] { dragging = false; });
        }
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! files.isEmpty() && e.getDistanceFromDragStart() <= 4) juce::File (files[0]).revealToUser();
        dragging = false;
    }
private:
    DroolLook& look;
    bool dragging = false;
};

class DroolEditor : public juce::AudioProcessorEditor,
                    public juce::FileDragAndDropTarget,
                    private juce::Slider::Listener,
                    private juce::Timer
{
public:
    explicit DroolEditor (DroolProcessor&);
    ~DroolEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray& files, int x, int y) override;

    // für Snapshot/Video-Test
    void advanceAnimation (float seconds) { tick (seconds); }
    juce::Slider* findKnob (const juce::String& labelText);
    void showPage (int p);
    void showLane (int l);

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<SliderAtt> att;
    };

    struct VoiceRow
    {
        juce::TextButton load { "+" };
        juce::Label name;
        juce::ComboBox rate;
        juce::TextButton mute { "M" };
        std::unique_ptr<ComboAtt> rateAtt;
        std::unique_ptr<ButtonAtt> muteAtt;
        std::array<Knob*, 6> knobs {}; // loop, density, range, pitch, decay, level
        juce::Rectangle<int> bounds, stringArea;
        std::unique_ptr<DiceButton> dice;
        int lastRandomGen = 0;
        float popStart = -100.0f;
        int lastHit = 0;
        float flash = 0.0f, wobble = 0.0f, wobblePhase = 0.0f;
        // Pattern-Cache für die Darstellung
        int loopLen = 16;
        std::array<bool, DroolProcessor::kMaxSteps> trig {};
        std::array<float, DroolProcessor::kMaxSteps> size {};
    };

    struct Particle { float x, y, vy, life; juce::Colour col; float r; };
    struct Ripple   { float age; };
    struct Drip     { float x, len, width, phase, speed, detachTimer; };
    struct KnobDrip { float x, y, vy, life, r; juce::Colour col; };

    Knob& makeKnob (const juce::String& paramId, const juce::String& text);
    void timerCallback() override;
    void sliderValueChanged (juce::Slider*) override;
    void paintMeter (juce::Graphics&);
    void tick (float dt);
    void refreshPatterns();
    void chooseSample (int voice);
    void applyTheme();
    float stepSpacing() const;

    void paintHeader (juce::Graphics&);
    void paintDrips (juce::Graphics&);
    void paintVoices (juce::Graphics&);
    void paintPanels (juce::Graphics&);
    void paintFFT (juce::Graphics&, juce::Rectangle<float>);
    void paintDelay (juce::Graphics&, juce::Rectangle<float>);
    void paintPage2 (juce::Graphics&);
    void paintLanes (juce::Graphics&, int v, float x0, float sp);
    void drawLane (int v, juce::Point<float> local);
    void chooseFile (int player);
    void showFxMenu (int slot);
    void refreshFxUI();
    void openScanner();

    DroolProcessor& proc;
    DroolLook look;

    juce::OwnedArray<Knob> knobs;
    std::array<VoiceRow, DroolProcessor::kNumVoices> rows;

    juce::TextButton themeButton { "LOOK" };
    DiceButton globalDice { look };
    juce::TextButton undoButton { "UNDO" };
    Knob* kChaos = nullptr;
    int lastGlobalRandomGen = 0;
    void showDiceMenu (int v);
    bool keyPressed (const juce::KeyPress&) override;
    DropPlayButton play { look };
    juce::TextButton reseed { "RESEED" };
    std::unique_ptr<ButtonAtt> playAtt;
    Knob* kBpm = nullptr, * kSeed = nullptr, * kDensity = nullptr, * kRange = nullptr, * kMaster = nullptr;

    std::array<juce::ComboBox, 2> seqTarget;
    std::array<juce::TextButton, 2> freeze;
    std::array<std::unique_ptr<ComboAtt>, 2> seqTargetAtt;
    std::array<Knob*, 2> seqLen {};
    std::unique_ptr<StepGrid> gridA, gridB;

    juce::ComboBox fftMode;
    std::unique_ptr<ComboAtt> fftModeAtt;
    Knob* kFftThresh = nullptr, * kFftJitter = nullptr, * kFftMix = nullptr;
    Knob* kDlyTime = nullptr, * kDlyFb = nullptr, * kDlyTone = nullptr, * kDlySeq = nullptr, * kDlyMix = nullptr;

    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> headerArea, dripArea, voicesArea;
    std::array<juce::Rectangle<int>, 4> panels;
    juce::Rectangle<float> fftView, dlyView;

    int tableSeed = -1;

    // Tabellen-Lanes
    int lane = -1; // -1 = Tropfen-Ansicht
    std::array<juce::TextButton, 1 + DroolProcessor::kNumLanes> laneButtons;
    std::array<LaneEditor, DroolProcessor::kNumVoices> laneEditors;

    // Seiten unten
    int page = 0;
    std::array<juce::TextButton, 2> pageButtons;
    std::vector<juce::Component*> page0, page1;
    juce::Rectangle<int> tabStrip;

    struct LooperUI
    {
        juce::TextButton rec { "REC" }, dub { "DUB" }, rev { "REV" }, clear { "CLEAR" };
        juce::ComboBox src, bars, speed;
        std::unique_ptr<ComboAtt> srcAtt, barsAtt, speedAtt;
        std::unique_ptr<ButtonAtt> dubAtt, revAtt;
        Knob* level = nullptr;
        juce::Rectangle<float> view;
        std::vector<float> peaks;
    };
    std::array<LooperUI, 2> loopUI;

    struct FileUI
    {
        juce::TextButton load { "+" }, on { "ON" };
        juce::ComboBox mode;
        std::unique_ptr<ComboAtt> modeAtt;
        std::unique_ptr<ButtonAtt> onAtt;
        std::array<Knob*, 4> knobs {}; // start, len, pitch, level
        juce::Rectangle<float> view;
        juce::Rectangle<int> nameArea;
    };
    std::array<FileUI, 2> fileUI;

    struct FxUI
    {
        juce::TextButton slot, edit { "EDIT" }, byp { "BYP" };
        std::unique_ptr<PluginWindow> window;
    };
    std::array<FxUI, DroolProcessor::kNumFxSlots> fxUI;
    juce::TextButton scanButton { "SCAN PLUGINS" };

    // Recording & Export (Tab-Leiste rechts)
    juce::TextButton recButton { "REC" }, expButton { "EXPORT LOOP" };
    juce::TextButton expStems { "STEMS" }, expSeamless { "SEAMLESS" }, expNorm { "NORM" };
    juce::ComboBox expBars;
    std::unique_ptr<ComboAtt> expBarsAtt;
    std::unique_ptr<ButtonAtt> expStemsAtt, expSeamlessAtt, expNormAtt;
    DragChip chip { look };
    int lastExportGen = 0;
    juce::Rectangle<int> recTimeArea, expLabelArea;
    std::unique_ptr<ScanWindow> scanWindow;
    float peakTimer = 0.0f;
    std::vector<Particle> particles;
    std::vector<Ripple> ripples;
    std::vector<Drip> drips;
    std::array<float, drool::SpectralFilter::kBands> bandsSmoothed {};
    double lastTime = 0.0;
    float clockSec = 0.0f;
    float seedChangeTime = 0.0f;   // Pop-in-Animation der hängenden Tropfen (auch beim Öffnen)
    float meterLevel = 0.0f;       // OUT-Tropfen, 0..1
    std::vector<KnobDrip> knobDrips;
    std::map<juce::Slider*, float> lastKnobDrip;
    juce::Rectangle<int> meterArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DroolEditor)
};
