# Trivium Ripper

Trivium Ripper is a JUCE-based **Audio Unit (AU)** plugin for macOS, designed for bass guitar processing in Logic Pro.

## Features

- 3-band parallel processing (low / mid / high)
- Linkwitz-Riley style band split
- Low band: compression, limiter, sub-octave
- Mid band: compression, saturation, chorus blend
- High band: compression, chorus
- Input/Output trim with digital-style IN/OUT meters
- Punk-inspired high-contrast UI with embedded local Google Font

## Tech Stack

- JUCE + `juce_dsp`
- C++17
- `AudioProcessorValueTreeState` parameters
- AU format target

## Build (macOS)

```bash
cmake -S . -B build
cmake --build build --config Release --target BassChorus_AU
```

The build installs the AU component to:

`~/Library/Audio/Plug-Ins/Components/Trivium Ripper.component`

## Logic Pro

1. Build/install the plugin.
2. Restart Logic Pro or rescan in Plugin Manager.
3. Load **Trivium Ripper** as an Audio Unit effect.

## Download

Latest release:

- https://github.com/sojohnnysaid/bass-chorus/releases

## License

No license file is currently included. Add one before public redistribution if needed.
