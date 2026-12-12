#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "SpectralEngine.h"
#include <array>
#include <atomic>
#include <vector>

class BotanicaAudioProcessor : public juce::AudioProcessor
{
public:
    BotanicaAudioProcessor();
    ~BotanicaAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Botanica"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static juce::StringArray rootNames();
    static juce::StringArray scaleNames();
    static const std::vector<int>& scaleIntervals (int scaleIndex);

    juce::AudioProcessorValueTreeState apvts;

    // read by the editor to drive the animation
    std::atomic<float> uiLevel { 0.0f };
    std::atomic<int>   uiGrainCount { 0 };

private:
    static constexpr int fftSize = SpectralEngine::fftSize;
    static constexpr int numBins = SpectralEngine::numBins;

    struct Grain
    {
        bool   active = false;
        double pos = 0.0, inc = 1.0;
        int    age = 0, len = 1;
        float  gL = 1.0f, gR = 1.0f;
    };

    void rebuildKeyTable (int root, int scaleIdx);
    float snapShift (float semis) const;
    void spawnGrain (int baseLen, float scatter, float pitchSpread, float glitch);
    void setParam (const juce::String& id, float plainValue);

    double sr = 44100.0;

    // spectral: main path (Wander) and the shimmer feedback path
    std::array<SpectralEngine, 2> specMain, specShim;
    std::array<float, numBins> keyClose {};
    std::vector<int> allowed;
    int cachedRoot = -1, cachedScale = -1;
    std::array<std::vector<float>, 2> dryRing;
    int dryPos = 0;

    // granular
    std::array<std::vector<float>, 2> grainBuf;
    int grainLen = 1, gWrite = 0;
    std::array<Grain, 48> grains;
    float spawnCountdown = 0.0f;
    double lastStart = -1.0;
    int lastLen = 1;
    juce::Random rng;

    // saturate / crush
    float crushHold[2] {}, crushCtr[2] {};
    juce::SmoothedValue<float> satSm, mixSm, dlyTimeSm;

    // cascade (tempo-synced ping-pong echo)
    std::array<std::vector<float>, 2> dlyBuf;
    int dlyLen = 1, dlyWrite = 0;
    float dlyLP[2] {};

    // haze (background-izer)
    float hazeLP1[2] {}, hazeLP2[2] {};

    // reverb with shimmer feedback
    juce::Reverb reverb;
    std::array<std::vector<float>, 2> shimRing;
    int shimLen = 1, shimW = 0, shimR = 0;
    float shimLP[2] {};

    juce::AudioBuffer<float> wetBuf, dryBuf, rvbBuf;
    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BotanicaAudioProcessor)
};
