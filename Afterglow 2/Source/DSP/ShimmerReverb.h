#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <vector>
#include "Biquad.h"

namespace afterglow
{
// Circular delay line with linear interpolation. read (1) = the sample written last.
struct DelayBuf
{
    std::vector<float> b;
    int mask = 0, w = 0;

    void prepare (int maxSamples)
    {
        int n = 1;
        while (n < maxSamples + 8) n <<= 1;
        b.assign ((size_t) n, 0.0f);
        mask = n - 1;
        w = 0;
    }

    void clear() { std::fill (b.begin(), b.end(), 0.0f); w = 0; }
    void write (float x) { b[(size_t) w] = x; w = (w + 1) & mask; }

    float read (float delay) const
    {
        const float rp = (float) w - delay;
        const int i0 = (int) std::floor (rp);
        const float f = rp - (float) i0;
        return b[(size_t) (i0 & mask)] * (1.0f - f) + b[(size_t) ((i0 + 1) & mask)] * f;
    }
};

struct Allpass
{
    DelayBuf buf;
    int len = 1;
    float g = 0.62f;

    void prepare (int length) { len = juce::jmax (1, length); buf.prepare (len + 4); }
    void clear() { buf.clear(); }

    float process (float x)
    {
        const float d = buf.read ((float) len);
        const float w = x + g * d;
        buf.write (w);
        return d - g * w;
    }
};

// Two overlapping, windowed read heads sweeping through a delay line = a simple granular pitch shifter.
class PitchShifter
{
public:
    void prepare (double sampleRate)
    {
        window = (float) (0.060 * sampleRate);
        buf.prepare ((int) window + 16);
        reset();
    }

    void reset() { buf.clear(); phase = 0.0f; }
    void setRatio (float r) { ratio = r; }

    float process (float x)
    {
        buf.write (x);

        float p1 = phase + 0.5f;
        if (p1 >= 1.0f) p1 -= 1.0f;

        const float s0 = std::sin (juce::MathConstants<float>::pi * phase);
        const float s1 = std::sin (juce::MathConstants<float>::pi * p1);
        const float out = buf.read (1.0f + phase * window) * s0 * s0
                        + buf.read (1.0f + p1 * window) * s1 * s1;

        phase += (1.0f - ratio) / window;
        if (phase >= 1.0f) phase -= 1.0f;
        if (phase < 0.0f)  phase += 1.0f;

        return out;
    }

private:
    DelayBuf buf;
    float window = 2880.0f, phase = 0.0f, ratio = 2.0f;
};

// Big, slow reverb: 8-line feedback delay network with a Hadamard mixing matrix, modulated lines,
// frequency-dependent decay, pre-delay and a "shimmer" path that pitch-shifts the tail
// and feeds it back into the reverb so every pass climbs higher.
class ShimmerReverb
{
public:
    static constexpr int N = 8;

    void prepare (double sampleRate)
    {
        sr = sampleRate;

        const float baseMs[N] = { 26.3f, 31.7f, 37.9f, 41.9f, 47.3f, 53.9f, 59.3f, 67.7f };
        for (int k = 0; k < N; ++k)
        {
            baseLen[(size_t) k] = baseMs[k] * 0.001f * (float) sr;
            line[(size_t) k].prepare ((int) (baseLen[(size_t) k] * 2.3f) + (int) (0.004 * sr) + 16);
            lfoRate[(size_t) k] = 0.07f + 0.031f * (float) k;
            lfoStart[(size_t) k] = (float) k / (float) N;
        }

        const float apMs[4] = { 4.7f, 7.9f, 11.3f, 16.1f };
        for (int k = 0; k < 4; ++k)
            ap[(size_t) k].prepare (juce::roundToInt (apMs[k] * 0.001f * (float) sr));

        preDelay.prepare ((int) (0.16 * sr));
        shifter.prepare (sr);

        modDepth = 0.0009f * (float) sr;
        sizeSmooth = 1.0f - std::exp (-1.0f / (float) (0.5 * sr));
        mixSmooth.reset (sr, 0.05);

        shHP.setCoeffs (biquad::highPass (sr, 180.0, 0.7071));
        shLP.setCoeffs (biquad::lowPass (sr, 6500.0, 0.7071));

        reset();
    }

    void reset()
    {
        for (auto& l : line) l.clear();
        for (auto& a : ap) a.clear();
        preDelay.clear();
        shifter.reset();
        shHP.reset();
        shLP.reset();
        dampZ.fill (0.0f);
        lfoPhase = lfoStart;
        shimFb = 0.0f;
        scaleCur = scaleTarget;
        preCur = preTarget;
        shimCur = shimTarget;
        mixSmooth.setCurrentAndTargetValue (mixTarget);
    }

    void setParams (float mix, float decaySec, float size01, float damp01,
                    float shimmer01, float ratio, float preMs)
    {
        mixTarget = mix;
        mixSmooth.setTargetValue (mix);
        rt60 = juce::jmax (0.2f, decaySec);
        scaleTarget = 0.6f + 1.6f * size01;
        const float cutoff = 14000.0f * std::pow (0.1f, damp01);          // 14 kHz .. 1.4 kHz
        dampA = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * cutoff / (float) sr);
        shimTarget = 0.55f * shimmer01;
        shifter.setRatio (ratio);
        shHP.setCoeffs (biquad::highPass (sr, ratio < 1.0f ? 45.0 : 180.0, 0.7071));   // keep low notes when shifting down
        preTarget = juce::jmax (1.0f, preMs * 0.001f * (float) sr);
    }

    // expects 2 channels
    void process (juce::AudioBuffer<float>& buffer)
    {
        if (buffer.getNumChannels() < 2)
            return;

        const int n = buffer.getNumSamples();
        float* L = buffer.getWritePointer (0);
        float* R = buffer.getWritePointer (1);

        // loop gains from the decay time (RT60) at the current room size
        std::array<float, N> g {};
        float gSq = 0.0f;
        for (size_t k = 0; k < (size_t) N; ++k)
        {
            g[k] = std::pow (10.0f, -3.0f * baseLen[k] * scaleCur / ((float) sr * rt60));
            gSq += g[k] * g[k];
        }
        // keep the loudness roughly constant no matter how long the tail is
        const float inScale = std::sqrt (juce::jmax (0.02f, 1.0f - gSq / (float) N));

        for (int i = 0; i < n; ++i)
        {
            scaleCur += (scaleTarget - scaleCur) * sizeSmooth;
            preCur   += (preTarget - preCur) * sizeSmooth;
            shimCur  += (shimTarget - shimCur) * 0.001f;
            const float m = mixSmooth.getNextValue() * 1.5f;

            // pre-delay + diffusion
            preDelay.write (0.5f * (L[i] + R[i]));
            float x = preDelay.read (preCur);
            for (auto& a : ap)
                x = a.process (x);

            // read the 8 lines (slightly modulated so the tail never rings metallic)
            std::array<float, N> y {}, t {};
            for (size_t k = 0; k < (size_t) N; ++k)
            {
                lfoPhase[k] += lfoRate[k] / (float) sr;
                if (lfoPhase[k] >= 1.0f) lfoPhase[k] -= 1.0f;
                const float d = baseLen[k] * scaleCur + modDepth * std::sin (juce::MathConstants<float>::twoPi * lfoPhase[k]);
                y[k] = line[k].read (juce::jmax (2.0f, d));

                dampZ[k] += dampA * (y[k] - dampZ[k]);       // darker with every pass
                t[k] = dampZ[k] * g[k];
            }

            hadamard (t.data());

            const float inj = (x + shimFb) * inScale;
            for (size_t k = 0; k < (size_t) N; ++k)
                line[k].write (t[k] + inj * injSign[k]);

            float oL = 0.0f, oR = 0.0f;
            for (size_t k = 0; k < (size_t) N; ++k)
            {
                oL += y[k] * outSignL[k];
                oR += y[k] * outSignR[k];
            }
            oL *= 0.35355339f;
            oR *= 0.35355339f;

            // shimmer: pitch-shift the tail and send it back in
            float sh = shifter.process (0.5f * (oL + oR));
            sh = shLP.process (shHP.process (sh));
            shimFb = std::tanh (sh * shimCur);

            L[i] += oL * m;
            R[i] += oR * m;
        }
    }

private:
    static void hadamard (float* x)
    {
        for (int h = 1; h < N; h <<= 1)
            for (int i = 0; i < N; i += h * 2)
                for (int j = i; j < i + h; ++j)
                {
                    const float a = x[j], b = x[j + h];
                    x[j] = a + b;
                    x[j + h] = a - b;
                }

        for (int i = 0; i < N; ++i)
            x[i] *= 0.35355339f;
    }

    static constexpr std::array<float, N> injSign  { 1.f, -1.f, 1.f, -1.f, -1.f, 1.f, -1.f, 1.f };
    static constexpr std::array<float, N> outSignL { 1.f, -1.f, 1.f, 1.f, -1.f, 1.f, -1.f, -1.f };
    static constexpr std::array<float, N> outSignR { 1.f, 1.f, -1.f, 1.f, 1.f, -1.f, -1.f, -1.f };

    double sr = 44100.0;

    std::array<DelayBuf, N> line;
    std::array<float, N> baseLen {}, lfoRate {}, lfoStart {}, lfoPhase {}, dampZ {};
    std::array<Allpass, 4> ap;
    DelayBuf preDelay;
    PitchShifter shifter;
    Biquad shHP, shLP;

    float rt60 = 6.0f, dampA = 0.5f, modDepth = 0.0f, sizeSmooth = 0.0f;
    float scaleTarget = 1.5f, scaleCur = 1.5f;
    float preTarget = 960.0f, preCur = 960.0f;
    float shimTarget = 0.0f, shimCur = 0.0f, shimFb = 0.0f;
    float mixTarget = 0.0f;
    juce::SmoothedValue<float> mixSmooth;
};
} // namespace afterglow
