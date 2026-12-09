#include "PluginEditor.h"
#include <cmath>

namespace
{
    const juce::Rectangle<int> win (190, 14, 112, 74);   // the window, in scene pixels
    constexpr float kPi = juce::MathConstants<float>::pi;
}

//==============================================================================
BotanicaAudioProcessorEditor::BotanicaAudioProcessorEditor (BotanicaAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    static const char* ids[]   = { "color", "shift", "sat", "crush", "rain", "mix",
                                   "gmix", "gdens", "gsize", "gscat", "gpitch", "gglitch" };
    static const char* names[] = { "Color", "Shift", "Saturate", "Crush", "Rain (Wet)", "Mix",
                                   "Grain Mix", "Density", "Size", "Scatter", "Pitch Spread", "Glitch" };

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        const auto accent = i < 6 ? juce::Colour (0xff7bd86a) : juce::Colour (0xff5cc8f0);

        k.slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
        k.slider.setColour (juce::Slider::thumbColourId, juce::Colours::white);
        k.slider.setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
        k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (k.slider);

        k.label.setText (names[i], juce::dontSendNotification);
        k.label.setJustificationType (juce::Justification::centred);
        k.label.setColour (juce::Label::textColourId, accent.brighter (0.4f));
        addAndMakeVisible (k.label);

        k.attachment = std::make_unique<SliderAttachment> (proc.apvts, ids[i], k.slider);
    }

    for (int i = 0; i < proc.getNumPrograms(); ++i)
        presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), juce::dontSendNotification);
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedItemIndex()); };
    addAndMakeVisible (presetBox);

    rootBox.addItemList (BotanicaAudioProcessor::rootNames(), 1);
    scaleBox.addItemList (BotanicaAudioProcessor::scaleNames(), 1);
    addAndMakeVisible (rootBox);
    addAndMakeVisible (scaleBox);
    rootAtt  = std::make_unique<ComboAttachment> (proc.apvts, "root", rootBox);
    scaleAtt = std::make_unique<ComboAttachment> (proc.apvts, "scale", scaleBox);

    snapButton.setColour (juce::ToggleButton::textColourId, juce::Colours::lightgrey);
    snapButton.setTooltip ("Snap the Shift knob to notes of the chosen key");
    addAndMakeVisible (snapButton);
    snapAtt = std::make_unique<ButtonAttachment> (proc.apvts, "snap", snapButton);

    for (auto& d : drops)
        d = { win.getX() + rng.nextFloat() * win.getWidth(), win.getY() - rng.nextFloat() * 70.0f, 140.0f + rng.nextFloat() * 80.0f };

    sceneImg = juce::Image (juce::Image::ARGB, LW, LH, true);
    finalImg = sceneImg;

    setSize (700, 620);
    startTimerHz (30);
}

BotanicaAudioProcessorEditor::~BotanicaAudioProcessorEditor()
{
    stopTimer();
}

//==============================================================================
void BotanicaAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (20);
    auto top  = area.removeFromTop (40);
    top.removeFromLeft (230);
    presetBox.setBounds (top.removeFromLeft (170).reduced (0, 6));
    top.removeFromLeft (8);
    rootBox.setBounds (top.removeFromLeft (60).reduced (0, 6));
    top.removeFromLeft (6);
    scaleBox.setBounds (top.removeFromLeft (110).reduced (0, 6));
    top.removeFromLeft (8);
    snapButton.setBounds (top.reduced (0, 6));

    area.removeFromTop (6);
    sceneArea = area.removeFromTop (LH * SC).withWidth (LW * SC);
    area.removeFromTop (10);

    const int cols = 6, rows = 2;
    const int cw = area.getWidth() / cols, rh = area.getHeight() / rows;
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto cell = juce::Rectangle<int> (area.getX() + (int) (i % cols) * cw,
                                          area.getY() + (int) (i / cols) * rh, cw, rh).reduced (4);
        knobs[i].label.setBounds (cell.removeFromTop (18));
        knobs[i].slider.setBounds (cell);
    }
}

void BotanicaAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff10130f));

    g.setColour (juce::Colour (0xff7bd86a));
    g.setFont (juce::FontOptions (28.0f, juce::Font::bold));
    g.drawText ("BOTANICA", 20, 20, 220, 40, juce::Justification::centredLeft);

    if (finalImg.isValid())
    {
        g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
        g.drawImage (finalImg, sceneArea.getX(), sceneArea.getY(), sceneArea.getWidth(), sceneArea.getHeight(),
                     0, 0, LW, LH);

        // glitch: horizontal strips of the picture slide sideways
        g.saveState();
        g.reduceClipRegion (sceneArea);
        for (const auto& s : strips)
            g.drawImage (finalImg, sceneArea.getX() + s.dx, sceneArea.getY() + s.sy * SC, LW * SC, s.sh * SC,
                         0, s.sy, LW, s.sh);
        g.restoreState();
    }

    g.setColour (juce::Colour (0xff2c3a28));
    g.drawRect (sceneArea, 2);
}

//==============================================================================
void BotanicaAudioProcessorEditor::spawnLeaf()
{
    if (leaves.size() > 60) return;

    static const juce::uint32 cols[] = { 0xff7bd86a, 0xffb5d84a, 0xffe0a030, 0xffc05a2a };
    const float scat = param ("gscat"), glitch = param ("gglitch");

    Leaf l;
    l.x = (float) win.getX() - 6.0f;
    l.y = (float) win.getY() + 6.0f + rng.nextFloat() * (float) (win.getHeight() - 22);
    l.vx = 25.0f + scat * 70.0f + rng.nextFloat() * 20.0f;
    l.vy = (rng.nextFloat() - 0.5f) * 20.0f;
    l.rot = rng.nextFloat() * 6.28f;
    l.vr = (rng.nextFloat() - 0.5f) * (4.0f + glitch * 14.0f);
    l.size = 2.5f + rng.nextFloat() * 2.5f;
    l.col = juce::Colour (cols[rng.nextInt (4)]);
    leaves.push_back (l);
}

void BotanicaAudioProcessorEditor::timerCallback()
{
    const float dt = 1.0f / 30.0f;
    t += dt;

    // volume -> plant growth (fast level follower, slow growth)
    lvl += (proc.uiLevel.load() - lvl) * 0.25f;
    growth += (juce::jlimit (0.0f, 1.0f, std::sqrt (lvl * 2.0f)) - growth) * 0.02f;

    const float rain = param ("rain"), color = param ("color"), gmix = param ("gmix");
    const float dens = param ("gdens"), glitch = param ("gglitch"), crush = param ("crush");
    const float shift = param ("shift");

    // Color -> flowers bloom one by one
    const int nFlowers = (int) std::round (color * 6.0f);
    for (size_t i = 0; i < bloom.size(); ++i)
        bloom[i] += (((int) i < nFlowers ? 1.0f : 0.0f) - bloom[i]) * 0.12f;

    // Granular -> every grain that spawns can send a leaf through the wind
    const int gc = proc.uiGrainCount.load();
    const int newGrains = juce::jlimit (0, 4, gc - lastGrainCount);
    lastGrainCount = gc;
    for (int i = 0; i < newGrains; ++i)
        if (rng.nextFloat() < 0.5f + gmix * 0.5f) spawnLeaf();
    if (gmix > 0.02f && rng.nextFloat() < gmix * dens * 0.12f) spawnLeaf();   // idle breeze

    for (size_t i = leaves.size(); i-- > 0;)
    {
        auto& l = leaves[i];
        l.x += l.vx * dt;
        l.y += (l.vy + std::sin (t * 3.0f + l.rot) * 12.0f) * dt;
        l.rot += l.vr * dt;
        if (l.x > (float) win.getRight() + 8.0f || l.y > (float) win.getBottom() || l.y < (float) win.getY() - 10.0f)
            leaves.erase (leaves.begin() + (long) i);
    }

    // Rain
    for (auto& d : drops)
    {
        d.y += d.vy * dt;
        d.x -= 18.0f * dt;
        if (d.y > (float) win.getBottom() - 14.0f || d.x < (float) win.getX())
        {
            d.x = (float) win.getX() + rng.nextFloat() * (float) win.getWidth() + 10.0f;
            d.y = (float) win.getY() - rng.nextFloat() * 20.0f;
        }
    }

    // Shift -> birds fly higher / lower; they cross the window
    birdLift += (shift / 12.0f * 28.0f - birdLift) * 0.1f;
    for (int i = 0; i < 3; ++i)
    {
        birdX[i] += (14.0f + (float) i * 5.0f) * dt;
        if (birdX[i] > (float) win.getRight() + 10.0f) birdX[i] = (float) win.getX() - 10.0f;
    }

    // Glitch -> slices of the picture jump sideways
    if (glitchFrames > 0) --glitchFrames;
    if (glitchFrames == 0)
    {
        strips.clear();
        if (rng.nextFloat() < glitch * glitch * 0.2f + (float) newGrains * glitch * 0.03f)
        {
            glitchFrames = 2 + rng.nextInt (4);
            const int n = 2 + rng.nextInt (4);
            for (int i = 0; i < n; ++i)
                strips.push_back ({ rng.nextInt (LH - 16), 3 + rng.nextInt (12),
                                    (rng.nextBool() ? 1 : -1) * (4 + rng.nextInt (36)) });
        }
    }

    renderScene();

    // Crush -> the whole picture gets blockier (stacks on top of the base pixel look)
    const int f = 1 + (int) (crush * 6.0f);
    if (f > 1)
    {
        auto small = sceneImg.rescaled (LW / f, LH / f, juce::Graphics::lowResamplingQuality);
        finalImg = small.rescaled (LW, LH, juce::Graphics::lowResamplingQuality);
    }
    else
    {
        finalImg = sceneImg;
    }

    repaint (sceneArea);
}

//==============================================================================
void BotanicaAudioProcessorEditor::renderScene()
{
    juce::Graphics g (sceneImg);
    g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);

    const float rain = param ("rain"), color = param ("color"), sat = param ("sat");
    const float gmix = param ("gmix"), shift = param ("shift");
    const int root = (int) param ("root"), scaleIdx = (int) param ("scale");
    const float windPower = gmix * (0.3f + param ("gdens") * 0.7f);
    const float growthDraw = 0.2f + 0.8f * growth;
    const int floorY = LH - 22;

    // ---- wall (warmer when Saturate is up, darker when it rains)
    g.fillAll (juce::Colour (0xff3a3047).brighter (sat * 0.25f).darker (rain * 0.25f));

    // ---- outside the window
    g.saveState();
    g.reduceClipRegion (win);

    const auto sky = juce::Colour (0xff5aa7e8).interpolatedWith (juce::Colour (0xff59606b), rain * 0.85f);
    g.setColour (sky);                    g.fillRect (win);
    g.setColour (sky.brighter (0.12f));   g.fillRect (win.getX(), win.getY() + 26, win.getWidth(), 20);
    g.setColour (sky.brighter (0.25f));   g.fillRect (win.getX(), win.getY() + 46, win.getWidth(), 28);

    // Saturate -> the sun
    {
        const float r = 5.0f + sat * 8.0f;
        const float sx = (float) win.getX() + 24.0f, sy = (float) win.getY() + 20.0f;
        g.setColour (juce::Colour (0xffffe27a).withAlpha (0.25f * sat));
        g.fillEllipse (sx - r * 2.0f, sy - r * 2.0f, r * 4.0f, r * 4.0f);
        g.setColour (juce::Colour (0xffffd34a).withAlpha (0.35f + 0.65f * sat));
        g.fillEllipse (sx - r, sy - r, r * 2.0f, r * 2.0f);
    }

    // Color -> rainbow
    if (color > 0.02f)
    {
        static const juce::uint32 rb[7] = { 0xffff3b30, 0xffff9500, 0xffffd60a, 0xff34c759, 0xff32ade6, 0xff5856d6, 0xffaf52de };
        const float cx = (float) win.getX() + 62.0f, cy = (float) win.getBottom() + 12.0f;
        for (int i = 0; i < 7; ++i)
        {
            const float r = 64.0f - (float) i * 3.2f;
            g.setColour (juce::Colour (rb[i]).withAlpha (0.9f * color));
            g.drawEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f, 3.4f);
        }
    }

    // clouds (greyer and heavier with Rain)
    for (int i = 0; i < 2; ++i)
    {
        const float cx = (float) win.getX() + std::fmod (t * 4.0f + (float) i * 70.0f, (float) win.getWidth() + 40.0f) - 20.0f;
        const float cy = (float) win.getY() + 10.0f + (float) i * 14.0f;
        g.setColour (juce::Colours::white.withAlpha (juce::jmax (0.15f, 0.85f - rain * 0.6f)));
        g.fillEllipse (cx, cy, 22.0f, 8.0f);
        g.fillEllipse (cx + 6.0f, cy - 4.0f, 14.0f, 9.0f);
    }
    if (rain > 0.05f)
    {
        g.setColour (juce::Colour (0xff3b4048).withAlpha (rain * 0.9f));
        g.fillRect (win.getX(), win.getY(), win.getWidth(), 12);
        for (int i = 0; i < 6; ++i)
            g.fillEllipse ((float) win.getX() + (float) i * 22.0f - 6.0f, (float) win.getY() + 4.0f, 26.0f, 14.0f);
    }

    // Shift -> birds
    for (int i = 0; i < 3; ++i)
    {
        const float bx = birdX[i];
        const float by = (float) win.getY() + 38.0f + (float) i * 9.0f - birdLift + std::sin (t * 2.0f + (float) i) * 2.0f;
        const float flap = std::sin (t * 9.0f + (float) i * 2.0f) * 2.5f;
        g.setColour (juce::Colour (0xff1c1c22));
        g.drawLine (bx - 4.0f, by - flap, bx, by, 1.6f);
        g.drawLine (bx, by, bx + 4.0f, by - flap, 1.6f);
    }

    // grass
    g.setColour (juce::Colour (0xff3f7d3a));
    g.fillRect (win.getX(), win.getBottom() - 14, win.getWidth(), 14);
    g.setColour (juce::Colour (0xff4f9a46));
    g.fillEllipse ((float) win.getX() - 10.0f, (float) win.getBottom() - 20.0f, 70.0f, 14.0f);
    g.fillEllipse ((float) win.getX() + 60.0f, (float) win.getBottom() - 18.0f, 70.0f, 12.0f);

    // Rain
    {
        const int nd = (int) (rain * (float) drops.size());
        g.setColour (juce::Colour (0xffaed8ff).withAlpha (0.8f));
        for (int i = 0; i < nd; ++i)
            g.drawLine (drops[(size_t) i].x, drops[(size_t) i].y, drops[(size_t) i].x - 1.0f, drops[(size_t) i].y + 3.5f, 1.0f);
    }

    // Granular -> wind and blowing leaves
    for (const auto& l : leaves)
    {
        juce::Path p;
        p.addEllipse (-l.size, -l.size * 0.4f, l.size * 2.0f, l.size * 0.8f);
        p.applyTransform (juce::AffineTransform::rotation (l.rot).translated (l.x, l.y));
        g.setColour (l.col);
        g.fillPath (p);
    }
    if (windPower > 0.05f)
    {
        g.setColour (juce::Colours::white.withAlpha (0.25f * windPower));
        for (int i = 0; i < 4; ++i)
        {
            const float wx = (float) win.getX() + std::fmod (t * (50.0f + (float) i * 20.0f) + (float) i * 31.0f, (float) win.getWidth() + 30.0f) - 15.0f;
            g.drawLine (wx, (float) win.getY() + 12.0f + (float) i * 15.0f, wx + 10.0f + windPower * 14.0f, (float) win.getY() + 12.0f + (float) i * 15.0f, 1.0f);
        }
    }

    // raindrops on the glass
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    for (int i = 0; i < (int) (rain * 14.0f); ++i)
        g.fillEllipse ((float) win.getX() + (float) ((i * 41) % win.getWidth()),
                       (float) win.getY() + std::fmod (t * 6.0f + (float) i * 13.0f, (float) win.getHeight()), 2.0f, 3.0f);

    g.restoreState();

    // ---- window frame and sill
    g.setColour (juce::Colour (0xff7a5230));
    g.drawRect (win.expanded (2), 3);
    g.fillRect (win.getCentreX() - 1, win.getY(), 2, win.getHeight());
    g.fillRect (win.getX(), win.getY() + 38, win.getWidth(), 2);
    g.fillRect (win.getX() - 6, win.getBottom() + 2, win.getWidth() + 12, 4);

    // ---- floor
    g.setColour (juce::Colour (0xff2a1f2a));
    g.fillRect (0, floorY, LW, LH - floorY);
    g.setColour (juce::Colour (0xff4a3548));
    g.fillRect (0, floorY, LW, 2);

    // ---- the plant (grows with volume)
    const float potX = 88.0f, potTop = (float) floorY - 17.0f;
    const float Hs = 18.0f + growthDraw * 72.0f;
    const float sway = std::sin (t * 1.6f) * (0.8f + windPower * 4.0f);
    const int nPairs = 2 + (int) (growthDraw * 6.0f);

    auto stemX = [&] (float frac) { return potX + sway * frac * frac * 1.5f; };

    juce::Path stem;
    stem.startNewSubPath (potX, potTop);
    for (int i = 1; i <= 12; ++i)
    {
        const float f = (float) i / 12.0f;
        stem.lineTo (stemX (f), potTop - Hs * f);
    }
    g.setColour (juce::Colour (0xff2f7d32));
    g.strokePath (stem, juce::PathStrokeType (2.5f));

    std::vector<juce::Point<float>> tips;
    for (int j = 0; j < nPairs; ++j)
    {
        const float frac = ((float) j + 1.0f) / ((float) nPairs + 1.0f);
        const float bx = stemX (frac), by = potTop - Hs * frac;
        const float len = (11.0f + (1.0f - frac) * 8.0f) * (0.7f + 0.3f * growthDraw) * (1.0f + 0.1f * lvl);
        const float wid = len * 0.42f;
        const float flutter = std::sin (t * 2.0f + (float) j) * windPower * 0.14f + sway * 0.03f;

        for (int side = 0; side < 2; ++side)
        {
            const float ang = side == 0 ? kPi + 0.55f + flutter : -0.55f + flutter;
            juce::Path leaf;
            leaf.addEllipse (0.0f, -wid * 0.5f, len, wid);
            leaf.applyTransform (juce::AffineTransform::rotation (ang).translated (bx, by));
            g.setColour (((j + side) % 2) ? juce::Colour (0xff3fa04a) : juce::Colour (0xff2f8a3c));
            g.fillPath (leaf);
            tips.push_back ({ bx + std::cos (ang) * len, by + std::sin (ang) * len });
        }
    }

    // Color -> flowers bloom (hue follows the key)
    auto drawFlower = [&g, this] (float cx, float cy, float amt, juce::Colour c)
    {
        if (amt < 0.05f) return;
        const float pr = 1.9f * amt, orad = 2.8f * amt;
        g.setColour (c);
        for (int k = 0; k < 5; ++k)
        {
            const float a = (float) k * 2.0f * kPi / 5.0f + t * 0.3f;
            g.fillEllipse (cx + std::cos (a) * orad - pr, cy + std::sin (a) * orad - pr, pr * 2.0f, pr * 2.0f);
        }
        g.setColour (juce::Colour (0xffffd34a));
        g.fillEllipse (cx - 1.4f * amt, cy - 1.4f * amt, 2.8f * amt, 2.8f * amt);
    };

    for (int i = 0; i < 6; ++i)
    {
        const auto c = juce::Colour::fromHSV (std::fmod ((float) root / 12.0f + 0.07f * (float) i, 1.0f), 0.65f, 1.0f, 1.0f);
        if (i == 0)
            drawFlower (stemX (1.0f), potTop - Hs - 2.0f, bloom[0], c);
        else
        {
            const int idx = (int) tips.size() - i;
            if (idx >= 0) drawFlower (tips[(size_t) idx].x, tips[(size_t) idx].y, bloom[(size_t) i], c);
        }
    }

    // pot
    g.setColour (juce::Colour (0xffb5562e));
    juce::Path pot;
    pot.startNewSubPath (potX - 13.0f, potTop + 5.0f);
    pot.lineTo (potX + 13.0f, potTop + 5.0f);
    pot.lineTo (potX + 10.0f, (float) floorY);
    pot.lineTo (potX - 10.0f, (float) floorY);
    pot.closeSubPath();
    g.fillPath (pot);
    g.setColour (juce::Colour (0xffc9683c));
    g.fillRect (potX - 16.0f, potTop, 32.0f, 5.0f);

    // ---- key display: the notes of the chosen key light up on the floor keyboard
    {
        const auto& scl = BotanicaAudioProcessor::scaleIntervals (scaleIdx);
        for (int i = 0; i < 12; ++i)
        {
            const int rel = ((i - root) % 12 + 12) % 12;
            bool inKey = false;
            for (int s : scl) if (s == rel) inKey = true;

            juce::Colour c (0xff25252b);
            if (inKey)
                c = juce::Colour::fromHSV (std::fmod ((float) root / 12.0f + 0.07f * (float) ((rel * 5) % 6), 1.0f), 0.55f, 1.0f, 1.0f)
                        .withMultipliedBrightness (0.55f + 0.45f * lvl);
            if (rel == 0) c = juce::Colours::white;

            g.setColour (c);
            g.fillRect (22 + i * 12, floorY + 6, 10, 12);
        }
    }

    // ---- Saturate -> sunlight pours into the room
    if (sat > 0.01f)
    {
        g.fillAll (juce::Colour (0xffffb347).withAlpha (sat * 0.10f));

        juce::Path beam;
        beam.startNewSubPath ((float) win.getX(), (float) win.getY() + 6.0f);
        beam.lineTo ((float) win.getX(), (float) win.getBottom());
        beam.lineTo (95.0f, (float) floorY);
        beam.lineTo (28.0f, (float) floorY - 34.0f);
        beam.closeSubPath();
        g.setColour (juce::Colour (0xffffd96a).withAlpha (0.10f + 0.25f * sat));
        g.fillPath (beam);

        juce::Path beam2;
        beam2.startNewSubPath ((float) win.getX() + 30.0f, (float) win.getBottom());
        beam2.lineTo ((float) win.getX() + 4.0f, (float) win.getBottom());
        beam2.lineTo (120.0f, (float) floorY);
        beam2.lineTo (150.0f, (float) floorY);
        beam2.closeSubPath();
        g.setColour (juce::Colour (0xffffe9a0).withAlpha (0.06f + 0.14f * sat));
        g.fillPath (beam2);
    }

    (void) shift;
}
