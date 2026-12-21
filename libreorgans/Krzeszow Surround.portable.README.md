# Krzeszow, Engler Organ

<!-- Written by LibreOrgan Sampler. To publish it: attach the zip beside this README (it holds the configuration and this README) to the form (a free GitHub account):
     https://github.com/zurek-jiri/LibreOrgan/issues/new?template=organ_configuration.yml -->

A complete LibreOrgan Sampler configuration of Krzeszow, Engler Organ, as recorded by Sonus Paradisi in 2 perspectives, Front and Rear, each on its own audio route: 4 divisions and 52 rows in the Stop List, transmissions and
extensions included (only the rows nested in stop folders are not counted). Whoever owns
the recordings loads the whole instrument in a single step.

**Download:** [Krzeszow Surround.portable.zip](https://github.com/zurek-jiri/LibreOrgan/raw/main/libreorgans/krzeszow-engler-organ/Krzeszow%20Surround.portable.zip) - *Load Configuration* in LibreOrgan Sampler opens the zip as it is and copies the configuration into your LibreOrgans folder; or unpack it and put the `Krzeszow Surround.portable.json` there yourself.

**No samples are published here.** The configuration merely names the folders it expects;
the recordings themselves are the property of their producer and are obtained from them.

## The configuration

- **Organ:** Krzeszow, Engler Organ.
- **Samples:** Sonus Paradisi - [https://www.sonusparadisi.cz/en/organs/germany/krzeszow-poland.html](https://www.sonusparadisi.cz/en/organs/germany/krzeszow-poland.html); the folders `000871`, `000872`, `000873` and `000874` (as they come, or in their RAR archives); perspectives Front and Rear (`05-rearMK4`). LibreOrgan Sampler 0.9.196 or later.
- **Expects:** library root of any name, holding the trees `000871/pipe_atk/hw`, `000871/pipe_atk/pedal`, `000872/pipe_atk/brust`, `000872/pipe_atk/pos`, `000873/pipe_re/hw`, `000873/pipe_re/pedal`, `000874/pipe_re/brust` and `000874/pipe_re/pos`.
- **Audio layout:** every division has the routes front, rear and noises; auxiliary (unused).
- **RAM:**
  - **4.3 GB** - 16-bit, 32 kHz, releases at half the rate, packed; *measured*
  - **43 GB** - 32-bit float, the files' own rate, full releases, no packing; *estimated*
- **Saved with:** LibreOrgan Sampler 0.9.196.
- **Author:** Jiri Zurek, 21 December 2026.

## Where to put the file

Put `Krzeszow Surround.portable.json` into your LibreOrgans folder (Configuration Editor > *LibreOrgans folder*; `Documents\LibreOrgan\LibreOrgans` by default) and load it from there. The sample folders are found in your sample locations (the folders above your sample libraries, remembered by the program and listed in the Configuration Editor). One not found shows "Sample folder not found" under its division: click it and choose any folder of the samples (the tree, a folder above it, a neighbouring tree) - the program finds the tree, the other missing ones around it, and remembers the place for every configuration to come. The folders `000871`, `000872`, `000873` and `000874` must stand side by side in one folder:

```
<a sample location>\
├── 000871\
│   ├── pipe_atk\hw\
│   └── pipe_atk\pedal\
├── 000872\
│   ├── pipe_atk\brust\
│   └── pipe_atk\pos\
├── 000873\
│   ├── pipe_re\hw\
│   └── pipe_re\pedal\
└── 000874\
    ├── pipe_re\brust\
    └── pipe_re\pos\
```

## Stop List

| Pedal | I | II | III |
|---|---|---|---|
| PED Majorbass 32' | RP Principal 8' | HW Burdonflaut 16' | BW Principal 8' |
| PED Subbas 16' | RP Flaut amabile 8' | HW Quintadena 16' | BW Rohrflaut 8' |
| PED Principal 16' | RP Octava 4' | HW Principal 8' | BW Octava 4' |
| PED Salicetbass 16' | RP Flaut allemande 8' | HW Viola di gambe 16' | BW Salicet 8' |
| PED Violonbass 16' | RP Quinta 2 2/3' | HW Octava 4' | BW Quinta 2 2/3' |
| PED Quintadenbass 16' | RP Quintadena 8' | HW Unda maris 8' | BW Vox humana 8' |
| PED Mixtura 2 2/3' | RP Superoctava 2' | HW Gemshornquinta 2 2/3' | BW Superoctava 2' |
| PED Octavbass 8' | RP Sedecima 1' | HW Flaut major 8' | BW Flaut minor 4' |
| PED Posaunenbass 32' | RP Mixtura 1 1/3' | HW Superoctava 2' | BW Quinta 1 1/3' |
| PED Flautbass 8' | RP Hautbois 8' | HW Gemshorn 8' | BW Sedecima 1' |
| PED Posaunenbass 16' |  | HW Mixtura 2' | BW Mixtura 1 1/3' |
| PED Gemshornquinta 5 1/3' |  | HW Traveur 8' | BW Trompet 8' |
| PED Trompetbass 8' |  | HW Cimbel 1 1/3' |  |
| PED Superoctava 4' |  | HW Nachthorn 4' |  |
| Blower On/Off |  |  |  |
| Calcantenglockel |  |  |  |

<!-- published by @zurekjiri (issue #368, 2026-12-21) -->
