#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <vector>

namespace afterglow
{
// Automatic volume swell: every time you pick a note, the volume fades up from silence
// (like riding a volume pedal), so notes bloom in instead of attacking.
//
// A tiny look-ahead delay (1.5 ms) lets the swell shut the volume *before* the pick
// attack arrives, so there are no clicks. The delay is always on, so latency never changes.
class VolumeSwell
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        lookahead = juce::jmax (8, juce::roundToInt (0.0015 * sr));

        for (auto& line : delayLine)
            line.assign ((size_t) kLineSize, 0.0f);

        fastAtk = coef (0.0004);
        fastRel = coef (0.030);
        slowAtk = coef (0.060);
        slowRel = coef (0.250);
        fadeLength = juce::jmax (4, lookahead - 28);
        reset();
    }

    int getLookaheadSamples() const { return lookahead; }

    void reset()
    {
        for (auto& line : delayLine)
            std::fill (line.begin(), line.end(), 0.0f);

        writePos = 0;
        fast = slow = 0.0f;
        progress = 1.0f;
        currentGain = 1.0f;
        fading = 0;
        holdoff = 0;
    }

    void setTimeMs (float ms) { timeMs = ms; }

    void process (juce::AudioBuffer<float>& buffer)
    {
        const int n = buffer.getNumSamples();
        const int ch = juce::jmin (buffer.getNumChannels(), 2);
        const bool active = timeMs >= 20.0f;
        const float step = active ? 1.0f / (float) (timeMs * 0.001 * sr) : 1.0f;

        float* data[2] = { buffer.getWritePointer (0), ch > 1 ? buffer.getWritePointer (1) : nullptr };

        for (int i = 0; i < n; ++i)
        {
            float detect = 0.0f;
            for (int c = 0; c < ch; ++c)
                detect = juce::jmax (detect, std::abs (data[c][i]));

            // delay the audio a little so the swell can react before the attack arrives
            float delayed[2] = { 0.0f, 0.0f };
            for (int c = 0; c < ch; ++c)
            {
                delayLine[(size_t) c][(size_t) writePos] = data[c][i];
                delayed[c] = delayLine[(size_t) c][(size_t) ((writePos - lookahead) & (kLineSize - 1))];
            }
            writePos = (writePos + 1) & (kLineSize - 1);

            float gain = 1.0f;

            if (active)
            {
                fast += (detect - fast) * (detect > fast ? fastAtk : fastRel);
                slow += (detect - slow) * (detect > slow ? slowAtk : slowRel);

                if (holdoff > 0)
                    --holdoff;

                // a new pick = the fast envelope jumps well above the slow one
                if (holdoff == 0 && fading == 0 && fast > 0.002f && fast > 1.7f * slow)
                {
                    fading = fadeLength;
                    fadeStart = currentGain;
                    holdoff = juce::roundToInt (0.12 * sr);
                }

                if (fading > 0)
                {
                    gain = fadeStart * ((float) fading / (float) fadeLength);
                    if (--fading == 0)
                        progress = 0.0f;
                }
                else
                {
                    progress = juce::jmin (1.0f, progress + step);
                    gain = progress * progress * (3.0f - 2.0f * progress);   // smooth S-curve
                }
            }
            else
            {
                progress = 1.0f;
                fading = 0;
            }

            currentGain = gain;

            for (int c = 0; c < ch; ++c)
                data[c][i] = delayed[c] * gain;
        }
    }

private:
    static constexpr int kLineSize = 1024;

    float coef (double seconds) const { return 1.0f - std::exp (-1.0f / (float) (seconds * sr)); }

    double sr = 44100.0;
    int lookahead = 72;
    int fadeLength = 40;
    float timeMs = 0.0f;

    std::array<std::vector<float>, 2> delayLine;
    int writePos = 0;

    float fastAtk = 0, fastRel = 0, slowAtk = 0, slowRel = 0;
    float fast = 0, slow = 0;
    float progress = 1.0f, currentGain = 1.0f, fadeStart = 1.0f;
    int fading = 0, holdoff = 0;
};
} // namespace afterglow
