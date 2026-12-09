#pragma once
#include "PluginProcessor.h"
#include <array>
#include <vector>

class BotanicaAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     private juce::Timer
{
public:
    explicit BotanicaAudioProcessorEditor (BotanicaAudioProcessor&);
    ~BotanicaAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void renderScene();
    void spawnLeaf();

    float param (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label  label;
        std::unique_ptr<SliderAttachment> attachment;
    };

    struct Leaf  { float x, y, vx, vy, rot, vr, size; juce::Colour col; };
    struct Drop  { float x, y, vy; };
    struct Strip { int sy, sh, dx; };

    BotanicaAudioProcessor& proc;
    std::array<Knob, 12> knobs;
    juce::ComboBox presetBox, rootBox, scaleBox;
    juce::ToggleButton snapButton { "Snap" };
    std::unique_ptr<ComboAttachment> rootAtt, scaleAtt;
    std::unique_ptr<ButtonAttachment> snapAtt;

    // the scene is drawn small (LW x LH) and scaled up 2x for the chunky pixel look
    static constexpr int LW = 330, LH = 135, SC = 2;
    juce::Image sceneImg, finalImg;
    juce::Rectangle<int> sceneArea;

    std::vector<Leaf>  leaves;
    std::array<Drop, 90> drops;
    std::vector<Strip> strips;
    std::array<float, 6> bloom {};
    float birdX[3] { 200.0f, 245.0f, 285.0f };
    float birdLift = 0.0f;
    float lvl = 0.0f, growth = 0.0f, t = 0.0f;
    int lastGrainCount = 0, glitchFrames = 0;
    juce::Random rng;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BotanicaAudioProcessorEditor)
};
