#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>

// One channel of STFT processing: phase-vocoder pitch shift plus "in the key" emphasis.
// Latency is exactly fftSize samples.
class SpectralEngine
{
public:
    static constexpr int fftOrder = 11;
    static constexpr int fftSize  = 1 << fftOrder;     // 2048
    static constexpr int hop      = fftSize / 4;       // 75% overlap
    static constexpr int numBins  = fftSize / 2 + 1;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (int i = 0; i < fftSize; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) fftSize);

        // measure what forward + inverse does to level so this works on any JUCE FFT backend
        fftData.fill (0.0f);
        fftData[0] = 1.0f;
        fft.performRealOnlyForwardTransform (fftData.data());
        fft.performRealOnlyInverseTransform (fftData.data());
        ifftScale = fftData[0] > 1.0e-6f ? 1.0f / fftData[0] : 1.0f;
        reset();
    }

    void setCompensate (bool c) { compensate = c; }

    void reset()
    {
        inRing.fill (0.0f);  outAccum.fill (0.0f);
        lastPhase.fill (0.0f);  sumPhase.fill (0.0f);
        inPos = outPos = hopCounter = 0;
    }

    // keyClose: per-bin closeness (0..1) to the chosen key, may be nullptr
    float process (float in, float ratio, float color, const float* keyClose)
    {
        inRing[(size_t) inPos] = in;
        const float out = outAccum[(size_t) outPos];
        outAccum[(size_t) outPos] = 0.0f;
        inPos  = (inPos + 1) % fftSize;
        outPos = (outPos + 1) % fftSize;

        if (++hopCounter >= hop)
        {
            hopCounter = 0;
            processFrame (ratio, color, keyClose);
        }
        return out;
    }

private:
    void processFrame (float ratio, float color, const float* keyClose)
    {
        const float twoPi = juce::MathConstants<float>::twoPi;

        for (int i = 0; i < fftSize; ++i)
            fftData[(size_t) i] = inRing[(size_t) ((inPos + i) % fftSize)] * window[(size_t) i];
        std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);

        fft.performRealOnlyForwardTransform (fftData.data());

        const float freqPerBin = (float) (sr / (double) fftSize);
        const float expct = twoPi * (float) hop / (float) fftSize;
        const float osamp = (float) (fftSize / hop);

        for (int k = 0; k < numBins; ++k)
        {
            const float re = fftData[(size_t) (2 * k)], im = fftData[(size_t) (2 * k + 1)];
            const float phase = std::atan2 (im, re);

            float delta = phase - lastPhase[(size_t) k];
            lastPhase[(size_t) k] = phase;
            delta -= (float) k * expct;
            delta -= twoPi * std::round (delta / twoPi);

            anaMagn[(size_t) k] = std::sqrt (re * re + im * im);
            anaFreq[(size_t) k] = ((float) k + osamp * delta / twoPi) * freqPerBin;
        }

        synMagn.fill (0.0f);
        synFreq.fill (0.0f);
        for (int k = 0; k < numBins; ++k)
        {
            const int idx = (int) ((float) k * ratio + 0.5f);
            if (idx >= 0 && idx < numBins)
            {
                synMagn[(size_t) idx] += anaMagn[(size_t) k];
                synFreq[(size_t) idx] = anaFreq[(size_t) k] * ratio;
            }
        }

        if (keyClose != nullptr && color > 0.001f)
        {
            const float lo = 0.25f, hi = 4.0f;
            for (int k = 0; k < numBins; ++k)
            {
                const float target = lo + (hi - lo) * keyClose[k];
                synMagn[(size_t) k] *= 1.0f + color * (target - 1.0f);
            }
        }

        for (int k = 0; k < numBins; ++k)
        {
            float tmp = synFreq[(size_t) k] / freqPerBin - (float) k;
            tmp = twoPi * tmp / osamp + (float) k * expct;
            sumPhase[(size_t) k] = std::remainder (sumPhase[(size_t) k] + tmp, twoPi);

            const float ph = sumPhase[(size_t) k];
            fftData[(size_t) (2 * k)]     = synMagn[(size_t) k] * std::cos (ph);
            fftData[(size_t) (2 * k + 1)] = synMagn[(size_t) k] * std::sin (ph);
        }
        fftData[1] = 0.0f;
        fftData[(size_t) (2 * (numBins - 1) + 1)] = 0.0f;

        fft.performRealOnlyInverseTransform (fftData.data());

        // shifted audio comes out quieter (bins spread out), so make up the measured loss
        float comp = 1.0f;
        if (compensate && std::abs (ratio - 1.0f) > 1.0e-4f)
        {
            const float l2 = std::log2 (ratio);
            const float dB = l2 > 0.0f ? 3.7f + 2.8f * juce::jmin (1.0f, l2)
                                       : 2.8f * (1.0f - juce::jmin (1.0f, -l2));
            comp = std::pow (10.0f, dB / 20.0f);
        }
        const float outScale = ifftScale / 1.5f * comp;   // Hann^2 overlapped 4x sums to 1.5
        for (int i = 0; i < fftSize; ++i)
            outAccum[(size_t) ((outPos + i) % fftSize)] += fftData[(size_t) i] * window[(size_t) i] * outScale;
    }

    double sr = 44100.0;
    juce::dsp::FFT fft { fftOrder };
    std::array<float, fftSize> window {}, inRing {}, outAccum {};
    std::array<float, 2 * fftSize> fftData {};
    std::array<float, numBins> lastPhase {}, sumPhase {}, anaMagn {}, anaFreq {}, synMagn {}, synFreq {};
    int inPos = 0, outPos = 0, hopCounter = 0;
    float ifftScale = 1.0f;
    bool compensate = true;
};
