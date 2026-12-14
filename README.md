# Breakdown Mute (WOLLER): v1.0.0

Drop the loops from your drop (kick, bass, hats, snare, music) into their lanes and press **Generate**. Breakdown Mute builds a finished breakdown out of your own sounds: one clip per lane, plus a **Wash Pad** and a **Sub Drone** made from your clips. Every clip is the same length and starts at bar 1 of the breakdown, so you drag each one onto its track at the same bar and they line up.

![Breakdown Mute](screenshot.png)

## How to use it

1. Put **Breakdown Mute** on any audio track (**Plug-Ins → WOLLER → Breakdown Mute**). The track's own audio passes through untouched; the preview plays through this track. The tempo always follows Ableton.
2. Drag a loop into each lane you want, from Ableton or Finder, or double-click a lane to browse. You don't need all five. Loops of 1, 2, 4 or more bars are repeated to fill the breakdown and snapped to whole bars. A single kick or snare hit works too: it repeats every beat. If a clip isn't close to whole bars at the project tempo, the lane says **"check the clip tempo"**.
3. Pick a **template** (Short 8, Standard 16 or Long 32 bars). If you like, change **Strip**, **Build**, **Gap** and **Strip order**.
4. Press **GENERATE**. After that, the breakdown updates by itself whenever you change anything.
5. **PREVIEW** plays the full mix. A lane's **>** solos it (click again for the mix). **LOOP** plays round and round, and changes swap in without restarting.
6. Drag each lane's **red arrow** into Ableton, or press **SAVE ALL** to save every lane at once.

Click a lane's name to show its settings in the panel below the lanes.

## The structure

Every breakdown sits on 8-bar phrases and has four sections. The timeline shows them, along with an **energy** curve: the real loudness of the preview mix.

| Template | Strip | Breathe | Build | Gap |
|---|---|---|---|---|
| Short 8 | 2 bars | 4 bars | 2 bars | 1/2 beat |
| Standard 16 | 4 bars | 8 bars | 4 bars | 1/2 beat |
| Long 32 | 8 bars | 16 bars | 8 bars | 1/2 beat |

- **Strip:** elements drop out **one at a time** (default: bass, then kick, then hats), not all at once. The snare leaves with the kick.
- **Breathe:** the music carries it, with a ghost of the groove underneath.
- **Build:** rolls, sweeps and returns push the tension up.
- **Gap:** silence right before the drop (Off, 1/2 beat or 1 beat). It's the end of the build, and it makes the drop hit much harder.

## The lanes

| Lane | What it does | Settings |
|---|---|---|
| **Kick** | Plays as normal until its strip slot. Breathe: **Mute**, **Ghost** (high-passed and quiet, so you feel it more than hear it), **Beat 1 only** or **Half-time**. Build: a **Roll** (1/4 notes, then 1/8, then 1/16 into the gap, getting louder), the **Full loop**, or Off. The roll uses a single kick hit found in your loop. | Breathe, Ghost Level, Ghost Cut, Build, Roll Rise |
| **Bass** | Drops out with a **low-pass filter** closing, a **cut with its own reverb tail**, or a hard cut. **Drop Tease:** in the last 1 or 2 bars of the build, the bass comes back under a rising low-pass, so the listener hears the drop coming. | Drop Out, Filter Time, Drop Tease, Tease Opens To |
| **Hats** | Breathe: **Thin** (off-beat 8ths only), **Ghost** or Mute. Build: **Gradual return** (thin, then full, rising from -24 dB), Full or Off. | Breathe, Build |
| **Snare** | Off (or Ghost) in the breathe section, then a **Roll** speeding up through the build (1/4, 1/8, 1/16, 1/32), optionally rising in pitch, or the loop fading back in. | Breathe, Build, Roll Rise |
| **Music** | Carries the breakdown, full or **Soft** (gently low-passed) in the breathe section. A **high-pass sweep** rises through the build. **Gap Throw:** the last beat rings out in reverb through the gap. | Breathe, HP Sweep, Sweep To, Gap Throw |
| **Wash Pad** | Made from your Music clip: a soft reverb wash with the same chords and tone. It fades in through the strip, fills the breathe section, then Swells, Holds or Fades in the build. It's usually what stops the middle feeling empty. | On, Level, Size, Tone, Build |
| **Sub Drone** | Made from your Bass clip: the plugin finds the bass's root note (shown in the lane) and holds it as a quiet sub from when the bass leaves, so the key carries through. You can pick the note yourself, and that also works without a Bass clip. | On, Note, Level, Build |

**Levels:** the lanes from your clips keep your original levels, so they sit in your mix the same as the drop. The Wash Pad and Sub Drone are set relative to your clips. Each one is a separate clip, so you can adjust it on its own track.

## Recipes

A recipe saves the settings, not the audio, so it works on any set of loops. Use **SAVE RECIPE** to save one and the **Recipe** menu to load one. Recipes are stored in `~/Music/WOLLER/Breakdown Mute/Recipes`, so they show up in every project.

Built-in recipes:
- **Standard:** the defaults (16 bars).
- **Quick Reset:** 8 bars.
- **Long Emotional:** 32 bars, 1-beat gap, kick and hats fully out, soft music and a bigger pad.
- **Hard Cut:** everything cuts at once, a kick roll with a pitch rise, and a hard 1-beat gap (techno style).
- **Half-time:** a half-time kick and ghost snare in the breathe section.

**RESET ALL** puts every setting back to default and keeps your clips loaded.

## Where files go

- **SAVE ALL** writes every lane into a new folder in `~/Music/Ableton/User Library/Samples/Breakdown Mute`. It shows up in Ableton's browser under **Places → User Library**. If your User Library is somewhere else, it goes to `~/Music/WOLLER/Breakdown Mute/Saved` instead.
- **Dragged clips** are written to `~/Music/WOLLER/Breakdown Mute/Renders`. That's a permanent folder and files are never overwritten, so Ableton never loses the audio. *Collect All and Save* copies them into your project.
- File names say what they are, for example `Chords_BD-WashPad_16bars_150bpm.wav` or `Bass_BD-SubDrone-Fs1_16bars_150bpm.wav`.
- **Your Ableton set remembers everything:** the clips (stored inside the set, so they come back even if the original files move), every setting and the selected lane.

## Get the Mac plugin (GitHub build)

1. Create a new **private** GitHub repository, for example `BreakdownMute`.
2. Click **uploading an existing file** and drag in everything *inside* this folder (`Source`, `Tools`, `CMakeLists.txt`, `README.md`, `screenshot.png`), not the folder itself. Commit.
3. The browser skips the hidden `.github` folder, so add the build script by hand: **Add file → Create new file**, named exactly `.github/workflows/build.yml`. Paste in the contents of the separate `build.yml` file and commit.
4. Open the **Actions** tab and wait for the green check (about 10–15 minutes). The **Package** step log should say `Architectures: x86_64 arm64` and `Universal build OK`. If the plugin isn't universal, the build stops there with a red cross, instead of handing you a plugin Ableton can't load.
5. Download **BreakdownMute-macOS**, unzip it, then double-click **BreakdownMute-VST3-mac.zip**. If the artifact download times out, the same zip is under **Code → Releases**.
6. If GitHub has no free Mac ("not acquired by runner" or "capacity"), click **Re-run failed jobs**. If it keeps failing, change `runs-on: macos-latest` to `runs-on: macos-15-intel` in build.yml. The result is still universal and runs natively on Apple Silicon.

## Install on your Mac

1. Move **Breakdown Mute.vst3** into `~/Library/Audio/Plug-Ins/VST3/`.
2. In Terminal, unblock it, then check that it's universal (this should print `x86_64 arm64`):
   ```
   xattr -cr ~/Library/Audio/Plug-Ins/VST3/"Breakdown Mute.vst3"
   lipo -archs ~/Library/Audio/Plug-Ins/VST3/"Breakdown Mute.vst3/Contents/MacOS/Breakdown Mute"
   ```
3. Quit Ableton (Cmd+Q) and reopen it. In **Settings → Plug-Ins**, hold **Option** and click **Rescan**. It appears under **Plug-Ins → WOLLER → Breakdown Mute**, and **v1.0.0** shows in its top-left corner.

**If Ableton won't load it,** check Ableton's log before changing anything:
```
grep -i "breakdown mute" ~/Library/Preferences/Ableton/Live*/Log.txt | tail -30
```

## Build locally

You need CMake 3.22+ and a C++17 compiler (Xcode on a Mac). JUCE 8.0.4 downloads automatically.
```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target BreakdownMute_VST3
```
To test, add `-DBRK_BUILD_TESTS=ON` to the first command and run `BrkTest out`. It checks loading, rendering, tempo and sample-rate changes, preview, solo and loop, dragged and saved files, recipes, Reset All, and saving and reopening the set, then saves screenshots. `Tools/EngineTest.cpp` tests the breakdown engine on its own:
```
g++ -O2 -std=c++17 -ISource -ITools Tools/EngineTest.cpp Source/BreakdownEngine.cpp -o EngineTest && ./EngineTest
```

## Versions

- **v1.0.0:** First release. Short/Standard/Long templates, strip order, gap, 5 clip lanes, Wash Pad, Sub Drone, energy curve, preview with solo and LOOP, drag-out, SAVE ALL, recipes, Reset All, and full set recall.

## Licence note

Built with JUCE (AGPLv3 or JUCE's commercial licences). It's fine for personal use; check JUCE's licence before selling it.
