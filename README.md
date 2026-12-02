# PocketKeys VST3: the phone's instruments inside FL Studio

A VST3 instrument plugin with the same 59 sampled instruments as the PocketKeys phone app (built from the same files), so a part you sketch on the phone sounds the same when you open it in FL. Play it from the phone over USB MIDI, a keyboard, or FL's piano roll.

**Status: v0.1, first working version.** It is built and tested on macOS. The Windows build (what FL on your PC needs) comes from the GitHub workflow below; it has not been loaded in FL Studio yet.

## What it does
- 59 instruments (piano, guitars, basses, strings, brass, organs, synth, world), grouped by category.
- Automatable parameters: **Instrument, Attack, Release, Tone** (same curve as the phone's tone knob), **Volume, Octave, Bend range**.
- MIDI: notes, velocity (same curve as the phone), sustain pedal (CC64), pitch bend, mod wheel (darkens the tone, as on the phone), all-notes-off / all-sound-off.
- 32 voices with oldest-voice stealing. 4-point Hermite resampling, which is cleaner than the browser's linear resampling on the phone.
- The FL project saves the instrument by its **id** (not by list position), so projects keep working if the library grows.
- Real-time safe: instruments load on a background thread; while one loads, the previous sound keeps playing. No locks, file access or memory allocation happen in the audio callback.

## Install on Windows (FL Studio)
1. Get `PocketKeys.vst3` for Windows: push this folder to a GitHub repository, open **Actions → build**, and download the **PocketKeys-Windows-VST3** artifact.
2. Copy the `PocketKeys.vst3` folder to `C:\Program Files\Common Files\VST3\`.
3. In FL: **Options → Manage plugins → Find installed plugins**, then add **PocketKeys** to the Channel Rack.
4. To play it from the phone: phone in MIDI mode, enable it in MIDI Settings → Input, and select the PocketKeys channel.

## Build it yourself
```
git clone --depth 1 --branch 8.0.4 https://github.com/juce-framework/JUCE.git third_party/JUCE
python3 tools/pack_samples.py ../pocketkeys-midi/sounds Resources/pocketkeys.pkbank   # only after the phone's sounds change
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
Output: `build/PocketKeys_artefacts/Release/VST3/PocketKeys.vst3` (about 19 MB, samples embedded) and a Standalone app.
Windows needs Visual Studio 2022 with C++, plus CMake.

## Tests
- `build/PKRenderTest_artefacts/Release/PKRenderTest` (engine test, 17 checks):
  - all 59 instruments decode and play;
  - pitch matches each source recording within ±1.3 cents;
  - note onset is 3.7 ms;
  - a 10-note chord at full velocity peaks at −3.8 dBFS (no clipping);
  - sustain pedal and release work;
  - voice stealing and CC123 all-notes-off work;
  - state save and restore work, and corrupt state is ignored;
  - the editor renders.
  It also writes `Tests/out/demo.wav` for listening.
- `build/PKHostTest_artefacts/Release/PKHostTest build/PocketKeys_artefacts/Release/VST3/PocketKeys.vst3` loads the **built** VST3 through JUCE's VST3 host code, the same route a DAW uses. It checks scan, instantiate, play, state save and editor opening (7 checks).

## Notes
- FluidR3's piano recordings are about 10–20 cents sharp of concert pitch at the source (the phone plays them the same way). A fine-tune parameter is a possible next step.
- Around 2,000 "MIDI CC" parameters appear in FL's parameter browser. That is normal for JUCE VST3 instruments: VST3 delivers pitch bend, mod wheel and sustain as parameters.
- **Licences:** JUCE 8 is AGPLv3 (or commercial). Personal use is fine. Distributing or selling the plugin requires either releasing the source under AGPLv3 or buying a JUCE licence. The samples are FluidR3 GM by Frank Wen, CC BY 3.0; keep the credit.
- Not covered yet (later stages): synth engines and drums from the phone, effects, two-way phone ↔ plugin link, and presets synced from the phone.
