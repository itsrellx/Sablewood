# Sablewood Keys

A piano and keys instrument plugin: 16 modelled instruments, 40 presets, effects, and a playable interface.
Every sound is computed in real time. There are no samples in this project.

## Get the plugin

### Without installing developer tools
1. Create a free GitHub account and a new repository.
2. Upload everything in this folder, including the hidden `.github` folder.
3. Open the **Actions** tab, choose **Build plugin** and wait for it to finish.
4. Download **SablewoodKeys-Windows** or **SablewoodKeys-macOS** from the bottom of that page.

### On your own computer
You need CMake 3.22+, Git, and Visual Studio with the C++ workload (Windows) or Xcode (Mac).

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --target SablewoodKeys_All

The result is in `build/SablewoodKeys_artefacts/Release`.

## Install
Copy `Sablewood Keys.vst3` to the folder below, then rescan plugins in your DAW.

- Windows: `C:\Program Files\Common Files\VST3`
- Mac: `/Library/Audio/Plug-Ins/VST3` (Audio Unit: `/Library/Audio/Plug-Ins/Components`)
- Linux: `~/.vst3`

The build is unsigned, so macOS may block it. If so, run:

    xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/Sablewood Keys.vst3"

## Change things
- Presets: `Source/Presets.h`. Copy a line, rename it, change the numbers (0 to 1).
- Instruments: `Engine::start` in `Source/Engine.h`.
- Interface: `Source/Editor.cpp`.
- Sound checks: `cmake --build build --target EngineTest`, then run it. Pass a folder to write a WAV of each preset.

Presets you save go to `Documents/Sablewood Keys/Presets`.

## Licence note
The plugin is built with JUCE 8, which is AGPLv3 or commercially licensed. If you distribute the plugin
without publishing its source, check JUCE's licence terms first.
