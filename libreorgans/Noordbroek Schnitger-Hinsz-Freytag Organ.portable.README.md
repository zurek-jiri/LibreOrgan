# Noordbroek Schnitger-Hinsz-Freytag Organ

<!-- Written by LibreOrgan Sampler. To publish it: attach the zip beside this README (it holds the configuration and this README) to the form (a free GitHub account):
     https://github.com/zurek-jiri/LibreOrgan/issues/new?template=organ_configuration.yml -->

A complete LibreOrgan Sampler configuration of Noordbroek Schnitger-Hinsz-Freytag Organ, as recorded by Sonus Paradisi in 4 perspectives, Direct, Diffuse, Distant and Rear, each on its own audio route: 3 divisions and 26 rows in the Stop List, transmissions and
extensions included (only the rows nested in stop folders are not counted). Whoever owns
the recordings loads the whole instrument in a single step.

**Download:** [Noordbroek Schnitger-Hinsz-Freytag Organ.portable.zip](https://github.com/zurek-jiri/LibreOrgan/raw/main/libreorgans/noordbroek-schnitger-hinsz-freytag-organ/Noordbroek%20Schnitger-Hinsz-Freytag%20Organ.portable.zip) - *Load Configuration* in LibreOrgan Sampler opens the zip as it is and copies the configuration into your LibreOrgans folder; or unpack it and put the `Noordbroek Schnitger-Hinsz-Freytag Organ.portable.json` there yourself.

**No samples are published here.** The configuration merely names the folders it expects;
the recordings themselves are the property of their producer and are obtained from them.

## The configuration

- **Organ:** Noordbroek Schnitger-Hinsz-Freytag Organ.
- **Samples:** Sonus Paradisi - [https://www.sonusparadisi.cz/en/organs/netherlands/noordbroek-organ.html](https://www.sonusparadisi.cz/en/organs/netherlands/noordbroek-organ.html); the folders `002296` and `002297` (as they come, or in their RAR archives); perspectives Direct (`ORTF`), Diffuse (`AB`), Distant (`04-distMk2H-SW`) and Rear (`Rea`). LibreOrgan Sampler 0.9.212 or later.
- **Expects:** library root of any name, holding the trees `002296/pipes/HW`, `002296/pipes/HWTr`, `002297/pipes/HW`, `002297/pipes/HWTr`, `002297/pipes/Ped`, `002297/pipes/PedTr`, `002297/pipes/rw` and `002297/pipes/rwTr`.
- **Audio layout:** every division has the routes direct, diffuse, distant, rear and noises; auxiliary (unused).
- **RAM:**
  - **7.9 GB** - 16-bit, 32 kHz, releases at half the rate, packed; *measured*
  - **79 GB** - 32-bit float, the files' own rate, full releases, no packing; *estimated*
- **Saved with:** LibreOrgan Sampler 0.9.212.
- **Author:** Jiri Zurek, 24 December 2026.

## Where to put the file

Put `Noordbroek Schnitger-Hinsz-Freytag Organ.portable.json` into your LibreOrgans folder (Configuration Editor > *LibreOrgans folder*; `Documents\LibreOrgan\LibreOrgans` by default) and load it from there. The sample folders are found in your sample locations (the folders above your sample libraries, remembered by the program and listed in the Configuration Editor). One not found shows "Sample folder not found" under its division: click it and choose any folder of the samples (the tree, a folder above it, a neighbouring tree) - the program finds the tree, the other missing ones around it, and remembers the place for every configuration to come. The folders `002296` and `002297` must stand side by side in one folder:

```
<a sample location>\
├── 002296\
│   ├── pipes\HW\
│   └── pipes\HWTr\
└── 002297\
    ├── pipes\HW\
    ├── pipes\HWTr\
    ├── pipes\Ped\
    ├── pipes\PedTr\
    ├── pipes\rw\
    └── pipes\rwTr\
```

## Stop List

| Pedal | I | II |
|---|---|---|
| Bourdon 16' | Quintadena 16' | Fluit douce 8' |
| Praestant 8' | Praestant 8' | Praestant 4' |
| Gedakt 8' | Holpijp 8' | Fluit 4' |
| Octaaf 4' | Octaaf 4' | Octaaf 2' |
| Basuin 16' | Speelfluit 4' | Scherp 1/2' |
| Trompet 8' | Quint 2 2/3' | Sesquialtera 2/3' |
| Cornet 4' | Octaaf 2' | Dulciaan 8' |
| Calcant | Mixtuur bas. 1' |  |
|  | Mixtuur disc. 1' (Ext.) |  |
|  | Trompet 8' |  |
|  | Vox humana 8' |  |

<!-- published by @zurekjiri (issue #390, 2026-12-24) -->
