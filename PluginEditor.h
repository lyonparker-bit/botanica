#pragma once
#include "PluginProcessor.h"
#include <array>
#include <vector>

namespace botanica
{
    inline const juce::Colour rose  { 0xffd9ac96 };
    inline const juce::Colour pearl { 0xfff3e8ff };

    // four-pointed sparkle star, the ornament used all through the artwork
    inline void addStar (juce::Path& p, float cx, float cy, float sz)
    {
        p.startNewSubPath (cx, cy - sz);
        p.quadraticTo (cx, cy, cx + sz, cy);
        p.quadraticTo (cx, cy, cx, cy + sz);
        p.quadraticTo (cx, cy, cx - sz, cy);
        p.quadraticTo (cx, cy, cx, cy - sz);
        p.closeSubPath();
    }

    inline juce::Font caps (float size, float kerning = 0.18f)
    {
        juce::Font f (juce::FontOptions ("Georgia", size, juce::Font::plain));
        f.setExtraKerningFactor (kerning);
        return f;
    }
}

//==============================================================================
class OrnateLookAndFeel : public juce::LookAndFeel_V4
{
public:
    OrnateLookAndFeel()
    {
        using namespace botanica;
        setColour (juce::ComboBox::textColourId, rose);
        setColour (juce::ComboBox::backgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
        setColour (juce::ComboBox::arrowColourId, rose);
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xf0120f18));
        setColour (juce::PopupMenu::textColourId, rose);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff2b2233));
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float a0, float a1, juce::Slider& s) override
    {
        using namespace botanica;
        const auto c = juce::Rectangle<int> (x, y, w, h).toFloat().getCentre();
        const float R = (float) juce::jmin (w, h) * 0.5f;
        const float rBody = R * 0.60f, rRing = R * 0.78f;
        const bool active = s.isMouseOverOrDragging();
        const float twoPi = juce::MathConstants<float>::twoPi;
        const float ang = a0 + pos * (a1 - a0);

        // sparkle stars at the four compass points
        g.setColour (rose.withAlpha (active ? 0.95f : 0.7f));
        for (int i = 0; i < 4; ++i)
        {
            juce::Path st;
            const float a = (float) i * juce::MathConstants<float>::halfPi;
            addStar (st, c.x + std::sin (a) * R * 0.96f, c.y - std::cos (a) * R * 0.96f, R * 0.13f);
            g.fillPath (st);
        }

        // thin ring and ticks
        g.setColour (rose.withAlpha (0.30f));
        g.drawEllipse (c.x - rRing, c.y - rRing, rRing * 2.0f, rRing * 2.0f, 1.0f);
        for (int i = 0; i <= 20; ++i)
        {
            const float a = a0 + (a1 - a0) * (float) i / 20.0f;
            const float r0 = rRing + 2.0f, r1 = rRing + (i % 5 == 0 ? 6.0f : 4.0f);
            g.setColour (rose.withAlpha ((float) i / 20.0f <= pos + 0.001f ? 0.8f : 0.3f));
            g.drawLine (c.x + std::sin (a) * r0, c.y - std::cos (a) * r0, c.x + std::sin (a) * r1, c.y - std::cos (a) * r1, 1.0f);
        }

        // glowing value arc
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, rRing, rRing, 0.0f, a0, ang, true);
        g.setColour (juce::Colour (0xffc9b6ff).withAlpha (active ? 0.38f : 0.22f));
        g.strokePath (arc, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (pearl.withAlpha (0.95f));
        g.strokePath (arc, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // metal body
        juce::ColourGradient body (juce::Colour (0xff4a4654), c.x - rBody * 0.4f, c.y - rBody * 0.5f,
                                   juce::Colour (0xff0b0a0f), c.x + rBody * 0.6f, c.y + rBody * 0.7f, false);
        g.setGradientFill (body);
        g.fillEllipse (c.x - rBody, c.y - rBody, rBody * 2.0f, rBody * 2.0f);

        for (int i = 0; i < 12; ++i)                      // brushed facets
        {
            const float t0 = twoPi * (float) i / 12.0f, t1 = twoPi * (float) (i + 1) / 12.0f;
            juce::Path wedge;
            wedge.startNewSubPath (c);
            wedge.lineTo (c.x + std::sin (t0) * rBody * 0.97f, c.y - std::cos (t0) * rBody * 0.97f);
            wedge.lineTo (c.x + std::sin (t1) * rBody * 0.97f, c.y - std::cos (t1) * rBody * 0.97f);
            wedge.closeSubPath();
            g.setColour (juce::Colours::white.withAlpha ((i % 2) ? 0.07f : 0.0f));
            g.fillPath (wedge);
        }

        g.setColour (rose.withAlpha (0.55f));
        g.drawEllipse (c.x - rBody, c.y - rBody, rBody * 2.0f, rBody * 2.0f, 1.5f);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.drawEllipse (c.x - rBody * 0.86f, c.y - rBody * 0.86f, rBody * 1.72f, rBody * 1.72f, 1.0f);

        juce::Path hi;                                    // soft highlight, upper left
        hi.addCentredArc (c.x, c.y, rBody * 0.92f, rBody * 0.92f, 0.0f, -1.9f, -0.7f, true);
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.strokePath (hi, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // pointer
        g.setColour (pearl);
        g.drawLine (c.x + std::sin (ang) * rBody * 0.18f, c.y - std::cos (ang) * rBody * 0.18f,
                    c.x + std::sin (ang) * rBody * 0.92f, c.y - std::cos (ang) * rBody * 0.92f, 2.0f);
        g.setColour (juce::Colour (0xff0b0a0f));
        g.fillEllipse (c.x - rBody * 0.14f, c.y - rBody * 0.14f, rBody * 0.28f, rBody * 0.28f);
    }

    int getSliderThumbRadius (juce::Slider&) override { return 6; }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                           float, float, juce::Slider::SliderStyle, juce::Slider& s) override
    {
        using namespace botanica;
        const float cx = (float) x + (float) width * 0.5f;
        const float top = (float) y, bot = (float) (y + height);
        const float mid = (top + bot) * 0.5f;
        const bool active = s.isMouseOverOrDragging();

        g.setColour (rose.withAlpha (0.30f));
        g.drawLine (cx, top, cx, bot, 1.2f);
        g.setColour (rose.withAlpha (0.9f));
        g.drawLine (cx - 5.0f, mid, cx + 5.0f, mid, 1.0f);
        g.setColour (pearl.withAlpha (0.85f));
        g.drawLine (cx, mid, cx, sliderPos, 2.0f);

        juce::ColourGradient glow (juce::Colour (0xffffe6d2).withAlpha (active ? 0.7f : 0.5f), cx, sliderPos,
                                   juce::Colour (0xffffe6d2).withAlpha (0.0f), cx + 24.0f, sliderPos, true);
        g.setGradientFill (glow);
        g.fillEllipse (cx - 24.0f, sliderPos - 24.0f, 48.0f, 48.0f);

        juce::Path st;
        addStar (st, cx, sliderPos, active ? 13.0f : 11.0f);
        g.setColour (juce::Colour (0xffffe9d6));
        g.fillPath (st);
        g.setColour (juce::Colours::white);
        g.fillEllipse (cx - 3.0f, sliderPos - 3.0f, 6.0f, 6.0f);
    }

    void drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox&) override
    {
        using namespace botanica;
        g.setColour (rose.withAlpha (0.35f));
        g.drawLine (0.0f, (float) height - 1.0f, (float) width, (float) height - 1.0f, 1.0f);
        juce::Path tri;
        const float ax = (float) width - 12.0f, ay = (float) height * 0.5f;
        tri.addTriangle (ax - 4.0f, ay - 2.5f, ax + 4.0f, ay - 2.5f, ax, ay + 3.0f);
        g.setColour (rose.withAlpha (0.9f));
        g.fillPath (tri);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return botanica::caps (14.0f, 0.12f); }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (0, 0, box.getWidth() - 20, box.getHeight());
        label.setFont (getComboBoxFont (box));
    }

    juce::Font getPopupMenuFont() override { return botanica::caps (15.0f, 0.06f); }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool) override
    {
        using namespace botanica;
        const bool on = b.getToggleState();
        const float h = (float) b.getHeight();
        juce::Path st;
        addStar (st, h * 0.5f, h * 0.5f, on ? h * 0.42f : h * 0.30f);
        if (on)
        {
            juce::ColourGradient gl (juce::Colour (0xffffe6d2).withAlpha (0.6f), h * 0.5f, h * 0.5f,
                                     juce::Colour (0xffffe6d2).withAlpha (0.0f), h * 1.3f, h * 0.5f, true);
            g.setGradientFill (gl);
            g.fillEllipse (-h * 0.3f, -h * 0.3f, h * 1.6f, h * 1.6f);
        }
        g.setColour (on ? juce::Colour (0xffffe9d6) : rose.withAlpha (highlighted ? 0.8f : 0.5f));
        g.fillPath (st);
        g.setFont (caps (13.0f, 0.2f));
        g.setColour (on ? juce::Colour (0xffffe9d6) : rose.withAlpha (0.75f));
        g.drawText (b.getButtonText(), (int) (h * 1.1f), 0, b.getWidth() - (int) (h * 1.1f), b.getHeight(), juce::Justification::centredLeft);
    }
};

//==============================================================================
class BotanicaAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     private juce::Timer
{
public:
    explicit BotanicaAudioProcessorEditor (BotanicaAudioProcessor&);
    ~BotanicaAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void drawScene (juce::Graphics&, float s);
    void drawUi (juce::Graphics&, float s);
    void drawTooltip (juce::Graphics&, juce::Point<float> anchor, const juce::String& name,
                      const juce::String& value, const juce::String& sub);
    int  hitObject (juce::Point<float> p) const;
    void spawnLeaf();

    float param (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }
    float norm (const char* id) const { return proc.apvts.getParameter (id)->getValue(); }

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        juce::Slider slider;
        std::unique_ptr<SliderAttachment> att;
        const char* id = ""; const char* name = ""; const char* sub = "";
        float cx = 0.0f, cy = 0.0f;                 // centre in artwork coordinates
    };

    struct Obj
    {
        const char* id; const char* name; const char* sub;
        bool circle; juce::Point<float> c; float r; juce::Rectangle<float> rect;
        int dir;                                    // 0 drag up, 1 drag down, 2 drag right
    };

    struct Leaf  { float x, y, vx, vy, rot, vr, size; juce::Colour col; };
    struct Drop  { float x, y, vy; };
    struct Spark { float x, y, vx, vy, life, max, size; };

    OrnateLookAndFeel look;
    BotanicaAudioProcessor& proc;
    juce::Image bgImage, sceneImg;

    std::array<Knob, 8> knobs;
    juce::Slider wander { juce::Slider::LinearVertical, juce::Slider::NoTextBox };
    std::unique_ptr<SliderAttachment> wanderAtt;
    juce::ComboBox presetBox, rootBox, scaleBox;
    juce::ToggleButton snapButton { "SNAP" };
    std::unique_ptr<ComboAttachment> rootAtt, scaleAtt;
    std::unique_ptr<ButtonAttachment> snapAtt;

    std::vector<Obj> objs;
    int hoverObj = -1, dragObj = -1;
    float dragStartNorm = 0.0f;
    juce::Point<float> dragStart;

    std::vector<Leaf> leaves;
    std::vector<Spark> sparks, embers;
    std::array<Drop, 100> drops;
    std::array<float, 40> wfX {}, wfS {}, wfL {};
    std::array<float, 14> ffX {}, ffY {}, ffP {};
    std::array<float, 70> moteX {}, moteY {}, moteP {};
    float t = 0.0f, lvl = 0.0f;
    int lastGrainCount = 0;
    juce::Random rng;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BotanicaAudioProcessorEditor)
};
