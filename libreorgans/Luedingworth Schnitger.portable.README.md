# Luedingworth, Arp Schnitger Organ

<!-- Written by LibreOrgan Sampler. To publish it: attach the zip beside this README (it holds the configuration and this README) to the form (a free GitHub account):
     https://github.com/zurek-jiri/LibreOrgan/issues/new?template=organ_configuration.yml -->

A complete LibreOrgan Sampler configuration of Luedingworth, Arp Schnitger Organ, as recorded by Sonus Paradisi in 3 perspectives, Direct, Diffuse and Rear, each on its own audio route: 4 divisions and 39 rows in the Stop List, transmissions and
extensions included (only the rows nested in stop folders are not counted). Whoever owns
the recordings loads the whole instrument in a single step.

**Download:** [Luedingworth Schnitger.portable.zip](https://github.com/zurek-jiri/LibreOrgan/raw/main/libreorgans/luedingworth-arp-schnitger-organ/Luedingworth%20Schnitger.portable.zip) - *Load Configuration* in LibreOrgan Sampler opens the zip as it is and copies the configuration into your LibreOrgans folder; or unpack it and put the `Luedingworth Schnitger.portable.json` there yourself.

**No samples are published here.** The configuration merely names the folders it expects;
the recordings themselves are the property of their producer and are obtained from them.

## The configuration

- **Organ:** Luedingworth, Arp Schnitger Organ.
- **Samples:** Sonus Paradisi - [https://www.sonusparadisi.cz/en/organs/germany/luedingworth-organ.html](https://www.sonusparadisi.cz/en/organs/germany/luedingworth-organ.html); the folders `002302` and `002303` (as they come, or in their RAR archives); perspectives Direct (`ORTF`), Diffuse (`AB`) and Rear (`Rea`). LibreOrgan Sampler 0.9.212 or later.
- **Expects:** library root of any name, holding the trees `002302/pipes/Luedingworth1nocRP`, `002302/pipes/Luedingworth1nocRP_TR`, `002302/pipes/Luedingworth2nocHW`, `002302/pipes/Luedingworth2nocHW_TR`, `002302/pipes/Luedingworth3nocPED`, `002302/pipes/Luedingworth3nocPED_TR`, `002303/pipes/Luedingworth1-2nocBW`, `002303/pipes/Luedingworth1-2nocBW_TR`, `002303/pipes/Luedingworth1nocRP`, `002303/pipes/Luedingworth1nocRP_TR`, `002303/pipes/Luedingworth2nocHW`, `002303/pipes/Luedingworth2nocHW_TR`, `002303/pipes/Luedingworth3nocPED` and `002303/pipes/Luedingworth3nocPED_TR`.
- **Audio layout:** every division has the routes direct, diffuse and rear; auxiliary (unused).
- **RAM:**
  - **6.4 GB** - 16-bit, 32 kHz, releases at half the rate, packed; *estimated*
  - **58 GB** - 32-bit float, 48 kHz, full releases, no packing; *measured*
- **Saved with:** LibreOrgan Sampler 0.9.212.
- **Author:** Jiri Zurek, 24 December 2026.

## Where to put the file

Put `Luedingworth Schnitger.portable.json` into your LibreOrgans folder (Configuration Editor > *LibreOrgans folder*; `Documents\LibreOrgan\LibreOrgans` by default) and load it from there. The sample folders are found in your sample locations (the folders above your sample libraries, remembered by the program and listed in the Configuration Editor). One not found shows "Sample folder not found" under its division: click it and choose any folder of the samples (the tree, a folder above it, a neighbouring tree) - the program finds the tree, the other missing ones around it, and remembers the place for every configuration to come. The folders `002302` and `002303` must stand side by side in one folder:

```
<a sample location>\
├── 002302\
│   ├── pipes\Luedingworth1nocRP\
│   ├── pipes\Luedingworth1nocRP_TR\
│   ├── pipes\Luedingworth2nocHW\
│   ├── pipes\Luedingworth2nocHW_TR\
│   ├── pipes\Luedingworth3nocPED\
│   └── pipes\Luedingworth3nocPED_TR\
└── 002303\
    ├── pipes\Luedingworth1-2nocBW\
    ├── pipes\Luedingworth1-2nocBW_TR\
    ├── pipes\Luedingworth1nocRP\
    ├── pipes\Luedingworth1nocRP_TR\
    ├── pipes\Luedingworth2nocHW\
    ├── pipes\Luedingworth2nocHW_TR\
    ├── pipes\Luedingworth3nocPED\
    └── pipes\Luedingworth3nocPED_TR\
```

## Stop List

| Pedal | I | II | III |
|---|---|---|---|
| PED Gedacht 16' | RP Gedacht 8' | OW Quintaden 16' | BP Gedackt 4' |
| PED Principal 8' | RP Principal 4' | OW Principal 8' | BP Holquint 2 2/3' |
| PED Trombone 16' | RP Spilfloet 4' | OW Rohrfloet 8' | BP Octav 2' |
| PED Octav 4' | RP Octav 2' | OW Octav 4' | BP Mixtur IV 1/3' |
| PED Trommet 8' | RP Wallfloit 2' | OW Rohrfloet 4' | BP Regal 8' |
| PED Nachthorn 2' | RP Suffloit 1 1/3' | OW Octav 2' | BP Gedacht 8' |
| PED Cornet 2' | RP Sexquialter II 1 1/3' | OW Nasat 2 2/3' |  |
| PED Raueschq. III 2 2/3' | RP Mixtur IV-VI 2/3' | OW Raueschq. III 2 2/3' |  |
| PED Mixtur V-VI 1 1/3' | RP Tertian II 2/5' | OW Zimmel III 1/6' |  |
| Blower On/Off | RP Dulcian 16' | OW Mixtur VI 1 1/3' |  |
| Vogelgesang |  | OW Trommet 8' |  |
| Zimbelstern |  |  |  |

<!-- published by @zurekjiri (issue #376, 2026-12-24) -->
