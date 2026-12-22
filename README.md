# GlitchWiz — Creative Vocal Chop, Glitch & Glitch DNA™ Instrument (VST3 / AU)

**GlitchWiz** is a modern **C++20 / JUCE 9.0.7** VST3/AU/Standalone instrument engineered for instant vocal chops, stutters, fills, transitions, and evolutionary sound design powered by **Glitch DNA™**.

## Highlights

- **Audio Import & Analysis**: Drag & drop **WAV, AIFF, FLAC, MP3** (with built-in demo vocal chop sample so it plays immediately). Automatic transient onset detection, silence detection, peak detection, vocal phrase detection, BPM estimation, and manual slice editing (split, drag boundary, delete, per-slice Fade/Gain/Pan/Pitch/Speed/Reverse/Prob/Lock/Favorite).
- **Per-Key MIDI Glitch Mode**: Every MIDI key triggers its own unique randomized slice sequence (e.g., `C3 → [8, 14, 22, 3]`, `D3 → [2, 18, 10, 29]`) with polyphony, velocity, note length, sustain pedal (CC64), and MIDI Learn.
- **32-Step Sequencer**: Sample-accurate sequencer with host PPQ sync, per-step Slice, Speed, Reverse, Repeat Count (`1/2/4/8/16`), Repeat Mode (`Ratchet / Machine Gun / Triplets / Swing Repeat`), Gate, Pitch, Pan, Volume, Probability, Humanize, Jump, Hold, Stutter Amount, Copy/Paste/Duplicate/Clear/Randomize, Swing, Shuffle, and Triplets.
- **14 Glitch Modes & Playback Speeds**: `1/64` to `4x` speeds, `Reverse / Tape Slow / Tape Speed Up / Granular Stretch / Time Stretch`, plus `Reverse, Tape Stop, Vinyl Stop, Buffer Repeat, Freeze, Granular, Retrigger, Stutter, Scratch, Beat Skip, Random Jump, Shuffle, Reverse Loop, Micro Loop`.
- **Glitch DNA™ (Signature Feature)**:
  - Deterministic unique DNA Signature (`GW-XXXX-XXXX-XX`) independent of presets
  - Evolution slider (`0%–100%`) with **10 Trait Locks** (`Slice Selection, Slice Order, Timing, Groove, FX, Pitch, Reverse, Repeats, Speed, Humanization`)
  - **DNA Fusion Lab** (`Parent A + Parent B → Child`) with 7 modes (`Balanced, Dominant A, Dominant B, Random, Musical, Experimental, Chaos`) and live similarity comparison
  - Unlimited Undo/Redo mutation history, Snapshots, JSON `.gwdna` Export/Import
  - Searchable, taggable, sortable **DNA Browser** (16 standard tags, favorites, color labels, ratings, recent/most used)
- **AI Glitch Generator**: Analyzes transients, rhythm, vocal phrasing, silence, energy, groove, and dynamics to synthesize structured musical call-and-response chop patterns.
- **Reorderable 16-Effect DSP Rack**: `Filter, Delay, Reverb, Compressor, Distortion, Bitcrusher, Chorus, Phaser, Flanger, Frequency Shifter, Ring Modulator, LoFi, Tape Saturation, Vinyl Noise, Stereo Width, Limiter`.
- **8 Performance Macros**: `Random Amount, Chaos, Density, Speed, Pitch, Reverse Chance, Repeat Amount, FX Mix`.

## Build Instructions

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target GlitchWiz_VST3 GlitchWiz_Standalone GlitchWizTests
ctest --test-dir build --output-on-failure
```

- **Linux output**: `build/GlitchWiz_artefacts/Release/VST3/GlitchWiz.vst3` & `Standalone/GlitchWiz`
- **macOS output**: Automatically also builds `GlitchWiz.component` (**AU**) in `build/GlitchWiz_artefacts/Release/AU/`.
- **Windows output**: Builds `GlitchWiz.vst3` and `GlitchWiz.exe` via MSVC/CMake.
