# nano-drone spec (v0.1)

## Idea

A pocket drone synth. Plug the iPod into headphones or a mixer, pick a drone, shape it, let it run forever. Changes morph in over about a second instead of jumping. The device streams live synthesis (see nano-audio-lab `docs/AUDIO.md`), so morphs can be real parameter glides.

## Sound engine

- 3 to 5 voices from a chord (root plus intervals), each with a detuned twin for beating.
- Wave shape from sine to band-limited saw.
- Soft lowpass whose cutoff breathes with a slow LFO.
- Optional noise layer, band-limited, for "air" or "wind".
- Gentle tanh saturation, stereo spread by panning voices and twins.
- Everything cycle-exact over the loop. 11025 Hz default, 22050 Hz as a "bright" option.

## Presets (from the prototype Art liked)

Values from `nano-audio-lab/experiments/drone-prototype/drone.py`:

1. Tanpura D: root 73.42 Hz, intervals 0 7 12 19, shape 0.8, cutoff 500 to 2200 Hz, detune 0.35 Hz, width 0.6
2. Dark Sub A: root 55 Hz, intervals 0 12 7, shape 0.35, cutoff 180 to 700 Hz, detune 0.15 Hz, width 0.4, noise 0.12 (60 to 400 Hz)
3. Glass E: root 164.81 Hz, intervals 0 7 14 15 22, shape 0.15, cutoff 1500 to 4500 Hz, two LFO cycles, detune 0.6 Hz, width 0.9 (good candidate for 22050 Hz)
4. Wind F: root 87.31 Hz, intervals 0 7 10 17, shape 0.5, cutoff 300 to 1200 Hz, detune 0.25 Hz, width 0.8, noise 0.45 (400 to 3500 Hz)

## Modes

- **Hold**: one loop, repeats forever.
- **Auto-evolve**: every N loops, pick new chord tones from the current scale and crossfade (2 s) into them. Never stops, never exactly repeats.

## Controls

- Touch screen: preset picker, then a parameter page with sliders or an XY pad: root note, scale, detune, brightness, movement, noise, width.
- Volume up / down: root up or down one semitone.
- Play/pause: start and stop. Long press: roll a new auto-evolve variation.
- Tilt (accelerometer): optional brightness morph.
- Home: stop audio and leave.

## Milestones

1. Port the prototype synthesis to C in nano-audio-lab `core/`, with a desktop preview that renders the 4 presets. Compare by ear with the Python versions.
2. Scaffold the app from Entrain, replace Entrain's tone engine with the drone core, Hold mode with the 4 presets, on device.
3. Parameter page and live retune. Done: a Tune page with root, chord and five sliders (detune, brightness, movement, noise, width). Changes and preset switches crossfade over 1 s.
4. Auto-evolve mode.
5. Buttons and tilt. Icon. `./start package` zip and a release on GitHub.
