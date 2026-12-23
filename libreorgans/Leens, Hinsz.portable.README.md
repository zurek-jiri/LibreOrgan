# Leens, Hinsz Organ

<!-- Written by LibreOrgan Sampler. To publish it: attach the zip beside this README (it holds the configuration and this README) to the form (a free GitHub account):
     https://github.com/zurek-jiri/LibreOrgan/issues/new?template=organ_configuration.yml -->

A complete LibreOrgan Sampler configuration of Leens, Hinsz Organ, as recorded by Sonus Paradisi in 5 perspectives, Direct, Diffuse, Distant, Organist and Rear, each on its own audio route: 3 divisions and 29 rows in the Stop List, transmissions and
extensions included (only the rows nested in stop folders are not counted). Whoever owns
the recordings loads the whole instrument in a single step.

**Download:** [Leens, Hinsz.portable.zip](https://github.com/zurek-jiri/LibreOrgan/raw/main/libreorgans/leens-hinsz-organ/Leens,%20Hinsz.portable.zip) - *Load Configuration* in LibreOrgan Sampler opens the zip as it is and copies the configuration into your LibreOrgans folder; or unpack it and put the `Leens, Hinsz.portable.json` there yourself.

**No samples are published here.** The configuration merely names the folders it expects;
the recordings themselves are the property of their producer and are obtained from them.

## The configuration

- **Organ:** Leens, Hinsz Organ.
- **Samples:** Sonus Paradisi - [https://www.sonusparadisi.cz/en/organs/netherlands/leens-hinsz-organ.html](https://www.sonusparadisi.cz/en/organs/netherlands/leens-hinsz-organ.html); the folders `002713`, `002714` and `002715` (as they come, or in their RAR archives); perspectives Direct (`ORTF`), Diffuse (`AB`), Distant (`04-distMk2H-SW`), Organist and Rear (`Rea`). LibreOrgan Sampler 0.9.204 or later.
- **Expects:** library root of any name, holding the trees `002713/pipes/After/1noc`, `002713/pipes/After/1nocTREM`, `002714/pipes/After/1noc`, `002714/pipes/After/1nocTREM`, `002714/pipes/After/2noc`, `002714/pipes/After/2nocTREM`, `002714/pipes/After/3noc`, `002714/pipes/After/3nocTREM`, `002715/pipes/After/1noc`, `002715/pipes/After/1nocTREM`, `002715/pipes/After/2noc`, `002715/pipes/After/2nocTREM`, `002715/pipes/After/3noc` and `002715/pipes/After/3nocTREM`.
- **Audio layout:** every division has the routes direct, diffuse, distant, organist and rear; auxiliary (unused).
- **RAM:**
  - **12 GB** - 16-bit, 32 kHz, releases at half the rate, packed; *measured*
  - **117 GB** - 32-bit float, the files' own rate, full releases, no packing; *estimated*
- **Saved with:** LibreOrgan Sampler 0.9.204.
- **Author:** Jiri Zurek, 23 December 2026.

## Where to put the file

Put `Leens, Hinsz.portable.json` into your LibreOrgans folder (Configuration Editor > *LibreOrgans folder*; `Documents\LibreOrgan\LibreOrgans` by default) and load it from there. The sample folders are found in your sample locations (the folders above your sample libraries, remembered by the program and listed in the Configuration Editor). One not found shows "Sample folder not found" under its division: click it and choose any folder of the samples (the tree, a folder above it, a neighbouring tree) - the program finds the tree, the other missing ones around it, and remembers the place for every configuration to come. The folders `002713`, `002714` and `002715` must stand side by side in one folder:

```
<a sample location>\
├── 002713\
│   ├── pipes\After\1noc\
│   └── pipes\After\1nocTREM\
├── 002714\
│   ├── pipes\After\1noc\
│   ├── pipes\After\1nocTREM\
│   ├── pipes\After\2noc\
│   ├── pipes\After\2nocTREM\
│   ├── pipes\After\3noc\
│   └── pipes\After\3nocTREM\
└── 002715\
    ├── pipes\After\1noc\
    ├── pipes\After\1nocTREM\
    ├── pipes\After\2noc\
    ├── pipes\After\2nocTREM\
    ├── pipes\After\3noc\
    └── pipes\After\3nocTREM\
```

## Stop List

| Pedal | I | II |
|---|---|---|
| Bourdon 16' | Quintadeen 16' | Fluit dous 8' |
| Prestant 8' | Prestant 8' | Prestant 4' |
| Roerquint 5 1/3' | Roerfluit 8' | Holpijp 4' |
| Octaaf 4' | Octaaf 4' | Octaaf 2' |
| Bazuin 16' | Speelfluit 4' | Nasard 2 2/3' |
| Mixtuur 1' | Quint 2 2/3' | Quint 1 1/3' |
| Trompet 8' | Octaaf 2' | Sexquialter 2/3' |
| Cornet 2' | Mixtuur 2/3' | Sherp 1/2' |
| Blower On/Off | Trompet 8' | Dulciaan 8' |
| Kalcantenklok | Vox humana 8' |  |

<!-- published by @zurekjiri (issue #370, 2026-12-23) -->
