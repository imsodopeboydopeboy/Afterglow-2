#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "Biquad.h"

namespace afterglow
{
// A speaker cabinet built from filters (no impulse responses needed):
// low-cut, a cabinet "thump", a mid scoop, a presence bump, and a steep high-cut.
struct CabVoicing
{
    float hpHz;
    float lowHz,  lowDb,  lowQ;
    float midHz,  midDb,  midQ;
    float presHz, presDb, presQ;
    float lpHz;
    bool  bypass;
};

inline const CabVoicing& cabVoicing (int index)
{
    static const CabVoicing v[] =
    {
        //  hp    low: hz   dB    Q     mid: hz   dB     Q     pres: hz   dB    Q     lp      bypass
        {  85.f,     120.f, 3.0f, 0.9f,      700.f, -2.5f, 0.8f,       2400.f, 3.5f, 1.1f,  5800.f, false },  // Open 1x12
        {  80.f,     105.f, 2.5f, 0.9f,      900.f, -1.5f, 0.9f,       3200.f, 4.5f, 1.3f,  7000.f, false },  // Chime 2x12
        {  70.f,      95.f, 4.5f, 1.0f,      500.f, -3.0f, 0.8f,       2800.f, 3.5f, 1.2f,  5000.f, false },  // Closed 4x12
        {  55.f,      90.f, 1.5f, 0.8f,      800.f, -1.0f, 0.7f,       5200.f, 2.5f, 0.8f, 10500.f, false },  // Hi-Fi Air
        {  20.f,     100.f, 0.0f, 1.0f,      800.f,  0.0f, 1.0f,       3000.f, 0.0f, 1.0f, 20000.f, true  },  // Off
    };
    return v[juce::jlimit (0, 4, index)];
}

class CabModel
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        reset();
        dirty = true;
        update();
    }

    void reset()
    {
        hp.reset(); low.reset(); mid.reset(); pres.reset(); lp1.reset(); lp2.reset();
    }

    void setVoicing (int index)
    {
        if (index != voicing) { voicing = index; dirty = true; }
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        update();

        if (cabVoicing (voicing).bypass)
            return;

        const int n = buffer.getNumSamples();
        const int ch = juce::jmin (buffer.getNumChannels(), 2);

        for (int c = 0; c < ch; ++c)
        {
            float* d = buffer.getWritePointer (c);
            for (int i = 0; i < n; ++i)
            {
                float x = hp.process (c, d[i]);
                x = low.process (c, x);
                x = mid.process (c, x);
                x = pres.process (c, x);
                x = lp1.process (c, x);
                d[i] = lp2.process (c, x);
            }
        }
    }

private:
    void update()
    {
        if (! dirty)
            return;

        dirty = false;
        const auto& v = cabVoicing (voicing);
        hp.setCoeffs (biquad::highPass (sr, v.hpHz, 0.7071));
        low.setCoeffs (biquad::peak (sr, v.lowHz, v.lowQ, v.lowDb));
        mid.setCoeffs (biquad::peak (sr, v.midHz, v.midQ, v.midDb));
        pres.setCoeffs (biquad::peak (sr, v.presHz, v.presQ, v.presDb));
        lp1.setCoeffs (biquad::lowPass (sr, v.lpHz, 0.5412));
        lp2.setCoeffs (biquad::lowPass (sr, v.lpHz, 1.3066));
    }

    double sr = 44100.0;
    int voicing = 0;
    bool dirty = true;
    StereoBiquad hp, low, mid, pres, lp1, lp2;
};
} // namespace afterglow
