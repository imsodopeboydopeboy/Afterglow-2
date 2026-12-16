// Offline test host for Afterglow.
//
//   AfterglowTestHost <path/to/Afterglow.vst3> <output-folder>
//
// Loads the real VST3 binary, plays a synthetic plucked-guitar arpeggio through every preset,
// writes each result to a WAV file, and prints peak / RMS / NaN checks. It also stress-tests
// odd sample rates and block sizes.

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <random>
#include "../Source/DSP/ShimmerReverb.h"

namespace
{
// Karplus-Strong plucked string, a decent stand-in for a clean DI guitar.
void addPluck (std::vector<float>& out, size_t start, double freq, double sr, float amp, std::mt19937& rng)
{
    const int period = juce::jmax (2, (int) std::round (sr / freq));
    std::vector<float> ring ((size_t) period);
    std::uniform_real_distribution<float> dist (-1.0f, 1.0f);

    float lp = 0.0f;
    for (auto& s : ring)
    {
        lp += 0.55f * (dist (rng) - lp);       // soften the pick noise a bit
        s = lp;
    }

    size_t idx = 0;
    for (size_t i = start; i < out.size(); ++i)
    {
        const size_t next = (idx + 1) % ring.size();
        const float y = ring[idx];
        ring[idx] = 0.9965f * 0.5f * (ring[idx] + ring[next]);
        idx = next;
        out[i] += y * amp;

        if (std::abs (y) < 1.0e-5f && i > start + (size_t) (sr * 6.0))
            break;
    }
}

std::vector<float> makeGuitarPhrase (double sr, double seconds)
{
    std::vector<float> sig ((size_t) (sr * seconds), 0.0f);
    std::mt19937 rng (1234);

    // Dmaj7 - Bm7 - Gmaj7 - A, arpeggiated
    const double chords[4][4] = { { 146.83, 220.00, 277.18, 369.99 },
                                  { 123.47, 185.00, 220.00, 293.66 },
                                  {  98.00, 146.83, 185.00, 246.94 },
                                  { 110.00, 164.81, 220.00, 277.18 } };
    const double step = 0.7;
    int n = 0;
    for (int chord = 0; chord < 4; ++chord)
        for (int note = 0; note < 4; ++note, ++n)
            addPluck (sig, (size_t) (sr * (0.2 + n * step)), chords[chord][note], sr, 0.28f, rng);

    return sig;
}

struct Stats
{
    double peak = 0.0, rmsPlay = 0.0, rmsTailEarly = 0.0, rmsTailLate = 0.0;
    int nonFinite = 0;
};

double toDb (double x) { return 20.0 * std::log10 (juce::jmax (x, 1.0e-9)); }

Stats render (juce::AudioPluginInstance& plugin, const std::vector<float>& input, double sr, int block,
              juce::AudioBuffer<float>& result, double playSeconds)
{
    plugin.reset();

    const size_t total = input.size();
    result.setSize (2, (int) total, false, true, false);
    result.clear();

    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    Stats s;

    double sumPlay = 0.0, sumEarly = 0.0, sumLate = 0.0;
    size_t nPlay = 0, nEarly = 0, nLate = 0;
    const size_t playEnd = (size_t) (playSeconds * sr);
    const size_t lateStart = total - (size_t) (sr * 1.0);

    for (size_t pos = 0; pos < total; pos += (size_t) block)
    {
        const int n = (int) juce::jmin ((size_t) block, total - pos);
        buf.setSize (2, n, false, false, true);

        for (int i = 0; i < n; ++i)
        {
            buf.setSample (0, i, input[pos + (size_t) i]);
            buf.setSample (1, i, input[pos + (size_t) i]);
        }

        plugin.processBlock (buf, midi);

        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                const float v = buf.getSample (c, i);
                if (! std::isfinite (v)) { ++s.nonFinite; continue; }

                s.peak = juce::jmax (s.peak, (double) std::abs (v));
                const size_t at = pos + (size_t) i;
                if (at < playEnd)       { sumPlay += (double) v * v;  ++nPlay; }
                else if (at >= lateStart) { sumLate += (double) v * v; ++nLate; }
                else if (at < playEnd + (size_t) (sr * 2.0)) { sumEarly += (double) v * v; ++nEarly; }
            }

        for (int c = 0; c < 2; ++c)
            result.copyFrom (c, (int) pos, buf, c, 0, n);
    }

    s.rmsPlay = std::sqrt (sumPlay / (double) juce::jmax ((size_t) 1, nPlay));
    s.rmsTailEarly = std::sqrt (sumEarly / (double) juce::jmax ((size_t) 1, nEarly));
    s.rmsTailLate = std::sqrt (sumLate / (double) juce::jmax ((size_t) 1, nLate));
    return s;
}

void writeWav (const juce::File& file, const juce::AudioBuffer<float>& buf, double sr)
{
    file.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer (
        wav.createWriterFor (new juce::FileOutputStream (file), sr, 2, 16, {}, 0));

    if (writer != nullptr)
        writer->writeFromAudioSampleBuffer (buf, 0, buf.getNumSamples());
}
} // namespace

// The pitch shifter that drives the shimmer, tested on its own with a clean sine wave.
void pitchShifterSelfTest()
{
    std::printf ("Pitch shifter self-test (sine in -> strongest output frequency):\n");
    const double sr = 48000.0;

    for (auto [name, semis] : { std::pair<const char*, double> { "Octave", 12 }, { "Fifth", 7 },
                                { "Octave + 5th", 19 }, { "Octave Down", -12 } })
    {
        afterglow::PitchShifter shifter;
        shifter.prepare (sr);
        const double ratio = std::pow (2.0, semis / 12.0);
        shifter.setRatio ((float) ratio);

        const double inFreq = 220.0;
        const int n = (int) (sr * 2.0);
        std::vector<double> out ((size_t) n);
        for (int i = 0; i < n; ++i)
            out[(size_t) i] = shifter.process ((float) std::sin (2.0 * juce::MathConstants<double>::pi * inFreq * i / sr));

        // find the strongest frequency with a direct DFT scan over 50..1500 Hz (last second only)
        double bestF = 0.0, bestMag = 0.0, total = 0.0;
        for (double f = 50.0; f < 1500.0; f += 0.5)
        {
            double re = 0.0, im = 0.0;
            for (int i = n / 2; i < n; ++i)
            {
                const double ph = 2.0 * juce::MathConstants<double>::pi * f * i / sr;
                re += out[(size_t) i] * std::cos (ph);
                im += out[(size_t) i] * std::sin (ph);
            }
            const double mag = std::sqrt (re * re + im * im);
            total += mag * mag;
            if (mag > bestMag) { bestMag = mag; bestF = f; }
        }

        std::printf ("  %-13s expected %7.1f Hz   measured %7.1f Hz   %s\n", name, inFreq * ratio, bestF,
                     std::abs (bestF - inFreq * ratio) < 0.08 * inFreq * ratio ? "ok" : "WRONG");
    }
    std::printf ("\n");
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    pitchShifterSelfTest();

    if (argc < 3)
    {
        std::printf ("usage: AfterglowTestHost <Afterglow.vst3> <output folder>\n");
        return 2;
    }

    const juce::File pluginFile (argv[1]);
    const juce::File outDir (argv[2]);
    outDir.createDirectory();

    juce::AudioPluginFormatManager formats;
    formats.addFormat (new juce::VST3PluginFormat());

    juce::OwnedArray<juce::PluginDescription> found;
    for (auto* format : formats.getFormats())
        format->findAllTypesForFile (found, pluginFile.getFullPathName());

    if (found.isEmpty())
    {
        std::printf ("FAIL: could not find a plugin in %s\n", pluginFile.getFullPathName().toRawUTF8());
        return 1;
    }

    std::printf ("Found plugin: %s (%s), %d inputs / %d outputs\n",
                 found[0]->name.toRawUTF8(), found[0]->pluginFormatName.toRawUTF8(),
                 found[0]->numInputChannels, found[0]->numOutputChannels);

    const double sr = 48000.0;
    const int block = 512;
    juce::String error;
    auto plugin = formats.createPluginInstance (*found[0], sr, block, error);

    if (plugin == nullptr)
    {
        std::printf ("FAIL: could not load: %s\n", error.toRawUTF8());
        return 1;
    }

    plugin->setPlayConfigDetails (2, 2, sr, block);
    plugin->prepareToPlay (sr, block);

    std::printf ("Loaded OK. Parameters: %d, presets: %d, latency: %d samples\n",
                 (int) plugin->getParameters().size(), plugin->getNumPrograms(), plugin->getLatencySamples());

    const double playSeconds = 13.6;
    const auto phrase = makeGuitarPhrase (sr, playSeconds + 9.0);
    int failures = 0;

    std::printf ("\n%-18s %9s %9s %11s %11s %7s\n", "preset", "peak dBFS", "play RMS", "tail 0-2s", "tail last1s", "NaNs");

    juce::AudioBuffer<float> result;
    for (int p = 0; p < plugin->getNumPrograms(); ++p)
    {
        plugin->setCurrentProgram (p);
        {   // let the host apply the program change
            juce::AudioBuffer<float> warm (2, block);
            juce::MidiBuffer m;
            warm.clear();
            plugin->processBlock (warm, m);
        }

        const auto s = render (*plugin, phrase, sr, block, result, playSeconds);
        const auto name = plugin->getProgramName (p);
        std::printf ("%-18s %9.1f %9.1f %11.1f %11.1f %7d\n", name.toRawUTF8(), toDb (s.peak), toDb (s.rmsPlay),
                     toDb (s.rmsTailEarly), toDb (s.rmsTailLate), s.nonFinite);

        if (s.nonFinite > 0 || s.peak > 1.0001 || s.rmsPlay < 1.0e-4 || s.rmsTailLate > s.rmsPlay)
        {
            std::printf ("   ^^^ PROBLEM\n");
            ++failures;
        }

        writeWav (outDir.getChildFile (juce::String::formatted ("%02d %s.wav", p + 1, name.toRawUTF8())), result, sr);
    }

    // ---- shimmer check: one A3 (220 Hz) note, reverb almost fully wet, shimmer maxed, for each interval.
    //      A proper shimmer puts a clear peak at 220 * 2^(semitones/12) Hz in the tail.
    std::printf ("\nShimmer interval check (single 220 Hz note):\n");
    {
        auto setNormalised = [&] (const char* name, float value)
        {
            for (auto* prm : plugin->getParameters())
                if (prm->getName (64) == name) { prm->setValue (value); return; }
        };

        std::vector<float> note ((size_t) (sr * 12.0), 0.0f);
        std::mt19937 rng (7);
        addPluck (note, (size_t) (sr * 0.2), 220.0, sr, 0.3f, rng);

        const char* names[] = { "Octave", "Fifth", "Octave + 5th", "Octave Down" };
        const double expected[] = { 440.0, 329.6, 659.3, 110.0 };

        for (int interval = 0; interval < 4; ++interval)
        {
            plugin->setCurrentProgram (7);                      // "Amp Only"
            setNormalised ("Reverb Mix", 0.9f);
            setNormalised ("Shimmer", 1.0f);
            setNormalised ("Shimmer Interval", (float) interval / 3.0f);
            setNormalised ("Decay", 0.6f);

            juce::AudioBuffer<float> warm (2, block);
            juce::MidiBuffer m;
            warm.clear();
            plugin->processBlock (warm, m);

            render (*plugin, note, sr, block, result, 12.0);
            writeWav (outDir.getChildFile (juce::String ("shimmer-") + names[interval] + ".wav"), result, sr);
            std::printf ("  %-13s expect a peak near %.1f Hz (see analysis)\n", names[interval], expected[interval]);
        }
    }

    // ---- stress: other sample rates / awkward block sizes on the busiest preset
    std::printf ("\nStress test (preset 'Wall of Glass'):\n");
    plugin.reset();   // done with the first instance
    for (double rate : { 44100.0, 88200.0, 96000.0 })
        for (int b : { 64, 127, 480, 1024 })
        {
            // a DAW creates a fresh instance whenever the audio settings change, so do the same
            juce::String err;
            auto stress = formats.createPluginInstance (*found[0], rate, b, err);
            if (stress == nullptr) { std::printf ("FAIL: %s\n", err.toRawUTF8()); ++failures; continue; }

            stress->setPlayConfigDetails (2, 2, rate, b);
            stress->prepareToPlay (rate, b);
            stress->setCurrentProgram (4);

            juce::AudioBuffer<float> warm (2, b);
            juce::MidiBuffer m;
            warm.clear();
            stress->processBlock (warm, m);

            const auto s = render (*stress, makeGuitarPhrase (rate, 18.0), rate, b, result, 12.0);
            const bool ok = s.nonFinite == 0 && s.peak <= 1.0001 && s.rmsTailLate < s.rmsPlay;
            std::printf ("  %6.0f Hz  block %4d  peak %6.1f dBFS  NaNs %d  %s\n", rate, b, toDb (s.peak), s.nonFinite,
                         ok ? "ok" : "PROBLEM");
            if (! ok) ++failures;
        }

    std::printf ("\n%s\n", failures == 0 ? "ALL CHECKS PASSED" : "SOME CHECKS FAILED");
    return failures == 0 ? 0 : 1;
}
