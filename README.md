# Kitsmith

Kitsmith is the Tracksmith family's drum instrument. It runs on its own, as a standalone app and a VST3
instrument, and it's built into [Tracksmith](https://github.com/brown111723/tracksmith).

It's built for dark, heavy, rhythmic music: game and film scores, industrial, metal and trailers. The brutal kits
are inspired by the big hybrid drum libraries (Heavyocity's Damage, Damage 2 and Oblivion): punchy, dirty and
aggressive.

- **Modelled drums**: 86 of them, played live. A pad's layer can be one of Synsmith's objects or waves - a war drum, a
  struck girder, a chain, a wave that drops two octaves in forty milliseconds - and it is really struck, every time. No
  two hits are alike; **Human** is how unlike. Nothing in them is recorded.
- **142 kits**: 25 modelled, and 117 made from recorded, hybrid and synthesised drums, in thirteen kinds: Brutal Hybrid,
  Trailer Ensemble, Hybrid Trap, Doom & Metal, Industrial, Ritual & Tribal, Cinematic, Hybrid, Metal, Rock, Pop & Punk,
  Indie, Electronic & Synth.
- **Browse**: kits by kind, tags, search and favourites. **The dice follow it**: choose Industrial and Distorted, and
  every roll makes a new kit of that sort.
- **Kit**: sixteen pads to play, the whole kit's knobs, and a mixer with a channel for every pad.
- **Pad**: up to sixteen layers, each an object, a wave or a sample, all at once, in turn, at random or split into bands.
  Each modelled layer has its material, size and shape; its envelope; a drop in pitch; several hits close together (claps,
  flams, crowds); a filter and dirt.
- **Effects**: three on every pad, four on the kit, from fourteen kinds, and ready-made chains.
- **Dice and locks** on everything. Where you click a dice is how far it goes: a nudge at its left edge, anything at its
  right. A new kit comes out as loud as the others. And undo.
- **Match** makes a kit that belongs with another sound: any Synsmith, Kitsmith or Rigsmith open in the same program. The drums are
  made of its wave, its materials and its dirt. Left to right on the button is close to distant.
- **Heard by the others**: a pad on another track can dip under the kick, or the snare can open its filter. Each kind of
  drum can be listened to by itself.
- **Your own samples**: drop them on a pad, as the whole sound or as another layer, or point the dice at your folders.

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
