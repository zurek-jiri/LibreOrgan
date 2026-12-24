# Menesterol, Grenzing, Dry Organ

<!-- Written by LibreOrgan Sampler. To publish it: attach the zip beside this README (it holds the configuration and this README) to the form (a free GitHub account):
     https://github.com/zurek-jiri/LibreOrgan/issues/new?template=organ_configuration.yml -->

A complete LibreOrgan Sampler configuration of Menesterol, Grenzing, Dry Organ, as recorded by Sonus Paradisi in one perspective, Dry, each on its own audio route: 3 divisions and 24 rows in the Stop List, transmissions and
extensions included (only the rows nested in stop folders are not counted). Whoever owns
the recordings loads the whole instrument in a single step.

**Download:** [Menesterol Genzing Dry.portable.zip](https://github.com/zurek-jiri/LibreOrgan/raw/main/libreorgans/menesterol-grenzing-dry-organ/Menesterol%20Genzing%20Dry.portable.zip) - *Load Configuration* in LibreOrgan Sampler opens the zip as it is and copies the configuration into your LibreOrgans folder; or unpack it and put the `Menesterol Genzing Dry.portable.json` there yourself.

**No samples are published here.** The configuration merely names the folders it expects;
the recordings themselves are the property of their producer and are obtained from them.

## The configuration

- **Organ:** Menesterol, Grenzing, Dry Organ.
- **Samples:** Sonus Paradisi - [https://www.sonusparadisi.cz/en/organs/france/menesterol-organ-model.html](https://www.sonusparadisi.cz/en/organs/france/menesterol-organ-model.html); the folders `000880` and `000881` (as they come, or in their RAR archives); perspectives Dry (`06-suchy`). LibreOrgan Sampler 0.9.212 or later.
- **Expects:** library root of any name, holding the trees `000880/pipe/pist/GrandOrgue`, `000880/pipe/pist/recit`, `000881/pipe/pist/GrandOrgue`, `000881/pipe/pist/pedal` and `000881/pipe/pist/recit`.
- **Audio layout:** every division has the routes dry; auxiliary (unused).
- **RAM:**
  - **1.5 GB** - 16-bit, 32 kHz, releases at half the rate, packed; *estimated*
  - **1.5 GB** - 16-bit, 32 kHz, releases at half the rate, packed; *measured*
  - **15 GB** - 32-bit float, the files' own rate, full releases, no packing; *estimated*
- **Saved with:** LibreOrgan Sampler 0.9.212.
- **Author:** Jiri Zurek, 24 December 2026.

## Where to put the file

Put `Menesterol Genzing Dry.portable.json` into your LibreOrgans folder (Configuration Editor > *LibreOrgans folder*; `Documents\LibreOrgan\LibreOrgans` by default) and load it from there. The sample folders are found in your sample locations (the folders above your sample libraries, remembered by the program and listed in the Configuration Editor). One not found shows "Sample folder not found" under its division: click it and choose any folder of the samples (the tree, a folder above it, a neighbouring tree) - the program finds the tree, the other missing ones around it, and remembers the place for every configuration to come. The folders `000880` and `000881` must stand side by side in one folder:

```
<a sample location>\
├── 000880\
│   ├── pipe\pist\GrandOrgue\
│   └── pipe\pist\recit\
└── 000881\
    ├── pipe\pist\GrandOrgue\
    ├── pipe\pist\pedal\
    └── pipe\pist\recit\
```

## Stop List

| Pedal | I | II |
|---|---|---|
| Soubasse 16' | Bourdon 16' | Bourdon 8' |
| Flute 8' | Bourdon 8' | Prestant 4' |
| Principal 4' | Montre 8' | Flute 4' |
| Flute 2' | Nasard 2 2/3' | Doublette 2' |
| Posaune 16' | Prestant 4' | Quinte 1 1/3' |
| Blower On/Off | Flute 2' | Cymbale 2/3' |
|  | Plein Jeu 1 1/3' | Sifflet 1' |
|  | Sesquialtera 1 1/3' | Dulzian 8' |
|  | Trompette B 8' |  |
|  | Trompette D 8' (Ext.) |  |

<!-- published by @zurekjiri (issue #386, 2026-12-24) -->
