# Menesterol Grenzing, Wet Organ

<!-- Written by LibreOrgan Sampler. To publish it: attach the zip beside this README (it holds the configuration and this README) to the form (a free GitHub account):
     https://github.com/zurek-jiri/LibreOrgan/issues/new?template=organ_configuration.yml -->

A complete LibreOrgan Sampler configuration of Menesterol Grenzing, Wet Organ, as recorded by Sonus Paradisi in 3 perspectives, Direct, Diffuse and Rear, each on its own audio route: 3 divisions and 24 rows in the Stop List, transmissions and
extensions included (only the rows nested in stop folders are not counted). Whoever owns
the recordings loads the whole instrument in a single step.

**Download:** [Menesterol Grenzing Wet.portable.zip](https://github.com/zurek-jiri/LibreOrgan/raw/main/libreorgans/menesterol-grenzing-wet-organ/Menesterol%20Grenzing%20Wet.portable.zip) - *Load Configuration* in LibreOrgan Sampler opens the zip as it is and copies the configuration into your LibreOrgans folder; or unpack it and put the `Menesterol Grenzing Wet.portable.json` there yourself.

**No samples are published here.** The configuration merely names the folders it expects;
the recordings themselves are the property of their producer and are obtained from them.

## The configuration

- **Organ:** Menesterol Grenzing, Wet Organ.
- **Samples:** Sonus Paradisi - [https://www.sonusparadisi.cz/en/organs/france/menesterol-organ-model.html](https://www.sonusparadisi.cz/en/organs/france/menesterol-organ-model.html); the folders `000880`, `000881` and `000882` (as they come, or in their RAR archives); perspectives Direct (`ORTF`), Diffuse (`AB`) and Rear (`Rea`). LibreOrgan Sampler 0.9.212 or later.
- **Expects:** library root of any name, holding the trees `000880/pipe/pist`, `000881/pipe/pist` and `000882/pipe/pist`.
- **Audio layout:** every division has the routes direct, diffuse, rear and noises; auxiliary (unused).
- **RAM:**
  - **3.0 GB** - 16-bit, 32 kHz, releases at half the rate, packed; *measured*
  - **30 GB** - 32-bit float, the files' own rate, full releases, no packing; *estimated*
- **Saved with:** LibreOrgan Sampler 0.9.212.
- **Author:** Jiri Zurek, 24 December 2026.

## Where to put the file

Put `Menesterol Grenzing Wet.portable.json` into your LibreOrgans folder (Configuration Editor > *LibreOrgans folder*; `Documents\LibreOrgan\LibreOrgans` by default) and load it from there. The sample folders are found in your sample locations (the folders above your sample libraries, remembered by the program and listed in the Configuration Editor). One not found shows "Sample folder not found" under its division: click it and choose any folder of the samples (the tree, a folder above it, a neighbouring tree) - the program finds the tree, the other missing ones around it, and remembers the place for every configuration to come. The folders `000880`, `000881` and `000882` must stand side by side in one folder:

```
<a sample location>\
├── 000880\
│   └── pipe\pist\
├── 000881\
│   └── pipe\pist\
└── 000882\
    └── pipe\pist\
```

## Stop List

| Pedal | I | II |
|---|---|---|
| Soubasse 16' | Bourdon 16' | Bourdon 8' |
| Flute 8' | Bourdon 8' | Prestant 4' |
| Principal 4' | Montre 8' | Flute 4' |
| Flute 2' | Nasard 2 2/3' | Doublette 2' |
| Posaune 16' | Prestant 4' | Quinte 1 1/3' |
| Blower On/Off | Flute 2' | Sifflet 1' |
|  | Plein Jeu 1 1/3' | Cymbale 2/3' |
|  | Sesquialtera 1 1/3' | Dulzian 8' |
|  | Trompette B 8' |  |
|  | Trompette D 8' (Ext.) |  |

<!-- published by @zurekjiri (issue #388, 2026-12-24) -->
