#include "PluginEditor.h"

namespace
{
const float pi = juce::MathConstants<float>::pi;

juce::Font mono (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), size,
                                          bold ? juce::Font::bold : juce::Font::plain));
}
}

// ============================================================================
// Tropfen-Geometrie
// ============================================================================

juce::Path drop::shape (float r, float tip)
{
    juce::Path p;
    p.startNewSubPath (0.0f, -tip);
    p.cubicTo (r * 0.55f, -tip * 0.55f, r, -r * 0.6f, r, 0.0f);
    p.addCentredArc (0.0f, 0.0f, r, r, 0.0f, pi * 0.5f, pi * 1.5f, false);
    p.cubicTo (-r, -r * 0.6f, -r * 0.55f, -tip * 0.55f, 0.0f, -tip);
    p.closeSubPath();
    return p;
}

void drop::fill (juce::Graphics& g, juce::Point<float> c, float r, float tip, float angle, juce::Colour col, float gloss)
{
    const auto t = juce::AffineTransform::rotation (angle).translated (c);
    auto p = shape (r, tip);
    p.applyTransform (t);

    if (gloss > 0.0f && r >= 2.5f)
    {
        // radiale 3D-Schattierung: Licht von oben links
        const auto hi = juce::Point<float> (-0.45f * r, -0.45f * r).transformedBy (t);
        const auto lo = juce::Point<float> (0.7f * r, 0.9f * r).transformedBy (t);
        g.setGradientFill (juce::ColourGradient (col.brighter (0.35f), hi, col.darker (0.45f), lo, true));
        g.fillPath (p);
        g.setColour (juce::Colours::white.withAlpha (gloss * col.getFloatAlpha()));
        const auto spot = juce::Point<float> (-0.38f * r, -0.15f * r).transformedBy (t);
        g.fillEllipse (spot.x - 0.18f * r, spot.y - 0.3f * r, 0.36f * r, 0.6f * r);
    }
    else
    {
        g.setColour (col);
        g.fillPath (p);
    }
}

void drop::outline (juce::Graphics& g, juce::Point<float> c, float r, float tip, float angle, juce::Colour col, float thickness)
{
    auto p = shape (r, tip);
    p.applyTransform (juce::AffineTransform::rotation (angle).translated (c));
    g.setColour (col);
    g.strokePath (p, juce::PathStrokeType (thickness));
}

// ============================================================================
// Look
// ============================================================================

void DroolLook::setTheme (Theme t)
{
    theme = t;
    if (theme == Theme::Classic)
    {
        bg      = juce::Colour (0xffd9d9d9);
        panel   = juce::Colour (0xffc6c6c6);
        ink     = juce::Colour (0xff111111);
        dim     = juce::Colour (0xff5e5e5e);
        track   = juce::Colour (0xffa9a9a9);
        accent  = juce::Colour (0xff1f3fbf);
        accent2 = juce::Colour (0xffd23a1e);
        alert   = juce::Colour (0xffd23a1e);
        liquid2 = juce::Colour (0xff5fa8ff);
    }
    else
    {
        bg      = juce::Colour (0xff0b0d0c);
        panel   = juce::Colour (0xff151917);
        ink     = juce::Colour (0xffe9efe9);
        dim     = juce::Colour (0xff7d8a83);
        track   = juce::Colour (0xff26302b);
        accent  = juce::Colour (0xffc8ff3d);
        accent2 = juce::Colour (0xff3de0ff);
        alert   = juce::Colour (0xffff5a3d);
        liquid2 = juce::Colour (0xff3de0ff);
    }

    setColour (juce::ResizableWindow::backgroundColourId, bg);
    setColour (juce::Label::textColourId, ink);
    setColour (juce::TextButton::buttonColourId, panel);
    setColour (juce::TextButton::buttonOnColourId, accent);
    setColour (juce::TextButton::textColourOffId, ink);
    setColour (juce::TextButton::textColourOnId, bg);
    setColour (juce::ComboBox::backgroundColourId, panel);
    setColour (juce::ComboBox::textColourId, ink);
    setColour (juce::ComboBox::outlineColourId, dim);
    setColour (juce::ComboBox::arrowColourId, ink);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, ink);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent);
    setColour (juce::PopupMenu::highlightedTextColourId, bg);
    setColour (juce::BubbleComponent::backgroundColourId, panel);
    setColour (juce::BubbleComponent::outlineColourId, dim);
    setColour (juce::TooltipWindow::backgroundColourId, panel);
    setColour (juce::TooltipWindow::textColourId, ink);
}

juce::Font DroolLook::getLabelFont (juce::Label&)              { return mono (11.0f); }
juce::Font DroolLook::getTextButtonFont (juce::TextButton&, int) { return mono (11.0f, true); }
juce::Font DroolLook::getComboBoxFont (juce::ComboBox&)        { return mono (11.0f); }

juce::Path DroolLook::dropRect (juce::Rectangle<float> r)
{
    juce::Path p;
    const float cs = juce::jmin (r.getHeight() * 0.5f, 18.0f);
    p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), cs, cs, true, true, false, true);
    return p;
}

void DroolLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                  float start, float end, juce::Slider&)
{
    const auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    const float size = juce::jmin (area.getWidth(), area.getHeight());
    const auto c = area.getCentre();
    const float rad = size * 0.5f;
    const float angle = start + pos * (end - start);

    juce::Path trackArc, valueArc;
    trackArc.addCentredArc (c.x, c.y, rad - 1.5f, rad - 1.5f, 0.0f, start, end, true);
    valueArc.addCentredArc (c.x, c.y, rad - 1.5f, rad - 1.5f, 0.0f, start, angle, true);
    g.setColour (track);
    g.strokePath (trackArc, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    // Wertebogen in der Tropfenfarbe: Lime am Anfang, Richtung Cyan mit steigendem Wert
    const float R = rad - 1.5f;
    const juce::Point<float> pS (c.x + std::sin (start) * R, c.y - std::cos (start) * R);
    const juce::Point<float> pE (c.x + std::sin (angle) * R, c.y - std::cos (angle) * R);
    if (pS.getDistanceFrom (pE) > 1.0f)
        g.setGradientFill (juce::ColourGradient (liquidAt (0.0f), pS, liquidAt (pos), pE, false));
    else
        g.setColour (liquidAt (0.0f));
    g.strokePath (valueArc, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Tropfen-Zeiger: Körper in der Mitte, Spitze zeigt auf den Wert
    const float r = rad * 0.36f, tip = rad * 0.84f;
    if (theme == Theme::Classic)
        drop::fill (g, c, r, tip, angle, ink, 0.0f);
    else
        drop::fill (g, c, r, tip, angle, ink.darker (0.12f), 0.45f);
}

void DroolLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& colour, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const auto p = dropRect (r);
    auto fillCol = colour;
    if (down) fillCol = fillCol.darker (0.2f);
    else if (over) fillCol = fillCol.brighter (0.08f);
    g.setColour (fillCol);
    g.fillPath (p);
    g.setColour (b.getToggleState() ? fillCol : dim.withAlpha (0.8f));
    g.strokePath (p, juce::PathStrokeType (1.0f));
}

void DroolLook::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
    const auto p = dropRect (r);
    g.setColour (panel);
    g.fillPath (p);
    g.setColour (dim.withAlpha (0.8f));
    g.strokePath (p, juce::PathStrokeType (1.0f));
    drop::fill (g, { (float) w - 12.0f, (float) h * 0.5f - 1.0f }, 3.0f, 6.5f, pi, accent, 0.0f);
}

// ============================================================================
// Play-Tropfen
// ============================================================================

void DropPlayButton::paintButton (juce::Graphics& g, bool over, bool)
{
    const auto b = getLocalBounds().toFloat();
    const float r = b.getHeight() * 0.27f, tip = b.getHeight() * 0.52f;
    const juce::Point<float> c (b.getCentreX(), b.getY() + tip + 2.0f);
    const bool on = getToggleState();

    if (on && beatFrac < 1.0f)
    {
        const float rr = r * (1.15f + beatFrac * 0.8f);
        g.setColour (look.liquidAt (beatFrac).withAlpha ((1.0f - beatFrac) * 0.6f));
        g.drawEllipse (c.x - rr, c.y - rr, 2.0f * rr, 2.0f * rr, 1.5f);
    }

    juce::Graphics::ScopedSaveState sss (g);
    const float sc = 1.0f + 0.07f * pulse;
    g.addTransform (juce::AffineTransform::scale (sc, sc, c.x, c.y));

    if (on)
    {
        drop::fill (g, c, r, tip, 0.0f, over ? look.accent.brighter (0.1f) : look.accent, 0.45f);
        g.setColour (look.bg);
        g.fillRect (juce::Rectangle<float> (r * 0.7f, r * 0.7f).withCentre (c.translated (0.0f, 1.0f)));
    }
    else
    {
        drop::outline (g, c, r, tip, 0.0f, look.accent, 2.0f);
        juce::Path tri;
        tri.addTriangle (c.x - r * 0.3f, c.y - r * 0.45f, c.x - r * 0.3f, c.y + r * 0.45f, c.x + r * 0.45f, c.y);
        g.setColour (look.accent);
        g.fillPath (tri);
    }
}

// ============================================================================
// StepGrid: 64 Tropfen, 16 x 4
// ============================================================================

int StepGrid::cellAt (juce::Point<float> p) const
{
    const float cw = (float) getWidth() / 16.0f, ch = (float) getHeight() / 4.0f;
    return juce::jlimit (0, 3, (int) (p.y / ch)) * 16 + juce::jlimit (0, 15, (int) (p.x / cw));
}

void StepGrid::mouseDown (const juce::MouseEvent& e)
{
    const int c = cellAt (e.position);
    paintValue = ! seq.steps[(size_t) c].load();
    seq.steps[(size_t) c].store (paintValue);
    lastCell = c;
    repaint();
}

void StepGrid::mouseDrag (const juce::MouseEvent& e)
{
    const int c = cellAt (e.position);
    if (c == lastCell) return;
    seq.steps[(size_t) c].store (paintValue);
    lastCell = c;
    repaint();
}

void StepGrid::paint (juce::Graphics& g)
{
    const int length = (int) len->load();
    const int playPos = seq.playPos.load();
    const float cw = (float) getWidth() / 16.0f, ch = (float) getHeight() / 4.0f;
    const float r = juce::jmin (cw * 0.3f, ch * 0.22f), tip = r * 2.2f;

    if (playPos != lastPos) { lastPos = playPos; lastPosMs = nowMs; }
    const float pulse = (float) std::exp (-(nowMs - lastPosMs) * 0.001 * 9.0);

    for (int i = 0; i < DroolProcessor::kMaxSteps; ++i)
    {
        const juce::Point<float> c ((float) (i % 16) * cw + cw * 0.5f, (float) (i / 16) * ch + ch * 0.5f + r * 0.45f);
        const bool inRange = i < length, on = seq.steps[(size_t) i].load(), cur = (i == playPos && inRange);
        const float rr = cur ? r * (1.0f + 0.35f * pulse) : r;

        if (cur)
        {
            g.setColour (look.ink.withAlpha (0.35f * pulse));
            g.drawEllipse (c.x - rr * 2.0f, c.y - rr * 0.4f, rr * 4.0f, rr * 1.6f, 1.0f); // kleiner Splash
        }

        if (on)
            drop::fill (g, c, rr, rr * 2.2f, 0.0f, ! inRange ? look.track : cur ? look.ink : look.liquidAt ((float) (i % 16) / 15.0f), 0.4f);
        else
            drop::outline (g, c, rr, rr * 2.2f, 0.0f, cur ? look.ink : inRange ? look.dim.withAlpha (0.7f) : look.track, cur ? 1.6f : 1.0f);
    }
    juce::ignoreUnused (tip);
}

// ============================================================================
// Editor
// ============================================================================

DroolEditor::Knob& DroolEditor::makeKnob (const juce::String& paramId, const juce::String& text)
{
    auto* k = knobs.add (new Knob());
    k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    k->slider.setPopupDisplayEnabled (true, true, this);
    k->slider.setRotaryParameters (pi * 1.25f, pi * 2.75f, true);
    auto* param = proc.apvts.getParameter (paramId);
    k->slider.setDoubleClickReturnValue (true, proc.apvts.getParameterRange (paramId).convertFrom0to1 (param->getDefaultValue()));
    k->label.setText (text, juce::dontSendNotification);
    k->label.setJustificationType (juce::Justification::centred);
    k->att = std::make_unique<SliderAtt> (proc.apvts, paramId, k->slider);
    k->slider.addListener (this);
    addAndMakeVisible (k->slider);
    addAndMakeVisible (k->label);
    return *k;
}

DroolEditor::DroolEditor (DroolProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    look.setTheme (DroolLook::Theme::Experimental);
    setLookAndFeel (&look);

    addAndMakeVisible (themeButton);
    themeButton.onClick = [this]
    {
        look.setTheme (look.getTheme() == DroolLook::Theme::Classic ? DroolLook::Theme::Experimental
                                                                    : DroolLook::Theme::Classic);
        applyTheme();
    };

    addAndMakeVisible (play);
    playAtt = std::make_unique<ButtonAtt> (proc.apvts, "play", play);
    addAndMakeVisible (reseed);
    reseed.onClick = [this] { proc.randomiseSeed(); };

    kBpm     = &makeKnob ("bpm", "BPM");
    kSeed    = &makeKnob ("seed", "SEED");
    kDensity = &makeKnob ("density", "DENSITY");
    kRange   = &makeKnob ("range", "RANGE");
    kMaster  = &makeKnob ("master", "MASTER");

    static const char* ids[] { "loop", "density", "range", "pitch", "decay", "level" };
    for (int v = 0; v < DroolProcessor::kNumVoices; ++v)
    {
        auto& r = rows[(size_t) v];
        const auto pre = "v" + juce::String (v + 1) + "_";

        addAndMakeVisible (r.load);
        r.load.setTooltip ("Sample laden (oder Datei auf die Zeile ziehen)");
        r.load.onClick = [this, v] { chooseSample (v); };
        addAndMakeVisible (r.name);
        r.name.setInterceptsMouseClicks (false, false);
        r.name.setFont (mono (12.0f));

        r.rate.addItemList (DroolProcessor::rateNames(), 1);
        addAndMakeVisible (r.rate);
        r.rateAtt = std::make_unique<ComboAtt> (proc.apvts, pre + "rate", r.rate);

        r.mute.setClickingTogglesState (true);
        addAndMakeVisible (r.mute);
        r.muteAtt = std::make_unique<ButtonAtt> (proc.apvts, pre + "mute", r.mute);

        for (size_t k = 0; k < 6; ++k)
        {
            r.knobs[k] = &makeKnob (pre + ids[k], {});
            r.knobs[k]->label.setVisible (false);
        }
    }

    for (int s = 0; s < 2; ++s)
    {
        const juce::String id = s == 0 ? "seqA" : "seqB";
        seqTarget[(size_t) s].addItem ("OFF", 1);
        for (int v = 0; v < DroolProcessor::kNumVoices; ++v)
            seqTarget[(size_t) s].addItem ("M" + juce::String (v + 1), v + 2);
        addAndMakeVisible (seqTarget[(size_t) s]);
        seqTargetAtt[(size_t) s] = std::make_unique<ComboAtt> (proc.apvts, id + "_target", seqTarget[(size_t) s]);

        freeze[(size_t) s].setButtonText (juce::String::fromUTF8 ("FREEZE → SEQ"));
        freeze[(size_t) s].setTooltip (juce::String::fromUTF8 ("Aktuelles Zufalls-Pattern des Ziel-Moduls in diesen Sequencer übernehmen"));
        freeze[(size_t) s].onClick = [this, s] { proc.freezeToSeq (s); };
        addAndMakeVisible (freeze[(size_t) s]);

        seqLen[(size_t) s] = &makeKnob (id + "_len", "LEN");
    }
    gridA = std::make_unique<StepGrid> (proc.seqs[0], proc.apvts.getRawParameterValue ("seqA_len"), look);
    gridB = std::make_unique<StepGrid> (proc.seqs[1], proc.apvts.getRawParameterValue ("seqB_len"), look);
    addAndMakeVisible (*gridA);
    addAndMakeVisible (*gridB);

    fftMode.addItemList ({ "GATE", "FREEZE" }, 1);
    addAndMakeVisible (fftMode);
    fftModeAtt = std::make_unique<ComboAtt> (proc.apvts, "fft_mode", fftMode);
    kFftThresh = &makeKnob ("fft_thresh", "THRESH");
    kFftJitter = &makeKnob ("fft_jitter", "JITTER");
    kFftMix    = &makeKnob ("fft_mix", "MIX");

    kDlyTime = &makeKnob ("dly_time", "TIME");
    kDlyFb   = &makeKnob ("dly_fb", "FDBK");
    kDlyTone = &makeKnob ("dly_tone", "TONE");
    kDlySeq  = &makeKnob ("dly_seq", "SEQ");
    kDlyMix  = &makeKnob ("dly_mix", "MIX");

    // Drip-Kante unter dem Header: feste Positionen, lebendige Längen
    juce::Random rng (2537);
    for (int i = 0; i < 17; ++i)
        drips.push_back ({ 30.0f + (float) i * 75.0f + rng.nextFloat() * 30.0f, 8.0f + rng.nextFloat() * 14.0f,
                           5.0f + rng.nextFloat() * 5.0f, rng.nextFloat() * 6.28f, 0.4f + rng.nextFloat() * 0.8f,
                           2.0f + rng.nextFloat() * 8.0f });
    bandsSmoothed.fill (-100.0f);

    setSize (1280, 840);
    applyTheme();
    refreshPatterns();
    lastTime = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (50);
}

DroolEditor::~DroolEditor()
{
    stopTimer();
    for (auto* k : knobs) k->slider.removeListener (this);
    setLookAndFeel (nullptr);
}

void DroolEditor::applyTheme()
{
    themeButton.setButtonText (look.getTheme() == DroolLook::Theme::Classic ? juce::String::fromUTF8 ("CLASSIC ⇄") : juce::String::fromUTF8 ("EXP ⇄"));
    for (auto* k : knobs) k->label.setColour (juce::Label::textColourId, look.dim);
    for (auto& r : rows) r.mute.setColour (juce::TextButton::buttonOnColourId, look.alert);
    for (auto& f : freeze)
    {
        f.setColour (juce::TextButton::textColourOffId, look.accent2);
        f.setColour (juce::TextButton::buttonColourId, look.bg);
    }
    reseed.setColour (juce::TextButton::textColourOffId, look.accent2);
    sendLookAndFeelChange();
    repaint();
}

void DroolEditor::chooseSample (int voice)
{
    chooser = std::make_unique<juce::FileChooser> (juce::String::fromUTF8 ("Sample für Modul ") + juce::String (voice + 1),
                                                   juce::File(), proc.formatManager.getWildcardForAllFormats());
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this, voice] (const juce::FileChooser& fc)
                          {
                              if (fc.getResult().existsAsFile())
                                  proc.loadSample (voice, fc.getResult());
                          });
}

void DroolEditor::filesDropped (const juce::StringArray& files, int x, int y)
{
    int target = 0;
    for (int v = 0; v < DroolProcessor::kNumVoices; ++v)
        if (rows[(size_t) v].bounds.contains (x, y)) target = v;

    for (const auto& f : files)
    {
        if (target >= DroolProcessor::kNumVoices) break;
        if (proc.loadSample (target, juce::File (f))) ++target;
    }
}

// --- Animation ------------------------------------------------------------------

juce::Slider* DroolEditor::findKnob (const juce::String& labelText)
{
    for (auto* k : knobs)
        if (k->label.getText() == labelText) return &k->slider;
    return nullptr;
}

void DroolEditor::sliderValueChanged (juce::Slider* s)
{
    // Beim Drehen tropft es von der Spitze des Reglers – in der Farbe des Werts
    auto& last = lastKnobDrip[s];
    if (clockSec - last < 0.07f || knobDrips.size() > 120) return;
    last = clockSec;

    const auto b = s->getBounds().toFloat().reduced (2.0f);
    const float rad = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const float pos = (float) s->valueToProportionOfLength (s->getValue());
    const auto rp = s->getRotaryParameters();
    const float angle = rp.startAngleRadians + pos * (rp.endAngleRadians - rp.startAngleRadians);
    const auto c = b.getCentre();
    const float tipLen = rad * 0.84f;
    knobDrips.push_back ({ c.x + std::sin (angle) * tipLen, c.y - std::cos (angle) * tipLen + 2.0f, 15.0f, 1.0f,
                           juce::jlimit (1.6f, 3.0f, rad * 0.12f), look.liquidAt (pos) });
}

float DroolEditor::stepSpacing() const
{
    int maxLoop = 1;
    for (const auto& r : rows) maxLoop = juce::jmax (maxLoop, r.loopLen);
    const float avail = (float) rows[0].stringArea.getWidth() - 20.0f;
    return juce::jlimit (7.5f, 34.0f, avail / (float) juce::jmax (1, maxLoop - 1));
}

void DroolEditor::refreshPatterns()
{
    const int seed = (int) proc.apvts.getRawParameterValue ("seed")->load();
    if (seed != tableSeed)
    {
        if (tableSeed != -1) seedChangeTime = clockSec;
        for (int v = 0; v < DroolProcessor::kNumVoices; ++v)
            tables[(size_t) v].generate (drool::voiceSeed (seed, v));
        tableSeed = seed;
    }

    std::array<int, DroolProcessor::kNumVoices> seqFor;
    seqFor.fill (-1);
    for (int s = 1; s >= 0; --s)
    {
        const int t = (int) proc.apvts.getRawParameterValue (s == 0 ? "seqA_target" : "seqB_target")->load();
        if (t > 0) seqFor[(size_t) (t - 1)] = s;
    }

    const float gD = proc.apvts.getRawParameterValue ("density")->load();
    const float gR = proc.apvts.getRawParameterValue ("range")->load();

    for (int v = 0; v < DroolProcessor::kNumVoices; ++v)
    {
        auto& r = rows[(size_t) v];
        const auto pre = "v" + juce::String (v + 1) + "_";
        const int sIdx = seqFor[(size_t) v];
        r.loopLen = juce::jlimit (1, DroolProcessor::kMaxSteps,
                                  (int) proc.apvts.getRawParameterValue (sIdx >= 0 ? (sIdx == 0 ? "seqA_len" : "seqB_len") : pre + "loop")->load());
        const float dens = proc.apvts.getRawParameterValue (pre + "density")->load() * gD;
        const float range = proc.apvts.getRawParameterValue (pre + "range")->load() * gR;
        for (int i = 0; i < DroolProcessor::kMaxSteps; ++i)
        {
            const auto& st = tables[(size_t) v].steps[(size_t) i];
            r.trig[(size_t) i] = sIdx >= 0 ? proc.seqs[(size_t) sIdx].steps[(size_t) i].load() : st.trig < dens;
            r.size[(size_t) i] = 1.0f - st.gain * range * 0.6f;
        }
    }
}

void DroolEditor::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = (float) juce::jlimit (0.0, 0.05, (now - lastTime) * 0.001);
    lastTime = now;
    tick (dt);
}

void DroolEditor::tick (float dt)
{
    clockSec += dt;
    refreshPatterns();

    const float sp = stepSpacing();
    bool anyHit = false;

    for (int v = 0; v < DroolProcessor::kNumVoices; ++v)
    {
        auto& r = rows[(size_t) v];
        const auto nm = proc.getSampleName (v);
        r.name.setText (nm.isEmpty() ? juce::String::fromUTF8 ("— drop sample —") : nm, juce::dontSendNotification);
        r.name.setColour (juce::Label::textColourId, nm.isEmpty() ? look.dim : look.ink);

        const int hits = proc.voiceHit[(size_t) v].load();
        if (hits != r.lastHit)
        {
            r.lastHit = hits;
            r.flash = 1.0f;
            r.wobble = 1.0f;
            anyHit = true;
            const int step = juce::jmax (0, proc.voiceStep[(size_t) v].load());
            const float x = (float) r.stringArea.getX() + 10.0f + (float) step * sp;
            const float y = (float) r.stringArea.getCentreY() - 6.0f;
            const float rMax = juce::jlimit (2.5f, 6.0f, sp * 0.32f);
            particles.push_back ({ x, y + rMax * 2.0f, 30.0f, 1.0f, look.accent2, rMax * (0.6f + 0.4f * r.size[(size_t) step]) });
        }
        r.flash *= std::exp (-dt * 6.0f);
        r.wobble *= std::exp (-dt * 5.0f);
        r.wobblePhase += dt * 55.0f;
    }

    // max. ein neuer Tropfen pro 1/8 s, max. 6 gleichzeitig -> lesbare Echos statt Ring-Teppich
    if (anyHit && ripples.size() < 6 && (ripples.empty() || ripples.back().age > 0.12f))
        ripples.push_back ({ -0.22f });

    for (auto& p : particles)
    {
        p.vy += 900.0f * dt;
        p.y += p.vy * dt;
        p.life -= dt * 1.8f;
    }
    particles.erase (std::remove_if (particles.begin(), particles.end(), [] (const Particle& p) { return p.life <= 0.0f; }),
                     particles.end());
    if (particles.size() > 200) particles.erase (particles.begin(), particles.begin() + 50);

    const float bpm = proc.apvts.getRawParameterValue ("bpm")->load();
    const float dlySec = proc.apvts.getRawParameterValue ("dly_time")->load() * 60.0f / juce::jmax (20.0f, bpm) / 4.0f;
    for (auto& rp : ripples) rp.age += dt;
    ripples.erase (std::remove_if (ripples.begin(), ripples.end(), [dlySec] (const Ripple& rp) { return rp.age > 6.0f * dlySec + 1.6f; }),
                   ripples.end());

    for (auto& d : drips)
    {
        d.phase += dt * d.speed;
        d.detachTimer -= dt;
        if (d.detachTimer <= 0.0f)
        {
            d.detachTimer = 3.0f + juce::Random::getSystemRandom().nextFloat() * 7.0f;
            const float len = d.len * (0.85f + 0.15f * std::sin (d.phase));
            particles.push_back ({ d.x, (float) dripArea.getY() + 4.0f + len + d.width * 0.5f, 20.0f, 0.6f, look.panel.brighter (0.25f), d.width * 0.32f });
        }
    }

    for (int b = 0; b < drool::SpectralFilter::kBands; ++b)
    {
        const float target = proc.getSpectrumBandDb (b);
        auto& s = bandsSmoothed[(size_t) b];
        s = target > s ? target : juce::jmax (target, s - dt * 45.0f); // schneller Attack, ruhiges Release
    }

    const float outDb = juce::Decibels::gainToDecibels (proc.uiOutLevel.load(), -60.0f);
    const float target = juce::jlimit (0.0f, 1.0f, (outDb + 60.0f) / 60.0f);
    meterLevel += (target - meterLevel) * juce::jmin (1.0f, dt * (target > meterLevel ? 25.0f : 6.0f));

    if (proc.uiRunning.load())
    {
        const double ppq = proc.uiPpq.load();
        const float frac = (float) (ppq - std::floor (ppq));
        play.pulse = std::exp (-frac * 7.0f);
        play.beatFrac = frac;
    }
    else
    {
        play.pulse = 0.0f;
        play.beatFrac = 1.0f;
    }
    play.repaint();

    for (auto& k : knobDrips)
    {
        k.vy += 700.0f * dt;
        k.y += k.vy * dt;
        k.life -= dt * 1.7f;
    }
    knobDrips.erase (std::remove_if (knobDrips.begin(), knobDrips.end(), [] (const KnobDrip& k) { return k.life <= 0.0f; }),
                     knobDrips.end());

    gridA->nowMs = gridB->nowMs = (double) clockSec * 1000.0;

    kBpm->label.setText (juce::String (bpm, 1) + " BPM", juce::dontSendNotification);
    kSeed->label.setText ("SEED " + juce::String::formatted ("%05d", tableSeed), juce::dontSendNotification);

    if (! knobDrips.empty())
        repaint();
    else
    {
        repaint (dripArea.getUnion (voicesArea));
        repaint (panels[2]);
        repaint (panels[3]);
        repaint (meterArea.expanded (4));
        repaint (headerArea.getX(), headerArea.getY(), 280, headerArea.getHeight());
    }
    gridA->repaint();
    gridB->repaint();
}

// --- Paint -----------------------------------------------------------------------

void DroolEditor::paint (juce::Graphics& g)
{
    g.fillAll (look.bg);
    paintPanels (g);
    paintVoices (g);
    paintHeader (g);
    paintDrips (g);
}

void DroolEditor::paintOverChildren (juce::Graphics& g)
{
    for (const auto& k : knobDrips)
        drop::fill (g, { k.x, k.y }, k.r, k.r * 2.3f, 0.0f, k.col.withAlpha (juce::jlimit (0.0f, 1.0f, k.life)), 0.4f);
}

void DroolEditor::paintMeter (juce::Graphics& g)
{
    // OUT-Pegel als Tropfen, der sich mit Flüssigkeit füllt (Welle auf der Oberfläche)
    const auto b = meterArea.toFloat().withTrimmedBottom (14.0f);
    const float r = b.getHeight() * 0.27f, tip = b.getHeight() * 0.52f;
    const juce::Point<float> c (b.getCentreX(), b.getY() + tip + 2.0f);
    auto shape = drop::shape (r, tip);
    shape.applyTransform (juce::AffineTransform::translation (c));

    const float bottom = c.y + r, topY = c.y - tip;
    const float level = juce::jlimit (0.0f, 1.0f, meterLevel);
    const float surf = bottom - level * (bottom - topY);

    {
        juce::Graphics::ScopedSaveState sss (g);
        g.reduceClipRegion (shape);
        juce::Path liquid;
        liquid.startNewSubPath (c.x - r - 2.0f, bottom + 2.0f);
        for (int i = 0; i <= 12; ++i)
        {
            const float x = c.x - r - 2.0f + (2.0f * r + 4.0f) * (float) i / 12.0f;
            liquid.lineTo (x, surf + 1.3f * std::sin ((float) i * 0.9f + clockSec * 7.0f) * juce::jmin (1.0f, level * 4.0f));
        }
        liquid.lineTo (c.x + r + 2.0f, bottom + 2.0f);
        liquid.closeSubPath();
        g.setGradientFill (juce::ColourGradient (look.liquidAt (0.0f), { c.x, bottom }, look.liquidAt (1.0f), { c.x, topY }, false));
        g.fillPath (liquid);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.fillEllipse (c.x - r * 0.55f, c.y - r * 0.45f, r * 0.36f, r * 0.6f);
    }

    g.setColour (level > 0.95f ? look.alert : look.dim);
    g.strokePath (shape, juce::PathStrokeType (1.3f));
    g.setFont (mono (11.0f));
    g.drawText ("OUT", meterArea.withTop (meterArea.getBottom() - 14), juce::Justification::centred);
}

void DroolEditor::paintHeader (juce::Graphics& g)
{
    g.setColour (look.panel);
    g.fillRect (headerArea);

    // Logo A "Drip"
    const auto logoFont = mono (30.0f, true);
    g.setFont (logoFont);
    const float x0 = (float) headerArea.getX() + 24.0f;
    const float base = (float) headerArea.getY() + 46.0f;
    const float wDR = juce::GlyphArrangement::getStringWidth (logoFont, "DR");
    const float w0  = juce::GlyphArrangement::getStringWidth (logoFont, "0");
    g.setColour (look.ink);
    g.drawSingleLineText ("DR", juce::roundToInt (x0), juce::roundToInt (base));
    g.drawSingleLineText ("L STR1NG", juce::roundToInt (x0 + wDR + 2.0f * w0), juce::roundToInt (base));
    g.setColour (look.accent);
    g.drawSingleLineText ("00", juce::roundToInt (x0 + wDR), juce::roundToInt (base));
    const float wob = std::sin (clockSec * 1.3f);
    drop::fill (g, { x0 + wDR + 0.5f * w0, base + 11.0f + wob }, 3.2f, 10.0f + wob, 0.0f, look.accent, 0.0f);
    drop::fill (g, { x0 + wDR + 1.5f * w0, base + 17.0f - wob }, 2.4f, 16.0f - wob, 0.0f, look.accent, 0.0f);

    g.setFont (mono (11.0f));
    g.setColour (look.dim);
    g.drawText ("8 RANDOM SAMPLER MODULES // AFTER TWERK 2004", juce::Rectangle<float> (x0 + 260.0f, base - 12.0f, 330.0f, 14.0f),
                juce::Justification::centredLeft);
    paintMeter (g);
}

void DroolEditor::paintDrips (juce::Graphics& g)
{
    const float top = (float) dripArea.getY();
    g.setColour (look.panel);
    g.fillRect (dripArea.getX(), dripArea.getY(), dripArea.getWidth(), 5);

    const float w = (float) dripArea.getWidth();
    const float ly = top + 4.5f;
    g.setGradientFill (juce::ColourGradient (look.liquidAt (0.0f).withAlpha (0.55f), 0.0f, ly, look.liquidAt (1.0f).withAlpha (0.55f), w, ly, false));
    g.fillRect (0.0f, ly - 0.75f, w, 1.5f);
    const float sx = std::fmod (clockSec, 7.0f) / 7.0f * (w + 300.0f) - 150.0f; // Glanz wandert alle 7 s durch
    {
        juce::ColourGradient shine (juce::Colours::white.withAlpha (0.0f), sx - 70.0f, ly, juce::Colours::white.withAlpha (0.0f), sx + 70.0f, ly, false);
        shine.addColour (0.5, juce::Colours::white.withAlpha (0.75f));
        g.setGradientFill (shine);
        g.fillRect (sx - 70.0f, ly - 1.0f, 140.0f, 2.0f);
    }

    for (size_t i = 0; i < drips.size(); ++i)
    {
        const auto& d = drips[i];
        const float len = d.len * (0.85f + 0.15f * std::sin (d.phase));
        const float r = d.width * 0.5f;
        const auto col = (i % 4 == 1) ? look.liquidAt (d.x / w) : look.panel;
        drop::fill (g, { d.x, top + 4.0f + len }, r, len, 0.0f, col, i % 4 == 1 ? 0.35f : 0.0f);
    }
}

void DroolEditor::paintVoices (juce::Graphics& g)
{
    // Spaltenköpfe
    static const char* heads[] { "LOOP", "DENS", "RANGE", "PITCH", "DECAY", "LEVEL" };
    const auto& r0 = rows[0];
    const int hy = voicesArea.getY();
    g.setFont (mono (11.0f));
    g.setColour (look.dim);
    g.drawText ("SAMPLE", r0.name.getX(), hy, 150, 16, juce::Justification::centredLeft);
    g.drawText (juce::String::fromUTF8 ("STRING · STEPS · DROPS"), r0.stringArea.getX(), hy, 300, 16, juce::Justification::centredLeft);
    g.drawText ("RATE", r0.rate.getX(), hy, r0.rate.getWidth(), 16, juce::Justification::centred);
    for (size_t k = 0; k < 6; ++k)
        g.drawText (heads[k], r0.knobs[k]->slider.getX() - 4, hy, r0.knobs[k]->slider.getWidth() + 8, 16, juce::Justification::centred);
    g.drawText ("MUTE", r0.mute.getX() - 4, hy, r0.mute.getWidth() + 8, 16, juce::Justification::centred);

    const float sp = stepSpacing();
    const float rMax = juce::jlimit (2.5f, 6.0f, sp * 0.32f);

    for (int v = 0; v < DroolProcessor::kNumVoices; ++v)
    {
        const auto& r = rows[(size_t) v];
        const bool muted = r.mute.getToggleState();

        if (v % 2 == 0)
        {
            g.setColour (look.panel.withAlpha (0.55f));
            g.fillRect (r.bounds);
        }

        // Nummer im Tropfen-Badge (blitzt bei Treffer)
        const auto badgeCol = muted ? look.track : look.dim.interpolatedWith (look.accent, r.flash);
        const juce::Point<float> bc ((float) r.bounds.getX() + 40.0f, (float) r.bounds.getCentreY() + 5.0f);
        {
            // Wackelpudding-Effekt beim Treffer
            juce::Graphics::ScopedSaveState sss (g);
            const float sy = 1.0f + 0.16f * r.flash * std::cos ((1.0f - r.flash) * 22.0f);
            g.addTransform (juce::AffineTransform::scale (1.0f / sy, sy, bc.x, bc.y + 11.0f));
            drop::fill (g, bc, 11.0f, 23.0f, 0.0f, badgeCol, 0.35f);
        }
        g.setColour (look.bg);
        g.setFont (mono (12.0f, true));
        g.drawText (juce::String (v + 1), juce::Rectangle<float> (22.0f, 16.0f).withCentre (bc.translated (0.0f, 1.0f)),
                    juce::Justification::centred);

        g.setFont (mono (11.0f));
        g.setColour (look.dim);
        g.drawText ("LOOP " + juce::String (r.loopLen), r.name.getX() + 3, r.name.getBottom(), 140, 14, juce::Justification::centredLeft);

        // Saite: Länge = Loop-Länge -> Polymetrie sichtbar; schwingt bei Treffer
        const float x0 = (float) r.stringArea.getX() + 10.0f;
        const float y0 = (float) r.stringArea.getCentreY() - 6.0f;
        const float len = (float) (r.loopLen - 1) * sp;
        auto stringY = [&] (float x)
        {
            const float t = len > 0.0f ? (x - x0) / len : 0.0f;
            return y0 + r.wobble * 3.5f * std::sin (pi * t) * std::sin (r.wobblePhase);
        };

        juce::Path str;
        str.startNewSubPath (x0 - 4.0f, y0);
        for (int s = 0; s <= 40; ++s)
        {
            const float x = x0 + len * (float) s / 40.0f;
            str.lineTo (x, stringY (x));
        }
        str.lineTo (x0 + len + 4.0f, y0);
        g.setColour (muted ? look.track : look.dim);
        g.strokePath (str, juce::PathStrokeType (1.5f));

        const int cur = proc.voiceStep[(size_t) v].load();
        for (int i = 0; i < r.loopLen; ++i)
        {
            const float x = x0 + (float) i * sp;
            const float y = stringY (x);
            // Pop-in nach Reseed (und beim Öffnen): Zeile für Zeile, Step für Step
            const float pt = juce::jlimit (0.0f, 1.0f, (clockSec - seedChangeTime - (float) v * 0.05f - (float) i * 0.008f) / 0.3f);
            const float pop = pt <= 0.0f ? 0.0f : 1.0f + 2.70158f * std::pow (pt - 1.0f, 3.0f) + 1.70158f * std::pow (pt - 1.0f, 2.0f);

            if (r.trig[(size_t) i] && pop > 0.02f)
            {
                const float rr = rMax * (0.55f + 0.45f * r.size[(size_t) i]) * pop;
                drop::fill (g, { x, y + rr * 2.1f }, rr, rr * 2.1f, 0.0f, muted ? look.track : look.accent, 0.4f);
            }
            else
            {
                g.setColour (look.dim.withAlpha (0.7f));
                g.fillEllipse (x - 1.5f, y - 1.5f, 3.0f, 3.0f);
            }
            if (i == cur)
            {
                g.setColour (look.accent2);
                g.drawEllipse (x - rMax - 1.5f, y - rMax - 1.5f, 2.0f * rMax + 3.0f, 2.0f * rMax + 3.0f, 1.3f);
            }
        }
    }

    // fallende Tropfen
    g.saveState();
    g.reduceClipRegion (dripArea.getUnion (voicesArea));
    for (const auto& p : particles)
        drop::fill (g, { p.x, p.y }, p.r, p.r * 2.2f, 0.0f, p.col.withAlpha (juce::jlimit (0.0f, 1.0f, p.life)), 0.4f);
    g.restoreState();
}

void DroolEditor::paintPanels (juce::Graphics& g)
{
    static const char* titles[] { "SEQ A \xc2\xb7 64 DROPS", "SEQ B \xc2\xb7 64 DROPS", "FFT \xc2\xb7 STALAKTIT", "SEQ DELAY \xc2\xb7 RIPPLE" };
    for (size_t i = 0; i < panels.size(); ++i)
    {
        const auto p = DroolLook::dropRect (panels[i].toFloat());
        g.setColour (look.panel);
        g.fillPath (p);
        const auto t = panels[i].reduced (14, 10).removeFromTop (14);
        drop::fill (g, { (float) t.getX() + 3.0f, (float) t.getY() + 8.0f }, 3.0f, 6.5f, 0.0f, look.liquidAt ((float) i / 3.0f), 0.0f);
        g.setColour (look.dim);
        g.setFont (mono (11.0f, true));
        g.drawText (juce::String::fromUTF8 (titles[i]), t.withTrimmedLeft (12), juce::Justification::topLeft);
    }
    paintFFT (g, fftView);
    paintDelay (g, dlyView);
}

void DroolEditor::paintFFT (juce::Graphics& g, juce::Rectangle<float> v)
{
    const float thr = proc.apvts.getRawParameterValue ("fft_thresh")->load();
    const bool freezeMode = proc.apvts.getRawParameterValue ("fft_mode")->load() > 0.5f;
    const float depth = v.getHeight() - 16.0f;
    auto yFor = [&] (float db) { return v.getY() + 2.0f + juce::jlimit (0.0f, 1.0f, (db + 90.0f) / 90.0f) * depth; };

    g.setColour (look.track);
    g.fillRect (v.getX(), v.getY(), v.getWidth(), 2.0f);

    const int n = drool::SpectralFilter::kBands;
    const float bw = v.getWidth() / (float) n;
    for (int b = 0; b < n; ++b)
    {
        const float db = bandsSmoothed[(size_t) b];
        const float yEnd = yFor (db);
        const bool above = db > thr;
        const auto col = freezeMode ? look.liquid2 : above ? look.liquidAt ((float) b / (float) (n - 1)) : look.dim.withAlpha (0.6f);
        const float cx = v.getX() + bw * ((float) b + 0.5f);
        g.setColour (col);
        g.fillRect (cx - 2.0f, v.getY() + 2.0f, 4.0f, juce::jmax (0.0f, yEnd - v.getY() - 2.0f));
        drop::fill (g, { cx, yEnd + 5.5f }, 3.0f, 6.0f, 0.0f, col, 0.0f);
    }

    const float ty = yFor (thr);
    g.setColour (look.accent);
    const float dash[] { 4.0f, 3.0f };
    g.drawDashedLine (juce::Line<float> (v.getX(), ty, v.getRight(), ty), dash, 2, 1.0f);
}

void DroolEditor::paintDelay (juce::Graphics& g, juce::Rectangle<float> v)
{
    const float fb = proc.apvts.getRawParameterValue ("dly_fb")->load();
    const float mix = proc.apvts.getRawParameterValue ("dly_mix")->load();
    const float bpm = proc.apvts.getRawParameterValue ("bpm")->load();
    const float dlySec = proc.apvts.getRawParameterValue ("dly_time")->load() * 60.0f / juce::jmax (20.0f, bpm) / 4.0f;

    const juce::Point<float> pool (v.getCentreX(), v.getBottom() - v.getHeight() * 0.24f);
    const float maxRx = v.getWidth() * 0.47f;

    // ruhende Pfütze
    g.setColour (look.track);
    g.drawEllipse (pool.x - maxRx, pool.y - maxRx * 0.24f, maxRx * 2.0f, maxRx * 0.48f, 1.0f);

    // Tropfen bildet sich oben
    const float grow = 0.5f + 0.5f * std::sin (clockSec * 2.0f);
    drop::fill (g, { v.getCentreX(), v.getY() + 12.0f + grow * 3.0f }, 3.5f + grow * 2.0f, 9.0f + grow * 4.0f, 0.0f, look.accent, 0.4f);

    for (const auto& rp : ripples)
    {
        if (rp.age < 0.0f)
        {
            const float t = 1.0f + rp.age / 0.22f;
            const float y = juce::jmap (t * t, v.getY() + 14.0f, pool.y - 8.0f);
            drop::fill (g, { pool.x, y }, 5.5f, 12.0f, 0.0f, look.accent, 0.45f);
            continue;
        }
        for (int k = 0; k < 6; ++k)
        {
            const float ea = rp.age - (float) k * dlySec;
            if (ea <= 0.0f || ea >= 1.6f) continue;
            const float rx = 10.0f + ea / 1.6f * maxRx;
            const float a = (k == 0 ? 1.0f : std::pow (fb, (float) k) * (0.3f + 0.7f * mix)) * (1.0f - ea / 1.6f);
            if (a < 0.02f) continue;
            g.setColour ((k == 0 ? look.accent : look.accent2).withAlpha (a));
            g.drawEllipse (pool.x - rx, pool.y - rx * 0.24f, rx * 2.0f, rx * 0.48f, k == 0 ? 2.0f : 1.4f);
        }
    }
}

// --- Layout ------------------------------------------------------------------------

void DroolEditor::resized()
{
    auto area = getLocalBounds();
    headerArea = area.removeFromTop (86);
    dripArea = area.removeFromTop (26);
    voicesArea = area.removeFromTop (18 + 8 * 54);

    // Header rechts -> links
    auto h = headerArea.reduced (16, 8);
    themeButton.setBounds (h.removeFromRight (96).withSizeKeepingCentre (96, 30));
    h.removeFromRight (12);
    meterArea = h.removeFromRight (40);
    h.removeFromRight (6);
    auto headerKnob = [&] (Knob* k, int w)
    {
        auto a = h.removeFromRight (w);
        k->label.setBounds (a.removeFromBottom (14));
        k->slider.setBounds (a.withSizeKeepingCentre (52, 52));
    };
    headerKnob (kMaster, 64);
    headerKnob (kRange, 64);
    headerKnob (kDensity, 64);
    h.removeFromRight (10);
    reseed.setBounds (h.removeFromRight (84).withSizeKeepingCentre (84, 30));
    h.removeFromRight (6);
    headerKnob (kSeed, 84);
    headerKnob (kBpm, 84);
    h.removeFromRight (6);
    play.setBounds (h.removeFromRight (56).withSizeKeepingCentre (56, 64));

    // Modulzeilen
    auto va = voicesArea.withTrimmedTop (18);
    for (auto& r : rows)
    {
        r.bounds = va.removeFromTop (54);
        auto row = r.bounds.withTrimmedLeft (62);
        r.load.setBounds (row.removeFromLeft (34).withSizeKeepingCentre (34, 26));
        row.removeFromLeft (8);
        r.name.setBounds (row.removeFromLeft (156).withSizeKeepingCentre (156, 20).translated (0, -7));
        row.removeFromLeft (8);
        r.stringArea = row.removeFromLeft (556);
        row.removeFromLeft (8);
        r.rate.setBounds (row.removeFromLeft (70).withSizeKeepingCentre (70, 26));
        row.removeFromLeft (8);
        for (auto* k : r.knobs) k->slider.setBounds (row.removeFromLeft (46).withSizeKeepingCentre (42, 42));
        row.removeFromLeft (8);
        r.mute.setBounds (row.removeFromLeft (40).withSizeKeepingCentre (40, 26));
    }

    // Panels
    auto pa = area.reduced (16, 10);
    const int pw = (pa.getWidth() - 30) / 4;
    for (size_t i = 0; i < panels.size(); ++i)
    {
        panels[i] = pa.removeFromLeft (pw);
        pa.removeFromLeft (10);
    }

    for (int s = 0; s < 2; ++s)
    {
        auto in = panels[(size_t) s].reduced (14, 10);
        in.removeFromTop (20);
        auto bottom = in.removeFromBottom (40);
        seqTarget[(size_t) s].setBounds (bottom.removeFromLeft (76).withSizeKeepingCentre (76, 26));
        bottom.removeFromLeft (6);
        auto lenA = bottom.removeFromLeft (64);
        seqLen[(size_t) s]->slider.setBounds (lenA.removeFromLeft (34).withSizeKeepingCentre (34, 34));
        seqLen[(size_t) s]->label.setBounds (lenA);
        seqLen[(size_t) s]->label.setJustificationType (juce::Justification::centredLeft);
        bottom.removeFromLeft (6);
        freeze[(size_t) s].setBounds (bottom.withSizeKeepingCentre (bottom.getWidth(), 26));
        (s == 0 ? gridA : gridB)->setBounds (in.withTrimmedBottom (6));
    }

    auto placeKnob = [] (juce::Rectangle<int>& a, Knob* k, int w)
    {
        auto c = a.removeFromLeft (w);
        k->label.setBounds (c.removeFromBottom (14));
        k->slider.setBounds (c.withSizeKeepingCentre (36, 36));
    };

    {
        auto in = panels[2].reduced (14, 10);
        in.removeFromTop (22);
        auto bottom = in.removeFromBottom (54);
        fftMode.setBounds (bottom.removeFromLeft (86).withSizeKeepingCentre (86, 26));
        bottom.removeFromLeft (6);
        for (auto* k : { kFftThresh, kFftJitter, kFftMix }) placeKnob (bottom, k, 60);
        fftView = in.withTrimmedBottom (6).toFloat();
    }
    {
        auto in = panels[3].reduced (14, 10);
        in.removeFromTop (22);
        auto bottom = in.removeFromBottom (54);
        const int w = bottom.getWidth() / 5;
        for (auto* k : { kDlyTime, kDlyFb, kDlyTone, kDlySeq, kDlyMix }) placeKnob (bottom, k, w);
        dlyView = in.withTrimmedBottom (4).toFloat();
    }
}
