#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <vector>
#include "Biquad.h"

namespace afterglow
{
// Stereo ping-pong delay with a darkening feedback path and gentle tape-style modulation.
class PingPongDelay
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;

        const int needed = (int) (sr * 2.3) + 16;
        int size = 1;
        while (size < needed) size <<= 1;

        for (auto& b : buf)
            b.assign ((size_t) size, 0.0f);

        mask = size - 1;
        smoothCoef = 1.0f - std::exp (-1.0f / (float) (0.25 * sr));
        mixSmooth.reset (sr, 0.05);
        reset();
    }

    void reset()
    {
        for (auto& b : buf)
            std::fill (b.begin(), b.end(), 0.0f);

        wr = 0;
        curDelay = targetDelay;
        lfoPhase = 0.0f;
        fbHP.reset();
        fbLP.reset();
        mixSmooth.setCurrentAndTargetValue (mixTarget);
        fbCur = feedback;
    }

    void setParams (float timeSamples, float newFeedback, float tone01, float mod01, float mix)
    {
        targetDelay = juce::jlimit (8.0f, (float) (sr * 2.0), timeSamples);
        feedback = juce::jlimit (0.0f, 0.95f, newFeedback);
        modDepth = mod01 * 0.0035f * (float) sr;
        mixTarget = mix;
        mixSmooth.setTargetValue (mix);

        const double lpFreq = 1200.0 * std::pow (7.5, (double) tone01);   // 1.2 kHz .. 9 kHz
        fbHP.setCoeffs (biquad::highPass (sr, 150.0, 0.7071));
        fbLP.setCoeffs (biquad::lowPass (sr, lpFreq, 0.7071));
    }

    // expects 2 channels
    void process (juce::AudioBuffer<float>& buffer)
    {
        const int n = buffer.getNumSamples();
        if (buffer.getNumChannels() < 2)
            return;

        float* L = buffer.getWritePointer (0);
        float* R = buffer.getWritePointer (1);
        const float lfoInc = 0.37f / (float) sr;

        for (int i = 0; i < n; ++i)
        {
            curDelay += (targetDelay - curDelay) * smoothCoef;
            fbCur += (feedback - fbCur) * 0.002f;

            const float lfoL = std::sin (juce::MathConstants<float>::twoPi * lfoPhase);
            const float lfoR = std::sin (juce::MathConstants<float>::twoPi * (lfoPhase + 0.25f));
            lfoPhase += lfoInc;
            if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;

            const float yl = readHermite (0, juce::jmax (4.0f, curDelay + modDepth * lfoL));
            const float yr = readHermite (1, juce::jmax (4.0f, curDelay + modDepth * lfoR));

            // feedback path: high-pass + low-pass (each repeat gets darker) + soft saturation
            float fl = fbLP.process (0, fbHP.process (0, yl));
            float fr = fbLP.process (1, fbHP.process (1, yr));
            fl = std::tanh (fl * fbCur);
            fr = std::tanh (fr * fbCur);

            const float in = 0.5f * (L[i] + R[i]);
            buf[0][(size_t) wr] = in + fr;     // right feeds left ...
            buf[1][(size_t) wr] = fl;          // ... left feeds right = ping-pong
            wr = (wr + 1) & mask;

            const float m = mixSmooth.getNextValue();
            L[i] += yl * m;
            R[i] += yr * m;
        }
    }

private:
    float readHermite (int ch, float delay) const
    {
        const float rp = (float) wr - delay;
        const int i0 = (int) std::floor (rp);
        const float f = rp - (float) i0;

        const auto& b = buf[(size_t) ch];
        const float ym1 = b[(size_t) ((i0 - 1) & mask)];
        const float y0  = b[(size_t) (i0 & mask)];
        const float y1  = b[(size_t) ((i0 + 1) & mask)];
        const float y2  = b[(size_t) ((i0 + 2) & mask)];

        const float c1 = 0.5f * (y1 - ym1);
        const float c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
        const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
        return ((c3 * f + c2) * f + c1) * f + y0;
    }

    double sr = 44100.0;
    std::array<std::vector<float>, 2> buf;
    int mask = 0, wr = 0;

    float targetDelay = 20000.0f, curDelay = 20000.0f, smoothCoef = 0.0f;
    float feedback = 0.4f, fbCur = 0.4f, modDepth = 0.0f, lfoPhase = 0.0f;
    float mixTarget = 0.0f;
    juce::SmoothedValue<float> mixSmooth;
    StereoBiquad fbHP, fbLP;
};
} // namespace afterglow
