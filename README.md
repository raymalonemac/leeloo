# Leeloo

A modal voice you bow, blow and strike: three exciters (bow, breath with a flow of noise, mallets and particles) feed a 64-mode resonator, a string or a set of strings, with a stereo reverb on top. Built on the open-source Elements DSP by Emilie Gillet.

**Play it in the browser:** https://raymalonemac.github.io/leeloo/

| | Web app | Plugin |
|---|---|---|
| Where | Any browser, incl. iPhone / iPad Safari | AUM, Loopy Pro, GarageBand (AUv3), Mac and Windows DAWs (AU / VST3) |
| Play | Hold PLAY, on-screen or computer keys, MIDI in (Chrome / Edge), mic as exciter | MIDI from the host; audio in as exciter (music-effect build) |
| Source | `index.html` (built from `web/`) | `plugin/` (JUCE 8, CMake) |

## The panel

- **Exciter (left half):** CONTOUR shapes the envelope; BOW, BLOW and STRIKE set each exciter's level; FLOW and MALLET pick the breath noise and the mallet/particle type; the three TIMBRE knobs brighten each exciter.
- **Resonator (right half):** COARSE / FINE set the pitch (or transpose played notes); GEOMETRY morphs the resonating object, BRIGHTNESS, DAMPING and POSITION shape it; SPACE adds reverb (fully right freezes it).
- **Small knobs (−/+):** how much the built-in LFO moves the parameter above; the CV jacks glow with it. FM sets vibrato depth.
- **PLAY:** hold to sound (bow and blow sustain while held). In the plugin, a long press cycles the resonator: modal, string, strings.
- **Jacks:** V/OCT goes back to the COARSE knob pitch, GATE strikes, the two EXT IN jacks route the mic to blow and/or strike, OUT L / OUT R pick stereo or mono.

Computer keys: `A`–`K` play notes, `Z` / `X` change octave, `Space` is PLAY.

## Downloads (plugin)

Every push that touches the plugin builds it with GitHub Actions and publishes a release with installers:

- **macOS** (Apple Silicon + Intel, AU / VST3 / Standalone): https://github.com/raymalonemac/leeloo/releases/latest/download/Leeloo-macOS.pkg
- **Windows** (x64, VST3 / Standalone): https://github.com/raymalonemac/leeloo/releases/latest/download/Leeloo-Windows-Setup.exe

The installers are not signed or notarized. On a Mac, if it is blocked: System Settings → Privacy & Security → Open Anyway. On Windows: More info → Run anyway.

## Building

**Web app:** `WASI_SDK=/path/to/wasi-sdk sh web/build_wasm.sh` (only after changing `core/`), then `python3 web/build.py leeloo` writes `index.html`.

**Mac plugin:** `cmake -S plugin -B build -G Xcode && cmake --build build --config Release`

**iPhone / iPad AUv3 (for AUM):**
```
cmake -S plugin -B build-ios -G Xcode -DCMAKE_SYSTEM_NAME=iOS \
      -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 -DLEELOO_TEAM_ID=YOUR_TEAM_ID
open build-ios/Leeloo.xcodeproj
```
Pick the `Leeloo_Standalone` scheme and your iPhone, then Run. With a free Apple ID the install expires after 7 days; a paid developer account lasts a year. Configure with `-DLEELOO_MUSIC_EFFECT=ON` to load it in AUM's effect slots with audio from another app as the exciter.

## Licence

DSP: MIT (Emilie Gillet). Panel art: CC BY-SA 3.0 (Emilie Gillet), adapted. Rest: MIT. See [LICENSE.md](LICENSE.md). Not affiliated with Mutable Instruments.
