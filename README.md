# OBELISK – two Model T-inspired tube heads in one plugin

JUCE 8 / CMake project. Three ways to run it:

| | What | Needs |
|---|---|---|
| **Standalone app** | Real-time amp: guitar in → amp → speakers/headphones, no DAW | build with JUCE (one script, below) |
| **VST3 / AU plugin** | Same amp inside Reaper etc. | build with JUCE |
| **`obelisk_render`** | Command-line tool: WAV in → WAV out, factory presets and WAV cabinet IRs | nothing – plain C++17, no JUCE, no downloads |

Mono + stereo, 44.1 / 48 / 88.2 / 96 kHz (also 176.4 / 192 kHz).

* **VINTAGE** – huge, loose, fuzzy: asymmetric triode stages with grid-leak bias shift, heavy supply sag, low feedback, output-transformer low-end saturation, slightly scooped mids.
* **Modern** – tighter and more aggressive: an additional gain stage that becomes more active toward the Modern voicing, faster bias/sag recovery, more negative feedback, tight pre-gain filtering, focused upper mids.
* **VOICE** morphs continuously between the two. The mode switch picks the starting point, Voice moves from there (Vintage: morph 0.0 → 0.4, Modern: 0.6 → 1.0).

> "Sunn" is a trademark of its owner. This is an independent, descriptive "inspired-by" design called Obelisk; it carries no Sunn name or artwork and is modelled from the sonic brief, **not** from the original schematic or component values.

## Windows setup: build the standalone and VST3

Use **Windows PowerShell**, not WSL: a WSL build produces Linux binaries that cannot be loaded directly by a Windows DAW.

For an automated setup, run this from the project folder and approve the administrator prompt:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\Scripts\setup_windows.ps1
```

The script checks for Visual Studio 2022 C++ tools, CMake, and Git; installs missing tools (or adds the C++ workload to an existing Visual Studio 2022 installation); and configures, builds, and installs the VST3. It needs `winget` (Windows App Installer) if packages are missing and an internet connection for downloads. If an installer requests a restart, restart Windows and run the script again. This does not enable ASIO in the standalone; see the ASIO note below.

Alternatively, do the steps manually:

1. Install Visual Studio 2022 Build Tools with the C++ workload, CMake, and Git using Windows Package Manager (`winget`):

   ```powershell
   winget install -e --id Microsoft.VisualStudio.2022.BuildTools --override "--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
   winget install -e --id Kitware.CMake
   winget install -e --id Git.Git
   ```

   Approve any administrator prompts. Close and reopen PowerShell afterward so the updated PATH is available.

2. In regular PowerShell, go to the project folder (replace the path with your checkout location) and configure the build:

   ```powershell
   cd "C:\path\to\obelisk"
   cmake -S . -B build-windows
   ```

   CMake 3.22 or newer and an internet connection are required; the first configure downloads JUCE 8.0.6. `build-windows` keeps the Windows build separate from any WSL build.

3. Open **PowerShell as administrator**, return to the project folder, and build:

   ```powershell
   cd "C:\path\to\obelisk"
   cmake --build build-windows --config Release --parallel 2
   ```

   The build also copies the VST3 to `C:\Program Files\Common Files\VST3\Obelisk.vst3`, which requires permission to write there. If a normal build fails with `Permission denied` at that copy step, rerun the build command in the administrator terminal.

The standalone executable is `build-windows\Obelisk_artefacts\Release\Standalone\Obelisk.exe`. The VST3 build is also available under `build-windows\Obelisk_artefacts\Release\VST3\Obelisk.vst3`; rescan plugins in your DAW if it does not appear. For low-latency Windows standalone use, see the ASIO note below.

## 1. Standalone application (real-time, no DAW)

The project already builds a JUCE Standalone; these scripts build only that:

```
Windows :  Scripts\build_standalone.bat
macOS / Linux :  ./Scripts/build_standalone.sh
```
Needs CMake ≥ 3.22, a C++17 compiler (Windows: Visual Studio 2022 or its Build Tools) and internet on the first run (downloads JUCE 8.0.6; or pass `-DOBELISK_JUCE_DIR=/path/to/JUCE`).
Result: `build-standalone/Obelisk_artefacts/Release/Standalone/Obelisk(.exe / .app)`.

First launch: open the **Options** menu (top-left of the window) → *Audio/MIDI Settings*, pick your interface, input channel and buffer size. JUCE's wrapper may start with the input muted to prevent feedback; unmute it once you're on headphones or have no speaker feedback path.

**Latency (important for playing).** Windows' default audio drivers are not low-latency. For a guitar amp use an interface with an **ASIO** driver: download Steinberg's ASIO SDK and build with
`Scripts\build_standalone.bat -DOBELISK_ASIO_SDK_DIR=C:\path\to\ASIOSDK` (the SDK is separately licensed; check its terms before distributing a build). Total plugin latency is 27 samples (0.56 ms) at 44.1/48 kHz and 23 samples at 88.2/96 kHz, on top of your driver's buffer. macOS (CoreAudio) is low-latency out of the box.

## 2. VST3 / AU plugin

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
`COPY_PLUGIN_AFTER_BUILD` is on, so the VST3 lands in JUCE's default VST3 install location (AU is added on macOS). JUCE 8.0.6 is governed by the [JUCE 8 EULA](https://juce.com/legal/juce-8-licence/), which has Starter, Indie, Pro, and Educational licence types; it is not a blanket AGPLv3/commercial dual licence. Check the EULA for its eligibility, seat, and distribution terms before building or distributing the plugin.

## 3. `obelisk_render` – command-line renderer (no JUCE)

```
Scripts\build_renderer.bat   (or ./Scripts/build_renderer.sh, or just: g++ -std=c++17 -O2 Tools/obelisk_render.cpp -o obelisk_render)

obelisk_render in.wav out.wav --preset "Sludge"                     # factory preset by number or name
obelisk_render in.wav out.wav --preset 5 --set gain=8 --set tight=7 # override parameters listed by --list
obelisk_render in.wav out.wav --ir my_cab.wav                       # your own cabinet IR (any sample rate)
obelisk_render in.wav out.wav --no-cab --normalize                  # amp only, peak to -1 dBFS
obelisk_render --demo outdir                                        # synthetic Drop-A riff through all presets
obelisk_render --export-cab cab.wav --rate 48000 --set cabSize=2 --set cabSpeaker=1   # built-in cab as a WAV IR
obelisk_render --list                                               # presets and parameter ids
```
Reads 16/24/32-bit PCM or 32-bit float WAV (mono/stereo); writes 24-bit WAV. Uses exactly the same DSP core and preset values as the plugin, with latency compensated.
`--set` takes plugin units (knobs 0..10, dB, ms, 0/1 switches, choice index).

## Controls

| Section | Controls |
|---|---|
| Amp | Gain, Master, Bass, Middle, Treble, Presence, Depth, Tight, Voice, VINTAGE/MODERN switch |
| Input boost | Tube-Screamer-style: Drive, Tone, Level, On (the soft-clipped branch is high-passed around 720 Hz and mixed with the dry signal; it is not a flat unity response below that frequency) |
| Noise gate | Threshold, Release, On (expander style, 2.5:1 below threshold, −60 dB floor, 0.5 ms opening time constant, so decays are followed rather than chopped) |
| Cabinet | On/Off (off = feed an external IR loader), 1x12 / 2x12 / 4x12, Vintage / Modern speaker, Built-in / User IR, **Load IR…** (WAV/AIFF/FLAC) |
| Graphic EQ | 5 bands (90 Hz, 250 Hz, 800 Hz, 2.5 kHz, 6 kHz), ±12 dB, post-amp / pre-cab |
| I/O | Input trim ±12 dB, Output level −24…+12 dB |

Presets: 9 factory presets (the six tonal targets, a Drop A preset, an edge-of-breakup sound, Init) plus user presets (SAVE button; stored in `<user app data>/Obelisk Audio/Obelisk/Presets/*.obpreset`). Program Change selects factory presets.

**MIDI CC (any channel):** 14 Gain · 15 Master · 16 Bass · 17 Middle · 18 Treble · 19 Presence · 20 Depth · 21 Tight · 22 Voice · 23-25 Boost Drive/Tone/Level · 26-27 Gate Thresh/Release · 28-32 EQ bands · 33 Input · 34 Output · 35 Mode (≥64 = Modern) · 36 Boost on · 37 Gate on · 38 Cab on · 39 EQ on · 40 Cab size · 41 Cab speaker.

## Signal flow and DSP

```
trim → gate → [ 4x (≤50 kHz) / 2x (≤100 kHz) / 1x (>100 kHz):
   TS boost → dynamic "tight" high-pass → V1 → coupling/Miller filters → gain pot → V2
   → V2b (modern) → tone stack (inside the preamp) → V3 → power amp with in-loop NFB → OT ] → 5-band EQ → cab IR → output
```
* **Tube-style stages**: asymmetric tanh curves with dynamic bias shift (grid-leak "blocking"), so distortion reacts to pick attack and guitar volume.
* **Tone stack between preamp stages**, so Bass/Middle/Treble change the *distortion*, not just the EQ.
* **Power amp**: push-pull saturation inside a feedback loop whose path is frequency-shaped: Presence removes feedback at HF, Depth removes it around a ~80-90 Hz resonance, Tight adds it at LF. Supply sag compresses the power stage and slightly drops preamp V2 gain (preamp/power-amp interaction). Output-transformer LF core saturation adds the weight.
* **Tight** = 12 dB/oct pre-gain high-pass. Its base cutoff is mapped exponentially over 22–380 Hz, then scaled by the mode/Voice setting (the static base cutoff tops out at about 203 Hz); a *dynamic* element raises it with low-frequency energy. Coupling-cap corners and LF feedback also follow the knob slightly.
* **Aliasing**: linear-phase half-band oversampling, first-order antiderivative anti-aliasing (ADAA) on the boost and gain/power-stage clippers, and 2nd-order band-limiting between stages. The output-transformer LF saturation uses direct `tanh`. IIR filters use double-precision TPT one-pole/state-variable filters or TDF-II biquads; oversampling uses half-band FIR filters.
* **Cabinets**: with no IR loaded, 1x12/2x12/4x12 × vintage/modern cabs are synthesised (speaker resonance, box modes, cone breakup, 4th-order roll-off, multi-speaker comb). **These are models, not captures** – load a real IR for the most convincing result. `--export-cab` writes them out as WAVs.

## What was actually verified

The checked-in DSP harness (`Tests/dsp_test.cpp`; recorded output in `Tests/last_run_output.txt`) reports:

| Check | Result |
|---|---|
| Oversampler latency (2x / 4x) | measured 23 / 27 samples = reported; measured response is within 0.01 dB at 16 kHz (the harness asserts < 0.1 dB only through 10 kHz) |
| Stability fuzz | 36 random parameter sets, full-scale noise + 55 Hz tones at 44.1 / 48 / 96 kHz: all finite, no runaway |
| Dynamic response (Gain 4.5, 110 Hz) | Vintage distortion 0.7 % → 5.3 % → 20 % → 37 % as the pick gets harder (−40 → −6 dB) |
| Tight, Drop A low string (55 Hz), share of output energy < 120 Hz at Tight 0 / 5 / 10 | Vintage 91 / 86 / 38 %; Modern 90 / 70 / 9 % |
| Aliasing (1.234 kHz sine, Gain 9, boost on at Drive 8), inharmonic energy below 7 kHz relative to total | Vintage −47.8 dB without oversampling → **−69.7 dB** at 4x; Modern −42.5 → **−53.2 dB** |

The renderer and JUCE targets are not exercised by this DSP harness. To make listening demos, create an output folder and run `obelisk_render --demo <output-folder>`; the repository does not include an `Obelisk_demos.zip`.

**Build and listening status:** a Windows Release build of the standalone, VST3, and renderer completed, and the VST3 was copied to the system folder. DAW loading and standalone audio operation have not been verified. The recorded DSP run did not test the JUCE layer; tonal balance was tuned from measurements rather than listening, so treat the voicing numbers (`updateControls()`) and preset values (`Presets.h`) as a starting point to voice by ear. Demo audio uses a synthetic plucked-string guitar, not a real one.

Known simplifications: dual-mono processing for stereo input; the graphic EQ sits before the cab; presets store parameters (and the user IR path), not IR files.
