#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

namespace
{
    struct Preset
    {
        const char* name;
        int root, scale, snap;
        float ember, shimmer, wander, mist, cascade, haze, mix, dust, gmix, gdens, gsize, gscat, gpitch, gglitch;
    };

    const Preset presets[] =
    {
        //  name              root sc sn  ember shimr  wand  mist  casc  haze  mix   dust  gmix  gdens gsize gscat gpitch gglch
        { "First Light",       0, 0, 0,   0.30f, 0.35f, 0.f, 0.20f, 0.20f, 0.20f, 0.55f, 0.00f, 0.30f, 0.40f, 0.45f, 0.40f, 0.20f, 0.10f },
        { "Rain On Glass",     0, 0, 0,   0.35f, 0.50f, 0.f, 0.75f, 0.35f, 0.40f, 0.70f, 0.05f, 0.45f, 0.60f, 0.50f, 0.50f, 0.30f, 0.15f },
        { "Moonlit Static",    9, 1, 1,   0.20f, 0.80f, 7.f, 0.55f, 0.60f, 0.55f, 0.80f, 0.45f, 0.60f, 0.80f, 0.30f, 0.70f, 0.50f, 0.40f },
        { "Candlewax",         2, 2, 0,   0.85f, 0.30f,-5.f, 0.25f, 0.25f, 0.15f, 0.60f, 0.20f, 0.40f, 0.50f, 0.60f, 0.30f, 0.20f, 0.20f },
        { "Far Away Hall",     7, 6, 0,   0.30f, 0.60f, 0.f, 0.80f, 0.50f, 0.90f, 0.85f, 0.10f, 0.35f, 0.30f, 0.70f, 0.40f, 0.25f, 0.10f },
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

    auto pct = [] (float v, int) { return String (roundToInt (v * 100.0f)) + "%"; };

    auto addF = [&p] (const char* id, const char* name, float lo, float hi, float def,
                      std::function<String (float, int)> fmt)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
                        NormalisableRange<float> (lo, hi), def,
                        AudioParameterFloatAttributes().withStringFromValueFunction (fmt)));
    };

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "root", 1 }, "Key", rootNames(), 0));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Scale", scaleNames(), 0));
    p.push_back (std::make_unique<AudioParameterBool>   (ParameterID { "snap", 1 }, "Snap Wander To Key", false));

    addF ("ember",   "Ember",    0.f, 1.f, 0.3f, pct);
    addF ("shimmer", "Shimmer",  0.f, 1.f, 0.35f, pct);
    addF ("wander",  "Wander", -12.f, 12.f, 0.f, [] (float v, int) { return String (v >= 0.0f ? "+" : "") + String (v, 1) + " st"; });
    addF ("mist",    "Mist",     0.f, 1.f, 0.2f, pct);
    addF ("cascade", "Cascade",  0.f, 1.f, 0.2f, pct);
    addF ("haze",    "Haze",     0.f, 1.f, 0.2f, pct);
    addF ("mix",     "Moon",     0.f, 1.f, 0.55f, pct);
    addF ("dust",    "Dust",     0.f, 1.f, 0.f,  [] (float v, int) { return String (roundToInt (16.0f - v * 11.0f)) + " bit"; });
    addF ("gmix",    "Seeds",    0.f, 1.f, 0.3f, pct);
    addF ("gdens",   "Swarm",    0.f, 1.f, 0.4f, [] (float v, int) { return String (roundToInt (2.0f + v * v * 70.0f)) + " /s"; });
    addF ("gsize",   "Dew",      0.f, 1.f, 0.45f, [] (float v, int) { return String (roundToInt (20.0f * std::pow (20.0f, v))) + " ms"; });
    addF ("gscat",   "Gust",     0.f, 1.f, 0.4f, pct);
    addF ("gpitch",  "Lilt",     0.f, 1.f, 0.2f, [] (float v, int) { return "+/- " + String (roundToInt (v * 12.0f)) + " st"; });
    addF ("gglitch", "Flicker",  0.f, 1.f, 0.1f, pct);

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

    for (auto& e : specMain) e.prepare (sampleRate);
    for (auto& e : specShim) { e.prepare (sampleRate); e.setCompensate (false); }   // keep the shimmer loop stable
    for (auto& d : dryRing) d.assign ((size_t) fftSize, 0.0f);
    dryPos = 0;

    grainLen = (int) (sampleRate * 4.0);
    for (auto& b : grainBuf) b.assign ((size_t) grainLen, 0.0f);
    gWrite = 0;
    for (auto& g : grains) g.active = false;
    spawnCountdown = 0.0f;
    lastStart = -1.0;

    crushHold[0] = crushHold[1] = crushCtr[0] = crushCtr[1] = 0.0f;

    dlyLen = (int) (sampleRate * 2.0) + 8;
    for (auto& d : dlyBuf) d.assign ((size_t) dlyLen, 0.0f);
    dlyWrite = 0;
    dlyLP[0] = dlyLP[1] = 0.0f;
    hazeLP1[0] = hazeLP1[1] = hazeLP2[0] = hazeLP2[1] = 0.0f;

    shimLen = 32768;
    for (auto& d : shimRing) d.assign ((size_t) shimLen, 0.0f);
    shimW = shimR = 0;
    shimLP[0] = shimLP[1] = 0.0f;

    reverb.setSampleRate (sampleRate);
    reverb.reset();

    satSm.reset (sampleRate, 0.03);  satSm.setCurrentAndTargetValue (*apvts.getRawParameterValue ("ember"));
    mixSm.reset (sampleRate, 0.03);  mixSm.setCurrentAndTargetValue (*apvts.getRawParameterValue ("mix"));
    dlyTimeSm.reset (sampleRate, 0.25);  dlyTimeSm.setCurrentAndTargetValue ((float) (sampleRate * 0.375));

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
        if (f < 90.0f) { keyClose[(size_t) k] = 0.2f; continue; }   // bins too wide to tell notes apart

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
void BotanicaAudioProcessor::spawnGrain (int baseLen, float scatter, float pitchSpread, float glitch)
{
    Grain* gr = nullptr;
    for (auto& g : grains) if (! g.active) { gr = &g; break; }
    if (gr == nullptr) return;

    float lenMul = 1.0f;
    if (rng.nextFloat() < glitch * 0.5f)
    {
        static const float m[3] = { 0.25f, 0.5f, 2.0f };
        lenMul = m[rng.nextInt (3)];
    }
    int len = juce::jlimit (64, (int) (sr * 0.8), (int) ((float) baseLen * lenMul));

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

    double startOld;
    if (stutter)
    {
        startOld = lastStart;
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
    if (buffer.getNumChannels() < 2 || n <= 0) return;

    if (wetBuf.getNumSamples() < n)
    {
        wetBuf.setSize (2, n);  dryBuf.setSize (2, n);  rvbBuf.setSize (2, n);
    }

    auto P = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };

    const int   root = (int) P ("root"), scaleIdx = (int) P ("scale");
    const float ember = P ("ember"), shimmer = P ("shimmer"), wander = P ("wander");
    const float mist = P ("mist"), cascade = P ("cascade"), haze = P ("haze"), dust = P ("dust");
    const float gmix = P ("gmix"), gdens = P ("gdens"), gsize = P ("gsize");
    const float gscat = P ("gscat"), gpitch = P ("gpitch"), gglitch = P ("gglitch");
    const bool  snap = P ("snap") > 0.5f;

    satSm.setTargetValue (ember);
    mixSm.setTargetValue (P ("mix"));

    if (root != cachedRoot || scaleIdx != cachedScale) rebuildKeyTable (root, scaleIdx);

    const float twoPi = juce::MathConstants<float>::twoPi;
    const float fs = (float) sr;

    const float ratio = std::pow (2.0f, (snap ? snapShift (wander) : wander) / 12.0f);
    const float mainColor = shimmer * 0.5f;

    // granular
    const float rate    = 2.0f + gdens * gdens * 70.0f;
    const float sizeSec = 0.02f * std::pow (20.0f, gsize);
    const int   baseLen = (int) (sizeSec * fs);
    const float gGain   = 1.1f / std::sqrt (juce::jmax (1.0f, rate * sizeSec));

    // crush
    const float steps  = std::pow (2.0f, 15.0f - dust * 11.0f);
    const float factor = 1.0f + dust * 14.0f;

    // cascade: dotted-eighth echo locked to the host tempo
    double bpm = 100.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm())
                bpm = *b;
    bpm = juce::jlimit (40.0, 240.0, bpm);
    dlyTimeSm.setTargetValue ((float) juce::jlimit (0.05 * sr, 1.9 * sr, sr * 60.0 / bpm * 0.75));
    const float cMix = cascade * 0.7f, fbAmt = 0.25f + cascade * 0.5f;
    const float lpA  = 1.0f - std::exp (-twoPi * 3500.0f / fs);

    // haze
    const float hazeFc = juce::jmin (20000.0f * std::pow (0.12f, haze), 0.45f * fs);
    const float hazeA  = 1.0f - std::exp (-twoPi * hazeFc / fs);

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
            auto& dr = dryRing[(size_t) ch];
            dry[ch][s] = dr[(size_t) dryPos];                 // dry path delayed to match the spectral latency
            dr[(size_t) dryPos] = in[ch];
            sp[ch] = specMain[(size_t) ch].process (in[ch], ratio, mainColor, keyClose.data());
        }
        dryPos = (dryPos + 1) % fftSize;

        // granular: records the spectral output, so grains inherit Wander and Shimmer
        grainBuf[0][(size_t) gWrite] = sp[0];
        grainBuf[1][(size_t) gWrite] = sp[1];

        float g2[2] = { 0.0f, 0.0f };
        if (gmix > 0.001f)
        {
            spawnCountdown -= 1.0f;
            if (spawnCountdown <= 0.0f)
            {
                spawnGrain (baseLen, gscat, gpitch, gglitch);
                spawnCountdown = (fs / rate) * (0.5f + rng.nextFloat());
            }

            for (auto& gr : grains)
            {
                if (! gr.active) continue;

                const float w = 0.5f - 0.5f * std::cos (twoPi * (float) gr.age / (float) gr.len);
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
        float v[2];

        for (int ch = 0; ch < 2; ++ch)
        {
            v[ch] = sp[ch] * (1.0f - gmix * 0.5f) + g2[ch] * gmix * gGain;

            if (satV > 0.001f)                                // Ember
            {
                const float d = 1.0f + satV * 12.0f;
                v[ch] = std::tanh (v[ch] * d) / std::tanh (d) / (1.0f + satV * 1.5f);
            }

            if (dust > 0.001f)                                // Dust
            {
                crushCtr[ch] += 1.0f;
                if (crushCtr[ch] >= factor)
                {
                    crushCtr[ch] -= factor;
                    crushHold[ch] = std::round (v[ch] * steps) / steps;
                }
                v[ch] = crushHold[ch];
            }
        }

        // Cascade
        {
            const float dt = dlyTimeSm.getNextValue();
            float rp = (float) dlyWrite - dt;
            if (rp < 0.0f) rp += (float) dlyLen;
            const int i0 = (int) rp % dlyLen;
            const int i1 = (i0 + 1) % dlyLen;
            const float fr = rp - std::floor (rp);
            const float dL = dlyBuf[0][(size_t) i0] * (1.0f - fr) + dlyBuf[0][(size_t) i1] * fr;
            const float dR = dlyBuf[1][(size_t) i0] * (1.0f - fr) + dlyBuf[1][(size_t) i1] * fr;

            dlyLP[0] += lpA * (dR - dlyLP[0]);                // ping-pong: each side feeds the other
            dlyLP[1] += lpA * (dL - dlyLP[1]);
            dlyBuf[0][(size_t) dlyWrite] = std::tanh (v[0] + dlyLP[0] * fbAmt);
            dlyBuf[1][(size_t) dlyWrite] = std::tanh (v[1] + dlyLP[1] * fbAmt);
            dlyWrite = (dlyWrite + 1) % dlyLen;

            v[0] += dL * cMix;
            v[1] += dR * cMix;
        }

        // Haze: darker, wider, a little quieter = further away
        if (haze > 0.001f)
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                hazeLP1[ch] += hazeA * (v[ch] - hazeLP1[ch]);
                hazeLP2[ch] += hazeA * (hazeLP1[ch] - hazeLP2[ch]);
                v[ch] = hazeLP2[ch];
            }
            const float m = (v[0] + v[1]) * 0.5f;
            const float sd = (v[0] - v[1]) * 0.5f * (1.0f + haze * 0.8f);
            const float trim = 1.0f - 0.25f * haze;
            v[0] = (m + sd) * trim;
            v[1] = (m - sd) * trim;
        }

        wet[0][s] = v[0];
        wet[1][s] = v[1];
    }

    // Mist + Shimmer: reverb, with an octave-up, in-key copy of its own tail fed back into it
    const float rvbSend  = juce::jmax (mist, shimmer * 0.5f, haze * 0.35f);
    const float shimGain = shimmer * 0.45f;

    for (int s = 0; s < n; ++s)
    {
        float f0 = 0.0f, f1 = 0.0f;
        if (shimR != shimW)
        {
            f0 = shimRing[0][(size_t) shimR];
            f1 = shimRing[1][(size_t) shimR];
            shimR = (shimR + 1) % shimLen;
        }
        rvbBuf.getWritePointer (0)[s] = wet[0][s] + f0 * shimGain;
        rvbBuf.getWritePointer (1)[s] = wet[1][s] + f1 * shimGain;
    }

    juce::Reverb::Parameters rp;
    rp.roomSize = 0.5f + juce::jmax (mist, shimmer * 0.6f) * 0.45f;
    rp.damping = 0.35f + haze * 0.3f;
    rp.wetLevel = 1.0f;
    rp.dryLevel = 0.0f;
    rp.width = 1.0f;
    rp.freezeMode = 0.0f;
    reverb.setParameters (rp);
    reverb.processStereo (rvbBuf.getWritePointer (0), rvbBuf.getWritePointer (1), n);

    const float lpS = 1.0f - std::exp (-twoPi * 7000.0f / fs);
    for (int s = 0; s < n; ++s)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            float shifted = 0.0f;
            if (shimmer > 0.001f)
            {
                shimLP[ch] += lpS * (rvbBuf.getReadPointer (ch)[s] - shimLP[ch]);
                shifted = std::tanh (specShim[(size_t) ch].process (std::tanh (shimLP[ch]), 2.0f, 0.8f, keyClose.data()));
            }
            shimRing[(size_t) ch][(size_t) shimW] = shifted;
        }
        shimW = (shimW + 1) % shimLen;
    }

    const float* rv[2] = { rvbBuf.getReadPointer (0), rvbBuf.getReadPointer (1) };
    float* out[2] = { inL, inR };
    for (int s = 0; s < n; ++s)
    {
        const float m = mixSm.getNextValue();
        for (int ch = 0; ch < 2; ++ch)
            out[ch][s] = dry[ch][s] * (1.0f - m) + (wet[ch][s] + rv[ch][s] * rvbSend * 0.9f) * m;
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
    setParam ("root", (float) p.root);  setParam ("scale", (float) p.scale);  setParam ("snap", (float) p.snap);
    setParam ("ember", p.ember);        setParam ("shimmer", p.shimmer);      setParam ("wander", p.wander);
    setParam ("mist", p.mist);          setParam ("cascade", p.cascade);      setParam ("haze", p.haze);
    setParam ("mix", p.mix);            setParam ("dust", p.dust);
    setParam ("gmix", p.gmix);          setParam ("gdens", p.gdens);          setParam ("gsize", p.gsize);
    setParam ("gscat", p.gscat);        setParam ("gpitch", p.gpitch);        setParam ("gglitch", p.gglitch);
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
