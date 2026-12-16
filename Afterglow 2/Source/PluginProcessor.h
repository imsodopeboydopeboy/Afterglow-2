#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "DSP/AmpModel.h"
#include "DSP/CabModel.h"
#include "DSP/VolumeSwell.h"
#include "DSP/PingPongDelay.h"
#include "DSP/ShimmerReverb.h"

class AfterglowProcessor : public juce::AudioProcessor
{
public:
    AfterglowProcessor();
    ~AfterglowProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Afterglow"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 20.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

private:
    double currentTempo() const;

    afterglow::AmpModel amp;
    afterglow::CabModel cab;
    afterglow::VolumeSwell swell;
    afterglow::PingPongDelay delay;
    afterglow::ShimmerReverb reverb;

    std::atomic<float>* pInGain = nullptr;  std::atomic<float>* pAmp = nullptr;
    std::atomic<float>* pDrive = nullptr;   std::atomic<float>* pBass = nullptr;
    std::atomic<float>* pMid = nullptr;     std::atomic<float>* pTreble = nullptr;
    std::atomic<float>* pCab = nullptr;     std::atomic<float>* pSwell = nullptr;
    std::atomic<float>* pDlyMix = nullptr;  std::atomic<float>* pDlyTime = nullptr;
    std::atomic<float>* pDlySync = nullptr; std::atomic<float>* pDlyFb = nullptr;
    std::atomic<float>* pDlyTone = nullptr; std::atomic<float>* pDlyMod = nullptr;
    std::atomic<float>* pRvMix = nullptr;   std::atomic<float>* pRvDecay = nullptr;
    std::atomic<float>* pRvSize = nullptr;  std::atomic<float>* pRvDamp = nullptr;
    std::atomic<float>* pRvShim = nullptr;  std::atomic<float>* pRvInterval = nullptr;
    std::atomic<float>* pRvPre = nullptr;   std::atomic<float>* pOut = nullptr;

    double sampleRateHz = 44100.0;
    float prevInGain = 1.0f, prevOutGain = 1.0f;
    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AfterglowProcessor)
};
