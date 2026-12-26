# Kitsmith

Kitsmith is the Tracksmith family's drum instrument. It runs on its own, as a standalone app and a VST3
instrument, and it's built into [Tracksmith](https://github.com/brown111723/tracksmith).

It's built for dark, heavy, rhythmic music: game and film scores, industrial, metal and trailers. The brutal kits
are inspired by the big hybrid drum libraries (Heavyocity's Damage, Damage 2 and Oblivion): punchy, dirty and
aggressive.

- **117 kits in 13 categories**: Brutal Hybrid, Trailer Ensemble, Hybrid Trap, Doom & Metal, Industrial, Ritual &
  Tribal, Cinematic, Hybrid, Metal, Rock, Pop & Punk, Indie, Electronic & Synth. 52 of them are brutal kits:
  the real kit and big ensemble drums slammed through drive, crush, Punish and clipping, with hybrid layers (subs,
  cracks, braams, glitches, metal) under and over every hit. 28 of those also use Rigsmith's designed foley and
  metals (junkyard clangs, chains, steam, pistons, bones, wood).
- **Any of Rigsmith's sounds on a pad**: `bank:` sources play its designed metals, clangs, impacts, foley, drones
  and FX, and its recorded instruments.
- **A browser** (BROWSE): every kit by category and tags (genre, mood, character, intensity, style), a search and
  favourites. **The dice follow it**: filter to Industrial + Distorted and every roll breeds a new kit from those
  kits, pad by pad, their effects and master chain with them. Locked pads stay.
- **Sixteen pads**, each a stack of layers (stacked, round-robin, random or band-split), with velocity layers, an
  envelope you draw over the waveform, a filter, EQ, drive, choke groups and outputs.
- **Effects**: three slots on every pad and four on the master. They include Drive (up to 200%, with Destroy and
  Grind modes), Crush, Punish, Clipper, Transient, Comp, Filter, Resonator, Tape, Delay, Reverb, Chorus and Width.
  There are also kit-wide Punish and Twist knobs.
- **Dice everywhere**: the kit, a pad's sound, its settings, its effects, the master chain, one layer. A dice
  range sets how far they go.
- **Your own samples**: drop files on a pad, or point the dice at your sample folders.

## Building

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Kitsmith_Standalone Kitsmith_VST3
```

JUCE, Rigsmith (the family's look and effects) and NeuralAmpModelerCore are fetched at pinned commits. Local
checkouts can be given with `-DKITSMITH_JUCE_DIR`, `-DKITSMITH_RIGSMITH_DIR`, `-DKITSMITH_NAM_DIR` and
`-DKITSMITH_EIGEN_DIR`. Tracksmith builds Kitsmith in from source (`cmake/KitsmithSources.cmake`).

## Licence

The code is AGPL-3.0 (see LICENSE). The recorded drums are public domain (VSCO 2 CE) and CC BY-SA 3.0
(Salamander Drumkit): see `Resources/kit/README.md`.
