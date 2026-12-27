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
| `KitLive.h/.cpp` | a layer that is played: a Synsmith layer with a pitch drop and several hits, struck a little differently each time |
| `KitDrums.h/.cpp` | the modelled drums and the kits made of them, as text; `DrumTrims.inc` (their levels) is written by the tests |
| `KitDice.h/.cpp` | the window's dice, by how far they go |
| `KitUi`, `KitPages`, `KitPadPages`, `KitsmithEditor` | the window, in the look it shares with Synsmith (Rigsmith's `Family/Panel.h`) |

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

## Live layers

A `kit::Layer` has either a sample or a `Live`. A `Live` owns a `rig::LayerBlock` (Synsmith's layer: a wave or a modelled
object) and plays one note on it, always the same, so a pad struck again while it rings is struck again, not doubled. Its
source is text, `live:object=War drum;tune=-12;env=Thud;drop=14`, written back from its knobs when a kit is saved. Hits
lean its knobs with `Block::modulate`, which leaves the knobs themselves alone. A pad's live layers share a `RigBuses`, so
one can drive another.

`KitsmithTests` (`-DKITSMITH_TESTS=ON`) plays every modelled drum and kit, and the dice, locks, undo and saving; `--trim`
levels the drums and then the kits. Run it twice after changing a drum: what the effects do depends on the level.
