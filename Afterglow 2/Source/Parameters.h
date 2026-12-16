#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace afterglow
{
namespace pid
{
    inline constexpr auto inGain     = "inGain";
    inline constexpr auto amp        = "amp";
    inline constexpr auto drive      = "drive";
    inline constexpr auto bass       = "bass";
    inline constexpr auto mid        = "mid";
    inline constexpr auto treble     = "treble";
    inline constexpr auto cab        = "cab";
    inline constexpr auto swell      = "swell";
    inline constexpr auto dlyMix     = "dlyMix";
    inline constexpr auto dlyTime    = "dlyTime";
    inline constexpr auto dlySync    = "dlySync";
    inline constexpr auto dlyFb      = "dlyFb";
    inline constexpr auto dlyTone    = "dlyTone";
    inline constexpr auto dlyMod     = "dlyMod";
    inline constexpr auto rvMix      = "rvMix";
    inline constexpr auto rvDecay    = "rvDecay";
    inline constexpr auto rvSize     = "rvSize";
    inline constexpr auto rvDamp     = "rvDamp";
    inline constexpr auto rvShim     = "rvShim";
    inline constexpr auto rvInterval = "rvInterval";
    inline constexpr auto rvPre      = "rvPre";
    inline constexpr auto outLevel   = "outLevel";
}

inline juce::StringArray ampNames()      { return { "Glass Clean", "Warm Chime", "Velvet Drive", "Wall of Sound" }; }
inline juce::StringArray cabNames()      { return { "Open 1x12", "Chime 2x12", "Closed 4x12", "Hi-Fi Air", "Off" }; }
inline juce::StringArray intervalNames() { return { "Octave", "Fifth", "Octave + 5th", "Octave Down" }; }

// semitones for each shimmer interval
inline float intervalSemitones (int index)
{
    static const float st[] = { 12.0f, 7.0f, 19.0f, -12.0f };
    return st[juce::jlimit (0, 3, index)];
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    using PID = ParameterID;
    using Attr = AudioParameterFloatAttributes;

    auto db = [] (float v, int) { return String (v, 1) + " dB"; };
    auto ms = [] (float v, int) { return String (roundToInt (v)) + " ms"; };
    auto pct = [] (float v, int) { return String (roundToInt (v * 100.0f)) + "%"; };
    auto fromPct = [] (const String& t) { return t.getFloatValue() / 100.0f; };

    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto pctParam = [&] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (
            PID { id, 1 }, name, NormalisableRange<float> (0.0f, 1.0f, 0.001f), def,
            Attr().withStringFromValueFunction (pct).withValueFromStringFunction (fromPct)));
    };

    // ---- amp
    p.push_back (std::make_unique<AudioParameterFloat> (PID { pid::inGain, 1 }, "Input",
        NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, Attr().withStringFromValueFunction (db)));
    p.push_back (std::make_unique<AudioParameterChoice> (PID { pid::amp, 1 }, "Amp", ampNames(), 0));
    pctParam (pid::drive,  "Drive",  0.35f);
    pctParam (pid::bass,   "Bass",   0.50f);
    pctParam (pid::mid,    "Mid",    0.45f);
    pctParam (pid::treble, "Treble", 0.55f);
    p.push_back (std::make_unique<AudioParameterChoice> (PID { pid::cab, 1 }, "Cab", cabNames(), 3));

    // ---- swell
    p.push_back (std::make_unique<AudioParameterFloat> (PID { pid::swell, 1 }, "Swell",
        NormalisableRange<float> (0.0f, 2000.0f, 1.0f, 0.5f), 0.0f,
        Attr().withStringFromValueFunction ([] (float v, int) { return v < 20.0f ? String ("Off") : String (roundToInt (v)) + " ms"; })));

    // ---- delay
    pctParam (pid::dlyMix, "Delay Mix", 0.30f);
    p.push_back (std::make_unique<AudioParameterFloat> (PID { pid::dlyTime, 1 }, "Delay Time",
        NormalisableRange<float> (40.0f, 1500.0f, 1.0f, 0.5f), 420.0f, Attr().withStringFromValueFunction (ms)));
    p.push_back (std::make_unique<AudioParameterBool> (PID { pid::dlySync, 1 }, "Dotted 1/8 Sync", false));
    pctParam (pid::dlyFb,   "Feedback",   0.45f);
    pctParam (pid::dlyTone, "Delay Tone", 0.50f);
    pctParam (pid::dlyMod,  "Delay Mod",  0.25f);

    // ---- reverb
    pctParam (pid::rvMix, "Reverb Mix", 0.35f);
    p.push_back (std::make_unique<AudioParameterFloat> (PID { pid::rvDecay, 1 }, "Decay",
        NormalisableRange<float> (0.5f, 20.0f, 0.1f, 0.5f), 6.0f,
        Attr().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " s"; })));
    pctParam (pid::rvSize, "Size", 0.60f);
    pctParam (pid::rvDamp, "Damping", 0.50f);
    pctParam (pid::rvShim, "Shimmer", 0.25f);
    p.push_back (std::make_unique<AudioParameterChoice> (PID { pid::rvInterval, 1 }, "Shimmer Interval", intervalNames(), 0));
    p.push_back (std::make_unique<AudioParameterFloat> (PID { pid::rvPre, 1 }, "Pre-Delay",
        NormalisableRange<float> (0.0f, 120.0f, 1.0f), 20.0f, Attr().withStringFromValueFunction (ms)));

    // ---- output
    p.push_back (std::make_unique<AudioParameterFloat> (PID { pid::outLevel, 1 }, "Output",
        NormalisableRange<float> (-24.0f, 6.0f, 0.1f), 0.0f, Attr().withStringFromValueFunction (db)));

    return { p.begin(), p.end() };
}
} // namespace afterglow
