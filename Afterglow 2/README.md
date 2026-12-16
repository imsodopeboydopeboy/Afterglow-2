# Afterglow: ambient guitar amps

A VST3 (plus Standalone app, and AU on Mac) built for ambient guitar: four amp voicings, speaker cabs,
an auto volume swell, a ping-pong delay and a shimmer reverb, with eight factory presets.

## Signal chain

`Input -> Volume Swell -> Amp (2x oversampled) -> Cab -> Ping-Pong Delay -> Shimmer Reverb -> Output`

| Section | What it does |
| --- | --- |
| **Amp** | Glass Clean (pedal-platform clean), Warm Chime (edge-of-breakup), Velvet Drive (creamy sustain), Wall of Sound (big and fuzzy). Drive, Bass, Mid, Treble. |
| **Cab** | Open 1x12, Chime 2x12, Closed 4x12, Hi-Fi Air, or Off. Filter-based, so no impulse-response files to load. |
| **Swell** | Every pick fades up from silence, like riding a volume pedal. 0 = off, up to 2 seconds. |
| **Delay** | Ping-pong, darkening repeats, tape wobble. "Dotted 1/8 Sync" locks it to your DAW tempo. |
| **Shimmer reverb** | Large 8-line reverb. Shimmer feeds a pitch-shifted copy back in: Octave, Fifth, Octave + 5th, Octave Down. |

Notes: mono guitar input is fine (it's sent to both channels). The plugin reports its latency (about 75 samples
at 48 kHz) so your DAW compensates. A safety soft-limiter on the output stops any feedback runaway.

## Getting the plugin (no coding needed): GitHub builds it for you

1. Create a free GitHub account and a new repository.
2. Upload everything in this folder (keep the `.github` folder).
3. Open the **Actions** tab, then **Build Afterglow**, then **Run workflow**.
4. When it's green, open the run and download **Afterglow-Windows** or **Afterglow-macOS**.

Install:

- **Windows:** copy `Afterglow.vst3` (the folder) into `C:\Program Files\Common Files\VST3\`
- **macOS:** copy `Afterglow.vst3` into `~/Library/Audio/Plug-Ins/VST3/` (and `Afterglow.component` into `~/Library/Audio/Plug-Ins/Components/` for Logic/GarageBand).
  Because the build isn't code-signed, macOS may block it the first time. Run `xattr -cr ~/Library/Audio/Plug-Ins/VST3/Afterglow.vst3` in Terminal, or allow it in System Settings, Privacy & Security.
- Rescan plugins in your DAW.

## Building it yourself

Needs CMake 3.22+ and a C++17 compiler (Visual Studio 2022, Xcode, or GCC/Clang).

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

JUCE 8.0.15 is downloaded automatically. Results land in `build/Afterglow_artefacts/Release/`.

## Playing tips

- Start with **Cathedral Clean** or **Slow Bloom**, then turn **Drive** down for more sparkle, up for more sustain.
- With high Swell times, play slower: picks closer together than the Swell time will keep re-fading.
- For huge sounds raise **Decay**, **Size** and **Shimmer**, and keep **Reverb Mix** around 40 to 55%.
- Put it first in your chain, or use your interface's direct monitoring off and monitor through the plugin
  (latency is small, but keep your buffer at 128 samples or lower for playing).

## Layout

`Source/DSP/` holds the amp, cab, swell, delay and reverb. `Source/PluginProcessor.*` wires them up and holds
the presets. `Source/PluginEditor.*` is the interface. `tools/TestHost.cpp` is an offline test host that renders
every preset to WAV and checks for NaNs and clipping (`-DAFTERGLOW_BUILD_TEST_HOST=ON`).

## Mac + Ableton Live (quick path)

1. Upload this folder to a GitHub repo, then Actions -> **Mac build for Ableton** -> Run workflow.
2. Download **Afterglow-Mac-Ableton**, unzip, right-click `INSTALL.command` -> Open (approve the prompt once).
3. Restart Ableton. If it doesn't appear: Settings -> Plug-Ins -> turn on **Use VST3 Plug-In System Folders** and press **Rescan**.
4. Find it under Plug-Ins -> Afterglow. Put it on an audio track with your guitar input.

Works on Apple Silicon and Intel, Live 11 or newer (VST3). Older Live 10 can use the AU version.
Tip: set the buffer size to 128 or lower and keep the track monitor on "In" or "Auto".
