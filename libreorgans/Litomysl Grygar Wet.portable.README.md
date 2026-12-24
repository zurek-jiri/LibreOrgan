# Litomysl, Grygar Wet Organ

<!-- Written by LibreOrgan Sampler. To publish it: attach the zip beside this README (it holds the configuration and this README) to the form (a free GitHub account):
     https://github.com/zurek-jiri/LibreOrgan/issues/new?template=organ_configuration.yml -->

A complete LibreOrgan Sampler configuration of Litomysl, Grygar Wet Organ, as recorded by Sonus Paradisi in one perspective, default, each on its own audio route: 5 divisions and 52 rows in the Stop List, transmissions and
extensions included (only the rows nested in stop folders are not counted). Whoever owns
the recordings loads the whole instrument in a single step.

**Download:** [Litomysl Grygar Wet.portable.zip](https://github.com/zurek-jiri/LibreOrgan/raw/main/libreorgans/litomysl-grygar-wet-organ/Litomysl%20Grygar%20Wet.portable.zip) - *Load Configuration* in LibreOrgan Sampler opens the zip as it is and copies the configuration into your LibreOrgans folder; or unpack it and put the `Litomysl Grygar Wet.portable.json` there yourself.

**No samples are published here.** The configuration merely names the folders it expects;
the recordings themselves are the property of their producer and are obtained from them.

## The configuration

- **Organ:** Litomysl, Grygar Wet Organ.
- **Samples:** Sonus Paradisi - [https://www.sonusparadisi.cz/en/organs/discontinued-organ-models/litomysl-organ-model.html](https://www.sonusparadisi.cz/en/organs/discontinued-organ-models/litomysl-organ-model.html); the folders `000311`, `000312`, `000313`, `000314`, `000315`, `000316`, `000317` and `000318` (as they come, or in their RAR archives); perspectives default. LibreOrgan Sampler 0.9.212 or later.
- **Expects:** library root of any name, holding the trees `000311/pipe`, `000312/pipe`, `000313/pipe`, `000314/pipe`, `000315/pipe`, `000316/pipe`, `000317/pipe` and `000318/pipe`.
- **Audio layout:** every division has the routes default and noises; auxiliary (unused).
- **RAM:**
  - **2.7 GB** - 16-bit, 32 kHz, releases at half the rate, packed; *measured*
  - **27 GB** - 32-bit float, the files' own rate, full releases, no packing; *estimated*
- **Saved with:** LibreOrgan Sampler 0.9.212.
- **Author:** Jiri Zurek, 24 December 2026.

## Where to put the file

Put `Litomysl Grygar Wet.portable.json` into your LibreOrgans folder (Configuration Editor > *LibreOrgans folder*; `Documents\LibreOrgan\LibreOrgans` by default) and load it from there. The sample folders are found in your sample locations (the folders above your sample libraries, remembered by the program and listed in the Configuration Editor). One not found shows "Sample folder not found" under its division: click it and choose any folder of the samples (the tree, a folder above it, a neighbouring tree) - the program finds the tree, the other missing ones around it, and remembers the place for every configuration to come. The folders `000311`, `000312`, `000313`, `000314`, `000315`, `000316`, `000317` and `000318` must stand side by side in one folder:

```
<a sample location>\
├── 000311\
│   └── pipe\
├── 000312\
│   └── pipe\
├── 000313\
│   └── pipe\
├── 000314\
│   └── pipe\
├── 000315\
│   └── pipe\
├── 000316\
│   └── pipe\
├── 000317\
│   └── pipe\
└── 000318\
    └── pipe\
```

## Stop List

| Pedal | I | II | III | IV |
|---|---|---|---|---|
| Subbas 16' | Burdon 16' | Copula maior 8' | Contra Salic. 16' | Tr. Imperial 32' |
| Contra Viol 16' | Principal 8' | Salicional 8' | Geig. Princip. 8' | Great Cornet 8' |
| QuintBas 10 2/3' | Gemshorn 8' | Prestant 4' | Lieb. Gedckt 8' | Tr. Magna 16' |
| Salicet Bass 16' | Oktave 4' | Copula minor 4' | Principal 4' | Tromp. Real 8' |
| Oktave 8' | KonzertFloete 8' | Oktave 2' | Aeoline 8' | Tr. Chamarant 4' |
| RohrGedackt 8' | Quinte 2 2/3' | Sesquialtera 2 2/3' | Nazard 2 2/3' |  |
| SuperOktav 4' | Gamba 8' | Quinte 1 1/3' | Voix celeste 8' |  |
| Cello 8' | Oktave 2' | HolzKrummhorn 8' | Wald Floete 2' |  |
| Mixtur V 2 2/3' | TraversFloete 4' | Akuta IV 2/3' | Gemshorn 4' |  |
| Bourdonant 4' | GrossMixtur 2' |  | Scharf V 1' |  |
| Posaune 16' | EngeTrompete 8' |  | Terz 1 3/5' |  |
| Bombarde 8' | KleinMixtur 1 1/3' |  | Oboe 8' |  |
| Blower OnOff |  |  | Vox Humana 8' |  |

<!-- published by @zurekjiri (issue #379, 2026-12-24) -->
