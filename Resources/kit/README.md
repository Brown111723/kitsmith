# Kitsmith's recorded drums

Both banks are built into Kitsmith (and into Tracksmith, which builds Kitsmith in). They feed the designed,
acoustic and brutal kits (`perc:` sources, see `Source/KitDesign.cpp` and `Source/KitAcoustic.cpp`).

- **`KitsmithPercussion.bin`**: 68 one-shots and swells from the **Versilian Community Sample Library (VSCO 2 CE)**
  by Versilian Studios. They are concert and marching bass drums, a large ethnic drum played with mallets, sticks
  and hands, timpani hits and rolls, tenor drums, snares, clash and suspended cymbals, gong hits, smacks, scrapes
  and rolls, brake drums and small metals.
  - Each is trimmed from the start of the hit, faded, peak-normalised, and stored as 16-bit FLAC.
  - Licence: public domain (CC0 1.0). Source: https://github.com/sgossner/VSCO-2-CE
- **`KitsmithDrums.bin`**: 136 hits from the **Salamander Drumkit** by Alexander Holm (overhead mix).
  - It covers two kicks, two snares (snares on and off), cross stick, rack and floor toms, hi-hat (closed, pedal,
    half, open), three crashes, two chinas, a splash, two rides with bells, and a cowbell.
  - There are three or four dynamics with up to four takes each, trimmed, faded, 16-bit FLAC at 44.1 kHz.
  - Licence: CC BY-SA 3.0 (https://creativecommons.org/licenses/by-sa/3.0/). Source: the trimmed archive at
    https://github.com/SoerenSofke/Salamander-Drumkit-Trim.
  - `build_drums_bank.py` rebuilds the bank from it. The bank itself, as an adaptation of the samples, is shared
    under the same licence.

Format (little endian): `KPB1`, u32 count, then per entry u16+UTF-8 name, u16+UTF-8 kind, u32 size, FLAC bytes.
