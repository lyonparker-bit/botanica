#include "PluginEditor.h"
#include <BinaryData.h>
#include <cmath>

namespace
{
    constexpr float kArtW = 1672.0f;   // artwork coordinate space
    constexpr float kPi = juce::MathConstants<float>::pi;

    juce::Colour rgba (float r, float g, float b, float a) { return juce::Colour::fromFloatRGBA (r, g, b, a); }

    juce::Path glassPath()
    {
        juce::Path p;
        p.startNewSubPath (612.0f, 762.0f);
        p.lineTo (612.0f, 293.0f);
        p.addCentredArc (860.0f, 293.0f, 248.0f, 248.0f, 0.0f, -kPi * 0.5f, kPi * 0.5f, false);
        p.lineTo (1108.0f, 762.0f);
        p.closeSubPath();
        return p;
    }

    void radial (juce::Graphics& g, float cx, float cy, float r, juce::Colour c, float squashY = 1.0f)
    {
        juce::ColourGradient cg (c, cx, cy, c.withAlpha (0.0f), cx + r, cy, true);
        juce::FillType ft (cg);
        if (squashY != 1.0f) ft.transform = juce::AffineTransform::scale (1.0f, squashY, cx, cy);
        g.setFillType (ft);
        g.fillRect (cx - r, cy - r * squashY, r * 2.0f, r * 2.0f * squashY);
    }
}

//==============================================================================
BotanicaAudioProcessorEditor::BotanicaAudioProcessorEditor (BotanicaAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);
    bgImage = juce::ImageCache::getFromMemory (BinaryData::bg_jpg, BinaryData::bg_jpgSize);

    // the eight rotary knobs on the right-hand panel
    struct Def { const char* id; const char* name; const char* sub; float cx, cy; };
    static const Def defs[8] = {
        { "mist",    "Mist",    "reverb",             1355.0f, 215.0f },
        { "dust",    "Dust",    "bit crush",          1485.0f, 215.0f },
        { "gmix",    "Seeds",   "grain mix",          1355.0f, 405.0f },
        { "gdens",   "Swarm",   "grain density",      1485.0f, 405.0f },
        { "gsize",   "Dew",     "grain size",         1355.0f, 595.0f },
        { "gscat",   "Gust",    "grain scatter",      1485.0f, 595.0f },
        { "gpitch",  "Lilt",    "grain pitch spread", 1355.0f, 785.0f },
        { "gglitch", "Flicker", "glitch and reverse", 1485.0f, 785.0f } };

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        k.id = defs[i].id;  k.name = defs[i].name;  k.sub = defs[i].sub;
        k.cx = defs[i].cx;  k.cy = defs[i].cy;
        k.slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k.slider.setRotaryParameters (kPi * 1.25f, kPi * 2.75f, true);
        k.slider.setMouseDragSensitivity (220);
        addAndMakeVisible (k.slider);
        k.att = std::make_unique<SliderAttachment> (proc.apvts, k.id, k.slider);
    }

    wander.setSliderStyle (juce::Slider::LinearVertical);
    wander.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    wander.setMouseDragSensitivity (260);
    addAndMakeVisible (wander);
    wanderAtt = std::make_unique<SliderAttachment> (proc.apvts, "wander", wander);

    for (int i = 0; i < proc.getNumPrograms(); ++i)
        presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), juce::dontSendNotification);
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedItemIndex()); };
    presetBox.setTextWhenNothingSelected ("PRESET");
    addAndMakeVisible (presetBox);

    rootBox.addItemList (BotanicaAudioProcessor::rootNames(), 1);
    scaleBox.addItemList (BotanicaAudioProcessor::scaleNames(), 1);
    addAndMakeVisible (rootBox);
    addAndMakeVisible (scaleBox);
    rootAtt  = std::make_unique<ComboAttachment> (proc.apvts, "root", rootBox);
    scaleAtt = std::make_unique<ComboAttachment> (proc.apvts, "scale", scaleBox);

    addAndMakeVisible (snapButton);
    snapAtt = std::make_unique<ButtonAttachment> (proc.apvts, "snap", snapButton);

    // things in the room you can grab (artwork coordinates)
    auto circ = [] (const char* id, const char* n, const char* s, float x, float y, float r, int dir)
    { return Obj { id, n, s, true, juce::Point<float> (x, y), r, juce::Rectangle<float>(), dir }; };
    auto box = [] (const char* id, const char* n, const char* s, float x, float y, float w, float h, int dir)
    { return Obj { id, n, s, false, juce::Point<float>(), 0.0f, juce::Rectangle<float> (x, y, w, h), dir }; };

    objs.push_back (box  ("ember",   "Ember",   "saturation",                         598.0f, 568.0f,  98.0f, 172.0f, 0));
    objs.push_back (circ ("shimmer", "Shimmer", "octave-up shimmer reverb",           432.0f, 668.0f, 78.0f, 0));
    objs.push_back (circ ("mix",     "Moon",    "dry / wet mix",                      948.0f, 170.0f, 66.0f, 2));
    objs.push_back (box  ("cascade", "Cascade", "tempo-synced echo",                  872.0f, 486.0f, 126.0f, 260.0f, 1));
    objs.push_back (box  ("haze",    "Haze",    "pushes the sound into the background", 616.0f, 590.0f, 486.0f, 172.0f, 2));

    for (auto& d : drops)
        d = { 620.0f + rng.nextFloat() * 480.0f, 60.0f + rng.nextFloat() * 700.0f, 520.0f + rng.nextFloat() * 220.0f };
    for (size_t i = 0; i < wfX.size(); ++i) { wfX[i] = rng.nextFloat(); wfS[i] = 0.6f + rng.nextFloat() * 0.8f; wfL[i] = 14.0f + rng.nextFloat() * 22.0f; }
    for (size_t i = 0; i < ffX.size(); ++i) { ffX[i] = 640.0f + rng.nextFloat() * 440.0f; ffY[i] = 360.0f + rng.nextFloat() * 330.0f; ffP[i] = rng.nextFloat() * 6.28f; }
    for (size_t i = 0; i < moteX.size(); ++i) { moteX[i] = rng.nextFloat(); moteY[i] = rng.nextFloat(); moteP[i] = rng.nextFloat() * 6.28f; }

    setSize (1100, 619);
    startTimerHz (30);
}

BotanicaAudioProcessorEditor::~BotanicaAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

//==============================================================================
void BotanicaAudioProcessorEditor::resized()
{
    const float s = (float) getWidth() / kArtW;

    for (auto& k : knobs)
        k.slider.setBounds (juce::Rectangle<int> (76, 76).withCentre (juce::Point<int> ((int) (k.cx * s), (int) (k.cy * s))));

    wander.setBounds ((int) (1595.0f * s) - 16, (int) (165.0f * s), 32, (int) (600.0f * s));

    presetBox.setBounds ((int) (96.0f * s), (int) (852.0f * s), (int) (236.0f * s), (int) (38.0f * s));
    rootBox.setBounds   ((int) (344.0f * s), (int) (852.0f * s), (int) (62.0f * s), (int) (38.0f * s));
    scaleBox.setBounds  ((int) (416.0f * s), (int) (852.0f * s), (int) (130.0f * s), (int) (38.0f * s));
    snapButton.setBounds ((int) (566.0f * s), (int) (852.0f * s), (int) (90.0f * s), (int) (38.0f * s));

    sceneImg = juce::Image (juce::Image::ARGB, getWidth(), getHeight(), true);
}

//==============================================================================
int BotanicaAudioProcessorEditor::hitObject (juce::Point<float> p) const
{
    for (size_t i = 0; i < objs.size(); ++i)
    {
        const auto& o = objs[i];
        if (o.circle ? (p.getDistanceFrom (o.c) <= o.r) : o.rect.contains (p))
            return (int) i;
    }
    return -1;
}

void BotanicaAudioProcessorEditor::mouseMove (const juce::MouseEvent& e)
{
    const float s = (float) getWidth() / kArtW;
    hoverObj = hitObject (e.position / s);
    setMouseCursor (hoverObj >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void BotanicaAudioProcessorEditor::mouseExit (const juce::MouseEvent&)
{
    if (dragObj < 0) hoverObj = -1;
}

void BotanicaAudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    const float s = (float) getWidth() / kArtW;
    const int h = hitObject (e.position / s);
    if (h < 0) return;

    dragObj = hoverObj = h;
    auto* par = proc.apvts.getParameter (objs[(size_t) h].id);
    dragStartNorm = par->getValue();
    dragStart = e.position;
    par->beginChangeGesture();
}

void BotanicaAudioProcessorEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (dragObj < 0) return;
    const auto& o = objs[(size_t) dragObj];
    float d;
    if (o.dir == 0)      d = (dragStart.y - e.position.y) / 160.0f;
    else if (o.dir == 1) d = (e.position.y - dragStart.y) / 160.0f;
    else                 d = (e.position.x - dragStart.x) / 190.0f;

    proc.apvts.getParameter (o.id)->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, dragStartNorm + d));
}

void BotanicaAudioProcessorEditor::mouseUp (const juce::MouseEvent&)
{
    if (dragObj >= 0)
        proc.apvts.getParameter (objs[(size_t) dragObj].id)->endChangeGesture();
    dragObj = -1;
}

//==============================================================================
void BotanicaAudioProcessorEditor::spawnLeaf()
{
    if (leaves.size() > 50) return;
    static const juce::uint32 cols[] = { 0xb39a86d0, 0xc0527a5a, 0xb8d29650, 0xb0a06fb0 };
    Leaf l;
    l.x = 600.0f;
    l.y = 120.0f + rng.nextFloat() * 560.0f;
    l.vx = 70.0f + param ("gscat") * 260.0f + rng.nextFloat() * 70.0f;
    l.vy = (rng.nextFloat() - 0.5f) * 60.0f;
    l.rot = rng.nextFloat() * 6.28f;
    l.vr = (rng.nextFloat() - 0.5f) * (4.0f + param ("gglitch") * 14.0f);
    l.size = 5.0f + rng.nextFloat() * 5.0f;
    l.col = juce::Colour (cols[rng.nextInt (4)]);
    leaves.push_back (l);
}

void BotanicaAudioProcessorEditor::timerCallback()
{
    const float dt = 1.0f / 30.0f;
    t += dt;
    lvl += (proc.uiLevel.load() - lvl) * 0.3f;

    const float shimmer = param ("shimmer"), ember = param ("ember");
    const float gmix = param ("gmix"), gdens = param ("gdens");

    // granular: every grain can send a leaf through the window
    const int gc = proc.uiGrainCount.load();
    const int newGrains = juce::jlimit (0, 4, gc - lastGrainCount);
    lastGrainCount = gc;
    for (int i = 0; i < newGrains; ++i)
        if (rng.nextFloat() < 0.4f + gmix * 0.5f) spawnLeaf();
    if (gmix > 0.02f && rng.nextFloat() < gmix * gdens * 0.1f) spawnLeaf();

    for (size_t i = leaves.size(); i-- > 0;)
    {
        auto& l = leaves[i];
        l.x += l.vx * dt;
        l.y += (l.vy + std::sin (t * 3.0f + l.rot) * 30.0f) * dt;
        l.rot += l.vr * dt;
        if (l.x > 1120.0f || l.y > 770.0f || l.y < 40.0f) leaves.erase (leaves.begin() + (long) i);
    }

    for (auto& d : drops)
    {
        d.y += d.vy * dt;
        d.x -= 40.0f * dt;
        if (d.y > 740.0f || d.x < 612.0f)
        {
            d.x = 640.0f + rng.nextFloat() * 470.0f;
            d.y = 50.0f + rng.nextFloat() * 40.0f;
        }
    }

    // sparkles drift up out of the crystal ball
    if (sparks.size() < 80 && rng.nextFloat() < shimmer * 0.6f)
        sparks.push_back ({ 432.0f + (rng.nextFloat() - 0.5f) * 90.0f, 640.0f, (rng.nextFloat() - 0.5f) * 14.0f,
                            -14.0f - rng.nextFloat() * 24.0f, 2.8f, 2.8f, 2.0f + rng.nextFloat() * 3.0f });
    for (size_t i = sparks.size(); i-- > 0;)
    {
        auto& p = sparks[i];
        p.x += (p.vx + std::sin (t * 2.0f + (float) i) * 5.0f) * dt;  p.y += p.vy * dt;  p.life -= dt;
        if (p.life <= 0.0f) sparks.erase (sparks.begin() + (long) i);
    }

    // embers rise from the candle
    if (embers.size() < 30 && rng.nextFloat() < ember * 0.3f)
        embers.push_back ({ 644.0f + (rng.nextFloat() - 0.5f) * 8.0f, 590.0f, (rng.nextFloat() - 0.5f) * 20.0f,
                            -30.0f - rng.nextFloat() * 40.0f, 1.6f, 1.6f, 1.5f + rng.nextFloat() * 1.5f });
    for (size_t i = embers.size(); i-- > 0;)
    {
        auto& p = embers[i];
        p.x += p.vx * dt;  p.y += p.vy * dt;  p.life -= dt;
        if (p.life <= 0.0f) embers.erase (embers.begin() + (long) i);
    }

    repaint();
}

//==============================================================================
void BotanicaAudioProcessorEditor::drawScene (juce::Graphics& g, float s)
{
    g.drawImage (bgImage, getLocalBounds().toFloat());
    g.addTransform (juce::AffineTransform::scale (s));      // from here on: artwork coordinates

    const float ember = param ("ember"), shimmer = param ("shimmer"), mist = param ("mist");
    const float cascade = param ("cascade"), haze = param ("haze"), mixV = param ("mix"), dust = param ("dust");
    const float gmix = param ("gmix"), gdens = param ("gdens");
    const float flick = 0.9f + 0.1f * std::sin (t * 9.0f) * std::sin (t * 3.7f + 1.0f) + 0.04f * std::sin (t * 17.0f);
    const auto glass = glassPath();

    // ------------------------------------------------------------ inside the window
    g.saveState();
    g.reduceClipRegion (glass);

    // moon halo (Moon = dry / wet)
    radial (g, 948.0f, 170.0f, 130.0f + mixV * 160.0f + lvl * 40.0f, rgba (0.72f, 0.70f, 1.0f, 0.10f + 0.32f * mixV));

    // drifting valley fog (Haze), plus a cool veil over the whole view
    g.setColour (rgba (0.55f, 0.52f, 0.80f, haze * 0.20f));
    g.fillRect (600.0f, 40.0f, 520.0f, 740.0f);
    for (int i = 0; i < 7; ++i)
    {
        const float fx = 520.0f + std::fmod (t * (6.0f + (float) i * 2.0f) + (float) i * 160.0f, 760.0f);
        const float fy = 590.0f + (float) (i % 4) * 42.0f + std::sin (t * 0.2f + (float) i) * 10.0f;
        radial (g, fx, fy, 210.0f, rgba (0.66f, 0.62f, 0.90f, 0.05f + haze * 0.30f + mist * 0.06f), 0.28f);
    }

    // rain (Mist)
    if (mist > 0.04f)
    {
        g.setColour (rgba (0.75f, 0.80f, 1.0f, 0.22f + 0.2f * mist));
        const int nd = (int) (mist * (float) drops.size());
        for (int i = 0; i < nd; ++i)
        {
            const auto& d = drops[(size_t) i];
            g.drawLine (d.x, d.y, d.x - 4.0f, d.y + 22.0f, 1.3f);
        }
    }

    // waterfall (Cascade): brighter streaks, mist at the foot, echo ripples
    {
        const float cx = 935.0f, half = 22.0f + cascade * 32.0f;
        const int ns = 10 + (int) (cascade * 28.0f);
        for (int k = 0; k < ns && k < (int) wfX.size(); ++k)
        {
            const float x = cx + (wfX[(size_t) k] - 0.5f) * half * 2.0f;
            const float y = 492.0f + std::fmod (t * 230.0f * wfS[(size_t) k] + (float) k * 53.0f, 246.0f);
            const float edge = 1.0f - std::abs (wfX[(size_t) k] - 0.5f) * 1.3f;
            g.setColour (rgba (0.88f, 0.92f, 1.0f, (0.12f + 0.42f * cascade + lvl * 0.2f) * edge));
            g.drawLine (x, y, x, y + wfL[(size_t) k], 1.6f);
        }
        radial (g, cx, 742.0f, 70.0f + cascade * 80.0f, rgba (0.78f, 0.84f, 1.0f, 0.10f + 0.28f * cascade), 0.55f);

        const int taps = 1 + (int) std::round (cascade * 3.0f);
        for (int i = 0; i < taps; ++i)
        {
            const float ph = std::fmod (t * 0.7f + (float) i * 0.35f, 1.4f) / 1.4f;
            g.setColour (rgba (0.82f, 0.88f, 1.0f, 0.5f * (1.0f - ph) * (0.2f + cascade)));
            g.drawEllipse (cx - (14.0f + ph * 120.0f), 742.0f - (3.0f + ph * 16.0f), (14.0f + ph * 120.0f) * 2.0f, (3.0f + ph * 16.0f) * 2.0f, 2.0f);
        }
    }

    // fireflies (Shimmer)
    const int nf = 2 + (int) (shimmer * 12.0f);
    for (int i = 0; i < nf && i < (int) ffX.size(); ++i)
    {
        const float fx = ffX[(size_t) i] + std::sin (t * 0.5f + ffP[(size_t) i]) * 24.0f;
        const float fy = ffY[(size_t) i] + std::cos (t * 0.4f + ffP[(size_t) i]) * 16.0f;
        const float a = 0.35f + 0.65f * std::abs (std::sin (t * 1.3f + ffP[(size_t) i]));
        radial (g, fx, fy, 12.0f, rgba (0.80f, 1.0f, 0.70f, 0.7f * a));
    }

    // leaves blowing past (the grains)
    for (const auto& l : leaves)
    {
        juce::Path p;
        p.addEllipse (-l.size, -l.size * 0.4f, l.size * 2.0f, l.size * 0.8f);
        g.setColour (l.col);
        g.fillPath (p, juce::AffineTransform::rotation (l.rot).translated (l.x, l.y));
    }
    if (gmix > 0.05f)
    {
        g.setColour (rgba (1.0f, 1.0f, 1.0f, 0.10f * gmix * (0.3f + gdens)));
        for (int i = 0; i < 5; ++i)
        {
            const float wx = 600.0f + std::fmod (t * (120.0f + (float) i * 40.0f) + (float) i * 90.0f, 560.0f);
            const float wy = 150.0f + (float) i * 110.0f;
            g.drawLine (wx, wy, wx + 40.0f + gmix * 50.0f, wy - 6.0f, 1.2f);
        }
    }

    // dust drifting in the moonlight (Dust)
    const int nm = 8 + (int) (dust * 60.0f);
    for (int i = 0; i < nm && i < (int) moteX.size(); ++i)
    {
        const float mx = 620.0f + moteX[(size_t) i] * 480.0f + std::sin (t * 0.3f + moteP[(size_t) i]) * 14.0f;
        const float my = 80.0f + moteY[(size_t) i] * 660.0f + std::cos (t * 0.25f + moteP[(size_t) i]) * 10.0f;
        g.setColour (rgba (0.86f, 0.88f, 1.0f, 0.18f + 0.45f * std::abs (std::sin (t + moteP[(size_t) i]))));
        g.fillRect (mx, my, 2.0f, 2.0f);
    }
    g.restoreState();

    // ------------------------------------------------------------ the candle (Ember)
    {
        const float hgt = 44.0f + ember * 36.0f, wid = 8.0f + ember * 6.0f;
        const float sway = std::sin (t * 7.0f) * 2.0f + std::sin (t * 13.0f + 1.0f) * 1.2f;

        radial (g, 644.0f, 620.0f, 170.0f + ember * 330.0f, rgba (1.0f, 0.58f, 0.27f, (0.06f + 0.34f * ember) * flick));
        radial (g, 644.0f, 615.0f, 44.0f + ember * 50.0f, rgba (1.0f, 0.85f, 0.55f, (0.20f + 0.35f * ember) * flick));

        const float layers[3] = { 1.0f, 0.72f, 0.42f };
        const juce::Colour cols[3] = { rgba (1.0f, 0.43f, 0.10f, 0.30f), rgba (1.0f, 0.70f, 0.22f, 0.45f), rgba (1.0f, 0.94f, 0.70f, 0.60f) };
        for (int i = 0; i < 3; ++i)
        {
            const float k = layers[i];
            juce::Path f;
            f.startNewSubPath (644.0f, 636.0f);
            f.quadraticTo (644.0f - wid * k * 1.15f, 636.0f - hgt * 0.38f * k, 644.0f + sway * k, 636.0f - hgt * k);
            f.quadraticTo (644.0f + wid * k * 1.15f, 636.0f - hgt * 0.38f * k, 644.0f, 636.0f);
            f.closeSubPath();
            g.setColour (cols[i]);
            g.fillPath (f);
        }
    }

    // ------------------------------------------------------------ the crystal ball (Shimmer)
    {
        radial (g, 432.0f, 668.0f, 120.0f, rgba (0.85f, 0.90f, 1.0f, 0.04f + 0.22f * shimmer + lvl * 0.15f));

        juce::Path ball;
        ball.addEllipse (432.0f - 66.0f, 668.0f - 66.0f, 132.0f, 132.0f);
        g.saveState();
        g.reduceClipRegion (ball);
        radial (g, 432.0f, 705.0f, 70.0f, rgba (1.0f, 0.92f, 0.75f, 0.10f + 0.42f * shimmer));
        const int np = 16 + (int) (shimmer * 44.0f);
        for (int k = 0; k < np; ++k)
        {
            const float ph = t * (0.6f + 0.02f * (float) k) + (float) k * 0.7f;
            const float rad = 6.0f + std::fmod ((float) k * 7.3f, 56.0f);
            const float px = 432.0f + std::cos (ph) * rad;
            const float py = 692.0f + std::sin (ph * 1.3f) * rad * 0.75f - rad * 0.3f;
            g.setColour (rgba (0.88f, 0.96f, 1.0f, (0.15f + 0.55f * shimmer) * (0.5f + 0.5f * std::sin (ph * 3.0f))));
            g.fillEllipse (px - 1.8f, py - 1.8f, 3.6f, 3.6f);
        }
        g.restoreState();
    }

    // sparks and embers
    for (const auto& p : sparks)
    {
        const float a = juce::jlimit (0.0f, 1.0f, p.life / p.max);
        g.setColour (rgba (0.86f, 1.0f, 0.93f, a * 0.9f));
        g.fillRect (p.x - p.size * a, p.y - 0.7f, p.size * a * 2.0f, 1.4f);
        g.fillRect (p.x - 0.7f, p.y - p.size * a, 1.4f, p.size * a * 2.0f);
    }
    for (const auto& p : embers)
    {
        const float a = juce::jlimit (0.0f, 1.0f, p.life / p.max);
        g.setColour (rgba (1.0f, 0.68f, 0.28f, a));
        g.fillRect (p.x, p.y, p.size, p.size);
    }
}

//==============================================================================
void BotanicaAudioProcessorEditor::drawTooltip (juce::Graphics& g, juce::Point<float> anchor, const juce::String& name,
                                                const juce::String& value, const juce::String& sub)
{
    using namespace botanica;
    const auto f1 = caps (13.0f, 0.16f);
    juce::Font f2 (juce::FontOptions ("Georgia", 11.5f, juce::Font::italic));

    const juce::String l1 = name.toUpperCase() + "   " + value;
    const float w = juce::jmax (juce::GlyphArrangement::getStringWidthInt (f1, l1), juce::GlyphArrangement::getStringWidthInt (f2, sub)) + 28.0f;
    const float h = 44.0f;
    const float x = juce::jlimit (6.0f, (float) getWidth() - w - 6.0f, anchor.x - w * 0.5f);
    const float y = juce::jlimit (6.0f, (float) getHeight() - h - 6.0f, anchor.y - h);

    g.setColour (juce::Colour (0xe6100d16));
    g.fillRoundedRectangle (x, y, w, h, 8.0f);
    g.setColour (rose.withAlpha (0.55f));
    g.drawRoundedRectangle (x, y, w, h, 8.0f, 1.0f);

    g.setFont (f1);
    g.setColour (pearl);
    g.drawText (l1, juce::Rectangle<float> (x, y + 5.0f, w, 18.0f), juce::Justification::centred);
    g.setFont (f2);
    g.setColour (rose.withAlpha (0.8f));
    g.drawText (sub, juce::Rectangle<float> (x, y + 23.0f, w, 16.0f), juce::Justification::centred);
}

void BotanicaAudioProcessorEditor::drawUi (juce::Graphics& g, float s)
{
    using namespace botanica;

    // names under the knobs
    g.setFont (caps (13.0f, 0.2f));
    for (const auto& k : knobs)
    {
        const bool on = k.slider.isMouseOverOrDragging();
        g.setColour (rose.withAlpha (on ? 1.0f : 0.78f));
        g.drawText (juce::String (k.name).toUpperCase(), juce::Rectangle<float> (k.cx * s - 60.0f, (k.cy + 84.0f) * s, 120.0f, 18.0f), juce::Justification::centred);
    }
    g.setColour (rose.withAlpha (wander.isMouseOverOrDragging() ? 1.0f : 0.78f));
    g.drawText ("WANDER", juce::Rectangle<float> (1595.0f * s - 60.0f, 785.0f * s, 120.0f, 18.0f), juce::Justification::centred);

    // hovered object: ornate ring and a tooltip
    const int ho = dragObj >= 0 ? dragObj : hoverObj;
    if (ho >= 0)
    {
        const auto& o = objs[(size_t) ho];
        auto* par = proc.apvts.getParameter (o.id);
        const float v = par->getValue();
        const juce::String vtxt = par->getText (v, 0);

        g.saveState();
        g.addTransform (juce::AffineTransform::scale (s));
        juce::Point<float> anchor;

        if (o.circle)
        {
            g.setColour (rose.withAlpha (0.55f));
            g.drawEllipse (o.c.x - o.r, o.c.y - o.r, o.r * 2.0f, o.r * 2.0f, 1.6f);
            juce::Path arc;
            arc.addCentredArc (o.c.x, o.c.y, o.r, o.r, 0.0f, kPi * 1.25f, kPi * 1.25f + kPi * 1.5f * v, true);
            g.setColour (pearl.withAlpha (0.95f));
            g.strokePath (arc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            for (int i = 0; i < 4; ++i)
            {
                juce::Path st;
                const float a = (float) i * juce::MathConstants<float>::halfPi;
                addStar (st, o.c.x + std::sin (a) * (o.r + 10.0f), o.c.y - std::cos (a) * (o.r + 10.0f), 9.0f);
                g.setColour (rose.withAlpha (0.9f));
                g.fillPath (st);
            }
            anchor = { o.c.x * s, (o.c.y - o.r - 14.0f) * s };
        }
        else
        {
            const auto r = o.rect.expanded (6.0f);
            g.setColour (rose.withAlpha (0.45f));
            g.drawRoundedRectangle (r, 16.0f, 1.6f);
            g.setColour (rose.withAlpha (0.9f));
            for (auto pt : { r.getTopLeft(), r.getTopRight(), r.getBottomLeft(), r.getBottomRight() })
            {
                juce::Path st;
                addStar (st, pt.x, pt.y, 9.0f);
                g.fillPath (st);
            }
            anchor = { r.getCentreX() * s, (r.getY() - 6.0f) * s };
            if (ho == 4) anchor.y = (r.getY() + 30.0f) * s;      // keep the fog tooltip on screen
        }
        g.restoreState();
        drawTooltip (g, anchor, o.name, vtxt, o.sub);
        return;
    }

    for (const auto& k : knobs)
        if (k.slider.isMouseOverOrDragging())
        {
            auto* par = proc.apvts.getParameter (k.id);
            drawTooltip (g, { k.cx * s, (k.cy - 66.0f) * s }, k.name, par->getText (par->getValue(), 0), k.sub);
            return;
        }

    if (wander.isMouseOverOrDragging())
    {
        auto* par = proc.apvts.getParameter ("wander");
        drawTooltip (g, { 1595.0f * s - 70.0f, 440.0f * s }, "Wander", par->getText (par->getValue(), 0), "spectral pitch shift");
    }
}

void BotanicaAudioProcessorEditor::paint (juce::Graphics& g)
{
    const float s = (float) getWidth() / kArtW;

    if (sceneImg.getWidth() != getWidth() || sceneImg.getHeight() != getHeight())
        sceneImg = juce::Image (juce::Image::ARGB, getWidth(), getHeight(), true);

    {
        juce::Graphics sg (sceneImg);
        drawScene (sg, s);
    }

    // Dust: the whole picture gets blockier
    const int f = 1 + (int) (param ("dust") * 7.0f);
    if (f > 1)
    {
        auto small = sceneImg.rescaled (juce::jmax (1, getWidth() / f), juce::jmax (1, getHeight() / f),
                                        juce::Graphics::lowResamplingQuality);
        g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
        g.drawImage (small, getLocalBounds().toFloat());
    }
    else
    {
        g.drawImageAt (sceneImg, 0, 0);
    }

    drawUi (g, s);
}
