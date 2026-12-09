#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

namespace
{
    struct Preset
    {
        const char* name;
        int   root, scale;
        float color, shift;
        int   snap;
        float gmix, gdens, gsize, gscat, gpitch, gglitch, sat, crush, rain, mix;
    };

    const Preset presets[] =
    {
        //  name              root scale color  shift snap gmix   gdens  gsize  gscat  gpitch gglch sat    crush  rain   mix
        { "Init Sprout",       0, 0,   0.40f,  0.f, 0,  0.30f, 0.40f, 0.45f, 0.40f, 0.20f, 0.10f, 0.10f, 0.00f, 0.10f, 0.60f },
        { "Greenhouse",        0, 0,   0.70f,  0.f, 0,  0.50f, 0.60f, 0.50f, 0.50f, 0.35f, 0.15f, 0.25f, 0.00f, 0.30f, 0.75f },
        { "Monsoon",           9, 1,   0.50f, -5.f, 1,  0.60f, 0.80f, 0.30f, 0.70f, 0.40f, 0.30f, 0.30f, 0.10f, 0.85f, 0.80f },
        { "Glitch Garden",     2, 2,   0.90f,  7.f, 1,  0.80f, 0.90f, 0.15f, 0.90f, 0.70f, 0.90f, 0.50f, 0.45f, 0.15f, 0.85f },
        { "Pixel Meadow",      7, 6,   0.80f, 12.f, 1,  0.50f, 0.50f, 0.25f, 0.40f, 0.50f, 0.50f, 0.20f, 0.80f, 0.00f, 0.70f },
    };
    constexpr int numPresets = (int) (sizeof (presets) / sizeof (presets[0]));
}

//==============================================================================
juce::StringArray BotanicaAudioProcessor::rootNames()
{
    return { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
}

juce::StringArray BotanicaAudioProcessor::scaleNames()
{
    return { "Major", "Minor", "Dorian", "Phrygian", "Lydian", "Mixolydian",
             "Pent Major", "Pent Minor", "Harm Minor", "Whole Tone" };
}

const std::vector<int>& BotanicaAudioProcessor::scaleIntervals (int idx)
{
    static const std::vector<std::vector<int>> s = {
        { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 3, 5, 7, 9, 10 },
        { 0, 1, 3, 5, 7, 8, 10 }, { 0, 2, 4, 6, 7, 9, 11 }, { 0, 2, 4, 5, 7, 9, 10 },
        { 0, 2, 4, 7, 9 },        { 0, 3, 5, 7, 10 },        { 0, 2, 3, 5, 7, 8, 11 },
        { 0, 2, 4, 6, 8, 10 } };
    return s[(size_t) juce::jlimit (0, (int) s.size() - 1, idx)];
}

juce::AudioProcessorValueTreeState::ParameterLayout BotanicaAudioProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto addF = [&p] (const char* id, const char* name, float lo, float hi, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
                                                            NormalisableRange<float> (lo, hi), def));
    };

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "root", 1 }, "Key", rootNames(), 0));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Scale", scaleNames(), 0));
    p.push_back (std::make_unique<AudioParameterBool>   (ParameterID { "snap", 1 }, "Snap Shift To Key", false));

    addF ("color",   "Color",        0.f, 1.f,  0.4f);
    addF ("shift",   "Shift",      -12.f, 12.f, 0.f);
    addF ("sat",     "Saturate",     0.f, 1.f,  0.1f);
    addF ("crush",   "Crush",        0.f, 1.f,  0.f);
    addF ("rain",    "Rain (Wet)",   0.f, 1.f,  0.1f);
    addF ("mix",     "Mix",          0.f, 1.f,  0.6f);
    addF ("gmix",    "Grain Mix",    0.f, 1.f,  0.3f);
    addF ("gdens",   "Density",      0.f, 1.f,  0.4f);
    addF ("gsize",   "Size",         0.f, 1.f,  0.45f);
    addF ("gscat",   "Scatter",      0.f, 1.f,  0.4f);
    addF ("gpitch",  "Pitch Spread", 0.f, 1.f,  0.2f);
    addF ("gglitch", "Glitch",       0.f, 1.f,  0.1f);

    return { p.begin(), p.end() };
}

BotanicaAudioProcessor::BotanicaAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
}

//==============================================================================
void BotanicaAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;

    for (int i = 0; i < fftSize; ++i)
        window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) fftSize);

    // Measure what a forward+inverse round trip does to level, so the output is correct on any JUCE FFT backend
    fftData.fill (0.0f);
    fftData[0] = 1.0f;
    fft.performRealOnlyForwardTransform (fftData.data());
    fft.performRealOnlyInverseTransform (fftData.data());
    ifftScale = fftData[0] > 1.0e-6f ? 1.0f / fftData[0] : 1.0f;

    for (auto& s : spec)
    {
        s.inRing.fill (0.0f);  s.outAccum.fill (0.0f);
        s.lastPhase.fill (0.0f);  s.sumPhase.fill (0.0f);
    }
    inPos = outPos = dryPos = hopCounter = 0;
    for (auto& d : dryRing) d.assign ((size_t) fftSize, 0.0f);

    grainLen = (int) (sampleRate * 4.0);
    for (auto& b : grainBuf) b.assign ((size_t) grainLen, 0.0f);
    gWrite = 0;
    for (auto& g : grains) g.active = false;
    spawnCountdown = 0.0f;
    lastStart = -1.0;

    crushHold[0] = crushHold[1] = crushCtr[0] = crushCtr[1] = 0.0f;
    reverb.setSampleRate (sampleRate);
    reverb.reset();

    satSm.reset (sampleRate, 0.03);  satSm.setCurrentAndTargetValue (*apvts.getRawParameterValue ("sat"));
    mixSm.reset (sampleRate, 0.03);  mixSm.setCurrentAndTargetValue (*apvts.getRawParameterValue ("mix"));

    wetBuf.setSize (2, samplesPerBlock);
    dryBuf.setSize (2, samplesPerBlock);
    rvbBuf.setSize (2, samplesPerBlock);

    cachedRoot = cachedScale = -1;
    setLatencySamples (fftSize);
}

bool BotanicaAudioProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && l.getMainInputChannelSet()  == juce::AudioChannelSet::stereo();
}

//==============================================================================
void BotanicaAudioProcessor::rebuildKeyTable (int root, int scaleIdx)
{
    cachedRoot = root;  cachedScale = scaleIdx;
    const auto& sc = scaleIntervals (scaleIdx);

    allowed.clear();
    for (int n = -12; n <= 12; ++n)
    {
        const int rel = ((n % 12) + 12) % 12;
        for (int s : sc) if (s == rel) { allowed.push_back (n); break; }
    }

    for (int k = 0; k < numBins; ++k)
    {
        const float f = (float) k * (float) sr / (float) fftSize;
        if (f < 90.0f) { keyClose[(size_t) k] = 0.2f; continue; }   // bins too wide to tell notes apart: leave level alone

        const float midi = 69.0f + 12.0f * std::log2 (f / 440.0f);
        float pc = std::fmod (midi - (float) root, 12.0f);
        if (pc < 0.0f) pc += 12.0f;

        float d = 12.0f;
        for (int s : sc)
        {
            float dd = std::abs (pc - (float) s);
            dd = juce::jmin (dd, 12.0f - dd);
            d = juce::jmin (d, dd);
        }
        keyClose[(size_t) k] = std::exp (-(d / 0.3f) * (d / 0.3f));
    }
}

float BotanicaAudioProcessor::snapShift (float semis) const
{
    float best = semis, bestD = 1.0e9f;
    for (int n : allowed)
    {
        const float d = std::abs ((float) n - semis);
        if (d < bestD) { bestD = d; best = (float) n; }
    }
    return best;
}

//==============================================================================
// One STFT frame: phase-vocoder pitch shift, then key emphasis ("Color"), then back to time domain.
void BotanicaAudioProcessor::processFrame (int ch)
{
    auto& sc = spec[(size_t) ch];
    const float twoPi = juce::MathConstants<float>::twoPi;

    for (int i = 0; i < fftSize; ++i)
        fftData[(size_t) i] = sc.inRing[(size_t) ((inPos + i) % fftSize)] * window[(size_t) i];
    std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);

    fft.performRealOnlyForwardTransform (fftData.data());

    const float freqPerBin = (float) (sr / (double) fftSize);
    const float expct = twoPi * (float) hop / (float) fftSize;
    const float osamp = (float) (fftSize / hop);

    // analysis: true frequency of every bin
    for (int k = 0; k < numBins; ++k)
    {
        const float re = fftData[(size_t) (2 * k)], im = fftData[(size_t) (2 * k + 1)];
        const float phase = std::atan2 (im, re);

        float delta = phase - sc.lastPhase[(size_t) k];
        sc.lastPhase[(size_t) k] = phase;
        delta -= (float) k * expct;
        delta -= twoPi * std::round (delta / twoPi);

        anaMagn[(size_t) k] = std::sqrt (re * re + im * im);
        anaFreq[(size_t) k] = ((float) k + osamp * delta / twoPi) * freqPerBin;
    }

    // spectral pitch shift: move bins
    synMagn.fill (0.0f);
    synFreq.fill (0.0f);
    for (int k = 0; k < numBins; ++k)
    {
        const int idx = (int) ((float) k * curRatio + 0.5f);
        if (idx >= 0 && idx < numBins)
        {
            synMagn[(size_t) idx] += anaMagn[(size_t) k];
            synFreq[(size_t) idx] = anaFreq[(size_t) k] * curRatio;
        }
    }

    // Color: boost bins that sit on notes of the chosen key, tuck the ones in between
    if (curColor > 0.001f)
    {
        const float lo = 0.25f, hi = 4.0f;
        for (int k = 0; k < numBins; ++k)
        {
            const float target = lo + (hi - lo) * keyClose[(size_t) k];
            synMagn[(size_t) k] *= 1.0f + curColor * (target - 1.0f);
        }
    }

    // synthesis
    for (int k = 0; k < numBins; ++k)
    {
        float tmp = synFreq[(size_t) k] / freqPerBin - (float) k;
        tmp = twoPi * tmp / osamp + (float) k * expct;
        sc.sumPhase[(size_t) k] = std::remainder (sc.sumPhase[(size_t) k] + tmp, twoPi);

        const float ph = sc.sumPhase[(size_t) k];
        fftData[(size_t) (2 * k)]     = synMagn[(size_t) k] * std::cos (ph);
        fftData[(size_t) (2 * k + 1)] = synMagn[(size_t) k] * std::sin (ph);
    }
    fftData[1] = 0.0f;
    fftData[(size_t) (2 * (numBins - 1) + 1)] = 0.0f;

    fft.performRealOnlyInverseTransform (fftData.data());

    const float outScale = ifftScale / 1.5f;   // Hann^2 overlapped 4x sums to 1.5
    for (int i = 0; i < fftSize; ++i)
        sc.outAccum[(size_t) ((outPos + i) % fftSize)] += fftData[(size_t) i] * window[(size_t) i] * outScale;
}

//==============================================================================
void BotanicaAudioProcessor::spawnGrain (int baseLen, float scatter, float pitchSpread, float glitch)
{
    Grain* gr = nullptr;
    for (auto& g : grains) if (! g.active) { gr = &g; break; }
    if (gr == nullptr) return;

    // glitch: sometimes the grain is much shorter or longer
    float lenMul = 1.0f;
    if (rng.nextFloat() < glitch * 0.5f)
    {
        static const float m[3] = { 0.25f, 0.5f, 2.0f };
        lenMul = m[rng.nextInt (3)];
    }
    int len = juce::jlimit (64, (int) (sr * 0.8), (int) ((float) baseLen * lenMul));

    // pitch: random notes of the SAME key the spectral side uses
    float ratio = 1.0f;
    if (pitchSpread > 0.01f && ! allowed.empty())
    {
        const int maxS = (int) std::round (pitchSpread * 12.0f);
        for (int tries = 0; tries < 8; ++tries)
        {
            const int n = allowed[(size_t) rng.nextInt ((int) allowed.size())];
            if (std::abs (n) <= maxS) { ratio = std::pow (2.0f, (float) n / 12.0f); break; }
        }
    }

    const bool reverse = rng.nextFloat() < glitch * 0.4f;
    const bool stutter = (rng.nextFloat() < glitch * 0.3f) && lastStart >= 0.0;

    auto wrapPos = [this] (double p)
    {
        while (p < 0.0) p += (double) grainLen;
        while (p >= (double) grainLen) p -= (double) grainLen;
        return p;
    };

    double startOld;   // oldest point of the audio this grain plays
    if (stutter)
    {
        startOld = lastStart;                       // repeat the previous grain's audio
        len = juce::jmin (len, lastLen, (int) (sr * 0.08));
    }
    else
    {
        const double back = (double) len * (double) ratio + 64.0 + (double) scatter * sr * 1.2 * (double) rng.nextFloat();
        startOld = wrapPos ((double) gWrite - back);
        lastStart = startOld;
        lastLen = len;
    }

    gr->pos = reverse ? wrapPos (startOld + (double) len * (double) ratio) : startOld;
    gr->inc = reverse ? -(double) ratio : (double) ratio;
    gr->age = 0;
    gr->len = len;

    const float pan = (rng.nextFloat() * 2.0f - 1.0f) * scatter;
    const float ang = (pan * 0.5f + 0.5f) * juce::MathConstants<float>::halfPi;
    gr->gL = std::cos (ang) * 1.414f;
    gr->gR = std::sin (ang) * 1.414f;
    gr->active = true;

    uiGrainCount.fetch_add (1);
}

//==============================================================================
void BotanicaAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2) return;

    if (wetBuf.getNumSamples() < n)
    {
        wetBuf.setSize (2, n);  dryBuf.setSize (2, n);  rvbBuf.setSize (2, n);
    }

    auto P = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };

    const int   root = (int) P ("root"), scaleIdx = (int) P ("scale");
    const float color = P ("color"), shift = P ("shift"), crush = P ("crush"), rain = P ("rain");
    const float gmix = P ("gmix"), gdens = P ("gdens"), gsize = P ("gsize");
    const float gscat = P ("gscat"), gpitch = P ("gpitch"), gglitch = P ("gglitch");
    const bool  snap = P ("snap") > 0.5f;

    satSm.setTargetValue (P ("sat"));
    mixSm.setTargetValue (P ("mix"));

    if (root != cachedRoot || scaleIdx != cachedScale) rebuildKeyTable (root, scaleIdx);

    curColor = color;
    curRatio = std::pow (2.0f, (snap ? snapShift (shift) : shift) / 12.0f);

    // granular settings for this block
    const float rate     = 2.0f + gdens * gdens * 70.0f;                     // grains per second
    const float sizeSec  = 0.02f * std::pow (20.0f, gsize);                  // 20 ms .. 400 ms
    const int   baseLen  = (int) (sizeSec * (float) sr);
    const float gGain    = 1.1f / std::sqrt (juce::jmax (1.0f, rate * sizeSec));

    // bit crusher settings
    const float steps  = std::pow (2.0f, 15.0f - crush * 11.0f);             // 16 bits down to 5
    const float factor = 1.0f + crush * 14.0f;                               // sample-rate reduction

    uiLevel.store (buffer.getMagnitude (0, n));

    float* inL = buffer.getWritePointer (0);
    float* inR = buffer.getWritePointer (1);
    float* wet[2] = { wetBuf.getWritePointer (0), wetBuf.getWritePointer (1) };
    float* dry[2] = { dryBuf.getWritePointer (0), dryBuf.getWritePointer (1) };

    for (int s = 0; s < n; ++s)
    {
        const float in[2] = { inL[s], inR[s] };
        float sp[2];

        for (int ch = 0; ch < 2; ++ch)
        {
            auto& sc = spec[(size_t) ch];
            auto& dr = dryRing[(size_t) ch];
            dry[ch][s] = dr[(size_t) dryPos];          // dry path delayed to line up with the spectral latency
            dr[(size_t) dryPos] = in[ch];

            sc.inRing[(size_t) inPos] = in[ch];
            sp[ch] = sc.outAccum[(size_t) outPos];
            sc.outAccum[(size_t) outPos] = 0.0f;
        }
        inPos  = (inPos + 1) % fftSize;
        outPos = (outPos + 1) % fftSize;
        dryPos = (dryPos + 1) % fftSize;

        if (++hopCounter >= hop)
        {
            hopCounter = 0;
            processFrame (0);
            processFrame (1);
        }

        // granular: records the spectral output, so grains inherit the Color + Shift sound
        grainBuf[0][(size_t) gWrite] = sp[0];
        grainBuf[1][(size_t) gWrite] = sp[1];

        float g2[2] = { 0.0f, 0.0f };
        if (gmix > 0.001f)
        {
            spawnCountdown -= 1.0f;
            if (spawnCountdown <= 0.0f)
            {
                spawnGrain (baseLen, gscat, gpitch, gglitch);
                spawnCountdown = ((float) sr / rate) * (0.5f + rng.nextFloat());
            }

            for (auto& gr : grains)
            {
                if (! gr.active) continue;

                const float w = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) gr.age / (float) gr.len);
                const int i0 = (int) gr.pos;
                const int i1 = (i0 + 1 >= grainLen) ? 0 : i0 + 1;
                const float fr = (float) (gr.pos - (double) i0);

                const float a = grainBuf[0][(size_t) i0] * (1.0f - fr) + grainBuf[0][(size_t) i1] * fr;
                const float b = grainBuf[1][(size_t) i0] * (1.0f - fr) + grainBuf[1][(size_t) i1] * fr;
                g2[0] += a * w * gr.gL;
                g2[1] += b * w * gr.gR;

                gr.pos += gr.inc;
                if (gr.pos >= (double) grainLen) gr.pos -= (double) grainLen;
                if (gr.pos < 0.0) gr.pos += (double) grainLen;
                if (++gr.age >= gr.len) gr.active = false;
            }
        }
        gWrite = (gWrite + 1) % grainLen;

        const float satV = satSm.getNextValue();

        for (int ch = 0; ch < 2; ++ch)
        {
            float v = sp[ch] * (1.0f - gmix * 0.5f) + g2[ch] * gmix * gGain;

            if (satV > 0.001f)                                   // saturate: warms everything before the crusher
            {
                const float d = 1.0f + satV * 12.0f;
                v = std::tanh (v * d) / std::tanh (d) / (1.0f + satV * 1.5f);
            }

            if (crush > 0.001f)                                  // crush: stacks on top of everything above
            {
                crushCtr[ch] += 1.0f;
                if (crushCtr[ch] >= factor)
                {
                    crushCtr[ch] -= factor;
                    crushHold[ch] = std::round (v * steps) / steps;
                }
                v = crushHold[ch];
            }

            wet[ch][s] = v;
        }
    }

    // rain: a reverb on top of the wet signal
    for (int ch = 0; ch < 2; ++ch)
        rvbBuf.copyFrom (ch, 0, wetBuf, ch, 0, n);

    juce::Reverb::Parameters rp;
    rp.roomSize = 0.5f + rain * 0.45f;
    rp.damping = 0.35f;
    rp.wetLevel = 1.0f;
    rp.dryLevel = 0.0f;
    rp.width = 1.0f;
    rp.freezeMode = 0.0f;
    reverb.setParameters (rp);
    reverb.processStereo (rvbBuf.getWritePointer (0), rvbBuf.getWritePointer (1), n);

    const float* rv[2] = { rvbBuf.getReadPointer (0), rvbBuf.getReadPointer (1) };
    float* out[2] = { inL, inR };
    for (int s = 0; s < n; ++s)
    {
        const float m = mixSm.getNextValue();
        for (int ch = 0; ch < 2; ++ch)
            out[ch][s] = dry[ch][s] * (1.0f - m) + (wet[ch][s] + rv[ch][s] * rain * 0.9f) * m;
    }
}

//==============================================================================
int BotanicaAudioProcessor::getNumPrograms() { return numPresets; }

const juce::String BotanicaAudioProcessor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, numPresets) ? presets[i].name : "";
}

void BotanicaAudioProcessor::setParam (const juce::String& id, float v)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (v));
}

void BotanicaAudioProcessor::setCurrentProgram (int i)
{
    if (! juce::isPositiveAndBelow (i, numPresets)) return;
    currentProgram = i;
    const auto& p = presets[i];
    setParam ("root", (float) p.root);   setParam ("scale", (float) p.scale);
    setParam ("color", p.color);         setParam ("shift", p.shift);   setParam ("snap", (float) p.snap);
    setParam ("gmix", p.gmix);           setParam ("gdens", p.gdens);   setParam ("gsize", p.gsize);
    setParam ("gscat", p.gscat);         setParam ("gpitch", p.gpitch); setParam ("gglitch", p.gglitch);
    setParam ("sat", p.sat);             setParam ("crush", p.crush);   setParam ("rain", p.rain);
    setParam ("mix", p.mix);
}

void BotanicaAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void BotanicaAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* BotanicaAudioProcessor::createEditor()
{
    return new BotanicaAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BotanicaAudioProcessor();
}
