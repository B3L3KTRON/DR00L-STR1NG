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
// 3D-Würfel
// ============================================================================

void DiceButton::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const float s = juce::jmin (b.getWidth(), b.getHeight()) * (hover ? 0.36f : 0.33f);
    const juce::Point<float> c (b.getCentreX(), b.getCentreY() + s * 0.05f);

    // Drehung + kleiner Hüpfer beim Würfeln
    const float t = spin;
    const float hop = std::sin (t * juce::MathConstants<float>::pi) * s * 0.5f;
    juce::Graphics::ScopedSaveState sss (g);
    g.addTransform (juce::AffineTransform::rotation ((1.0f - (1.0f - t) * (1.0f - t)) * juce::MathConstants<float>::twoPi * 0.75f * (t > 0.0f ? 1.0f : 0.0f), c.x, c.y)
                        .translated (0.0f, -hop));

    const float k = 0.866f;
    const juce::Point<float> top (c.x, c.y - s), right (c.x + s * k, c.y - s * 0.5f), mid = c, left (c.x - s * k, c.y - s * 0.5f);
    const juce::Point<float> bl (c.x - s * k, c.y + s * 0.5f), bot (c.x, c.y + s), br (c.x + s * k, c.y + s * 0.5f);

    auto face = [&g] (juce::Point<float> a, juce::Point<float> b2, juce::Point<float> c2, juce::Point<float> d, juce::Colour col)
    {
        juce::Path p;
        p.startNewSubPath (a); p.lineTo (b2); p.lineTo (c2); p.lineTo (d); p.closeSubPath();
        g.setColour (col);
        g.fillPath (p);
        g.setColour (col.darker (0.6f).withAlpha (0.6f));
        g.strokePath (p, juce::PathStrokeType (0.8f));
    };

    const auto base = locked ? look.track : look.liquidAt (hue);
    face (top, right, mid, left, base.brighter (0.25f));      // Oberseite: Licht
    face (left, mid, bot, bl, base.darker (0.35f));            // linke Seite
    face (mid, right, br, bot, base.darker (0.75f));           // rechte Seite: Schatten

    // Augen: Oberseite 1 (als Tropfen), links 2, rechts 3 – bilinear auf die Flächen gelegt
    auto onFace = [] (juce::Point<float> a, juce::Point<float> b2, juce::Point<float> d, float u, float v)
    { return a + (b2 - a) * u + (d - a) * v; };
    const float pr = s * 0.11f;
    const auto pip = locked ? look.dim : look.bg;
    drop::fill (g, onFace (left, top, mid, 0.5f, 0.5f).translated (0.0f, pr * 0.3f), pr * 1.1f, pr * 2.4f, 0.0f, pip, 0.0f);
    g.setColour (pip.withAlpha (0.85f));
    for (auto uv : { std::pair<float, float> { 0.3f, 0.3f }, { 0.7f, 0.7f } })
    {
        const auto q = onFace (left, mid, bl, uv.first, uv.second);
        g.fillEllipse (q.x - pr * 0.8f, q.y - pr, pr * 1.6f, pr * 2.0f);
    }
    for (auto uv : { std::pair<float, float> { 0.25f, 0.25f }, { 0.5f, 0.5f }, { 0.75f, 0.75f } })
    {
        const auto q = onFace (mid, right, bot, uv.first, uv.second);
        g.fillEllipse (q.x - pr * 0.8f, q.y - pr, pr * 1.6f, pr * 2.0f);
    }

    if (locked)
    {
        // kleines Schloss unten rechts
        const float lx = b.getRight() - 9.0f, ly = b.getBottom() - 9.0f;
        g.setColour (look.ink);
        g.fillRoundedRectangle (lx - 4.0f, ly - 2.0f, 8.0f, 6.0f, 1.0f);
        juce::Path arc;
        arc.addCentredArc (lx, ly - 2.0f, 2.6f, 3.0f, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
        g.strokePath (arc, juce::PathStrokeType (1.3f));
    }
}

// ============================================================================
// Ziehen-Chip
// ============================================================================

void DragChip::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (0.5f);
    const auto p = DroolLook::dropRect (b);
    if (files.isEmpty())
    {
        g.setColour (look.dim.withAlpha (0.6f));
        g.strokePath (p, juce::PathStrokeType (1.0f));
        g.setColour (look.dim);
        g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 11.0f, juce::Font::plain)));
        g.drawText ("noch kein Export", b, juce::Justification::centred);
        return;
    }
    g.setGradientFill (juce::ColourGradient (look.liquidAt (0.0f), b.getTopLeft(), look.liquidAt (1.0f), b.getTopRight(), false));
    g.fillPath (p);
    if (glow > 0.01f)
    {
        g.setColour (juce::Colours::white.withAlpha (0.5f * glow));
        g.fillPath (p);
    }
    drop::fill (g, { b.getX() + 12.0f, b.getCentreY() + 2.0f }, 4.0f, 8.0f, juce::MathConstants<float>::pi, look.bg, 0.0f);
    g.setColour (look.bg);
    g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 11.0f, juce::Font::bold)));
    const auto txt = files.size() == 1 ? juce::String::fromUTF8 ("ZIEHEN \xc2\xb7 WAV") : juce::String::fromUTF8 ("ZIEHEN \xc2\xb7 ") + juce::String (files.size()) + " WAVS";
    g.drawText (txt, b.withTrimmedLeft (22), juce::Justification::centred);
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

    globalDice.hue = 0.5f;
    globalDice.setTooltip (juce::String::fromUTF8 ("Alles würfeln (gesperrte Spuren bleiben)  ·  Stärke über CHAOS"));
    globalDice.onClick = [this] { proc.randomiseAll(); };
    globalDice.onMenu = [this] { proc.randomiseAll(); };
    addAndMakeVisible (globalDice);
    undoButton.setTooltip (juce::String::fromUTF8 ("Letzten Wurf zurücknehmen (Cmd+Z) – bis zu 30 Schritte"));
    undoButton.onClick = [this] { proc.undo(); };
    addAndMakeVisible (undoButton);
    setWantsKeyboardFocus (true);
    playAtt = std::make_unique<ButtonAtt> (proc.apvts, "play", play);
    addAndMakeVisible (reseed);
    reseed.onClick = [this] { proc.randomiseSeed(); };

    kBpm     = &makeKnob ("bpm", "BPM");
    kSeed    = &makeKnob ("seed", "SEED");
    kDensity = &makeKnob ("density", "DENSITY");
    kRange   = &makeKnob ("range", "RANGE");
    kMaster  = &makeKnob ("master", "MASTER");
    kChaos   = &makeKnob ("chaos", "CHAOS");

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

        r.dice = std::make_unique<DiceButton> (look);
        r.dice->hue = (float) v / 7.0f;
        r.dice->setTooltip (juce::String::fromUTF8 ("Würfeln: Pattern + Sound dieser Spur  ·  Rechtsklick: nur Pattern / nur Sound / Tabelle / sperren"));
        r.dice->onClick = [this, v] { proc.randomiseVoice (v, DroolProcessor::RandAll); };
        r.dice->onMenu = [this, v] { showDiceMenu (v); };
        addAndMakeVisible (*r.dice);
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

    // --- Tabellen-Lanes --------------------------------------------------------------
    static const char* laneNames[] { "DROPS", "CHANCE", "PITCH", "START", "PAN", "LEVEL", "REV" };
    for (int i = 0; i < (int) laneButtons.size(); ++i)
    {
        auto& b = laneButtons[(size_t) i];
        b.setButtonText (laneNames[i]);
        b.setRadioGroupId (4711);
        b.setClickingTogglesState (true);
        b.setTooltip (i == 0 ? "Saiten mit Tropfen" : "Zufallstabelle zeichnen: auf die Saiten malen");
        b.onClick = [this, i] { if (laneButtons[(size_t) i].getToggleState()) showLane (i - 1); };
        addAndMakeVisible (b);
    }
    laneButtons[0].setToggleState (true, juce::dontSendNotification);
    for (int v = 0; v < DroolProcessor::kNumVoices; ++v)
    {
        laneEditors[(size_t) v].onDraw = [this, v] (juce::Point<float> pt) { drawLane (v, pt); };
        addChildComponent (laneEditors[(size_t) v]);
    }

    // --- Seiten unten -------------------------------------------------------------------
    static const char* pageNames[] { "SEQ \xc2\xb7 FFT \xc2\xb7 DELAY", "LOOP \xc2\xb7 FILES \xc2\xb7 FX BUS" };
    for (int i = 0; i < 2; ++i)
    {
        auto& b = pageButtons[(size_t) i];
        b.setButtonText (juce::String::fromUTF8 (pageNames[i]));
        b.setRadioGroupId (4712);
        b.setClickingTogglesState (true);
        b.onClick = [this, i] { if (pageButtons[(size_t) i].getToggleState()) showPage (i); };
        addAndMakeVisible (b);
    }
    pageButtons[0].setToggleState (true, juce::dontSendNotification);

    page0 = { gridA.get(), gridB.get(), &seqTarget[0], &seqTarget[1], &freeze[0], &freeze[1], &fftMode };
    for (auto* k : { seqLen[0], seqLen[1], kFftThresh, kFftJitter, kFftMix, kDlyTime, kDlyFb, kDlyTone, kDlySeq, kDlyMix })
    {
        page0.push_back (&k->slider);
        page0.push_back (&k->label);
    }

    // --- Looper -----------------------------------------------------------------------
    for (int i = 0; i < 2; ++i)
    {
        auto& L = loopUI[(size_t) i];
        const juce::String pre = i == 0 ? "lpA_" : "lpB_";
        L.src.addItem ("MIX", 1);
        for (int v = 0; v < DroolProcessor::kNumVoices; ++v) L.src.addItem ("M" + juce::String (v + 1), v + 2);
        L.bars.addItemList ({ "1 BAR", "2 BARS", "4 BARS", "8 BARS" }, 1);
        L.speed.addItemList ({ "x1/2", "x1", "x2" }, 1);
        L.src.setTooltip ("Quelle: MIX (alle Module + Files) oder ein einzelnes Modul");
        L.srcAtt   = std::make_unique<ComboAtt> (proc.apvts, pre + "src", L.src);
        L.barsAtt  = std::make_unique<ComboAtt> (proc.apvts, pre + "bars", L.bars);
        L.speedAtt = std::make_unique<ComboAtt> (proc.apvts, pre + "speed", L.speed);
        L.dub.setClickingTogglesState (true);
        L.rev.setClickingTogglesState (true);
        L.dubAtt = std::make_unique<ButtonAtt> (proc.apvts, pre + "dub", L.dub);
        L.revAtt = std::make_unique<ButtonAtt> (proc.apvts, pre + "rev", L.rev);
        L.rec.setTooltip (juce::String::fromUTF8 ("Aufnahme startet auf der nächsten 1 und läuft exakt die gewählten Takte"));
        L.rec.onClick = [this, i] { proc.looperRecord (i); };
        L.clear.onClick = [this, i] { proc.looperClear (i); };
        L.level = &makeKnob (pre + "level", "LEVEL");
        for (auto* c : std::initializer_list<juce::Component*> { &L.rec, &L.dub, &L.rev, &L.clear, &L.src, &L.bars, &L.speed })
        {
            addAndMakeVisible (c);
            page1.push_back (c);
        }
        page1.push_back (&L.level->slider);
        page1.push_back (&L.level->label);
    }

    // --- File-Player --------------------------------------------------------------------
    for (int i = 0; i < 2; ++i)
    {
        auto& F = fileUI[(size_t) i];
        const juce::String pre = i == 0 ? "fpA_" : "fpB_";
        F.load.setTooltip ("Datei laden (oder auf den Player ziehen)");
        F.load.onClick = [this, i] { chooseFile (i); };
        F.on.setClickingTogglesState (true);
        F.onAtt = std::make_unique<ButtonAtt> (proc.apvts, pre + "on", F.on);
        F.mode.addItemList ({ "FREE", "BAR" }, 1);
        F.mode.setTooltip (juce::String::fromUTF8 ("FREE: läuft durch  |  BAR: springt auf jeder 1 an den Bereichsanfang"));
        F.modeAtt = std::make_unique<ComboAtt> (proc.apvts, pre + "mode", F.mode);
        F.knobs = { &makeKnob (pre + "start", "START"), &makeKnob (pre + "len", "LEN"),
                    &makeKnob (pre + "pitch", "PITCH"), &makeKnob (pre + "level", "LEVEL") };
        for (auto* c : std::initializer_list<juce::Component*> { &F.load, &F.on, &F.mode })
        {
            addAndMakeVisible (c);
            page1.push_back (c);
        }
        for (auto* k : F.knobs) { page1.push_back (&k->slider); page1.push_back (&k->label); }
    }

    // --- FX-Bus --------------------------------------------------------------------------
    for (int sIdx = 0; sIdx < DroolProcessor::kNumFxSlots; ++sIdx)
    {
        auto& X = fxUI[(size_t) sIdx];
        X.slot.onClick = [this, sIdx] { showFxMenu (sIdx); };
        X.edit.onClick = [this, sIdx]
        {
            auto& ui = fxUI[(size_t) sIdx];
            if (ui.window != nullptr) { ui.window.reset(); return; }
            if (auto* inst = proc.getFxInstance (sIdx))
                ui.window = std::make_unique<PluginWindow> (*inst, [sp = juce::Component::SafePointer<DroolEditor> (this), sIdx]
                {
                    juce::MessageManager::callAsync ([sp, sIdx] { if (sp != nullptr) sp->fxUI[(size_t) sIdx].window.reset(); });
                });
        };
        X.byp.setClickingTogglesState (true);
        X.byp.onClick = [this, sIdx] { proc.setFxBypass (sIdx, fxUI[(size_t) sIdx].byp.getToggleState()); };
        for (auto* c : std::initializer_list<juce::Component*> { &X.slot, &X.edit, &X.byp })
        {
            addAndMakeVisible (c);
            page1.push_back (c);
        }
    }
    scanButton.onClick = [this] { openScanner(); };
    addAndMakeVisible (scanButton);
    page1.push_back (&scanButton);
    proc.onFxChanged = [sp = juce::Component::SafePointer<DroolEditor> (this)] { if (sp != nullptr) sp->refreshFxUI(); };
    refreshFxUI();

    // --- Recording & Export -----------------------------------------------------------
    recButton.setTooltip (juce::String::fromUTF8 ("Master-Aufnahme: nimmt frei auf, was rauskommt (24-Bit-WAV in ~/Music/DR00L STR1NG/Recordings)"));
    recButton.onClick = [this]
    {
        if (proc.isMasterRecording()) proc.stopMasterRecording();
        else proc.startMasterRecording();
    };
    expButton.setTooltip (juce::String::fromUTF8 ("Loop-Export: startet auf der nächsten 1, nimmt exakt die gewählten Takte auf, "
                                                  "faltet Delay-/Release-Fahnen nahtlos ein und schreibt Tempo + Loop-Punkte in die WAV"));
    expButton.onClick = [this] { proc.armLoopExport(); };
    expBars.addItemList ({ "1 BAR", "2 BARS", "4 BARS", "8 BARS", "16 BARS" }, 1);
    expBarsAtt = std::make_unique<ComboAtt> (proc.apvts, "exp_bars", expBars);
    for (auto* b : { &expStems, &expSeamless, &expNorm }) b->setClickingTogglesState (true);
    expStems.setTooltip (juce::String::fromUTF8 ("Zusätzlich jede Spur einzeln: M1–M8 (trocken), FILES, LOOPERS"));
    expSeamless.setTooltip (juce::String::fromUTF8 ("Nahtloser Loop: die Fahne hinter dem Loop-Ende wird auf den Anfang gefaltet"));
    expNorm.setTooltip (juce::String::fromUTF8 ("Auf -1 dBFS normalisieren (gleicher Gain für alle Stems)"));
    expStemsAtt    = std::make_unique<ButtonAtt> (proc.apvts, "exp_stems", expStems);
    expSeamlessAtt = std::make_unique<ButtonAtt> (proc.apvts, "exp_seamless", expSeamless);
    expNormAtt     = std::make_unique<ButtonAtt> (proc.apvts, "exp_norm", expNorm);
    chip.setTooltip (juce::String::fromUTF8 ("Ziehen: Datei(en) direkt in die DAW  ·  Klick: im Finder zeigen"));
    for (auto* c : std::initializer_list<juce::Component*> { &recButton, &expButton, &expBars, &expStems, &expSeamless, &expNorm, &chip })
        addAndMakeVisible (c);
    lastExportGen = proc.exportGeneration.load();
    chip.files = proc.lastExportFiles;

    // Drip-Kante unter dem Header: feste Positionen, lebendige Längen
    juce::Random rng (2537);
    for (int i = 0; i < 17; ++i)
        drips.push_back ({ 30.0f + (float) i * 75.0f + rng.nextFloat() * 30.0f, 8.0f + rng.nextFloat() * 14.0f,
                           5.0f + rng.nextFloat() * 5.0f, rng.nextFloat() * 6.28f, 0.4f + rng.nextFloat() * 0.8f,
                           2.0f + rng.nextFloat() * 8.0f });
    bandsSmoothed.fill (-100.0f);

    setSize (1280, 880);
    applyTheme();
    refreshPatterns();
    showPage (0);
    lastTime = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (50);
}

DroolEditor::~DroolEditor()
{
    stopTimer();
    proc.onFxChanged = nullptr;
    for (auto& X : fxUI) X.window.reset();
    scanWindow.reset();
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
    for (auto& L : loopUI) L.rec.setColour (juce::TextButton::buttonOnColourId, look.alert);
    for (auto& X : fxUI) X.byp.setColour (juce::TextButton::buttonOnColourId, look.alert);
    scanButton.setColour (juce::TextButton::textColourOffId, look.accent2);
    recButton.setColour (juce::TextButton::buttonOnColourId, look.alert);
    expButton.setColour (juce::TextButton::buttonOnColourId, look.accent2);
    chip.repaint();
    scanButton.setColour (juce::TextButton::buttonColourId, look.bg);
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
    if (page == 1 && panels[2].contains (x, y) && ! files.isEmpty())
    {
        proc.loadFile (y < panels[2].getCentreY() ? 0 : 1, juce::File (files[0]));
        return;
    }

    int target = 0;
    for (int v = 0; v < DroolProcessor::kNumVoices; ++v)
        if (rows[(size_t) v].bounds.contains (x, y)) target = v;

    for (const auto& f : files)
    {
        if (target >= DroolProcessor::kNumVoices) break;
        if (proc.loadSample (target, juce::File (f))) ++target;
    }
}

// --- Würfel ---------------------------------------------------------------------

void DroolEditor::showDiceMenu (int v)
{
    static const char* laneNames[] { "CHANCE", "PITCH", "START", "PAN", "LEVEL", "REV" };
    juce::PopupMenu m;
    m.addItem (1, "Pattern + Sound");
    m.addItem (2, "Nur Pattern (Tabelle, Loop, Dichte)");
    m.addItem (3, "Nur Sound (Rate, Pitch, Range, Decay, Level)");
    if (lane >= 0) m.addItem (4, juce::String ("Nur Tabelle ") + laneNames[lane]);
    m.addSeparator();
    m.addItem (5, juce::String::fromUTF8 ("Spur sperren (globaler Würfel lässt sie in Ruhe)"), true, proc.isVoiceLocked (v));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (rows[(size_t) v].dice.get()),
                     [sp = juce::Component::SafePointer<DroolEditor> (this), v] (int r)
                     {
                         if (sp == nullptr || r == 0) return;
                         auto& p = sp->proc;
                         if (r == 1) p.randomiseVoice (v, DroolProcessor::RandAll);
                         if (r == 2) p.randomiseVoice (v, DroolProcessor::RandPattern);
                         if (r == 3) p.randomiseVoice (v, DroolProcessor::RandSound);
                         if (r == 4 && sp->lane >= 0) p.randomiseLane (v, sp->lane);
                         if (r == 5)
                         {
                             p.setVoiceLocked (v, ! p.isVoiceLocked (v));
                             sp->rows[(size_t) v].dice->locked = p.isVoiceLocked (v);
                             sp->rows[(size_t) v].dice->repaint();
                         }
                     });
}

bool DroolEditor::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0)) { proc.undo(); return true; }
    if (k == juce::KeyPress ('r', juce::ModifierKeys::commandModifier, 0)) { proc.randomiseAll(); return true; }
    return false;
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
    const int seed = proc.tablesSeed.load();
    if (seed != tableSeed)
    {
        if (tableSeed != -1) seedChangeTime = clockSec;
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
            const auto st = proc.tables[(size_t) v].step (i);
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

    for (int i = 0; i < 2; ++i)
    {
        static const char* recText[] { "REC", "ARMED", "REC \xe2\x97\x8f", "RE-REC" };
        const int st = juce::jlimit (0, 3, proc.looperState (i));
        loopUI[(size_t) i].rec.setButtonText (juce::String::fromUTF8 (recText[st]));
        loopUI[(size_t) i].rec.setToggleState (st == 1 || st == 2, juce::dontSendNotification);
    }
    // Würfel: Wurf erkennen -> Würfel dreht sich, Tropfen der Spur poppen neu auf
    {
        const int gg = proc.randomGeneration.load();
        if (gg != lastGlobalRandomGen)
        {
            lastGlobalRandomGen = gg;
            seedChangeTime = clockSec;
            globalDice.spin = 1.0f;
        }
        globalDice.spin = juce::jmax (0.0f, globalDice.spin - dt * 2.2f);
        globalDice.repaint();
        undoButton.setEnabled (proc.canUndo());

        for (int v = 0; v < DroolProcessor::kNumVoices; ++v)
        {
            auto& r = rows[(size_t) v];
            const int g = proc.voiceRandomGen[(size_t) v].load();
            if (g != r.lastRandomGen)
            {
                r.lastRandomGen = g;
                r.dice->spin = 1.0f;
                r.popStart = clockSec + (float) v * 0.05f; // sofort, unabhängig von der Zeilen-Staffelung
            }
            if (r.dice->spin > 0.0f) { r.dice->spin = juce::jmax (0.0f, r.dice->spin - dt * 2.5f); r.dice->repaint(); }
            if (r.dice->locked != proc.isVoiceLocked (v)) { r.dice->locked = proc.isVoiceLocked (v); r.dice->repaint(); }
        }
    }

    // Recording & Export
    {
        const bool rec = proc.isMasterRecording();
        recButton.setToggleState (rec, juce::dontSendNotification);
        if (rec)
        {
            const int secs = (int) proc.masterRecSeconds();
            recButton.setButtonText (juce::String::fromUTF8 ("\xe2\x97\x8f ") + juce::String::formatted ("%02d:%02d", secs / 60, secs % 60));
        }
        else
            recButton.setButtonText (juce::String::fromUTF8 ("\xe2\x97\x8f REC"));

        const int es = proc.exportState();
        juce::String et = "EXPORT LOOP";
        if (es == DroolProcessor::ExpArmed)          et = std::fmod (clockSec, 0.6f) < 0.3f ? "WARTE AUF 1" : "";
        else if (es == DroolProcessor::ExpCapturing) et = juce::String::fromUTF8 ("\xe2\x97\x8f ") + juce::String (juce::roundToInt (proc.exportProgress() * 100.0f)) + " %";
        else if (es >= DroolProcessor::ExpDone)      et = "SCHREIBE ...";
        expButton.setButtonText (et);
        expButton.setToggleState (es == DroolProcessor::ExpArmed || es == DroolProcessor::ExpCapturing, juce::dontSendNotification);

        const int gen = proc.exportGeneration.load();
        if (gen != lastExportGen)
        {
            lastExportGen = gen;
            chip.files = proc.lastExportFiles;
            chip.glow = 1.0f;
        }
        chip.glow *= std::exp (-dt * 3.0f);
        chip.setTooltip (proc.exportMessage.isNotEmpty() ? proc.exportMessage
                                                         : juce::String::fromUTF8 ("Ziehen: Datei(en) direkt in die DAW  ·  Klick: im Finder zeigen"));
        if (chip.glow > 0.01f) chip.repaint();
        repaint (tabStrip);
    }

    peakTimer += dt;
    if (page == 1 && peakTimer > 0.15f)
    {
        peakTimer = 0.0f;
        for (int i = 0; i < 2; ++i) proc.looperOverview (i, loopUI[(size_t) i].peaks, 120);
    }

    if (! knobDrips.empty())
        repaint();
    else
    {
        repaint (dripArea.getUnion (voicesArea));
        if (page == 0) { repaint (panels[2]); repaint (panels[3]); }
        else for (auto& pr : panels) repaint (pr);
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

    // Tab-Leiste: Aufnahmezeit-Hinweis, Export-Label, Fortschritt als Flüssigkeitslinie
    g.setFont (mono (11.0f, true));
    g.setColour (look.dim);
    g.drawText ("LOOP EXPORT", expLabelArea, juce::Justification::centredRight);
    if (proc.exportState() == DroolProcessor::ExpCapturing)
    {
        const auto eb = expButton.getBounds().toFloat();
        const float w = eb.getWidth() * proc.exportProgress();
        g.setGradientFill (juce::ColourGradient (look.liquidAt (0.0f), eb.getX(), 0.0f, look.liquidAt (1.0f), eb.getRight(), 0.0f, false));
        g.fillRoundedRectangle (eb.getX(), eb.getBottom() + 2.0f, w, 2.0f, 1.0f);
    }
    if (proc.exportMessage.isNotEmpty())
    {
        g.setFont (mono (10.0f));
        g.setColour (look.dim);
        g.drawText (proc.exportMessage, recTimeArea, juce::Justification::centredLeft, true);
    }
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

    g.setFont (mono (10.0f));
    g.setColour (look.dim.withAlpha (0.8f));
    g.drawText ("AFTER TWERK 2004", juce::Rectangle<float> (x0 + 110.0f, base + 8.0f, 160.0f, 12.0f), juce::Justification::centredLeft);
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
    g.drawText ("TABLE", r0.stringArea.getX(), hy, 50, 16, juce::Justification::centredLeft);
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
        if (lane >= 0) { paintLanes (g, v, x0, sp); continue; }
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
            const float popBase = juce::jmax (seedChangeTime, r.popStart);
            const float pt = juce::jlimit (0.0f, 1.0f, (clockSec - popBase - (float) v * 0.05f - (float) i * 0.008f) / 0.3f);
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
    static const char* titles0[] { "SEQ A \xc2\xb7 64 DROPS", "SEQ B \xc2\xb7 64 DROPS", "FFT \xc2\xb7 STALAKTIT", "SEQ DELAY \xc2\xb7 RIPPLE" };
    static const char* titles1[] { "LOOPER A", "LOOPER B", "FILE PLAYER A / B", "FX BUS \xc2\xb7 VST3 / AU" };
    const auto& titles = page == 0 ? titles0 : titles1;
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
    if (page == 0)
    {
        paintFFT (g, fftView);
        paintDelay (g, dlyView);
    }
    else
        paintPage2 (g);
}

// --- Lanes -----------------------------------------------------------------------------

void DroolEditor::showLane (int l)
{
    lane = juce::jlimit (-1, DroolProcessor::kNumLanes - 1, l);
    laneButtons[(size_t) (lane + 1)].setToggleState (true, juce::dontSendNotification);
    for (auto& le : laneEditors) le.setVisible (lane >= 0);
    repaint (voicesArea);
}

void DroolEditor::drawLane (int v, juce::Point<float> local)
{
    if (lane < 0) return;
    auto& r = rows[(size_t) v];
    const float sp = stepSpacing();
    const int step = juce::jlimit (0, r.loopLen - 1, juce::roundToInt ((local.x - 10.0f) / sp));
    const float top = 6.0f, bottom = (float) r.stringArea.getHeight() - 6.0f;
    const float n = juce::jlimit (0.0f, 1.0f, (bottom - local.y) / (bottom - top));
    proc.setLane (v, lane, step, DroolProcessor::laneIsBipolar (lane) ? n * 2.0f - 1.0f : n);
    repaint (r.bounds);
}

void DroolEditor::paintLanes (juce::Graphics& g, int v, float x0, float sp)
{
    const auto& r = rows[(size_t) v];
    const auto a = r.stringArea.toFloat();
    const float top = a.getY() + 6.0f, bottom = a.getBottom() - 6.0f;
    const bool bip = DroolProcessor::laneIsBipolar (lane);
    const float base = bip ? (top + bottom) * 0.5f : bottom;
    const float rr = juce::jlimit (2.5f, 5.0f, sp * 0.28f);
    const int cur = proc.voiceStep[(size_t) v].load();

    g.setColour (look.track);
    g.drawLine (x0 - 4.0f, base, x0 + (float) (r.loopLen - 1) * sp + 4.0f, base, 1.0f);

    for (int i = 0; i < r.loopLen; ++i)
    {
        const float val = proc.getLane (v, lane, i);
        const float n = bip ? (val + 1.0f) * 0.5f : val;
        const float x = x0 + (float) i * sp;
        const float y = bottom - n * (bottom - top);
        g.setColour (look.dim.withAlpha (0.55f));
        g.drawLine (x, base, x, y, 1.2f);
        drop::fill (g, { x, y }, rr, rr * 2.1f, 0.0f, look.liquidAt (n), 0.4f);
        if (i == cur)
        {
            g.setColour (look.accent2);
            g.drawEllipse (x - rr - 2.0f, y - rr - 2.0f, 2.0f * rr + 4.0f, 2.0f * rr + 4.0f, 1.3f);
        }
    }
}

// --- Seite 2: Looper, Files, FX-Bus ---------------------------------------------------------

void DroolEditor::showPage (int p)
{
    page = juce::jlimit (0, 1, p);
    pageButtons[(size_t) page].setToggleState (true, juce::dontSendNotification);
    for (auto* c : page0) c->setVisible (page == 0);
    for (auto* c : page1) c->setVisible (page == 1);
    if (page == 1)
        for (int i = 0; i < 2; ++i) proc.looperOverview (i, loopUI[(size_t) i].peaks, 120);
    repaint();
}

void DroolEditor::chooseFile (int player)
{
    chooser = std::make_unique<juce::FileChooser> (juce::String::fromUTF8 ("Datei für Player ") + (player == 0 ? "A" : "B"),
                                                   juce::File(), proc.formatManager.getWildcardForAllFormats());
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this, player] (const juce::FileChooser& fc)
                          {
                              if (fc.getResult().existsAsFile()) proc.loadFile (player, fc.getResult());
                          });
}

void DroolEditor::refreshFxUI()
{
    for (int sIdx = 0; sIdx < DroolProcessor::kNumFxSlots; ++sIdx)
    {
        auto& X = fxUI[(size_t) sIdx];
        const auto name = proc.getFxName (sIdx);
        X.slot.setButtonText (name.isEmpty() ? "+ PLUGIN" : name);
        X.edit.setEnabled (name.isNotEmpty());
        X.byp.setEnabled (name.isNotEmpty());
        X.byp.setToggleState (proc.getFxBypass (sIdx), juce::dontSendNotification);
        if (name.isEmpty()) X.window.reset();
    }
    repaint (panels[3]);
}

void DroolEditor::openScanner()
{
    if (scanWindow != nullptr) { scanWindow->toFront (true); return; }
    scanWindow = std::make_unique<ScanWindow> (proc, [sp = juce::Component::SafePointer<DroolEditor> (this)]
    {
        juce::MessageManager::callAsync ([sp] { if (sp != nullptr) sp->scanWindow.reset(); });
    });
}

void DroolEditor::showFxMenu (int slot)
{
    juce::Array<juce::PluginDescription> fxTypes;
    for (const auto& t : proc.knownPlugins.getTypes())
        if (! t.isInstrument) fxTypes.add (t);

    juce::PopupMenu m;
    if (fxTypes.isEmpty())
        m.addItem (2, juce::String::fromUTF8 ("Noch keine Plugins bekannt – jetzt scannen …"));
    else
        juce::KnownPluginList::addToMenu (m, fxTypes, juce::KnownPluginList::sortByManufacturer);
    m.addSeparator();
    m.addItem (2, juce::String::fromUTF8 ("Plugins scannen …"));
    if (proc.getFxInstance (slot) != nullptr) m.addItem (1, "Slot leeren");

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&fxUI[(size_t) slot].slot),
                     [sp = juce::Component::SafePointer<DroolEditor> (this), slot, fxTypes] (int result)
                     {
                         if (sp == nullptr || result == 0) return;
                         if (result == 1) { sp->fxUI[(size_t) slot].window.reset(); sp->proc.removeFx (slot); return; }
                         if (result == 2) { sp->openScanner(); return; }
                         const int idx = juce::KnownPluginList::getIndexChosenByMenu (fxTypes, result);
                         if (idx >= 0)
                         {
                             sp->fxUI[(size_t) slot].window.reset();
                             sp->proc.loadFx (slot, fxTypes[idx]);
                         }
                     });
}

void DroolEditor::paintPage2 (juce::Graphics& g)
{
    // Looper: Wellenform des Loops, Abspielkopf als Tropfen
    for (int i = 0; i < 2; ++i)
    {
        const auto& L = loopUI[(size_t) i];
        const auto v = L.view;
        g.setColour (look.bg.withAlpha (0.7f));
        g.fillRoundedRectangle (v, 6.0f);

        const int st = proc.looperState (i);
        const float ph = proc.looperPhase (i);
        const float cy = v.getCentreY();
        const int n = (int) L.peaks.size();
        float sum = 0.0f;
        for (auto pk : L.peaks) sum += pk;

        if (n > 0 && sum > 0.0f)
        {
            const float bw = v.getWidth() / (float) n;
            for (int b = 0; b < n; ++b)
            {
                const float h = juce::jmin (1.0f, L.peaks[(size_t) b] * 1.6f) * v.getHeight() * 0.42f;
                g.setColour (look.liquidAt ((float) b / (float) n).withAlpha (st == drool::Looper::Playing ? 0.9f : 0.5f));
                g.fillRect (v.getX() + (float) b * bw + 0.5f, cy - h, juce::jmax (1.0f, bw - 1.0f), juce::jmax (1.0f, 2.0f * h));
            }
        }

        g.setFont (mono (11.0f));
        if (st == 0 && sum <= 0.0f)
        {
            g.setColour (look.dim);
            g.drawText (juce::String::fromUTF8 ("REC \xe2\x86\x92 startet auf der n\xc3\xa4" "chsten 1"), v.toNearestInt(), juce::Justification::centred);
        }
        else if (st == 1)
        {
            g.setColour (look.accent2.withAlpha (0.5f + 0.5f * std::sin (clockSec * 9.0f)));
            g.drawText ("WARTET AUF DIE 1", v.toNearestInt(), juce::Justification::centred);
        }

        if (st >= 2)
        {
            const float x = v.getX() + ph * v.getWidth();
            g.setColour (st == 2 ? look.alert : look.ink);
            g.drawLine (x, v.getY() + 12.0f, x, v.getBottom() - 4.0f, 1.3f);
            drop::fill (g, { x, v.getY() + 8.0f }, 3.5f, 7.5f, pi, st == 2 ? look.alert : look.accent2, 0.4f);
        }
    }

    // File-Player: Wellenform, gewählter Bereich, Abspielposition
    for (int i = 0; i < 2; ++i)
    {
        const auto& F = fileUI[(size_t) i];
        const auto v = F.view;
        g.setColour (look.bg.withAlpha (0.7f));
        g.fillRoundedRectangle (v, 5.0f);

        const auto nm = proc.getFileName (i);
        g.setFont (mono (11.0f));
        g.setColour (nm.isEmpty() ? look.dim : look.ink);
        g.drawText ((i == 0 ? "A  " : "B  ") + (nm.isEmpty() ? juce::String::fromUTF8 ("\xe2\x80\x94 Datei laden \xe2\x80\x94") : nm),
                    F.nameArea, juce::Justification::centredLeft, true);

        const auto& pk = proc.getFilePeaks (i);
        if (pk.empty()) continue;
        const float start = proc.apvts.getRawParameterValue (i == 0 ? "fpA_start" : "fpB_start")->load();
        const float len = proc.apvts.getRawParameterValue (i == 0 ? "fpA_len" : "fpB_len")->load();
        const float r0 = start, r1 = start + len * (1.0f - start);
        const int n = (int) pk.size();
        const float bw = v.getWidth() / (float) n, cy = v.getCentreY();
        for (int b = 0; b < n; ++b)
        {
            const float t = (float) b / (float) n;
            const bool in = t >= r0 && t <= r1;
            const float h = juce::jmin (1.0f, pk[(size_t) b] * 1.3f) * v.getHeight() * 0.45f;
            g.setColour (in ? look.liquidAt (t) : look.track);
            g.fillRect (v.getX() + (float) b * bw, cy - h, juce::jmax (1.0f, bw), juce::jmax (1.0f, 2.0f * h));
        }
        const float pos = proc.filePos (i);
        if (pos >= 0.0f)
        {
            const float x = v.getX() + pos * v.getWidth();
            g.setColour (look.ink);
            g.drawLine (x, v.getY(), x, v.getBottom(), 1.2f);
        }
    }

    // FX-Bus: Slot-Nummern als Tropfen, Kette von oben nach unten, Fehlermeldung
    for (int sIdx = 0; sIdx < DroolProcessor::kNumFxSlots; ++sIdx)
    {
        const auto b = fxUI[(size_t) sIdx].slot.getBounds().toFloat();
        const bool used = proc.getFxInstance (sIdx) != nullptr;
        const bool byp = proc.getFxBypass (sIdx);
        const juce::Point<float> c (b.getX() - 12.0f, b.getCentreY() + 2.0f);
        drop::fill (g, c, 6.0f, 12.0f, 0.0f, used ? (byp ? look.track : look.liquidAt ((float) sIdx / 3.0f)) : look.track, used ? 0.4f : 0.0f);
        g.setColour (look.bg);
        g.setFont (mono (10.0f, true));
        g.drawText (juce::String (sIdx + 1), juce::Rectangle<float> (12.0f, 10.0f).withCentre (c.translated (0.0f, 0.5f)), juce::Justification::centred);
    }
    if (proc.lastFxError.isNotEmpty())
    {
        g.setColour (look.alert);
        g.setFont (mono (10.0f));
        g.drawText (proc.lastFxError, scanButton.getBounds().translated (0, -18).withHeight (16), juce::Justification::centredLeft, true);
    }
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
    tabStrip = area.removeFromTop (30);
    {
        auto t = tabStrip.reduced (16, 4).withTrimmedTop (4);
        pageButtons[0].setBounds (t.removeFromLeft (150));
        t.removeFromLeft (6);
        pageButtons[1].setBounds (t.removeFromLeft (178));
        t.removeFromLeft (12);
        recButton.setBounds (t.removeFromLeft (82));
        t.removeFromLeft (8);
        chip.setBounds (t.removeFromRight (150));
        t.removeFromRight (6);
        expButton.setBounds (t.removeFromRight (112));
        t.removeFromRight (5);
        expNorm.setBounds (t.removeFromRight (52));
        t.removeFromRight (5);
        expSeamless.setBounds (t.removeFromRight (84));
        t.removeFromRight (5);
        expStems.setBounds (t.removeFromRight (62));
        t.removeFromRight (5);
        expBars.setBounds (t.removeFromRight (84));
        t.removeFromRight (6);
        expLabelArea = t.removeFromRight (84);
        recTimeArea = t;
    }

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
    h.removeFromRight (18);
    undoButton.setBounds (h.removeFromRight (60).withSizeKeepingCentre (60, 28));
    h.removeFromRight (4);
    headerKnob (kChaos, 64);
    globalDice.setBounds (h.removeFromRight (60).withSizeKeepingCentre (60, 64));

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
        row.removeFromLeft (6);
        r.dice->setBounds (row.removeFromLeft (40).withSizeKeepingCentre (40, 40));
    }
    for (int v = 0; v < DroolProcessor::kNumVoices; ++v)
        laneEditors[(size_t) v].setBounds (rows[(size_t) v].stringArea);
    {
        auto lb = juce::Rectangle<int> (rows[0].stringArea.getX() + 46, voicesArea.getY() + 1, rows[0].stringArea.getWidth() - 46, 17);
        for (auto& b : laneButtons) b.setBounds (lb.removeFromLeft (62).reduced (2, 0));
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

    // --- Seite 2 ---
    for (int i = 0; i < 2; ++i)
    {
        auto& L = loopUI[(size_t) i];
        auto in = panels[(size_t) i].reduced (14, 10);
        in.removeFromTop (22);
        auto row2 = in.removeFromBottom (42);
        in.removeFromBottom (4);
        auto row1 = in.removeFromBottom (26);
        in.removeFromBottom (6);
        L.view = in.toFloat();
        L.rec.setBounds (row1.removeFromLeft (70));
        row1.removeFromLeft (5);
        L.dub.setBounds (row1.removeFromLeft (50));
        row1.removeFromLeft (5);
        L.rev.setBounds (row1.removeFromLeft (50));
        row1.removeFromLeft (5);
        L.clear.setBounds (row1);
        L.src.setBounds (row2.removeFromLeft (64).withSizeKeepingCentre (64, 26));
        row2.removeFromLeft (4);
        L.bars.setBounds (row2.removeFromLeft (76).withSizeKeepingCentre (76, 26));
        row2.removeFromLeft (4);
        L.speed.setBounds (row2.removeFromLeft (58).withSizeKeepingCentre (58, 26));
        L.level->label.setBounds (row2.removeFromBottom (12));
        L.level->slider.setBounds (row2.withSizeKeepingCentre (30, 30));
    }
    {
        auto in = panels[2].reduced (14, 10);
        in.removeFromTop (22);
        const int half = in.getHeight() / 2;
        for (int i = 0; i < 2; ++i)
        {
            auto& F = fileUI[(size_t) i];
            auto r = (i == 0 ? in.removeFromTop (half) : in).reduced (0, 2);
            auto top = r.removeFromTop (24);
            F.load.setBounds (top.removeFromLeft (28));
            top.removeFromLeft (6);
            F.on.setBounds (top.removeFromRight (40));
            top.removeFromRight (4);
            F.mode.setBounds (top.removeFromRight (66));
            top.removeFromRight (4);
            F.nameArea = top;
            r.removeFromTop (3);
            auto knobsRow = r.removeFromBottom (44);
            F.view = r.toFloat();
            const int kw = knobsRow.getWidth() / 4;
            for (auto* k : F.knobs)
            {
                auto c = knobsRow.removeFromLeft (kw);
                k->label.setBounds (c.removeFromBottom (12));
                k->slider.setBounds (c.withSizeKeepingCentre (30, 30));
            }
        }
    }
    {
        auto in = panels[3].reduced (14, 10);
        in.removeFromTop (22);
        scanButton.setBounds (in.removeFromBottom (26));
        in.removeFromBottom (22);
        const int rh = in.getHeight() / DroolProcessor::kNumFxSlots;
        for (auto& X : fxUI)
        {
            auto r = in.removeFromTop (rh).withTrimmedLeft (24);
            X.byp.setBounds (r.removeFromRight (44).withSizeKeepingCentre (44, 26));
            r.removeFromRight (4);
            X.edit.setBounds (r.removeFromRight (48).withSizeKeepingCentre (48, 26));
            r.removeFromRight (6);
            X.slot.setBounds (r.withSizeKeepingCentre (r.getWidth(), 28));
        }
    }
}
