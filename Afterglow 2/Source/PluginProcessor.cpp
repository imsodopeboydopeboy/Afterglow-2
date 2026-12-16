#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace afterglow;

//==============================================================================
// Factory presets. Anything not listed falls back to the parameter's default.
// (Input and Output level are never touched, so your gain staging survives preset changes.)
//==============================================================================
namespace
{
struct Preset
{
    const char* name;
    std::vector<std::pair<const char*, float>> values;
};

const std::vector<Preset>& presets()
{
    static const std::vector<Preset> list =
    {
        { "Cathedral Clean",
          { { pid::amp, 0 }, { pid::drive, 0.25f }, { pid::bass, 0.50f }, { pid::mid, 0.40f }, { pid::treble, 0.60f },
            { pid::cab, 3 }, { pid::swell, 0.f },
            { pid::dlyMix, 0.30f }, { pid::dlySync, 1 }, { pid::dlyFb, 0.50f }, { pid::dlyTone, 0.45f }, { pid::dlyMod, 0.30f },
            { pid::rvMix, 0.45f }, { pid::rvDecay, 9.f }, { pid::rvSize, 0.80f }, { pid::rvDamp, 0.45f },
            { pid::rvShim, 0.25f }, { pid::rvInterval, 0 }, { pid::rvPre, 25.f } } },

        { "Slow Bloom",
          { { pid::amp, 1 }, { pid::drive, 0.35f }, { pid::bass, 0.45f }, { pid::mid, 0.45f }, { pid::treble, 0.55f },
            { pid::cab, 1 }, { pid::swell, 900.f },
            { pid::dlyMix, 0.35f }, { pid::dlySync, 1 }, { pid::dlyFb, 0.55f }, { pid::dlyTone, 0.40f }, { pid::dlyMod, 0.35f },
            { pid::rvMix, 0.50f }, { pid::rvDecay, 12.f }, { pid::rvSize, 0.85f }, { pid::rvDamp, 0.50f },
            { pid::rvShim, 0.35f }, { pid::rvInterval, 0 }, { pid::rvPre, 30.f } } },

        { "Dawn Shimmer",
          { { pid::amp, 0 }, { pid::drive, 0.15f }, { pid::bass, 0.45f }, { pid::mid, 0.35f }, { pid::treble, 0.65f },
            { pid::cab, 1 }, { pid::swell, 0.f },
            { pid::dlyMix, 0.25f }, { pid::dlySync, 1 }, { pid::dlyFb, 0.45f }, { pid::dlyTone, 0.55f }, { pid::dlyMod, 0.25f },
            { pid::rvMix, 0.55f }, { pid::rvDecay, 14.f }, { pid::rvSize, 0.90f }, { pid::rvDamp, 0.40f },
            { pid::rvShim, 0.60f }, { pid::rvInterval, 2 }, { pid::rvPre, 20.f } } },

        { "Velvet Haze",
          { { pid::amp, 2 }, { pid::drive, 0.40f }, { pid::bass, 0.50f }, { pid::mid, 0.50f }, { pid::treble, 0.45f },
            { pid::cab, 0 }, { pid::swell, 400.f },
            { pid::dlyMix, 0.30f }, { pid::dlyTime, 520.f }, { pid::dlyFb, 0.50f }, { pid::dlyTone, 0.35f }, { pid::dlyMod, 0.40f },
            { pid::rvMix, 0.40f }, { pid::rvDecay, 7.f }, { pid::rvSize, 0.70f }, { pid::rvDamp, 0.55f },
            { pid::rvShim, 0.15f }, { pid::rvInterval, 0 }, { pid::rvPre, 15.f } } },

        { "Wall of Glass",
          { { pid::amp, 3 }, { pid::drive, 0.55f }, { pid::bass, 0.40f }, { pid::mid, 0.35f }, { pid::treble, 0.50f },
            { pid::cab, 2 }, { pid::swell, 1200.f },
            { pid::dlyMix, 0.35f }, { pid::dlySync, 1 }, { pid::dlyFb, 0.60f }, { pid::dlyTone, 0.40f }, { pid::dlyMod, 0.30f },
            { pid::rvMix, 0.55f }, { pid::rvDecay, 15.f }, { pid::rvSize, 1.00f }, { pid::rvDamp, 0.55f },
            { pid::rvShim, 0.40f }, { pid::rvInterval, 0 }, { pid::rvPre, 35.f } } },

        { "Sinking Ocean",
          { { pid::amp, 1 }, { pid::drive, 0.30f }, { pid::bass, 0.55f }, { pid::mid, 0.40f }, { pid::treble, 0.45f },
            { pid::cab, 3 }, { pid::swell, 600.f },
            { pid::dlyMix, 0.40f }, { pid::dlyTime, 640.f }, { pid::dlyFb, 0.55f }, { pid::dlyTone, 0.30f }, { pid::dlyMod, 0.50f },
            { pid::rvMix, 0.50f }, { pid::rvDecay, 10.f }, { pid::rvSize, 0.80f }, { pid::rvDamp, 0.60f },
            { pid::rvShim, 0.50f }, { pid::rvInterval, 3 }, { pid::rvPre, 20.f } } },

        { "Tape Memories",
          { { pid::amp, 0 }, { pid::drive, 0.30f }, { pid::bass, 0.50f }, { pid::mid, 0.45f }, { pid::treble, 0.45f },
            { pid::cab, 0 }, { pid::swell, 0.f },
            { pid::dlyMix, 0.45f }, { pid::dlyTime, 380.f }, { pid::dlyFb, 0.60f }, { pid::dlyTone, 0.30f }, { pid::dlyMod, 0.60f },
            { pid::rvMix, 0.25f }, { pid::rvDecay, 3.f }, { pid::rvSize, 0.50f }, { pid::rvDamp, 0.55f },
            { pid::rvShim, 0.0f }, { pid::rvPre, 10.f } } },

        { "Amp Only",
          { { pid::amp, 0 }, { pid::drive, 0.35f }, { pid::cab, 0 }, { pid::swell, 0.f },
            { pid::dlyMix, 0.0f }, { pid::rvMix, 0.0f } } },
    };

    return list;
}
} // namespace

//==============================================================================
AfterglowProcessor::AfterglowProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "AFTERGLOW", createLayout())
{
    pInGain = apvts.getRawParameterValue (pid::inGain);   pAmp = apvts.getRawParameterValue (pid::amp);
    pDrive = apvts.getRawParameterValue (pid::drive);     pBass = apvts.getRawParameterValue (pid::bass);
    pMid = apvts.getRawParameterValue (pid::mid);         pTreble = apvts.getRawParameterValue (pid::treble);
    pCab = apvts.getRawParameterValue (pid::cab);         pSwell = apvts.getRawParameterValue (pid::swell);
    pDlyMix = apvts.getRawParameterValue (pid::dlyMix);   pDlyTime = apvts.getRawParameterValue (pid::dlyTime);
    pDlySync = apvts.getRawParameterValue (pid::dlySync); pDlyFb = apvts.getRawParameterValue (pid::dlyFb);
    pDlyTone = apvts.getRawParameterValue (pid::dlyTone); pDlyMod = apvts.getRawParameterValue (pid::dlyMod);
    pRvMix = apvts.getRawParameterValue (pid::rvMix);     pRvDecay = apvts.getRawParameterValue (pid::rvDecay);
    pRvSize = apvts.getRawParameterValue (pid::rvSize);   pRvDamp = apvts.getRawParameterValue (pid::rvDamp);
    pRvShim = apvts.getRawParameterValue (pid::rvShim);   pRvInterval = apvts.getRawParameterValue (pid::rvInterval);
    pRvPre = apvts.getRawParameterValue (pid::rvPre);     pOut = apvts.getRawParameterValue (pid::outLevel);
}

bool AfterglowProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    const auto& in  = layouts.getMainInputChannelSet();

    if (out != juce::AudioChannelSet::stereo())
        return false;

    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void AfterglowProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sampleRateHz = sampleRate;

    amp.prepare (sampleRate, samplesPerBlock);
    cab.prepare (sampleRate);
    swell.prepare (sampleRate);
    delay.prepare (sampleRate);
    reverb.prepare (sampleRate);

    prevInGain  = juce::Decibels::decibelsToGain (pInGain->load());
    prevOutGain = juce::Decibels::decibelsToGain (pOut->load());

    setLatencySamples (juce::roundToInt (amp.getLatencySamples()) + swell.getLookaheadSamples());
}

double AfterglowProcessor::currentTempo() const
{
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm())
                return juce::jlimit (30.0, 300.0, *bpm);

    return 120.0;
}

void AfterglowProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int n = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();

    if (n == 0 || buffer.getNumChannels() < 2)
    {
        buffer.clear();
        return;
    }

    if (numIn == 0)
        buffer.clear();
    else if (numIn == 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, n);          // mono guitar -> both channels

    for (int c = 2; c < buffer.getNumChannels(); ++c)
        buffer.clear (c, 0, n);

    // ---- input level
    const float inGain = juce::Decibels::decibelsToGain (pInGain->load());
    buffer.applyGainRamp (0, n, prevInGain, inGain);
    prevInGain = inGain;

    // ---- volume swell (before the amp, so the amp "blooms" along with it)
    swell.setTimeMs (pSwell->load());
    swell.process (buffer);

    // ---- amp + cab
    amp.setVoicing ((int) pAmp->load());
    amp.setControls (pDrive->load(), pBass->load(), pMid->load(), pTreble->load());
    amp.process (buffer);

    cab.setVoicing ((int) pCab->load());
    cab.process (buffer);

    // ---- delay (free time in ms, or dotted eighth locked to the host tempo)
    const bool sync = pDlySync->load() > 0.5f;
    const double delaySeconds = sync ? (60.0 / currentTempo()) * 0.75 : (double) pDlyTime->load() * 0.001;
    delay.setParams ((float) (delaySeconds * sampleRateHz), pDlyFb->load(), pDlyTone->load(),
                     pDlyMod->load(), pDlyMix->load());
    delay.process (buffer);

    // ---- shimmer reverb
    const float ratio = std::pow (2.0f, intervalSemitones ((int) pRvInterval->load()) / 12.0f);
    reverb.setParams (pRvMix->load(), pRvDecay->load(), pRvSize->load(), pRvDamp->load(),
                      pRvShim->load(), ratio, pRvPre->load());
    reverb.process (buffer);

    // ---- output level + safety soft-limiter (never lets a feedback runaway hurt your ears or speakers)
    const float outGain = juce::Decibels::decibelsToGain (pOut->load());
    buffer.applyGainRamp (0, n, prevOutGain, outGain);
    prevOutGain = outGain;

    for (int c = 0; c < 2; ++c)
    {
        float* d = buffer.getWritePointer (c);
        for (int i = 0; i < n; ++i)
        {
            float x = d[i];
            if (! std::isfinite (x))
                x = 0.0f;

            const float a = std::abs (x);
            if (a > 0.9f)
                x = std::copysign (0.9f + 0.1f * std::tanh ((a - 0.9f) * 10.0f), x);

            d[i] = x;
        }
    }
}

//==============================================================================
juce::AudioProcessorEditor* AfterglowProcessor::createEditor()
{
    return new AfterglowEditor (*this);
}

int AfterglowProcessor::getNumPrograms() { return (int) presets().size(); }

const juce::String AfterglowProcessor::getProgramName (int index)
{
    const auto& list = presets();
    return (index >= 0 && index < (int) list.size()) ? list[(size_t) index].name : "";
}

void AfterglowProcessor::setCurrentProgram (int index)
{
    const auto& list = presets();
    if (index < 0 || index >= (int) list.size())
        return;

    currentProgram = index;

    // start from defaults (except input/output level), then apply the preset's values
    for (auto* param : getParameters())
    {
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (param))
        {
            if (p->getParameterID() == pid::inGain || p->getParameterID() == pid::outLevel)
                continue;

            p->setValueNotifyingHost (p->getDefaultValue());
        }
    }

    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

//==============================================================================
void AfterglowProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void AfterglowProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AfterglowProcessor();
}
