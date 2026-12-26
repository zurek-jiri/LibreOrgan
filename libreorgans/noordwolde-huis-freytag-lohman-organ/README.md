# Noordwolde, Huis - Freytag - Lohman Organ

<!-- Written by LibreOrgan Sampler. To publish it: attach the zip beside this README (it holds the configuration and this README) to the form (a free GitHub account):
     https://github.com/zurek-jiri/LibreOrgan/issues/new?template=organ_configuration.yml -->

A complete LibreOrgan Sampler configuration of Noordwolde, Huis - Freytag - Lohman Organ, as recorded by Sonus Paradisi in 4 perspectives, Dry, Diffuse, Distant and Rear, each on its own audio route: 3 divisions and 22 rows in the Stop List, transmissions and
extensions included (only the rows nested in stop folders are not counted). Whoever owns
the recordings loads the whole instrument in a single step.

**Download:** [Noordwolde, Huis-Freytag-Lohman.portable.zip](https://github.com/zurek-jiri/LibreOrgan/raw/main/libreorgans/noordwolde-huis-freytag-lohman-organ/Noordwolde,%20Huis-Freytag-Lohman.portable.zip) - *Load Configuration* in LibreOrgan Sampler opens the zip as it is and copies the configuration into your LibreOrgans folder; or unpack it and put the `Noordwolde, Huis-Freytag-Lohman.portable.json` there yourself.

**No samples are published here.** The configuration merely names the folders it expects;
the recordings themselves are the property of their producer and are obtained from them.

## The configuration

- **Organ:** Noordwolde, Huis - Freytag - Lohman Organ.
- **Samples:** Sonus Paradisi - [https://www.sonusparadisi.cz/en/organs/netherlands/noordwolde.html](https://www.sonusparadisi.cz/en/organs/netherlands/noordwolde.html); the folders `002308` and `002309` (as they come, or in their RAR archives); perspectives Dry (`recsuchy`), Diffuse (`AB`), Distant (`04-distMk2H-SW`) and Rear (`Rea`). LibreOrgan Sampler 0.9.213 or later.
- **Expects:** library root of any name, holding the trees `002308/pipes/Noordwolde1nocRW`, `002308/pipes/Noordwolde1nocRW_TREM`, `002308/pipes/Noordwolde2nocPed`, `002308/pipes/Noordwolde2nocPed_TREM`, `002308/pipes/Noordwolde3nocHW`, `002308/pipes/Noordwolde3nocHW_TREM`, `002309/pipes/Noordwolde1nocRW`, `002309/pipes/Noordwolde1nocRW_TREM`, `002309/pipes/Noordwolde2nocPed`, `002309/pipes/Noordwolde2nocPed_TREM`, `002309/pipes/Noordwolde3nocHW` and `002309/pipes/Noordwolde3nocHW_TREM`.
- **Audio layout:** every division has the routes dry, diffuse, distant and rear; auxiliary (unused).
- **RAM:**
  - **6.7 GB** - 16-bit, 32 kHz, releases at half the rate, packed; *measured*
  - **67 GB** - 32-bit float, the files' own rate, full releases, no packing; *estimated*
- **Saved with:** LibreOrgan Sampler 0.9.213.
- **Author:** Jiri Zurek, 26 December 2026.

## Where to put the file

Put `Noordwolde, Huis-Freytag-Lohman.portable.json` into your LibreOrgans folder (Configuration Editor > *LibreOrgans folder*; `Documents\LibreOrgan\LibreOrgans` by default) and load it from there. The sample folders are found in your sample locations (the folders above your sample libraries, remembered by the program and listed in the Configuration Editor). One not found shows "Sample folder not found" under its division: click it and choose any folder of the samples (the tree, a folder above it, a neighbouring tree) - the program finds the tree, the other missing ones around it, and remembers the place for every configuration to come. The folders `002308` and `002309` must stand side by side in one folder:

```
<a sample location>\
├── 002308\
│   ├── pipes\Noordwolde1nocRW\
│   ├── pipes\Noordwolde1nocRW_TREM\
│   ├── pipes\Noordwolde2nocPed\
│   ├── pipes\Noordwolde2nocPed_TREM\
│   ├── pipes\Noordwolde3nocHW\
│   └── pipes\Noordwolde3nocHW_TREM\
└── 002309\
    ├── pipes\Noordwolde1nocRW\
    ├── pipes\Noordwolde1nocRW_TREM\
    ├── pipes\Noordwolde2nocPed\
    ├── pipes\Noordwolde2nocPed_TREM\
    ├── pipes\Noordwolde3nocHW\
    └── pipes\Noordwolde3nocHW_TREM\
```

## Stop List

| Pedal | I | II |
|---|---|---|
| Bourdon 16' | Praestant 8' | Holpijp 8' |
| Bazuin 16' | Roerfluit 8' | Praestant 4' |
| Praestant 8' | Octaaf 4' | Roerfluit 4' |
| Octaaf 4' | Violadigamba 8' | Octaaf 2' |
| Cornet 4' | Mixtuur 1 1/3' | Speelfluit 2' |
| Blower On/Off | Fluit 4' | Flageolet 1' |
| Schel | Trompet 8' | Voxhumana 8' |
|  | Fluit 2' |  |

<!-- published by @zurekjiri (issue #392, 2026-12-26) -->
