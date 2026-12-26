# Kitsmith: design

## Where the code lives

```
rigsmith   (the family look, BuiltInProcessor, effects)
   ^
kitsmith   (this repo: builds alone as a plug-in, pins a Rigsmith release)
   ^
tracksmith (pins it; builds it in from source with Tracksmith's own Rigsmith)
```

| File | What |
|---|---|
| `Kitsmith.h/.cpp` | the processor: pads, layers, voices, effects slots, dice, kits, state |
| `KitFx.h/.cpp` | the fifteen effects (three per pad, four on the master) |
| `KitDesign.h/.cpp` | recorded banks, designed sounds (ensembles, rooms, punch, grit), the designed and brutal kits |
| `KitAcoustic.cpp` | the acoustic kits (the Salamander kit mixed for rock, metal, punk, indie, pop) |
| `Hybrid.h/.cpp` | modelled hybrid drums (taiko, metal, scrapes, subs, braams...) and the hybrid kits |
| `KitBrowser.h/.cpp` | the library: tags, filter, favourites, snapshots and breeding |
| `KitsmithEditor.h/.cpp` | the window: pads, the selected pad's pages, BROWSE |

## The brutal kits

These are built by `buildBrutal` (KitDesign.cpp) from a character: grit, crush, punch, room, sub, players, tone,
tune, a variant and a drive mode. The variants are:

- 0: an industrial kit (the real kit destroyed)
- 1: an ensemble (big skins, many hands)
- 2: hybrid trap (808s, cracks, glitches)
- 3: doom (low, distorted, metal)
- 4: ritual (hands, skins, wind and metal)

Each pad is a stack:

- The kick and snare are band-split: a sub, the drum and a click (or crack).
- Every pad goes through effects suited to its place: Drive in the kit's mode (up to Destroy and Grind), Punish
  on the snare, crushed hats, resonated metal, clipped booms.

## Breeding

With a filter set, `breedKit` takes a base kit from the filtered library. Each pad comes from the base, or (30%)
from another filtered kit. Its sources are nudged: a designed, hybrid or synthesised drum gets new characters
and seed, while a recording stays as it is. Its effects' knobs move a little. The master chain sometimes comes
from another kit. `breedPad` does the same for one pad.
