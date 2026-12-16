#pragma once

#include <juce_dsp/juce_dsp.h>
#include "Biquad.h"

namespace afterglow
{
// One "amp" = a voicing: how tight the low end is, how much gain the preamp has,
// how asymmetric (even-harmonic) the clipping is, how much it "sags" (compresses and blooms),
// where the tone controls sit, and how much fizz is filtered off the top.
struct AmpVoicing
{
    float tightenHz;
    float gainMin, gainMax;      // preamp gain at Drive = 0 / 1
    float stage2;                // second gain stage
    float bias;                  // asymmetry
    float sag;                   // compression / bloom
    float bassHz, midHz, midQ, trebleHz;
    float lpHz;                  // fizz filter
    float outTrim;               // level compensation
};

inline const AmpVoicing& ampVoicing (int index)
{
    static const AmpVoicing v[] =
    {
        //  tight   gMin   gMax   st2   bias   sag   bass   mid    midQ  treble  lp      trim
        {   80.f,   1.0f,   5.0f, 1.0f, 0.04f, 0.10f, 110.f,  650.f, 0.8f, 3400.f, 9500.f, 0.55f },  // Glass Clean
        {  110.f,   2.0f,  12.0f, 1.2f, 0.12f, 0.20f, 120.f, 1000.f, 0.9f, 4200.f, 8000.f, 0.45f },  // Warm Chime
        {  130.f,   4.0f,  36.0f, 2.2f, 0.08f, 0.30f, 100.f,  700.f, 0.7f, 3000.f, 6800.f, 0.34f },  // Velvet Drive
        {   90.f,  10.0f, 100.0f, 4.0f, 0.14f, 0.40f,  90.f,  500.f, 0.6f, 2600.f, 5800.f, 0.26f },  // Wall of Sound
    };
    return v[juce::jlimit (0, 3, index)];
}

class AmpModel
{
public:
    void prepare (double sampleRate, int maxBlockSize)
    {
        sr = sampleRate;
        maxBlock = juce::jmax (1, maxBlockSize);

        oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
            2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        oversampling->initProcessing ((size_t) maxBlock);

        const float osRate = (float) (sr * 2.0);
        dcCoef = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * 25.0f / osRate);
        envAtk = 1.0f - std::exp (-1.0f / (0.004f * osRate));
        envRel = 1.0f - std::exp (-1.0f / (0.180f * osRate));

        reset();
        dirty = true;
        updateFilters();
        currentGain = targetGain;
    }

    float getLatencySamples() const { return oversampling != nullptr ? oversampling->getLatencyInSamples() : 0.0f; }

    void reset()
    {
        if (oversampling != nullptr)
            oversampling->reset();

        for (auto& s : st)
            s = {};

        for (int c = 0; c < 2; ++c)
        {
            tighten.reset(); toneB.reset(); toneM.reset(); toneT.reset(); lp1.reset(); lp2.reset();
        }
    }

    void setVoicing (int index)
    {
        if (index != voicing) { voicing = index; dirty = true; }
    }

    // all 0..1
    void setControls (float newDrive, float newBass, float newMid, float newTreble)
    {
        if (newDrive != drive || newBass != bass || newMid != mid || newTreble != treble)
        {
            drive = newDrive; bass = newBass; mid = newMid; treble = newTreble;
            dirty = true;
        }
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        if (oversampling == nullptr)
            return;

        updateFilters();

        const int total = buffer.getNumSamples();
        const int ch = juce::jmin (buffer.getNumChannels(), 2);

        for (int start = 0; start < total; start += maxBlock)
        {
            const int n = juce::jmin (maxBlock, total - start);
            juce::AudioBuffer<float> sub (buffer.getArrayOfWritePointers(), ch, start, n);
            processChunk (sub, ch, n);
        }
    }

private:
    struct ChannelState
    {
        float lp1 = 0.f, lp2 = 0.f, env = 0.f;
    };

    void updateFilters()
    {
        if (! dirty)
            return;

        dirty = false;
        const auto& v = ampVoicing (voicing);

        tighten.setCoeffs (biquad::highPass (sr, v.tightenHz, 0.7071));
        toneB.setCoeffs (biquad::lowShelf (sr, v.bassHz, (bass - 0.5) * 24.0));
        toneM.setCoeffs (biquad::peak (sr, v.midHz, v.midQ, (mid - 0.5) * 18.0));
        toneT.setCoeffs (biquad::highShelf (sr, v.trebleHz, (treble - 0.5) * 24.0));
        lp1.setCoeffs (biquad::lowPass (sr, v.lpHz, 0.5412));   // together a 4th-order Butterworth
        lp2.setCoeffs (biquad::lowPass (sr, v.lpHz, 1.3066));

        targetGain = v.gainMin * std::pow (v.gainMax / v.gainMin, drive);
    }

    void processChunk (juce::AudioBuffer<float>& chunk, int ch, int n)
    {
        const auto& v = ampVoicing (voicing);

        // tighten the low end before it hits the preamp
        for (int c = 0; c < ch; ++c)
        {
            float* d = chunk.getWritePointer (c);
            for (int i = 0; i < n; ++i)
                d[i] = tighten.process (c, d[i]);
        }

        juce::dsp::AudioBlock<float> block (chunk.getArrayOfWritePointers(), (size_t) ch, (size_t) n);
        auto up = oversampling->processSamplesUp (block);
        const size_t nUp = up.getNumSamples();

        const float g0 = currentGain, g1 = targetGain;
        const float biasOffset1 = std::tanh (v.bias), biasOffset2 = std::tanh (v.bias * 0.5f);

        for (int c = 0; c < ch; ++c)
        {
            float* d = up.getChannelPointer ((size_t) c);
            auto& s = st[c];

            for (size_t i = 0; i < nUp; ++i)
            {
                const float g = g0 + (g1 - g0) * (float) i / (float) nUp;

                // stage 1: asymmetric soft clipping
                float y1 = std::tanh (d[i] * g + v.bias) - biasOffset1;
                s.lp1 += dcCoef * (y1 - s.lp1);
                y1 -= s.lp1;

                // "sag": the louder the signal, the less the second stage gets pushed (bloom + sustain)
                const float a = std::abs (y1);
                s.env += (a - s.env) * (a > s.env ? envAtk : envRel);
                const float g2 = v.stage2 / (1.0f + v.sag * 4.0f * s.env);

                // stage 2
                float y2 = std::tanh (y1 * g2 + v.bias * 0.5f) - biasOffset2;
                s.lp2 += dcCoef * (y2 - s.lp2);
                d[i] = (y2 - s.lp2) * v.outTrim;
            }
        }

        currentGain = g1;
        oversampling->processSamplesDown (block);

        // tone stack + fizz filter
        for (int c = 0; c < ch; ++c)
        {
            float* d = chunk.getWritePointer (c);
            for (int i = 0; i < n; ++i)
            {
                float x = toneB.process (c, d[i]);
                x = toneM.process (c, x);
                x = toneT.process (c, x);
                x = lp1.process (c, x);
                d[i] = lp2.process (c, x);
            }
        }
    }

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    double sr = 44100.0;
    int maxBlock = 512;

    int voicing = 0;
    float drive = 0.35f, bass = 0.5f, mid = 0.5f, treble = 0.5f;
    bool dirty = true;

    float targetGain = 1.0f, currentGain = 1.0f;
    float dcCoef = 0.f, envAtk = 0.f, envRel = 0.f;

    ChannelState st[2];
    StereoBiquad tighten, toneB, toneM, toneT, lp1, lp2;
};
} // namespace afterglow
