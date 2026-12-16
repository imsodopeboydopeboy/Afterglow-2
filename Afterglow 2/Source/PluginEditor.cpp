#include "PluginEditor.h"

using namespace afterglow;

namespace
{
const juce::Colour bgTop     { 0xff0d1018 };
const juce::Colour bgBottom  { 0xff1a2031 };
const juce::Colour panelFill { 0xff141925 };
const juce::Colour panelEdge { 0xff262d3f };
const juce::Colour textDim   { 0xff8d97ad };
const juce::Colour textMain  { 0xffd5dcec };

const juce::Colour accentAmp    { 0xffffb067 };
const juce::Colour accentCab    { 0xffffd27a };
const juce::Colour accentSwell  { 0xffff7a90 };
const juce::Colour accentDelay  { 0xff5fd4c4 };
const juce::Colour accentReverb { 0xffa58bff };

juce::Font makeFont (float height, bool bold = false)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}
} // namespace

//==============================================================================
AfterglowLookAndFeel::AfterglowLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff1c2232));
    setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff303852));
    setColour (juce::ComboBox::textColourId, textMain);
    setColour (juce::ComboBox::arrowColourId, textDim);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1a2030));
    setColour (juce::PopupMenu::textColourId, textMain);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff343e5c));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::Slider::textBoxTextColourId, textMain);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, textDim);
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff1c2232));
    setColour (juce::TextButton::textColourOffId, textMain);
}

void AfterglowLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                                             float startAngle, float endAngle, juce::Slider& s)
{
    const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);
    const bool enabled = s.isEnabled();

    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (4.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float arcRadius = radius - 3.0f;

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
    g.setColour (juce::Colour (0xff262d3f));
    g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path value;
    value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, angle, true);
    g.setColour (enabled ? accent : accent.withAlpha (0.25f));
    g.strokePath (value, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float bodyR = radius * 0.64f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff343c52), centre.x, centre.y - bodyR,
                                             juce::Colour (0xff171b27), centre.x, centre.y + bodyR, false));
    g.fillEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);
    g.setColour (juce::Colour (0xff0b0d13));
    g.drawEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.2f);

    juce::Path pointer;
    pointer.addRoundedRectangle (-1.8f, -bodyR + 3.0f, 3.6f, bodyR * 0.42f, 1.5f);
    g.setColour (enabled ? accent.brighter (0.3f) : accent.withAlpha (0.3f));
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
}

void AfterglowLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const auto accent = b.findColour (juce::ToggleButton::tickColourId);
    const bool on = b.getToggleState();

    g.setColour (on ? accent.withAlpha (0.22f) : juce::Colour (0xff1c2232));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (on ? accent : juce::Colour (0xff303852).brighter (highlighted ? 0.25f : 0.0f));
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.2f);
    g.setColour (on ? accent : textDim);
    g.setFont (makeFont (11.0f, true));
    g.drawText (b.getButtonText(), r, juce::Justification::centred);
}

//==============================================================================
AfterglowEditor::AfterglowEditor (AfterglowProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    setSize (980, 520);

    // --- preset bar
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        presetBox.addItem (proc.getProgramName (i), i + 1);

    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.setTextWhenNothingSelected ("Presets");
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
    presetPrev.onClick = [this] { stepPreset (-1); };
    presetNext.onClick = [this] { stepPreset (+1); };
    addAndMakeVisible (presetBox);
    addAndMakeVisible (presetPrev);
    addAndMakeVisible (presetNext);

    // --- amp / cab
    kInput  = addKnob (pid::inGain, "INPUT", accentAmp);
    kDrive  = addKnob (pid::drive,  "DRIVE", accentAmp);
    kBass   = addKnob (pid::bass,   "BASS",  accentAmp);
    kMid    = addKnob (pid::mid,    "MID",   accentAmp);
    kTreble = addKnob (pid::treble, "TREBLE", accentAmp);
    kOutput = addKnob (pid::outLevel, "OUTPUT", accentCab);

    addCombo (ampBox, ampNames());
    addCombo (cabBox, cabNames());
    ampAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, pid::amp, ampBox);
    cabAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, pid::cab, cabBox);

    // --- swell
    kSwell = addKnob (pid::swell, "SWELL TIME", accentSwell);

    // --- delay
    kDlyMix  = addKnob (pid::dlyMix,  "MIX",      accentDelay);
    kDlyTime = addKnob (pid::dlyTime, "TIME",     accentDelay);
    kDlyFb   = addKnob (pid::dlyFb,   "FEEDBACK", accentDelay);
    kDlyTone = addKnob (pid::dlyTone, "TONE",     accentDelay);
    kDlyMod  = addKnob (pid::dlyMod,  "MOD",      accentDelay);

    syncButton.setColour (juce::ToggleButton::tickColourId, accentDelay);
    addAndMakeVisible (syncButton);
    syncAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, pid::dlySync, syncButton);

    // --- reverb
    kRvMix   = addKnob (pid::rvMix,   "MIX",     accentReverb);
    kRvDecay = addKnob (pid::rvDecay, "DECAY",   accentReverb);
    kRvSize  = addKnob (pid::rvSize,  "SIZE",    accentReverb);
    kRvDamp  = addKnob (pid::rvDamp,  "DAMPING", accentReverb);
    kRvShim  = addKnob (pid::rvShim,  "SHIMMER", accentReverb);
    kRvPre   = addKnob (pid::rvPre,   "PRE-DLY", accentReverb);

    addCombo (intervalBox, intervalNames());
    intervalAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, pid::rvInterval, intervalBox);

    ampPanel    = { {}, "AMP",              "",                       accentAmp };
    cabPanel    = { {}, "CAB & OUTPUT",     "",                       accentCab };
    swellPanel  = { {}, "SWELL",            "auto volume pedal",      accentSwell };
    delayPanel  = { {}, "DELAY",            "",                       accentDelay };
    reverbPanel = { {}, "SHIMMER REVERB",   "",                       accentReverb };

    startTimerHz (10);
    timerCallback();
}

AfterglowEditor::~AfterglowEditor()
{
    setLookAndFeel (nullptr);
}

AfterglowEditor::Knob* AfterglowEditor::addKnob (const char* paramId, const juce::String& text, juce::Colour accent)
{
    auto k = std::make_unique<Knob>();

    k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 74, 18);
    k->slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    k->slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
    k->slider.setDoubleClickReturnValue (true, proc.apvts.getParameter (paramId)->convertFrom0to1 (
                                                  proc.apvts.getParameter (paramId)->getDefaultValue()));
    addAndMakeVisible (k->slider);

    k->label.setText (text, juce::dontSendNotification);
    k->label.setJustificationType (juce::Justification::centred);
    k->label.setFont (makeFont (11.0f, true));
    k->label.setColour (juce::Label::textColourId, textDim);
    addAndMakeVisible (k->label);

    k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, paramId, k->slider);

    knobs.push_back (std::move (k));
    return knobs.back().get();
}

void AfterglowEditor::addCombo (juce::ComboBox& box, const juce::StringArray& items)
{
    box.addItemList (items, 1);
    addAndMakeVisible (box);
}

void AfterglowEditor::stepPreset (int delta)
{
    const int count = proc.getNumPrograms();
    const int index = (proc.getCurrentProgram() + delta + count) % count;
    proc.setCurrentProgram (index);
    presetBox.setSelectedId (index + 1, juce::dontSendNotification);
}

void AfterglowEditor::timerCallback()
{
    // when the delay is locked to the host tempo, the Time knob does nothing - grey it out
    const bool sync = proc.apvts.getRawParameterValue (pid::dlySync)->load() > 0.5f;
    if (kDlyTime->slider.isEnabled() == sync)
        kDlyTime->slider.setEnabled (! sync);
}

//==============================================================================
void AfterglowEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (bgTop, 0.0f, 0.0f, bgBottom, 0.0f, (float) getHeight(), false));
    g.fillAll();

    // title
    {
        juce::ColourGradient grad (accentAmp, 24.0f, 0.0f, accentReverb, 230.0f, 0.0f, false);
        g.setGradientFill (grad);
        g.setFont (makeFont (30.0f, true));
        g.drawText ("AFTERGLOW", 24, 12, 240, 40, juce::Justification::centredLeft);

        g.setColour (textDim);
        g.setFont (makeFont (12.0f));
        g.drawText ("ambient guitar amps", 220, 22, 200, 24, juce::Justification::centredLeft);
    }

    for (const auto* panel : { &ampPanel, &cabPanel, &swellPanel, &delayPanel, &reverbPanel })
    {
        const auto area = panel->area.toFloat();
        g.setColour (panelFill);
        g.fillRoundedRectangle (area, 10.0f);
        g.setColour (panelEdge);
        g.drawRoundedRectangle (area.reduced (0.5f), 10.0f, 1.0f);

        // little coloured tab + title
        g.setColour (panel->colour);
        g.fillRoundedRectangle (area.getX() + 12.0f, area.getY() + 16.0f, 3.0f, 14.0f, 1.5f);
        g.setFont (makeFont (12.0f, true));
        g.drawText (panel->title, (int) area.getX() + 22, (int) area.getY() + 10, 170, 26, juce::Justification::centredLeft);

        if (panel->hint.isNotEmpty())
        {
            g.setColour (textDim);
            g.setFont (makeFont (11.0f));
            g.drawText (panel->hint, panel->area.withTrimmedRight (14).withHeight (46).withTrimmedTop (10),
                        juce::Justification::centredRight);
        }
    }
}

void AfterglowEditor::layoutKnobs (juce::Rectangle<int> area, std::initializer_list<Knob*> items)
{
    const int each = area.getWidth() / (int) items.size();

    for (auto* k : items)
    {
        auto cell = area.removeFromLeft (each);
        k->label.setBounds (cell.removeFromTop (16));
        k->slider.setBounds (cell);
    }
}

void AfterglowEditor::resized()
{
    auto r = getLocalBounds();

    // preset bar (top right)
    auto top = r.removeFromTop (64);
    auto bar = top.removeFromRight (400).reduced (0, 18).withTrimmedRight (20);
    presetNext.setBounds (bar.removeFromRight (30));
    bar.removeFromRight (4);
    presetPrev.setBounds (bar.removeFromRight (30));
    bar.removeFromRight (8);
    presetBox.setBounds (bar);

    r.reduce (16, 0);
    auto rowA = r.removeFromTop (196);
    r.removeFromTop (12);
    auto rowB = r.removeFromTop (222);

    ampPanel.area = rowA.removeFromLeft (480);
    rowA.removeFromLeft (12);
    cabPanel.area = rowA.removeFromLeft (220);
    rowA.removeFromLeft (12);
    swellPanel.area = rowA;

    delayPanel.area = rowB.removeFromLeft (436);
    rowB.removeFromLeft (12);
    reverbPanel.area = rowB;

    auto body = [] (juce::Rectangle<int> panel)
    {
        auto inner = panel.reduced (12, 10);
        auto header = inner.removeFromTop (30);
        return std::make_pair (header, inner);
    };

    {
        auto [header, inner] = body (ampPanel.area);
        ampBox.setBounds (header.removeFromRight (170).reduced (0, 2));
        layoutKnobs (inner, { kInput, kDrive, kBass, kMid, kTreble });
    }
    {
        auto [header, inner] = body (cabPanel.area);
        cabBox.setBounds (header.removeFromRight (120).reduced (0, 2));
        layoutKnobs (inner.reduced (40, 0), { kOutput });
    }
    {
        auto [header, inner] = body (swellPanel.area);
        juce::ignoreUnused (header);
        layoutKnobs (inner.reduced (50, 0), { kSwell });
    }
    {
        auto [header, inner] = body (delayPanel.area);
        syncButton.setBounds (header.removeFromRight (140).reduced (0, 3));
        layoutKnobs (inner, { kDlyMix, kDlyTime, kDlyFb, kDlyTone, kDlyMod });
    }
    {
        auto [header, inner] = body (reverbPanel.area);
        intervalBox.setBounds (header.removeFromRight (140).reduced (0, 2));
        layoutKnobs (inner, { kRvMix, kRvDecay, kRvSize, kRvDamp, kRvShim, kRvPre });
    }
}
