# FraktalSynth303 V2

FraktalSynth303 V2 is a JUCE-based synthesizer plugin written in C++, featuring expanded sound design capabilities, improved oscillators, and a built-in preset system.

---

##  New in Version 2

###  Preset System

* Built-in preset selection via dropdown
* Save and load your own presets

###  Randomization

* Random button for generating new sounds instantly

###  Oscillators

* Second oscillator (same architecture as Osc 1)
* Granular oscillators supported on both
* Improved waveform clarity and sound quality
* Oscillator 2 includes octave range from -2 to +2

###  Portamento

* Smooth pitch transitions via portamento control

###  Filter Types

Selectable filter modes:

* LP4 (Low-pass)
* HP4 (High-pass)
* BP2 (Band-pass)
* Notch

###  Unison Controls

* UNI DET (detune)
* UNI SPR (stereo spread)

###  LFO 2

Additional LFO with routing options:

* PWM
* Cutoff
* Pitch
* Morph

###  Effects

* Improved delay (stronger and smoother)
* Improved reverb (softer and richer)

###  Arpeggiator

* Time divisions: 1/4, 1/8, 1/16, 1/32
* Modes: Up, Down, Up/Down, Random
* Note stacking: single note up to 4-note chords

###  Sample Oscillator

* Dedicated oscillator for user samples
* Root key selection
* Loop modes: Off, Forward, Ping-Pong

###  Oscilloscope

* Simple single-line oscilloscope

---

##  Installation

### VST3

Copy:

```
FraktalSynth303.vst3
```

to:

```
/Library/Audio/Plug-Ins/VST3/
```

### AU (macOS)

Copy:

```
FraktalSynth303.component
```

to:

```
/Library/Audio/Plug-Ins/Components/
```

Then restart your DAW and rescan plugins.

---

## Presets

FraktalSynth303 V2 now includes an internal preset system.

You can:

* Select presets via dropdown
* Save your own presets

### REAPER Users (Legacy Support)

Presets can also still be managed via your DAW.

To load `.RPL` preset libraries in Reaper:

1. Load FraktalSynth303 in Reaper
2. Open the plugin window
3. Click the "+" (preset menu)
4. Select "Import preset library..."
5. Choose the `.RPL` file

Note: In earlier versions, presets were handled only by the DAW.

---

## 🛠 Build Instructions

Requirements:

* JUCE
* Xcode (macOS)

Steps:

1. Open the project in the `MacOSX` folder
2. Build and run using Xcode

---

## License

This plugin is licensed under the GNU General Public License v3.0 (GPL v3).

You are free to use, modify, and redistribute this software under the terms of the GPL v3.

If you distribute compiled binaries, you must make the source code available under the same license.

Full license:
https://www.gnu.org/licenses/gpl-3.0.txt

---

## Source Code

As required by the GPL v3, the full source code is available at:

https://github.com/richblaha/FraktalSynth303V2

---

## Built With

JUCE framework (https://juce.com) — used under GPL v3.
