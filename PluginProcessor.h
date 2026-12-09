#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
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
    double getTailLengthSeconds() const override { return 3.0; }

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

    // read by the editor to drive the greenhouse animation
    std::atomic<float> uiLevel { 0.0f };
    std::atomic<int>   uiGrainCount { 0 };

private:
    static constexpr int fftOrder = 11;
    static constexpr int fftSize  = 1 << fftOrder;     // 2048
    static constexpr int hop      = fftSize / 4;       // 75% overlap
    static constexpr int numBins  = fftSize / 2 + 1;

    struct SpecChan
    {
        std::array<float, fftSize> inRing {};
        std::array<float, fftSize> outAccum {};
        std::array<float, numBins> lastPhase {};
        std::array<float, numBins> sumPhase {};
    };

    struct Grain
    {
        bool   active = false;
        double pos = 0.0, inc = 1.0;
        int    age = 0, len = 1;
        float  gL = 1.0f, gR = 1.0f;
    };

    void processFrame (int ch);
    void rebuildKeyTable (int root, int scaleIdx);
    float snapShift (float semis) const;
    void spawnGrain (int baseLen, float scatter, float pitchSpread, float glitch);
    void setParam (const juce::String& id, float plainValue);

    double sr = 44100.0;

    // spectral engine
    juce::dsp::FFT fft { fftOrder };
    std::array<float, fftSize> window {};
    std::array<float, 2 * fftSize> fftData {};
    std::array<float, numBins> anaMagn {}, anaFreq {}, synMagn {}, synFreq {}, keyClose {};
    std::array<SpecChan, 2> spec;
    std::array<std::vector<float>, 2> dryRing;
    int inPos = 0, outPos = 0, dryPos = 0, hopCounter = 0;
    float ifftScale = 1.0f;
    float curRatio = 1.0f, curColor = 0.0f;
    int cachedRoot = -1, cachedScale = -1;
    std::vector<int> allowed;   // semitone shifts (-12..12) that stay inside the key

    // granular engine
    std::array<std::vector<float>, 2> grainBuf;
    int grainLen = 1, gWrite = 0;
    std::array<Grain, 48> grains;
    float spawnCountdown = 0.0f;
    double lastStart = -1.0;
    int lastLen = 1;
    juce::Random rng;

    // saturate / crush / rain / mix
    float crushHold[2] {}, crushCtr[2] {};
    juce::Reverb reverb;
    juce::SmoothedValue<float> satSm, mixSm;
    juce::AudioBuffer<float> wetBuf, dryBuf, rvbBuf;

    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BotanicaAudioProcessor)
};
