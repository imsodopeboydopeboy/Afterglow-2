#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

//==============================================================================
class AfterglowLookAndFeel : public juce::LookAndFeel_V4
{
public:
    AfterglowLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool shouldDrawButtonAsHighlighted,
                           bool shouldDrawButtonAsDown) override;
};

//==============================================================================
class AfterglowEditor : public juce::AudioProcessorEditor,
                        private juce::Timer
{
public:
    explicit AfterglowEditor (AfterglowProcessor&);
    ~AfterglowEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    struct Panel
    {
        juce::Rectangle<int> area;
        juce::String title;
        juce::String hint;
        juce::Colour colour;
    };

    Knob* addKnob (const char* paramId, const juce::String& text, juce::Colour accent);
    void addCombo (juce::ComboBox& box, const juce::StringArray& items);
    void layoutKnobs (juce::Rectangle<int> area, std::initializer_list<Knob*> items);
    void stepPreset (int delta);
    void timerCallback() override;

    AfterglowProcessor& proc;
    AfterglowLookAndFeel laf;

    std::vector<std::unique_ptr<Knob>> knobs;
    Knob *kInput = nullptr, *kDrive = nullptr, *kBass = nullptr, *kMid = nullptr, *kTreble = nullptr,
         *kOutput = nullptr, *kSwell = nullptr,
         *kDlyMix = nullptr, *kDlyTime = nullptr, *kDlyFb = nullptr, *kDlyTone = nullptr, *kDlyMod = nullptr,
         *kRvMix = nullptr, *kRvDecay = nullptr, *kRvSize = nullptr, *kRvDamp = nullptr,
         *kRvShim = nullptr, *kRvPre = nullptr;

    juce::ComboBox presetBox, ampBox, cabBox, intervalBox;
    juce::TextButton presetPrev { "<" }, presetNext { ">" };
    juce::ToggleButton syncButton { "DOTTED 1/8 SYNC" };

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ampAttachment, cabAttachment, intervalAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> syncAttachment;

    Panel ampPanel, cabPanel, swellPanel, delayPanel, reverbPanel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AfterglowEditor)
};
