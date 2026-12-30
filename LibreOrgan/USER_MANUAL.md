# LibreOrgan Sampler - User Manual

**PIPE ORGAN SAMPLER FOR CREATIVE MINDS.**
**Design your console, build your stop list, perform!**

LibreOrgan Sampler plays sampled pipe organs: every pipe is a recording, every stop a
folder of recordings. The program turns any number of such folders into an
organ with up to seven manuals and a pedal - couplers, combinations, crescendo,
swell boxes, tremulants, a wind model, reverb per microphone perspective, and
extensions and transmissions built from the stops you have.

**The program listens to the pipes.** At the load it measures the pitch of
every pipe from its sound: samples need no tuning data, a wrong figure in a
file is corrected, and a release is tuned to the attack it follows.

This manual lives inside the program: *Configuration Editor > About &
licences...*. The chapter box above the text jumps to any chapter, *Find*
searches it, *A-* / *A+* (or Ctrl + wheel) change the text size. Text can be
selected with the mouse and copied (Ctrl+C, or the right-click menu). Chapter
names shown as links jump to the chapter. **F1** over any control of any
window opens its chapter, and every right-click menu ends with *Manual: ...*;
the "?" beside every option of the Configuration Editor does the same, with
the heading at the top. Parts 1 to 7 explain the program as you use it, part
8 is the reference of every option, part 10 holds the technical details.

Contents

1. [Getting started](#1-getting-started)
2. [The main window](#2-the-main-window)
3. [Stops and their voicing](#3-stops-and-their-voicing)
4. [The Stop List](#4-the-stop-list)
5. [Divisions and audio](#5-divisions-and-audio)
6. [Playing](#6-playing)
7. [Filled pipes](#7-filled-pipes)
8. [Configuration Editor reference](#8-configuration-editor-reference)
9. [Messages, the activity log, reporting a problem, licences](#9-messages-the-activity-log-reporting-a-problem-licences)
10. [Technical details](#10-technical-details)

---

# 1. Getting started

## 1.1 What you need

- Samples: folders of WAV files, one folder per stop. Sonus Paradisi sample
  folders (wave format) work as they are, packed in their RAR archives or
  unpacked. Other samples must follow "How the sample folders must be
  organised".
- An audio interface. ASIO on Windows gives the lowest latency and the most
  polyphony; Windows Audio works too. macOS: CoreAudio. Linux: JACK (PipeWire)
  or ALSA.
- A MIDI keyboard or an organ console with MIDI out.

No organ definition file is needed: load the folders, the program proposes the
organ, you shape it and save it as a configuration. A configuration somebody
else published for the same samples saves you all of that: *Load
Configuration*, choose the file, play. LibreOrgan Sampler does not load Hauptwerk
organ definitions either: a definition beside the samples is read only for
where the sample folders are and how the stops are arranged in the divisions;
the perspectives and the relative volumes are the program's own deduction, and
the organ is built from the folders ([A Hauptwerk organ already installed](#a-hauptwerk-organ-already-installed)).

## 1.2 Installation

One executable, no installation. Download the archive of your system from the
releases page, unpack it, put the program anywhere, start it:
`LibreOrgan-windows.zip` (Windows 10/11, 64-bit), `LibreOrgan-macos.zip`
(Apple silicon, macOS 11 or newer), `LibreOrgan-macos-10.11-intel.zip`
(Intel Macs, macOS 10.11 or newer), `LibreOrgan-linux-x86_64.tar.gz`
(`tar xzf`; Ubuntu 24.04, Mint 22, Debian 13, Fedora 39 or newer),
`LibreOrgan-linux-arm64.tar.gz` (a Raspberry Pi 4 or 5 with a 64-bit OS,
Raspberry Pi OS Bookworm or newer; a test build - count on a few thousand
pipes of polyphony). The window title shows the version.

Linux: *Install menu entry and icon* at the bottom of the Configuration Editor
puts the program into the application menu with its icon. The entry follows
the executable: after moving it or downloading a new one, start that file
once from the file manager and the menu runs it from then on.

## 1.3 The first start, step by step

### Step 1: Size

Resize the window like any other. If the console is too big or too small for
your screen, move *Interface size* in the Configuration Editor.

### Step 2: Divisions

The *Divisions:* box in the upper left corner of the main window sets how
many manuals the console has; the pedal is always there.

### Step 3: MIDI

Right-click the keyboard icon in a division's header, choose *MIDI Learn...*
and press any key on the keyboard that is to play the division. Repeat for
every division. (*Settings* in the header opens the Divisions dialog, where the
device and channel can also be chosen by hand.)

### Step 4: Samples

*Stop List* in the top bar, *Load folder...*, choose the top folder of the
samples of one division - or the RAR archive(s) the set came in - and say
which division its stops go to. Repeat for every division, or load one tree
holding everything and move the stops between divisions in the table. *Apply
and reload*: the stops appear as buttons ([The loading window](#the-loading-window)).
A bought RAR set, a configuration
from GitHub or an installed Hauptwerk organ take shorter roads:
[The ways to an organ](#15-the-ways-to-an-organ).

### Step 5: Audio

*Audio routing* in the top bar (or the button of the same name in a
division's *Settings*): drag a perspective of *Organ out* onto an output of
a sound card - the pair glows where it will land, let go, and the organ plays
there (Windows: an ASIO card when you have it); a card not open yet is a
button below, drop the perspective on it. One row per perspective sends every
division the same way; the arrow before it unfolds the divisions. Give the
card 48 kHz and a buffer of 512 samples in its combos. Leave the *auxiliary*
perspective silent. Details: [Audio routing](#audio-routing); the effects of
a row (volume, equalizer, IR reverb) in [Effects](#53-effects).

### Step 6: Play

Draw the stops and play.

### Step 7: Save

*Save Configuration* writes everything - folders, stops, voicing, audio, MIDI,
combinations, couplers, crescendo - into one file in your LibreOrgans
folder. *Load the last configuration at startup* (Configuration Editor >
Console) opens it again next time.

## 1.4 Where the files are

**Your samples: anywhere you like.** Keep every folder tree of an organ on one
disk, under one folder, and never move it again: the configuration stores the
paths relative to that place, and every place you once chose is remembered.

**RAR archives: anywhere you like.** The program reads the samples straight
out of the archives you choose - in *Load folder...*, *Load Configuration* or
a merge - and remembers where they lie (`Locations.txt`, below), so the next
configuration of the same set finds them without a question. It never opens an
archive you did not choose.

**Linux: mount the sample disk permanently.** A disk the desktop mounts only
when you open it in the file manager (`/run/media/...`) is not there after a
reboot. Give it a permanent mount ("Mount at system startup" in the desktop's
Disks & Devices settings, or `/etc/fstab`) and point the locations there. If a
remembered location does lie under `/run/media` and is missing at a load or when the Organ catalog opens, the
program mounts the disk by its label itself; when folders are still missing, it
mounts every data disk that is not mounted and looks again (the loading window
says so).

**Your configurations** live in one folder: `Documents\LibreOrgan\
LibreOrgans` (chosen anew in the Configuration Editor, *LibreOrgans
folder*). Every import writes there, Load and Save start there; a file opened
from elsewhere is copied there by the load box, or loaded where it is. The
exports for publishing go into its `Publish` subfolder; recordings into
*Recordings folder* (`LibreRecordings` beside the configurations by default).

**The settings of this computer**: `C:\Users\<you>\AppData\Roaming\LibreOrgan`
on Windows, `~/Library/LibreOrgan` on macOS, `~/.config/LibreOrgan` on
Linux. In it `settings.json`, `Locations.txt` (the sample locations and the
chosen archives, one path per line, editable), `Patterns.json` (your folder
name patterns), the archive indexes, the filled pipes cache, the activity log
and the reports. The Configuration Editor shows the locations (*Sample and IR
locations*) and opens the file (*Show*).

How a configuration finds its folders on a new computer: [Where the program
looks for folders](#103-where-the-program-looks-for-folders).

## 1.5 The ways to an organ

Every one of them ends with *Save Configuration*.

### A set in RAR archives

Put all the archives of the set in one folder on your sample disk. *Load
Configuration*, choose all of them at once (Ctrl or Shift in the file dialog):
the program reads what they hold, offers the Hauptwerk organ definition (or a
configuration) found inside and loads the whole organ from the archives. The
archives are remembered. A set sold as several separate archives can be loaded
from one of them: the others with a name like it are read too, before the organ
loads, and the Messages name them.

### The organ catalog

*Organ catalog* (top bar) lists the organs published for LibreOrgan Sampler:
the organ, its divisions and stops, the RAM it takes at the least, its
perspectives, the day it was published, and whether its sample folders are
on this computer - where
they are not, the last column links to the page where they are bought or
downloaded. A click on
a column's header sorts; the filter row narrows the list by a word, by RAM or
to the organs whose samples are here. *Download and load* (or a double-click)
fetches the configuration and loads it through the load box, as *Load
Configuration* does; it is copied into your LibreOrgans folder.

The catalog holds configurations, not samples: the sample folders must be on
this computer, and *README* opens the organ's page with their producer. Where
the samples are free (the Rural Organ demo), *Download with its samples*
fetches the archive into `Documents\LibreOrgan\LibreSamples` and loads the
organ from it. The internet is asked only while this window is open. Plug-ins
of a downloaded configuration come switched off. On Linux the download needs
`curl` or `wget`.

The same zips are on GitHub (`libreorgans/INDEX.md` of the project): a zip
downloaded there is chosen in *Load Configuration* as it is. On a computer
that knows no sample location yet, "Sample folders not found" shows the way.

### A Hauptwerk organ already installed

*Load Configuration*, choose the organ definition in Hauptwerk's
`OrganDefinitions` folder (`<organ>.Organ_Hauptwerk_xml`). LibreOrgan Sampler does
not load the definition - it builds the organ from the sample folders, as
always. The definition is read for two things only: where the sample folders
are and how the stops are arranged in the divisions. From that LibreOrgan Sampler
deduces the microphone perspectives and the relative volumes of the stops, the
divisions and the pipes - its own computation, which the definition does not
hold (Hauptwerk knows no perspectives and no relative volumes, only absolute
pipe levels and "stop-ranks") - and the rest - the pipes, their pitch, footage
and tuning - comes from the folders themselves. The result is an
LibreOrgan Sampler configuration in your LibreOrgans folder, which you shape and
save like any other. Encrypted sets (`.hbw`) cannot be read. The rules:
[Hauptwerk import rules](#104-hauptwerk-import-rules).

### A set without a definition

*Stop List* > *Load folder...* with the top folder of the samples, say which
division, repeat per division, *Apply and reload*. [The Stop List](#4-the-stop-list) explains
the table, [How the sample folders must be organised](#17-how-the-sample-folders-must-be-organised) what the program makes
of the folder names.

### A second volume or perspective set of the same organ

Best: load all the volumes at once - choose every archive of the set together
in *Load Configuration*. Volume by volume: load the first, then **right-click**
*Load Configuration* > *Merge another configuration into this organ* with the
second one's definition, configuration or archives. Stops you have gain the
new perspective, new stops are added. A perspective set whose folders stand
beside yours under a new prefix joins your rows the same way, in the merge and
in *Load folder...* alike. How the program decides that two folders are the
same pipes: [The tuning gate of a perspective join](#105-the-tuning-gate-of-a-perspective-join).

### The samples moved, a new disk, a new computer

Load the configuration as it is: the trees are looked for at their old place,
then in every remembered location; a folder of the right name but with other
samples is refused. What is not found shows the notice below; one click puts
everything right and the new place is remembered.

### Sample folders not found

A division that misses a folder tree shows the orange notice "Sample folder
not found" under its header. Click it, pick the tree, and choose **any folder
of the set** - the tree itself, a folder above it, or a neighbouring tree. The
program finds the tree from there, checks that it holds the stop folders the
table expects, looks for the other missing trees around it, loads everything
found and remembers the place. The Stop List offers the same for every missing
tree (orange cells, *Load folder...*), and *Unload folder...* drops a tree you
do not own.

## 1.6 Configurations

### Saving and loading

A configuration is one file holding the whole instrument. *Save Configuration*
and *Load Configuration* are in the top bar; Load also takes a published
`.zip`, RAR archives, or a Hauptwerk definition (not loaded as such: read for
the folder paths and the stop arrangement only, the organ is built from the
folders). Any of these files dropped on the program's icon (or opened with
the program), or onto the console itself, is loaded the same way. With an
organ loaded, the load box also asks whether the file replaces it or is
merged into it. A configuration with unsaved changes asks at quit or at the next
load: *Save*, *Don't Save* or *Cancel*. Before the samples load, a box asks
how they are to be held in RAM (storage, packing, rate -
[Sample storage in RAM](#sample-storage-in-ram)) and, for an organ with
several perspectives, which of them to load (all ticked at first; an unticked
one costs no memory and no loading time - [4.3 Perspectives](#43-perspectives));
the choice is saved with the configuration. For an organ this computer has loaded before, the box also
says how much memory the choice takes and how much can be used.

### The loading window

Three lines: what is being read, what the program does right now (the stop
being decoded, the tuning analysis, the pipe fills), and the reading speed
("Reading from the disk at N MB/s" - a big organ loads as fast as the disk
delivers, about 500 MB/s from a SATA SSD, several times that from NVMe).
Then *Compiling the Stop List* with its steps. *Cancel* stops the loading at
the next stop; the instrument is built from what was loaded. Only after the
window closes are the copies of the filled pipes built in the background (a
dark track under a stop button, filling orange); the organ plays at once.

### Portable configuration (to share with others)

Tick **Portable configuration (to share with others)** in the Save box. The
export holds the organ alone - folders, Stop List, voicing, IR reverbs,
couplers, combinations, crescendo, temperaments - and nothing of your computer
(no MIDI or audio devices; every route plays through the default device on the
other computer). It never touches your ordinary configuration: it writes one
file, `<name>.portable.zip` (the configuration and its README inside - the
file to upload; *Load Configuration* opens it too), into the `Publish`
subfolder. The save asks once for the organ, the samples' producer, the link
and your name; the README is written by the program.

Then *Publish on GitHub*: the form opens in your browser with the title and the
organ filled in, the `Publish` folder beside it - drag the zip into the form
and submit. A robot checks it and proposes it; after the merge the organ is a
line of `libreorgans/INDEX.md`. A new version replaces the old one.

### Merging another configuration into the loaded organ

Right-click *Load Configuration* > *Merge another configuration into this
organ* (or choose *Merge it into the loaded organ* in the load box of an
ordinary load). The loaded organ stays in the memory as it is; the load box's
choices of the sample storage are for the added organ alone - each organ may
have its own bit depth, rate and packing. The added stops become further rows under the rows of their division
(drag them where they belong), their folder trees join yours, their voicing
comes along. When the program finds that an added folder is a further
perspective of a stop you have, it joins that stop's row as the new
perspective instead of adding a row. A stop whose folder is already loaded is
shared, not added - its transmissions pass to the stop you have; a stop whose
folders you play in another division wins over those rows, which become
transmissions of it; two stops of one name get "(2)". Two organs rarely stand at
one pitch, so the merge switches *Equal at 440 Hz* on. The merged organ is
loaded, not saved: *Save Configuration* keeps it.

### GLOBAL RESET

*GLOBAL RESET* (top bar), with nothing ticked, leaves the organ loaded and
puts its controls back: stops, couplers and tremulants off, the sliders, the
voicing, the effects and the noises at their defaults, the combinations and
the crescendo emptied. *Unload everything* empties the instrument - the organ
and its samples, audio routing, transmissions, couplers and stop grids. The
other boxes each reset what they name and nothing else: the audio outputs, the
MIDI learn (the keyboards of the divisions and everything learned on the
console), the whole MIDI hardware (every device, card, keyboard and display;
*Undo* in its window brings it back), the transmissions, the pattern lists, the
couplers shown, the stop grids. The MIDI learn, the MIDI hardware and the
pattern lists belong to the computer, not to an organ: they go only when their
own boxes are ticked. The Messages tab keeps the reset's summary.

## 1.7 How the sample folders must be organised

### Folders and files

A top folder holds one folder per stop; a stop folder holds the WAV files of
its pipes and the folders of its releases. A set with several microphone
perspectives has the stop folders several times, each with its perspective's
prefix:

```
POS Organ Samples                <- the top folder: "Load folder..." in the Stop List
├── Principal8                   <- one folder per stop
│   ├── 036-C.wav                <- one WAV per pipe, named after its MIDI key
│   ├── ...
│   └── rel                      <- the releases, named like the attacks
├── dir-Trompete 8               <- the "Direct" perspective of Trompete 8
├── dif-Trompete 8               <- the "Diffuse" perspective of the same stop
├── rear-Trompete 8              <- the "Rear" perspective
└── Mixtura
    └── Chiff                    <- a one-shot stop, nested: allowed
```

- Any folder holding WAV files is a stop, however deep it is nested. A folder
  whose name starts with "rel" holds the releases of its parent. The stop's
  name comes from the folder's name: a footage at its end ("Nasat 3" = 2 2/3',
  also glued to the word: "Quinta3", "Quint113") is shown with its foot mark;
  a name without footage is fine, the pitch is read from the samples.
- A file name begins with the MIDI key number, optionally with the note
  (036.wav, 036-C.wav, 059-B3.wav). Several files with the same number are
  round-robin variants; a two- or three-digit suffix after an underscore
  (`060-C4_070.wav`) is a velocity layer ([Velocity layers](#35-velocity-layers)).
- Mono and stereo files are both fine. Loop points and the recorded pitch come
  from the WAV's smpl chunk ([The smpl chunk and the file names](#101-the-smpl-chunk-and-the-file-names)); a file
  without it is no obstacle: the program measures its pitch from the sound.
- Missing pipes and missing loops are no obstacle: gaps are filled from the
  neighbouring pipes ([What a filled pipe is](#71-what-a-filled-pipe-is)), a file without loops plays to
  its end and loops as a whole.
- A stop recorded as a left and a right half (`quintaton16L` and
  `quintaton16R`, or `quintaton16` and `quintaton16L` with one channel
  silent in each) becomes a stop folder with the two halves as its ranks. A
  half loaded alone is known by its silent channel and the other half beside
  it on the disk; a half loaded elsewhere moves under the stop folder its
  other half makes, and the division it left is offered a transmission of
  the joined stop.

### Releases

The folder `rel` inside the stop folder, files named like the attacks. Several
folders for different note lengths are honoured: `rel500` (or `rel_0500`) for
keys held up to 500 ms, `rel1500` up to 1.5 s, plain `rel` for the rest. A
stop without releases plays too: the sound fades out when the key goes up.

### Microphone perspectives

Folders of the same stops under several prefixes (`dir-`, `dif-`, `rear-`) are
recognised as perspectives, each with its own audio route. The prefixes are
listed in *Perspective prefixes* (Configuration Editor > Folder name patterns;
also *Perspective Patterns...* in the top bar), one line per perspective: the
name first, then every prefix of that perspective, separated by semicolons.
New prefixes found in a set are added by themselves; a perspective added or
renamed in the Stop List gets its line at once.

### One-shot stops and folders to skip

Folders matching *One-shot stops (folder contains)* ("Chiff", "Chimes",
"Tubular", "Celesta", "Harp", "Glockenspiel") play once from start to end
whenever the key is released - chiffs, percussion, bells. Folders matching
*Ignored folders (folder contains)* ("output", "Traktur", "mustr") are not loaded
as stops; a folder named after its sibling with "tr"/"trem" appended is a
[recorded tremulant](#recorded-tremulants) of that stop - no pattern is needed for it. A pattern without a star matches anywhere in the name, "\*x"
the end of it, "x\*" its start.

### Sample archives (RAR)

Nothing needs unpacking. *Load folder...*, *Load Configuration* and *Merge*
take `.rar` files (a multi-volume set by its first part, several archives at
once with Ctrl or Shift) and read the samples out of them; a folder that is
also on the disk wins over the archive. The first load of an archive reads its
index (seconds on an SSD, minutes for a big set on a hard disk); the index is
kept. A stored (uncompressed) archive reads as fast as plain files, a
compressed one at the speed of the decompression. Only the archives you chose
are ever read, and every one of them is remembered. *Unpack the archives into
a folder first* in the Load folder window unpacks them instead (keep the
folder tree as the archive has it).

---

# 2. The main window

From top to bottom: the top bar of buttons, the combination row, the global
sound sliders with the polyphony display, and the workspace - one column per
division with its header and its stop grid. A button *Messages: N new* appears in
the top bar when the program has something to say ([Messages](#91-messages)).

## 2.1 Top bar buttons

Every button can be hidden (Configuration Editor > Console > [Top bar](#top-bar)) and
fired from a MIDI control (right-click it, *Learn MIDI On trigger*; a learned
button fires even when hidden). The order is yours: hold a button down for
two seconds - or right-click a button or the bar's free space and choose
*Arrange the top bar* - then drag the buttons to their places and click
anywhere else to finish; *Top bar: back to the built-in order* undoes it.

- **PANIC** silences every sounding pipe.
- **Record** records the stereo mix to a WAV file; click again to stop
  ([Recording](#65-recording)).
- **Stop List** - the table of the whole organ ([The Stop List](#4-the-stop-list)).
- **Guided tour** (on a teaching organ such as the Rural Organ demo) walks
  through the console in ten steps with an arrow to every element.
- **Couplers...** ([Couplers](#61-couplers)), **Temperaments** ([Temperaments](#63-temperaments)).
- **Hide all voicing** folds every open voicing row.
- **Perspective Patterns..., Ignored Patterns..., One-shot Patterns...** -
  the folder name lists ([Folder name patterns](#85-folder-name-patterns-one-per-line)).
- **Stop-Merging** renders the engaged stops into one new stop
  ([Stop-Merging](#36-stop-merging)).
- **Load Voicing / Save Voicing** (hidden by default) - the voicing as a
  file: everything an unfolded voicing row sets, for every stop, transmission
  and extension. Loading sets the voicing of what is there; it never adds,
  removes or moves a transmission.
- **Organ catalog** - the published organs, downloaded and loaded from the
  program ([The organ catalog](#the-organ-catalog)).
- **MIDI hardware** - a console's keyboards, switches with LEDs, pedals and
  displays, and the MIDI monitor ([MIDI hardware](#67-midi-hardware)).
- **Load Configuration / Save Configuration** - the instrument as a file; a
  right-click on Load offers the merge.
- **Shut down PC** (hidden by default) saves everything, quits and shuts the
  computer down without a question - for a console without a screen (a MIDI
  piston). An instrument without a file is kept as "Shutdown rescue
  configuration.json" beside the settings.
- **GLOBAL RESET** ([GLOBAL RESET](#global-reset)), **Configuration Editor**
  ([Configuration Editor reference](#8-configuration-editor-reference)).

## 2.2 The combination row

The pistons (their number: the *Pistons* box in the row), *Set*, the stepping
buttons *<<* / *>>*, the bank buttons (held down they scroll) with the black
bank display between them - its first line names the combinations file in
use ("default" = the combinations saved in the configuration), its second
the bank, its third the bank's note (long texts are cut with "...", the
tooltip holds them whole); click the display and two boxes open in it: the
bank number on the left, a note on the right (the piece it serves, where it
starts), Enter sets both; the small *v* in its corner lists the annotated
banks -, the display of the combination in use,
*Tutti* (every stop on), *X* (every stop off), *HR* (back to the hand
registration), *Save* / *Load* for
combination files (their own folder, `Documents\LibreOrgan\LibreCombinations`;
the file last used with an organ is read again when the organ loads), and
the crescendo.

- Click a piston to recall its combination; with *Set* on, a click stores
  what is on now in the piston, and *<<* / *>>* store it in the previous /
  next piston and go there.
- A piston that holds a combination is a darker grey (a taught crescendo
  step the same). The piston in use is orange; other pistons holding the
  same combination are a lighter dark grey.
- *<<*, *>>*, the bank buttons and every piston are MIDI-learnable
  (right-click). Combinations are part of the configuration.

### HR - back to the hand registration

When a combination (general or divisional) or the crescendo takes over, the
program keeps what you had set by hand. *HR* switches exactly that on again
and everything else off. What is kept is the registration as it stood before
the first combination since your hand last changed a stop; change stops by
hand after a recall and the next recall keeps that state instead. The
blower is left alone. MIDI-learnable (right-click);
[Show the HR button](#show-the-hr-button) hides it.

### Divisional combinations

A division can have its own combination buttons, 1 to 10, in a row under the
couplers of its heading. A divisional combination holds what is on **in that
division alone** - its stops, the transmissions that sound in it, its
tremulant and, if you say so, the couplers played from its keyboard - and a
recall leaves every other division as it is.

- **Store:** light the *Set* of the combination row and press the button -
  there is no second Set. **Recall:** press it with *Set* off.
- The buttons **follow the bank**, like the general pistons. A button that
  holds something is darker; it is orange while exactly its registration is
  on in the division.
- **How many** (Off = none) and whether they hold the **couplers**: a right
  click on the division's name or on one of the buttons, the Divisions
  dialog, or the division's section of the Configuration Editor - one
  setting, three places. Switched off, the buttons go; what they hold stays.
- **Size:** as large as the coupler buttons, or small - the same menu, or
  [Divisional combination buttons](#divisional-combination-buttons).
- A right click on a button also learns its MIDI message and clears it.
  They are saved with the general combinations (configuration and
  combination files).

### How a combination works

- **A combination is the list of what is on** - stops, transmissions,
  extensions, the buttons of noises, couplers, tremulants. It lists nothing
  that is off.
- **A recall switches on what the combination lists and everything else
  off** - also a stop that was loaded into the organ after the combination
  was stored. Only the difference is switched: what stays on sounds on.
- **The piston is orange** while exactly the listed things are on.
- **Never part of a combination:** the blower, and a recording with a
  tremulant (it goes with its stop's button).
- **An empty combination** - never stored, stored with nothing on, or none of
  its stops is in the organ - does what
  [An empty piston switches everything off](#an-empty-piston-switches-everything-off) says.
- **Stops that are not in the organ now** (a perspective or a package not
  loaded, a folder taken away, a combinations file of another organ) wait in
  the combination and play again when they are back; the piston's tooltip
  names them. Storing the piston anew drops them.
- **A stop is found** by its division and its name. A stop dragged to another
  division or renamed takes its combinations along; one that stands only once
  in the organ is found by its name alone.
- **What a combination holds** is your choice in the Configuration Editor
  (Console > Combinations): the [noise buttons](#combinations-hold-the-noise-buttons),
  the [couplers](#combinations-hold-the-couplers) and the
  [tremulants](#combinations-hold-the-tremulants) (on by default); the
  [voicing](#combinations-hold-the-voicing-of-the-stops), the
  [top row's sliders](#combinations-hold-the-top-rows-sliders), the
  [swell positions](#combinations-hold-the-swell-positions), the
  [tremulants' rate and depth](#combinations-hold-the-tremulants-rate-and-depth)
  and the [temperament](#combinations-hold-the-temperament) (off by
  default). A group that is switched off is neither stored nor changed, and
  a combination changes a group only when it was stored with it.

## 2.3 The crescendo

A row of segments, one per step (40 by default). Drag it or move a learned
MIDI controller (right-click: *Learn MIDI continuous controller*). *Cresc.*
switches it on; switching it off brings back the registration set by hand.
*Crescendo settings...* (right-click the display) teaches the steps: *Set*
on, engage the stops, click the step; the dialog also sets the number of
steps, whether the crescendo may switch hand-registered stops off, and saves
or loads the steps as a file. Moving between steps switches only the
difference: a chord held through the crescendo never restarts.

## 2.4 Global sound sliders and the polyphony display

The sliders of *Configuration Editor > Global sound* can each be shown on the
main panel (the checkbox beside them in the editor); all are MIDI-learnable.

**Every slider of the program is one bar**: its name and its value are
written in it, the fill runs from the default to the value and the bright
line marks the value. Drag left or right (the value moves from where it
is - a click alone changes nothing), turn the wheel, **double-click** for
the default (in anything that scrolls - the Configuration Editor, a scrolled
dialog, the stops with their open voicings - the wheel **scrolls**; a slider
takes it once you moved the mouse onto it and the page has stood for a
moment, and shows that with a thin orange frame; a slider the page carried
under a resting mouse stays deaf), **click once** to type the value (Enter takes it, Esc leaves
it), right-click for MIDI learn. The top row keeps one line as long as the
names fit (they shrink first); short of room, all its sliders show the name
above the value. The per-key sliders of a voicing row are the same bars
upright, their value under them.


The polyphony display begins with the **audio meter**: a vertical bargraph of
the highest sample that goes to a sound card - the sum of all routes playing
into the same output - measured before the limiter (green to -12 dB, orange
to -3 dB, red while the limiter works), and
the *CLIP* dot above it, which stays lit after a clip until you click it. The
limiter (on every route and on the sum of the routes of a card's output)
softens everything above -0.2 dBFS, so the card never gets more than 0 dBFS - when the dot lights, lower the
master or the division volumes. Then the voices sounding now (*NOW*), the most at once
over the last seconds (*PEAK*), the *DSP* load (the time the busiest audio
thread needed for its last block, as a share of the block; above 100 % the
sound breaks - [Getting the most polyphony](#57-getting-the-most-polyphony)), the memory the program holds
(*RAM GB*; orange when the computer is nearly full) and the polyphony *LIMIT*
(editable; the measurement writes its verdict there - a measured or typed
limit is that organ's own on this computer; an organ never measured starts
at the highest limit an organ has here). The DSP cell shows
"!N" in orange when the program found N clicks in its own output
([The discontinuity detector](#1010-the-discontinuity-detector)) and "no
audio" when a device is open but silent. Every cell has a tooltip.

A load stops by itself when the memory runs short; the stops left out are
named in a message and stay in the pool of the Stop List
([Memory and the loading stop](#106-memory-and-the-loading-stop)).

## 2.5 Division headers

Each column starts with a header: the keyboard icon (red while a key is
pressed; right-click: *MIDI Learn...*, *Clear learned keyboard MIDI*), the
division's name (double-click it to give the division an **alias** shown
beside its numeral, "I. Hauptwerk"; the Divisions dialog has the same field;
it travels with the organ), the swell bar (drag it; right-click to learn the swell pedal
or open *Swell settings...*), the *Tremulant* button (registration, like a
stop; right-click: *Tremulant settings...*) and *Settings*, which opens the
Divisions dialog. A right-click on the division's name lists the swell,
tremulant and wind settings of the division, its
[divisional combinations](#divisional-combinations) and moves the division to the
other program window; a right-click on the coupler rows below opens the
[couplers' own menu](#61-couplers). Drag the dividers between the
columns to share out the width. The mouse wheel scrolls the workspace, over
an open voicing row too; a slider takes the wheel once the mouse moved onto
it and the workspace stands (its thin orange frame says so).

## 2.6 Two program windows, screens, small screens

The first start opens the main window nearly as large as the screen, with a
margin at every edge and the taskbar free; from then on the window comes back
where you left it. *Console > Program windows* opens a second window; *Shown
in window* in a division's section, or *Move this division to window 2* in
the right-click menu of its header, moves the division there. *Interface
size* is the program's own scale over the system's display scale, estimated
at the first start for Full HD, 4K and Retina screens alike. Every dialog
scrolls when the window is smaller than its content.

---

# 3. Stops and their voicing

## 3.1 Stop buttons

A stop is a button on its division's grid: click to engage (orange), click
again to disengage. The small corner button ("+") opens its **voicing row**,
"-" folds it.

A button carrying a Roman numeral in brackets ("Cornet [III]") is a **stop
folder**: a stop with other stops indented under it; its button switches
them all. Open its voicing and the children appear under it, each with its
own button and voicing row (a child can be switched alone to hear it by
itself). The numeral can be hidden per stop (*Rank count*).

A caption ending in "(Ext.)" or "(Trsm.)" is a **transmission**: the pipes
of another stop played here, possibly transposed - "(Ext.)" in the stop's own
division (a 16' or 4' extension of an 8' stop), "(Trsm.)" in another one.
[Transmissions and extensions](#34-transmissions-and-extensions).

## 3.2 Arranging the grid

Press a stop button for two seconds, release - or right-click the empty
workspace and choose *Enter arrange mode*: every stop and transmission can
be dragged to another cell or into another division. A click on empty
workspace ends the mode. The same menu's *Stop order* lays the division out
by the kind of stop - the flues from the lowest to the highest, then the
mixtures and the cornet, then the reeds, from the bottom row upwards (AGO)
or from the top row downwards (BDO); the principal chorus, its mixtures and
the chorus reeds stand at the left (a flute where a footage has no
principal), the rest at the right. The kinds are
read from the stops' names: a stop put wrong is dragged where it belongs.
*Upside down* reverses the rows; *As it was before the ordering* takes an
ordering back.

- Dragging a stop into another division moves it there with its voicing and
  transmissions. A name is unique within a division: a stop whose name the
  other division has already becomes "Principal 8 (2)" there, its cell and
  its transmissions' cells go with it.
- Dragging with the **right mouse button**, or with **Shift** held, makes a
  **copy**: a new transmission where the copy lands (in the stop's own
  division: an extension).
- The red x in a button's corner removes the stop (its transmissions go with
  it, a warning lists them) or the transmission. A stop folder with children
  is not removed; take them out first.
- **Making a stop folder:** let the dragged item rest over another stop's
  button until a dim orange bar appears under that button, then pull it a
  little *down* onto the bar - it lights up, and the drop indents the item
  under that stop. Pull back up and the drop is an ordinary move again; a
  quick drop never indents. A copy (right button or Shift) dropped on the lit
  bar becomes an extension or transmission inside the folder. **Taking a stop
  out:** open the folder's voicing and drag the child from there onto a cell
  of the grid.
- **What sounds in a stop folder:** the folder's button switches the folder,
  never the rows under it. Each row has its own button (open the folder's
  voicing): with the folder on, only the rows that are on sound. A row
  switched off stays in the memory. The rows' switches belong to the organ:
  Tutti, the general cancel, the crescendo and the combinations switch the
  folder alone (a combination brings the rows back too when
  [Combinations hold the voicing of the stops](#combinations-hold-the-voicing-of-the-stops)
  is on).
- A **free cell** (dashed) offers on a click: a new empty stop folder, a new
  stop from the ready-made stops of the loaded folders that no division uses
  yet, and the division's pooled stops and transmissions.

The same can be done in the table of the
Stop List ([The table](#42-the-table)).

## 3.3 The voicing row

Open it with the corner button. Beside the button: transposition, alias,
switches and perspectives; under it the pitch information on a line of its
own, then the sliders and the velocity layers; under them the folding rows
of per-key sliders. The voicing is never wider than it must be: with a
per-key row unfolded it is as wide as that row's keys, with all of them
folded it is narrow - the controls above wrap onto as many lines as that
width needs.

### Transposition

The stop's transposition against its sample files on their own numbers (the
file "036" on key 36): every semitone from -24 to +24, each as a pure
interval with the footage it gives - "0 -> 8' (as the original)", "-12 ->
16'", "+7 -> 5 1/3'", "+3 -> 6 2/3'" (octaves bold). The button's footage
follows it, and so do the stop's transmissions. A change reloads the stop's
samples at once. The program sets it by itself where it can: from a
Hauptwerk definition, or from the samples' pitch against the footage in the
folder's name ("quintaton 16" whose files sound 8' on their numbers gets
-12). A whole organ standing a semitone off is a tuning, not a transposition,
and stays at 0. The same setting is the Stop List column "Transp."; clearing
that cell lets the program find it again.

### Alias

The caption of the button. *Automatic* shows the folder name; type any text
to show that instead (an alias without a footage gets the stop's footage
appended; a footage typed into the alias is kept as typed, on a transmission
too). The alias is only a caption: saved states, combinations and MIDI
bindings use the stop's real name.

### Footage

On (default): the button shows a footage - the one typed into the alias,
else the one measured from the pipes. Off: the name alone, on this stop's
button and on its transmissions (bells, a carillon, effects).

### One-shot

The stop plays each sample once from start to end whenever the key is
released (chimes, harp, celesta); nothing is cut or faded by the key going
up. The switch starts as the *One-shot stops* patterns say and overrides
them for this stop once touched.

### Release crossfade

The sustain-release crossfade of this stop as a multiple of the global
[Sustain fade-out on key release](#sustain-fade-out-on-key-release) and
[Release sample fade-in](#release-sample-fade-in) (x0.5 to x10, default x1). Bells,
chimes and other ringing stops want x5 to x10; a Hauptwerk definition's own
crossfade lengths set it at the import where they exceed the organ's usual.

### Rank count

On stop folders: whether the button carries the Roman numeral of the ranks
that sound with it.

### Perspective boxes

One on/off box per microphone perspective of the stop (their volumes are the
routes' volumes in the [Effects](#53-effects) of the Audio routing).

### Velocity layer boxes

A tick box per layer and one for the plain files: [Velocity layers](#35-velocity-layers).
In a compound stop "_070" may be the original recording beside a fine-tuned
one: [Fine-tuned mixtures](#fine-tuned-mixtures).

### Stop volume

-24 to +12 dB, the level of the whole stop.

### Attack Gain and Attack Time

The start of every note raised or lowered by Attack Gain (-6 to +6 dB) for
the first half of Attack Time (0-500 ms, default 150), fading back over the
second half: more chiff or a softer speaking, the held tone untouched. How
much later or sooner each pipe speaks is the row [Attack per key](#attack-per-key).

### Random pitch error

0-40 cents (default 4): every pipe gets its own small random detune at every
note, as real pipes never speak twice alike. The division's *Random tuning
error of pipes* must be on.

### Undulation (beats/s at a1)

For celestes: the stop beats this many times per second against an in-tune
rank at a1 (negative = flat). A rank recorded sharp or flat throughout is
recognised as a celeste when the detune shrinks towards the treble or the
stop's name says celeste (Unda Maris, Voix céleste, Vox angelica, Schwebung
...), and starts with its recorded undulation; the tuning log says why a
rank was not taken for one. The slider
reads "needs 440 Hz" until the organ is retuned to a1 = 440 Hz
([Temperaments](#63-temperaments)); its tooltip tells the cents at the
bottom and the top of the compass.

### Formants (filled pipes)

0-100 % (default 30): how far the body of the sound follows the pitch shift
of the pipes this stop borrows from neighbours - [Filled pipes](#7-filled-pipes).

### Orig. Pitch / temperament

Information: the recorded pitch (a1 = ... Hz), the footage read from the
samples (the sounding footage of a mixture or mutation in brackets, and the
breaks) and the temperament the recording was found to be in. How the
footage is measured: [How the footage of a stop is measured](#102-how-the-footage-of-a-stop-is-measured).

### Volume per key and Treble per key

Two folding rows of per-key sliders (-9 to +9 dB; the treble is a high shelf
above *Treble per key: shelf start frequency*). Under every note name a tick
box switches the pipe on or off: an unticked pipe is silent and is never
filled from a neighbour - a cornet keeps its compass; press a box and drag
over its neighbours to switch them all at once. *Reset to 0 dB* beside
each header; dragging with the right mouse button paints one value across a
row. The **All** slider before the first key (darker blue; in the *Attack per
key* row too) moves every slider of its row by the same amount on top of what
each one has, and springs back to 0 when released - the keys keep their
values. A slider turns **orange** while its key sounds (the keys the couplers play too, in
the division where they sound); a **green line** marks a filled
pipe (hover it for its source), an **orange note name** a sample without
loop points, a **grey slider** no pipe at all.

### Attack per key

A third folding row of the stop's own voicing: how much later (positive) or
how much sooner (negative, -300 to +300 ms) each pipe speaks after the key. A
delay adds to the global [Attack minimum delay](#attack-minimum-delay); a cut
starts the sample that far into its attack with a fade-in
([Attack cut fade-in](#attack-cut-fade-in), 20 ms by default), so a lazy
pipe speaks promptly. *Randomize* (on by default): 30 to 100 % of the value at
every stroke, and a tone repeated within the delay comes sooner, as the global
delay does; off = the value exactly. *Reset to 0 ms* beside the header; the
right mouse button paints a value across the row. A transmission has the row
too: its value is **added** to what the parent stop has for the pipe the key
sounds, so a lazy pipe stays corrected there and the row only trims it for
that transmission. The tick box under a key's name is its **chiff**: ticked,
the cut beginning still sounds beside the cut attack
([Attack cut: the cut beginning still sounds](#attack-cut-the-cut-beginning-still-sounds));
unticked, that key plays its cut attack alone. The box can be clicked only
for a key whose attack is cut.

## 3.4 Transmissions and extensions

A transmission is an extra button that plays the pipes of another stop, on
any division (its own included). Made in the Stop List (the *Transmissions*
cell) or on the grid (a right-button or Shift drag in arrange mode). Its
voicing row has its own **Transposition** (-24 to +24, a pure interval each:
-12 makes a 16' extension of an 8' stop, +12 a 4' one; the caption follows),
*Taken from* (the source), *Volume vs. parent stop* (-10 to +10 dB), its own
per-key sliders and pipe boxes, and *Formants* for the pipes only it asks for.
The shifted pipe is retuned so that the new footage is a pure interval of the
played key; the temperament follows the played key.

A pipe sounds once however many keys hold it (the stop, a transmission, a
coupler): the loudest route sets its volume, and it keeps the tuning of the
key that started it until it stops. Keys beyond the rank's compass (the
bottom octave of a 16' extension) play **filled pipes**: [Filled pipes](#7-filled-pipes).

## 3.5 Velocity layers

An organ key never plays softer when struck gently. A stop **with velocity
layers** plays the layer the velocity falls into - a gentle stroke selects
the recording of a gentle stroke. A stop **without layers** softens the
attack of a gentle stroke in volume and colour over its first tens of
milliseconds (the *Key velocity* settings of [Advanced global audio](#83-advanced-global-audio)), the
held tone untouched. *Ignore MIDI velocity (organ keys)* in the division's
settings - on by default - sends every key at full velocity.

A file is a layer when its name ends in "_NNN" (`060-C4_070.wav` plays up to
velocity 70; above it the plain file or the next layer). The voicing row shows
a tick box per layer and one for the plain files ("_128"). An unticked layer
sends its velocities to the next layer up or the plain files; with nothing
ticked the plain files play (*Velocity layers: an unticked _128 never plays*
makes such a key silent instead). A layer need not be a softer stroke: see
[Fine-tuned mixtures](#fine-tuned-mixtures). The keyboard drawing of the
Divisions dialog shows the velocity of the last key.

### Fine-tuned mixtures

Some sample sets carry their compound stops (mixtures, a Sesquialtera, a
Siebenquart) twice: the original recording as the layer "_070" and a
resynthesised version, its ranks tuned pure, as the plain files. A velocity
layer was the only place Hauptwerk offered for a second version of a pipe, so
the files are built that way and the program carries it on. With *Ignore MIDI
velocity* on (the default) the fine-tuned version plays; untick "_070" in the
voicing row and it plays at every velocity. The releases are the original
recordings: the program tunes them to the attack that sounded
([Release tuned to its attack by](#release-tuned-to-its-attack-by)).

## 3.6 Stop-Merging

*Stop-Merging* (top bar, hidden by default) renders the engaged stops and
transmissions, with their whole voicing, into one new stop per perspective: a
folder named after the stops (`StopMerged_Principal_8_Octava_4`) inside the
loaded folder tree, with proper WAV files, loop points and release folders. A
transmission merged alone turns a pitch-shifted extension into files.

---

# 4. The Stop List

*Stop List* in the top bar opens the **Stop List dialog**: one table for the
whole organ, one row per stop with its division, name, alias, transposition
and transmissions, and one column per perspective holding the sample folder
that plays that perspective of the stop. Everything the grid does with stops
can be done here as well, and this is where the organ is built from folders.

## 4.1 Folder trees and the pool

- **Load folder...** loads a folder tree (the samples of an organ, or part of
  them) or the RAR archive(s) they came in, and asks which division its stops
  go to. A tree is loaded once and its folders can serve any division. A tree
  loaded into an organ that has rows already is first tried as a further
  perspective of the loaded stops: folders named like the rows' folders under
  a new prefix, with the same tuning, join their rows as the new perspective
  ([The tuning gate of a perspective join](#105-the-tuning-gate-of-a-perspective-join)); the rest become new rows.
  Folders the organ plays already are left out (the Messages name them); when
  stops of other divisions play them, the program offers transmissions of those
  stops into the division instead (the ranks of one stop folder under a stop
  folder of that name).
  When a tree of the organ is missing on this computer, the menu lists it as
  **NOT FOUND on this computer: replace "..." with a folder on this
  computer...** ([Sample folders not found](#sample-folders-not-found)).
  A folder holding the sample files themselves is loaded as a tree of that
  one stop. Folders or archives dragged from the file manager onto a
  division's column on the console are loaded there the same way (a folder
  without sample folders is refused with a message).
- **Unload folder...** removes one tree from the whole organ; the rows that
  had folders of that tree only go with it, a row with a folder of another
  tree stays. A tree not on this computer is marked NOT FOUND here, so a
  package you do not own can be dropped. **Unload all folder trees** empties
  the organ.
- The table starts out as the automatic rules built the divisions from the
  folder names and the perspective prefixes, and can be corrected wherever
  the rules could not pair the folders.
- The info line at the bottom counts the folders found, used, free and
  missing.

## 4.2 The table

- **Order:** the rows open in the order of the grid (row by row, left to
  right). Drag a stop name up or down to change it; *Apply* asks whether the
  grid should follow.
- **Division:** drag a row into another division's block, or choose it in
  the row's combo box. The stop moves with its folders.
- **Stop folders:** drag a name a little to the **right** and the row is
  indented under the row above: it becomes that stop's child and sounds with
  it while its own button is on - that is a stop folder ("Cornet [III]"). Drag it **left** to take it
  out again. A tree shows the levels. Dragged right once more the row goes to
  the second level: the [recorded tremulant](#recorded-tremulants) of the row
  above it. (On the grid: [Arranging the grid](#32-arranging-the-grid).)
- **Folder cells:** click a cell to choose one of the free folders of all
  loaded trees (a folder serves one cell only); the x beside a cell frees its
  folder; a cell dragged onto another takes or swaps. The path shows in a
  tip; an orange cell is a folder not on this computer.
- **Transmissions:** the cell shows where the stop's transmissions go; click
  it to add one into any division or to remove one. They act at once, no
  Apply needed. *Show Trsm.* lists every transmission as a grey row of the
  division it plays in.
- **Add stop...** adds an empty stop folder or one of the ready-made stops no
  division uses yet. The x at a row's start removes the stop (its folders
  become free). **Remove empty stops** removes every row without folders and
  children. **Stop Order** orders every division: by the kind of stop (AGO
  or BDO, on the grid at once - see
  [3.2 Arranging the grid](#32-arranging-the-grid)), or upside down (the
  table's rows reversed, a stop folder keeps its children; *Apply and
  reload* asks whether the grid follows).
- **Aliases from folders** gives every stop without an alias the bare name of
  its sample folder (no parents, no perspective prefix, a capital, the
  footage with its foot mark).
- **Name** is the stop's identity (voicing, combinations, MIDI); derived from
  the folders, a typed name is kept until cleared. **Alias** is only what is
  shown. **Transp.**: [Transposition](#transposition) - empty means found by the program.
- **Swap divisions...** exchanges two divisions whole - stops, alias,
  couplers (II/I becomes I/II), tremulant, swell, wind, volume, audio routes,
  combinations and crescendo; only the keyboard (MIDI, compass) stays with
  the numeral. **Reset division...** forgets one division's table.

## 4.3 Perspectives

Every perspective is a column of the table and an audio route of every
division. **Add perspective...** adds a column (a known name or a new one)
and writes its line into *Perspective prefixes*; the x of the switch after
the name in the column header removes the column. **To rename a perspective, double-click
its name in the column header** and type the new one: the column, the
patterns line, the routes and the saved voicing follow after *Apply and
reload*. "default" is the route of folders without a perspective prefix.

**The order of the perspectives** - the columns here, the boxes of every
voicing row, the rows of Audio routing - is the order of the
lines in *Perspective prefixes*, the auxiliary route always last. An organ
read from a definition gets its lines in the usual order - Dry, Semi-Dry,
Front, default, Direct, Diffuse, Distant, any other by the alphabet, Rear -
and a perspective without a line ("default") stands at its place in that
order. **Drag a column header
left or right** to change it: the lines take the new order, saved with the
configuration, and the voicing boxes and the routing rows follow at once;
nothing is reloaded.

**Loaded, unloaded, taken out.** Beside every folder and beside every
perspective's name stands a switch with three places: **left** = loaded,
**middle** (the dash) = the folder stays in the table but is not loaded
(dimmed; it leaves the memory), **right** (x) = taken out of the row (the
column: removed). A perspective's switch stands between left and middle when
only some of its folders are loaded; switched off and on again, such a
column first comes back as it was when the dialog opened (a second click on
the left loads all of it). Dimmed always
means *not in the memory* - also a folder a cancelled load did not reach.
*Apply and reload* frees and reads what changed; the rest of the organ
stays in the memory. A perspective of which nothing is loaded has no row in
Audio routing. The load box's perspective boxes set the same thing for a
whole perspective; it is saved with the configuration.

## 4.4 Ignored and one-shot patterns

*Ignored Patterns...* and *One-shot Patterns...* (top bar, or the
Configuration Editor's [Folder name patterns](#85-folder-name-patterns-one-per-line)) are lists of folder-name
parts. A folder matching an ignored pattern is not loaded; when the list is
changed with an organ loaded, the next *Apply and reload* takes the folders
that match out of their rows (the log names them), so a rank you decided to
skip disappears from the grid. The lists are saved with the configuration,
and your own additions are kept on this computer (`Patterns.json`) through
every load.

## 4.5 Apply and reload

*Apply and reload* (grey while the table equals what is loaded) saves the
table and loads the changed divisions. Stops whose folders are loaded keep
their samples and copies; only new folders are read, only missing copies
built; folders left out of the table are freed. A table that only takes
away - rows, folders, perspectives, folders switched to *not loaded* - is
applied at once: the memory is freed, nothing is read, no loading window,
and the perspectives that stay play on through their routes. Moving rows between
divisions or into a stop folder reloads nothing. A stop with transmissions
cannot be removed or renamed without a warning. Closing the window with
changes not applied asks: *Apply and reload*, *Discard* or *Cancel*. What
the window shows while it loads: [The loading window](#the-loading-window).

---

# 5. Divisions and audio

*Settings* in a division header opens the Divisions dialog at that division.
Its settings are the same as the division's section of the Configuration
Editor ([Division sections](#86-division-sections-pedal-manual-i--manual-vii)); the dialog adds the keyboard drawing. The
sound cards, channels and effects are in [Audio routing](#audio-routing) -
the *Audio routing...* button at the bottom opens it.

## 5.1 Keyboard, MIDI and compass

- [Played by](#played-by): the keyboards learned for the division ("Shared
  with ..." appears when another division has one of them). A keyboard plugged
  in while the program runs is opened at once.
- *Ignore MIDI velocity (organ keys)* (the dialog says *Disable MIDI
  velocity*): on by default - every key is a full stroke ([Velocity layers](#35-velocity-layers)).
- *MIDI transposition*: the keyboard plays this many semitones away.
  [Compass](#compass) *from* and *to*: the lowest and highest key (defaults:
  pedal 36 to 67, manuals 36 to 96); keys outside play nothing on this
  division and are free for another division on the same channel or for MIDI
  learn.
- *Bass octave layout* for historic bass octaves, with
  [follows MIDI transposition](#bass-octave-layout-follows-midi-transposition).
- The keyboard drawing shows what the division takes: the keys outside the
  compass and the keys a layout leaves out are dark, a key the layout moves
  carries the note it plays; the last key shows its velocity.
- The alias of the division is typed beside its numeral.

## 5.2 Swell, tremulant, wind

### The swell

The swell bar in the division header shows the shutters: drag it, or move the
learned swell pedal. Right-click it: *Start MIDI Learn* (move the pedal fully
both ways and let it rest; a further pedal: *MIDI Learn one more pedal...*),
*Clear MIDI assignment*, *Swell settings...*. Its settings: [Swell: maximum attenuation when closed](#swell-maximum-attenuation-when-closed) and [Swell: shutter inertia (settling time)](#swell-shutter-inertia-settling-time) per division (the Divisions dialog, the
division's section of the Editor, or the right-click menu), and [Swell: harmonic filter](#swell-harmonic-filter) for every
division (the box also dulls the tone). The shutters follow the pedal with the
inertia set, so a sudden stroke arrives smoothly.

### The tremulant

The *Tremulant* button in the division header is registration like a stop: it
sits in combinations and crescendo steps and is MIDI-learnable (right-click:
*Learn*, *Clear MIDI assignment*, *Tremulant settings...*). Its settings per
division: [Tremulant rate](#tremulant-rate), [Tremulant depth](#tremulant-depth) (the pitch modulation), [Tremulant pitch drop](#tremulant-pitch-drop) (a running tremulant takes wind:
the pipes sound a little lower) and [Tremulant phase drift between ranks](#tremulant-phase-drift-between-ranks) (0 = every stop dips at once,
a large value lets a full registration shimmer); for every division: [Tremulant: volume change per cent of pitch](#tremulant-volume-change-per-cent-of-pitch) (how
much the level follows the pitch), [Tremulant: harmonic filter](#tremulant-harmonic-filter), [Tremulant: harmonic filter steady loss](#tremulant-harmonic-filter-steady-loss) and [Tremulant: harmonic filter phase](#tremulant-harmonic-filter-phase) (the tone breathes with the
level). The strength wanders between 60 and 100 % of the depth from cycle to
cycle, and the children of a stop folder are spread in phase like the ranks of
a mixture, so nothing pulses mechanically. One tremulant may shake several
divisions: tick them under *Tremulant also shakes* (the Divisions dialog, the
Tremulant settings of the right-click, the Configuration Editor) - its own
division always; a division shaken by another's tremulant follows its rate,
depth and phase while its own tremulant is off.

### Recorded tremulants

Many sample folders hold the pipes of a stop a second time, recorded with the
tremulant running (folders named like the stop's with "tr" or "trem"
appended, or the same folder in a tree "OWTR" beside "OW"). Such a recording
is a row of the **second level** of [The Stop List](#4-the-stop-list): it
stands under its stop, indented twice, with *Tremmed* and the division whose
tremulant plays it where other rows have their transmissions. While that
tremulant runs at the speed the recording was made at and its tick *Recorded
tremulant (N Hz)* is on, the recording
sounds instead of the stop - through the stop's button, its transmissions and
the couplers; the tremulant model is silent for it. A key or a perspective
the recording has no files for plays the plain pipe with the model. The
tremulant that counts is the one shaking the stop's own division, whichever
keyboard plays the pipes - a transmission trembles with its home division.

- **The tick** stands with the tremulant's settings in the Divisions dialog,
  in the right-click *Tremulant settings...* and in the Configuration Editor
  ([Tremulant: recorded samples](#tremulant-recorded-samples)) - only while
  the organ holds recordings this tremulant plays - and names their speeds.
  A recording comes on by itself whenever the rate stands at its speed - the
  tick's text is orange then; at any other rate the model plays and the text
  is white. Unticked, the model plays whatever the rate; the rate stays where
  it is. Ticking it sets the nearest recorded speed when the rate stands at
  none.
- **In the voicing** of the stop the recording is a row of its own under it
  (a tree shows the levels) with its own stop volume, volume, treble and
  attack per key and release crossfade - everything else is its stop's
  (perspective and velocity-layer boxes, attack gain and time, random pitch
  error, one-shot, transposition). Its button puts its samples into the
  memory or gives the memory back - off, the stop plays with the model;
  nothing else of the organ is loaded or built anew for it. It is
  no stop: no place in combinations, crescendo or Tutti, no alias, no
  transmissions.
- **Made by hand:** in the Stop List drag the name of the folder's row right
  twice (once = a stop folder's child, twice = the recording of the row above
  it); on the grid indent the stop under its stop and choose the division in
  its *Tremmed by* box. Transmissions of a stop moved there are deleted - the
  program asks first.
- **A stop moved to another division** keeps its recording and the speed it
  was recorded at; *Tremmed by* becomes the new division, unless the
  tremulant it named shakes that division too. The new division's tremulant
  plays it at the recording's speed - its tick then names two speeds when
  the division has recordings of its own at another one. Until the rate
  stands there the button of the recording says *needs trem. at N Hz* and
  the stop plays with the model.
- A tremulant switched under held keys crosses the pipes over in phase
  ([Recorded tremulant: crossfade](#recorded-tremulant-crossfade)); the
  release of a recording gets a share of the model
  ([Recorded tremulant: model on its releases](#recorded-tremulant-model-on-its-releases)).
- The load box has the tick *Recorded tremulants* after the perspectives:
  unticked they are not loaded.

From a Hauptwerk definition the program reads here - as for the pipes - only
where these sample folders lie and what they belong to (the stop, the
tremulant and its speed); the definition itself is not loaded. Without one
the names of the folders decide and the speed is measured in the samples; a
stop with two recordings has two tremulants, and where the second one sits is
a guess - set its division in the Stop List.

### The wind model

The wind has no button: it sags under a heavy registration and many keys, and
every key stroke shakes it a little. Right-click the division header's
background for *Wind settings...* (or the Divisions dialog). Per division: [Wind: depth (maximum pitch sag)](#wind-depth-maximum-pitch-sag)
(0 switches it off for the division), [Wind: oscillation frequency](#wind-oscillation-frequency), [Wind: number of oscillations](#wind-number-of-oscillations), [Wind: oscillation strength](#wind-oscillation-strength), [Wind: sag settling lag](#wind-sag-settling-lag) and [Wind: also affects divisions](#wind-also-affects-divisions) (the other
divisions fed from the same wind get half of this one's sag); for every
division: [Wind: harmonic filter](#wind-harmonic-filter), [Wind: volume change per cent of sag](#wind-volume-change-per-cent-of-sag), the shares of one stop, one pipe and two pipes in the full
sag, and [Wind: maximum wind model effect](#wind-maximum-wind-model-effect) (0 % switches the whole model off).

### Audio routing

The *Audio routing* button of the top bar draws the routes as **cables**
between *Organ out* and *Sound cards*. On the left stand the
perspectives (Front, Rear ...), one row each when every division sends it
the same way; the arrow before it unfolds the divisions (P., I., II.) so
each gets a cable of its own; a perspective the divisions send differently
is unfolded by itself. To the right lie the **sound cards in use** with
their **outputs** along the bottom edge and the driver's channel names
standing above them (a card with many outputs grows wide, never tall);
each shows its driver, rate and buffer (combos - ASIO too; a size set in
the driver's panel shows within a second), the latency, *Driver panel*,
*Reopen* and *Test* (a soft tone for a second on every route of that card -
you hear where it goes). Every other card of every driver is a button below
in a section per driver - ASIO first and unfolded, then Aggregated WASAPI,
then the rest, folded (the orange caption folds and unfolds; without ASIO
the aggregate comes first): drop a perspective onto one and the card opens
with its first pair and moves up among the cards in use. *Button size* sets
the size of those buttons, the outputs and their names; *compact*, for a
small screen, draws small squares and the first ten letters of a channel's
name (the whole name in its tooltip), so the cards are low. On Windows a
device may play through two drivers at once (ASIO and Windows Audio): both
cards then say so in an orange line and the *Audio routing* button of the top
bar turns orange - it works, but costs polyphony; drag one of the two cards by
its title onto the other and every cable plays through one driver. Only an
exclusive-mode driver keeps a card to itself there. An ASIO card whose
device is not connected is listed all the same (Windows lists the driver):
it is **grey**, with the driver's reason in its tooltip, and takes no
cable. The program asks the cards itself - when the dialog first opens and
whenever Windows reports a device coming or going: connect the device and
the card becomes active, unplug a card in use and it turns grey within a
few seconds, its cables waiting until it is back (a click on a grey card
asks at once). On Linux a card open
through another driver is grey; it takes a drop only when the drop moves
every route off that other card. A card whose driver fails while the program
runs (some do when their output goes away - headphones pulled out) is stopped
and grey until it answers again, the other cards play on; a second failure
keeps it grey until the next start. A card that opens is asked for 48 kHz
(or the rate the samples are stored at, when a card can run at it); a driver
that refuses keeps its own rate. A Windows Audio output shows the channels
Windows mixes for it - stereo, 5.1 or 7.1, as *Configure speakers* in
Windows' sound settings says. On Windows every dialog stays above the main
window: move it aside or close it to reach what it covers. The cards in
use stand in rows, each as wide as its outputs: drag a card by its title - the
orange line shows between which two cards it lands (the others move aside),
the dashed strip under the last row makes a new row; the cables run in the
aisles between the rows, never across a card.

**Drag an organ output** (a line of *Organ out*) **onto a card's output**:
while the mouse is over a card its
output and the pair partner glow orange and the label under the cursor says
what will land there ("7+8"); let go and that stereo pair replaces the
route's channels, with **Shift** another cable is *added* (a multi-channel
output: the pipes are spread over its speakers as
[Pipe distribution](#pipe-distribution) says), with **Alt** a single channel is taken (mono). Press a **cable** and it is yours: it
leaves its output and follows the mouse - let go on another output (or
card) to plug it there, anywhere else and it returns; a click alone selects
it (the others dim), Delete or the x at its end removes it; the last cable
gone, the organ output is silent. Several cables into the same outputs stripe the
output in all their colours and clamp it one ring outside the other.

**Every organ output** ends with a small **meter** (the large meter
in miniature: four green segments, three orange, red for three seconds
after a clip of the row or of its card's sum) and the **fx** button -
grey while everything of it is default, orange when an effect is set or a
module set apart; it opens the row's [Effects](#53-effects), a right-click
on it resets them to the default. The cables take the primary colours first
(yellow, blue, red, then green, magenta, cyan, orange, white) in the order of
the perspectives; the auxiliary takes the next one. The header of
the dialog carries the **Master volume** (the console's slider itself - one
value, two places), the console's **audio meter** with its CLIP dot, and
**Measure Polyphony**, the [polyphony measurement](#measure-the-maximum-polyphony).
Three or more routes dropped onto an Aggregated WASAPI card at once go one by
one behind a progress window.

**A device that is not there** (switched off, unplugged, taken by another
program): the route keeps it and its channels, the card says so, the program
tries it every 2 seconds and plays again the moment it answers. A device that
opened but gives no audio is reopened by itself; when that does not help, the
DSP cell reads *no audio* and the Messages name it.

**Playing into another program** (ReaRoute into REAPER and the like): that
program's own audio device sets the pace. With an ASIO card behind it the
route works like a card of this program's own. Through the Windows sound
system the blocks come in bursts - it plays, with about half the polyphony;
the [measurement](#measure-the-maximum-polyphony) says so in its report.
On Linux no extra driver is needed: a program running on JACK (REAPER) is
itself a card among the PipeWire cards, its inputs are that card's outputs,
and the buffer is the one set in this program's Buffer box; REAPER shows a
new buffer only after its Preferences are opened and closed.

### Routing files

Three buttons on the line of the titles keep a routing for later.

- **Save routing...** writes the cables (sound cards, outputs, rate, buffer)
  and the effects of every route into one file.
- **Load routing...** asks once: **Load cables only** (the usual choice) or
  **Load cables and effects**. The effects carry the volumes of the divisions
  and perspectives - on another organ they overwrite its balance, and the box
  says so in a warning; it names the organ the file was saved from.
- **Use as default for new organs** makes these cables this computer's
  default. An organ that brings no audio of this computer - a published
  configuration, a Hauptwerk import, folders dropped on an empty console -
  gets them by itself: the cables only, never the effects. Without a saved
  default such an organ plays through this computer's default card.
- **This computer's default card** is the first card that can be used: the
  card of the saved default, then - on Windows - the first ASIO card of a
  real device that answers (software ASIO drivers - ReaRoute, ASIO4ALL,
  FlexASIO and the like - are never taken by themselves), then the system's
  default output, then any output that opens. It is found before anything
  opens, so the console of a start without an organ plays through it too;
  with no organ loaded a card that is not there is never reported.

A route is matched by its perspective's name and its division; a route the
file does not know takes the cables of its nearest one, and the
[Messages](#91-messages) name it.

## 5.3 Effects

The **fx** button of an organ output in [Audio routing](#audio-routing) opens the
effects of that **route** (a division's: "Effects: I. Front") or of the
whole **perspective** ("Effects: Front"). On the left stands the chain in the
order the engine applies it - [Pipe distribution](#pipe-distribution),
*Division volume* (a route's only), *Volume*,
*Channel separation*, *Equalizer*, *IR reverb* - on the right the module you
chose. Every slider has MIDI learn (right-click) and F1. The dialog opens on
the module you looked at last.

Before every module's name stands its switch, **ON** or **OFF** (the same
switch is in the module's header): OFF, the sound passes untouched and every
setting is kept. Right-click the switch to learn a MIDI control for it. A
route's linked module shows the perspective's switch and is locked like its
sliders. The order of *Volume*, *Channel separation* and *Equalizer* is
yours: hold a module down for two seconds - or right-click the chain and
choose *Arrange the chain* - then drag a framed module to its place and
click anywhere else to finish. *Pipe distribution* and *Division volume* stay first
and the *IR reverb* last; the order belongs to the perspective and all its
routes share it. *Reset* in a module's header and *Reset all
effects* at the top put things back: a route's module is LINKED to the
perspective again, a perspective's module goes to its default and every route
of it follows it again (the fx button turns grey). *Set for all perspectives*
in a module's header of a perspective's dialog copies that module to every
other perspective, the noises' own too - never to the auxiliary.

### LINKED

A route's modules (all but the [Volume](#volume)) follow the **perspective**
while their *LINKED* button is orange: the sliders show the perspective's values and are locked - set the
perspective once and every division plays it. Press *LINKED* and it goes
grey: the values are the route's own from now on; press it again and the
perspective's come back. New routes are born linked. The perspective's dialog
says how many routes follow each module and opens any route set apart. Nothing
is summed and nothing is a second path: a perspective's effect is the same
effect on each of its routes, each rendered alone - with four divisions, four
times the DSP of one.

### Pipe distribution

How the pipes are spread over the speakers of a **multi-channel output** -
an organ output with several cables (Shift + drag additional cables from the
same organ output in [Audio routing](#audio-routing)). A mono sample plays
from one speaker, a stereo one from a pair. It is always the first item of
the chain: where a pipe plays is decided when it starts.

- **By key** - each key has its speaker, in turn: C, C#, D ... (the C and C#
  sides of an organ).
- **By key and stop** - as by key, with a speaker offset per stop: each
  further stop of the division's grid is offset by one speaker.
- **By speaker load** - every pipe goes to the speaker where the fewest
  similar pipes sound: neighbouring notes, the same note and its octaves are
  kept apart. A pipe keeps its speaker while it sounds and a few seconds after.

**OFF**: every speaker plays every pipe. A stereo pipe stays stereo - its
left channel in the left speakers, its right in the right ones; the speakers
are left, right, left ... in the order of the cables, so an odd last speaker
is a left one. With nothing to distribute (stereo
samples through one pair of speakers) the module is OFF and cannot be
switched on.

### Volume

Three volumes add up, and none of them is ever copied over another:

- **Division volume** - the level of the whole division: every perspective
  of it, its auxiliary and its noises. The balance of the divisions belongs
  here; a Hauptwerk organ definition's levels of the divisions are put here.
- **Volume** of a perspective, -30 to +6 dB (the far left is silence): every
  division of the perspective moves together, their balance stays.
- **Own volume** of a division in one perspective (a route's dialog), 0 dB by
  default: on top of the two above, for the rare division that needs another
  level in one perspective alone. It has no LINKED button; *Reset* puts it
  back to 0 dB.

*Set for all perspectives* gives the perspective's Volume to the others; the
divisions' own volumes stay.

### Channel separation

At 100 % every pipe sounds only on its own channel pair; lower, every channel
also carries that share of the others - the stereo width narrows; at 0 % all
channels carry the same sum.

### Equalizer

Five bands, numbered 1 to 5 - a low shelf, three peaks, a high shelf - each
with its frequency, gain (+-18 dB), Q (the width of a peak, the slope of a
shelf) and an on/off box. The graph shows the response: drag a point (its
number is the row's) for frequency and gain, the wheel over it for Q; the
rows under it do the same in numbers. A
band at 0 dB costs nothing. The EQ sits after the separation and before the
IR, so the room hears the equalized sound.

### IR reverb

*Load IR...* (WAV, AIFF or FLAC; mono, stereo or true stereo with four
channels; the chooser starts where an IR was chosen last), *Clear*, the
dry/wet ratio, and the shaping of the wet signal: high and low cut (they grow
with the dry/wet ratio - nothing is cut at 0 % wet), pre-delay, wet volume,
decay (the IR shortened) and fade-out (the shortened IR dies away over that
share of its end). An IR costs the DSP a fixed amount per route whatever the
polyphony; [IR processing](#ir-processing) lightens it on weak computers.

**The buffer size decides more than anything else.** 512 samples at 48 kHz
(10.7 ms, unnoticeable on an organ) renders tens of thousands of voices; 64
samples breaks at a few hundred. 512 is the default and the size to measure
with. **One rate for every device**: the samples are loaded at 48 kHz, so
give every device 48 kHz and the same buffer size; a device at another rate
gets its pipes resampled on the way, at a small cost and a step below the
quality of the resampling on load.

### Plug-ins in the chain

The **+** under a perspective's chain adds a plug-in - VST3 on every system,
Audio Units too on macOS - from the list the scan found
([Plug-ins (VST3)](#87-plug-ins-vst3)). It lands right before the *IR
reverb*; *Arrange the chain* moves it among *Volume*, *Channel separation*
and *Equalizer*. A plug-in belongs to the **perspective**: it works on every
route of it, an instance for each, all with the one setting you make.

Its card has the **ON / OFF** switch (OFF, the sound passes untouched and the
setting is kept), *Open editor* - the plug-in's own window, always a window
of its own - and *Remove*; the line under them says on how many routes it
works, its latency and the time it takes per block. An **orange line** under
it warns when the plug-in does not suit playing: it delays the sound by 10 ms
or more (every route of the organ waits for it), or it takes a quarter of the
audio buffer's time. Stereo and mono plug-ins
are taken (a mono one works on each channel separately); instruments are not
offered.

**Use plug-ins sparingly and expect little.** Many of them were made for
mixing recorded tracks, not for an instrument played in real time: they
**delay the sound**, they **cost polyphony** (each works once per route), and
a faulty one can **bring the program down**. The organ itself needs none.

A plug-in is somebody else's program inside this one, and what guards the
organ against a faulty one is this:

- a plug-in file is tried by the scan in a process of its own; one that
  crashes there or does not answer is refused and never loaded;
- a plug-in with latency delays every other route by the same amount, so the
  perspectives stay together;
- a plug-in switched on or off, added or removed glides in and out (it works
  unheard for a tenth of a second first), so the switch is no click;
- a plug-in that needs more time than the audio buffer allows, block after
  block, is switched OFF and a message says so;
- a plug-in's **window** is tried in a process of its own before it is first
  opened (once for each plug-in; a slow one takes a while): one whose window
  crashes or hangs there is not opened in the program - the plug-in keeps
  working on the sound with the setting it has;
- on Windows a plug-in that fails inside its own code while it is loaded or
  while it works on the sound is caught: it is switched OFF, the organ plays
  on, and a message asks you to start the program again before using it;
- after a start that follows a crash with plug-ins loaded - or with **Shift**
  held at the start - every plug-in is OFF and not loaded; switch them ON one
  by one, and the one that brings the program down is the one to remove.

With plug-ins in a chain the master volume acts after them (a compressor does
not move with the master). A configuration carries its plug-ins' names and
settings, never the plug-ins: on a computer without one the row is grey, the
organ plays without that effect and the setting is kept for the day the
plug-in is there.

## 5.4 The auxiliary route

One more route per division: a mixdown of everything the division plays -
all its perspectives together - with its own sound card, outputs, volume,
separation and IR.

**What it is for:** a dry set gets a second room - the auxiliary route on the
rear speakers with another IR is a "Rear" perspective the set never had. Or
monitoring: headphones, a control room.

**What it costs:** every pipe is rendered once more for it, so every pipe
takes twice the voices and the organ reaches its polyphony limit with half as
many pipes sounding. The measured limit itself counts voices and stays the
same. Without a cable the route costs nothing.

Leave it without a cable unless you need the mixdown - a set with several
perspectives rarely does - and never send it to the outputs of one of the
perspectives: they would only sound twice.

## 5.5 Sound cards on Windows, Linux and macOS

LibreOrgan Sampler plays through **several sound cards at the same time**, every
route on the device you choose, and can mix kinds of driver in one organ.

### Audio on Windows

- **ASIO**: the professional driver of an interface - the lowest latency, the
  most polyphony. One driver is opened once and shared by every route on it;
  a second interface with its own driver is opened beside it. Its buffer size
  is set in the driver's control panel. Use it for every route when you can.
- **Windows Audio (WASAPI)**: any Windows sound device, the on-board chip
  included. More latency, less polyphony per route.
- **Aggregated WASAPI**: several Windows devices joined into one with all
  their channels; every device is a stereo pair in the channel list and the
  ticked channels are the devices the route opens. Keep its buffer at 480
  samples or more (the Windows audio engine feeds 10 ms packets).

Mixing ASIO and WASAPI routes in one organ works, at a price: less polyphony
(the time is split between threads) and different latencies per division.
The highest polyphony: one ASIO driver, all routes on it.

### Audio on Linux

Every current distribution runs PipeWire, which reduces every card to a
stereo pair for the desktop. An organ needs every output, so:

1. **Set the interface to the "Pro Audio" profile** (KDE: System Settings >
   Sound, the card's Profile box; GNOME: Settings > Sound > Output >
   Configuration; any desktop: `pavucontrol`, tab Configuration). The card
   then appears under its own name with every channel; use the on-board chip
   for the desktop.
2. **Install PipeWire's JACK library**: `sudo apt install pipewire-jack
   pipewire-bin pavucontrol` (Ubuntu, Debian, Mint), `sudo dnf install
   pipewire-jack-audio-connection-kit pipewire-utils pavucontrol` (Fedora),
   `sudo pacman -S pipewire-jack pavucontrol` (Arch), `sudo zypper install
   pipewire-libjack-0_3 pipewire-tools pavucontrol` (openSUSE). Log out and
   in again.
3. **Realtime permission for your user**: `ulimit -r` must say 95 or more
   and `groups` must list `audio`. If not:
   ```
   sudo usermod -aG audio $USER
   sudo sh -c 'printf "@audio - rtprio 95\n@audio - memlock unlimited\n" > /etc/security/limits.d/audio.conf'
   ```
   then log out and in again. Without it the desktop pushes the audio thread
   aside and the sound breaks long before the processor is busy. The activity
   log says whether the thread was raised to realtime.

**With PipeWire every card is played through PipeWire.** The Audio routing
lists each card once, under *PipeWire*, with the outputs of its profile (all
of them in Pro Audio); the program connects its outputs itself, and the
buffer size and rate chosen on a card are handed to PipeWire for every
program. A card is never "held" or "busy" there - the desktop and the organ
share it. A card switched on or off appears in the open Audio routing, or
leaves it, within two seconds. An organ without cables of its own (a
published configuration, a new organ) plays into the card the system plays
through - the output chosen in the desktop's sound settings. Beside the
cards stands the system's default output (under ALSA), which is PipeWire
too. A configuration saved on a card's direct ALSA device moves to the same
card's PipeWire entry by itself. MIDI devices are never listed among the
sound cards. The cards' direct ALSA devices stay hidden: the unfolded *ALSA*
section has the tick box *Show the cards' direct ALSA devices* for the rare
case - **not recommended**, and mutually exclusive with PipeWire: a card
opened directly plays nowhere else until every cable is removed from it.

**A Linux without PipeWire** (plain ALSA, PulseAudio, a JACK server of its
own) keeps the ALSA list of the cards: a card another program holds is left
out, *List unusable devices too* beside the list shows it dimmed, and a cable
dropped on it waits until the card is free.

### Audio on macOS

One driver, CoreAudio. Every audio device of the system is listed; several
cards are joined into one with *Audio MIDI Setup* (Utilities), which the
program then plays through like any other device. The audio threads are
given time-constraint priority by themselves. Two builds: Apple silicon
(macOS 11 or newer) and Intel (macOS 10.11 or newer; an Intel Mac of 2010 on
macOS 10.13 is one of the test machines).

## 5.6 Audio devices not ready at start

Devices that cannot be opened at start-up (unplugged, late - an RME
registers a few seconds after a rate switch) are waited for six seconds;
devices still absent are named once, their routes stay silent until the
device appears and then reopen by themselves.

## 5.7 Getting the most polyphony

Every sounding pipe is one **voice** per audio route of its division: three
perspectives render every pipe three times, and the auxiliary route, when it
has a cable, as many times again.
So the polyphony a computer reaches depends on the organ - the routes, the
IRs on them, the drivers and buffer sizes, the samples - which is why
*Maximum polyphony* is saved with the configuration and measured with the
organ loaded (*Measure the maximum polyphony*). What decides:

- **The buffer size**: 512 samples allows twice the work of 256; an organ
  does not need a small buffer.
- **[The auxiliary route](#54-the-auxiliary-route)** doubles the voices of
  every pipe while it has a cable: half as many pipes within the same limit.
- **IR reverb** costs on every route that has one, whether pipes sound or
  not (a silent route switches it off); true stereo IRs cost twice, long IRs
  more (*Decay*). Dry/wet 0 % or *Clear* removes the cost.
- **The driver layout**: all routes on one ASIO driver (or one Windows Audio
  device) share the whole pool of render threads. Every open device has a
  driver thread of its own, so an organ spread over several devices can
  measure more than on one - at the price of different latencies.
- **Compress samples in RAM** and **Full kernel from** on an old processor
  cost render time; the report names what was in force.

The *DSP* value is the whole callback of the busiest device as a share of
its period; several hundred per cent means the audio thread was kept waiting
by something else on the computer. What the measurement sees and what it
cannot: [The polyphony measurement](#108-the-polyphony-measurement).

---

# 6. Playing

## 6.1 Couplers

*Couplers...* (top bar): one column per division (the keyboard played) with
every coupler it can have - every division at unison, 16' and 4' (the
division itself included: "I/I 16'" is an octave coupler), the melody and
bass couplers and **Unison Off**. Ticked couplers appear on the division's
coupler rail in the main window, shown like stops ("II/I 16'" = division II
pulled over keyboard I at 16'); they are registration (combinations,
crescendo, MIDI). **Unison Off** silences the division's own pitch; its
couplers still work. **Kammerton** ("I Kammerton") makes a keyboard play its own
division two semitones lower as well - the chamber pitch some organs offer
beside their choir pitch; with *Unison Off* on, at that pitch alone. A **melody coupler** couples only the highest key held,
a **bass coupler** only the lowest (*Melody/bass couplers: new extreme key
only*, *Melody couplers: legato grace time*). *Button size* (small, normal,
large) sets the size of every coupler button; it travels with the organ.

The coupler grid under the division header is a cell grid like the stop
grid: every button the same size, each keeps its cell, free cells stay free.
Right-click the grid for its menu (*Enter arrange mode*, *Couplers...*, the
manual), or hold a coupler three seconds: the free cells appear dashed (a
spare row too), drag a coupler into a free cell or onto another coupler to
swap the two; a click outside ends the arranging.

## 6.2 Combinations and the crescendo

[The combination row](#22-the-combination-row) and [The crescendo](#23-the-crescendo).

## 6.3 Temperaments

*Temperaments* (top bar): thirty historical temperaments and your own ("+"
shows the cent deviations per pitch class; a custom one can be edited).

- **The samples' base temperament** is the temperament the organ was
  recorded in. The program measures it from every rank's recorded pitches
  and chooses it by itself when two thirds of the ranks agree ("Base
  temperament set from the samples" in the activity log). When they
  disagree, or the set has no pitch data, **double-click** the temperament
  (or *Samples' base temperament* in the Configuration Editor). Every
  stop's voicing row reports what its own ranks were found to be in.
- **The target temperament** is the temperament the organ plays in: a
  **single click** (or *Target temperament*). Every pipe is retuned by the
  difference; choosing the recorded temperament itself plays the samples as
  recorded. Every temperament is MIDI-learnable; *<< Previous* and *Next >>*
  step through the list and are MIDI-learnable too - two buttons of a
  console reach every temperament.
- **Two organs merged**, each recorded in its own temperament: nothing to do.
  The retune works rank by rank - every rank's own recorded deviations are
  taken out and the target's put in - so both organs play the target
  temperament in tune with each other. The base temperament shown is the one
  that prevails among the ranks; a rank whose recording could not be
  measured takes that one.

**Set diapason a1 = 440 Hz (all stops)** retunes every pipe from its recorded
pitch to a1 = 440 Hz, so
that the stops of different organs (recorded at 435, 440, 442, 465 Hz ...)
agree, and celeste beats and the global *Pitch* mean what they say; the
merge switches it on. A large retune is applied to the mixed output of every
route with a proper resampler, so the pipes keep their recorded speed
([Retune buses and the full kernel](#109-retune-buses-and-the-full-kernel)).

## 6.4 MIDI learn

Everything a console can play is learned by a right-click and *Learn MIDI
...*, then a move of the control: stops, transmissions, couplers, tremulants,
pistons and stepping buttons, the crescendo, the swell bars, every global
slider, every top-bar button, the keyboards themselves (the keyboard icon in
the header). The bindings are part of the configuration. A switch may send a
note, a control change, a program change or an NRPN.

**Several controls for one thing.** Every learn adds: a stop may have several
switches, a swell several pedals, a division several keyboards. *Clear MIDI
assignment* unfolds into what was learned - a click on a line takes that one
away.

*Learn - toggle on each press* is for a button that sends presses only; the
kind used last is remembered and ticked. A controller that counts the other
way (a swell pedal that sends its highest value when closed) gets *Inverse
MIDI value* in the same menu. A switch is never learned on a key of a
keyboard.

**The LED of a taught button.** The button's state is sent back to the device
it was taught from, by the same message (on = 127, off = 0): the LED over the
button follows. A Novation Launchpad shows it as the pad's colour - that of
its division, full when the stop is on, dim when it is off, dark when the
organ has no such stop; Launchpad X, Mini Mk3 and Pro must stand in a
lighting custom mode (factory: Custom 3 or 4) or in programmer mode. To
switch it off: [MIDI learn: LEDs of the taught buttons](#midi-learn-leds-of-the-taught-buttons).
A whole console is described once instead of taught stop by stop, and what
was taught here is listed there too: see [MIDI hardware](#67-midi-hardware).

## 6.5 Recording

*Record* in the top bar records the stereo mix to a WAV file; click again to
stop (a short fade ends it). The file dialog starts in *Recordings folder*
(Configuration Editor > Console; `LibreRecordings` beside the LibreOrgans
folder by default).

## 6.6 Noises

The mechanical sounds of the organ: the keys (press and release), the
drawknobs, the couplers, a running tremulant, the blower, and the effects with
a button of their own (calcant bell, rossignol, zimbelstern, drum ...). A noise
is played as its file is - never tuned, never touched by the wind, the
tremulant or the swell - through the route of its division and perspective, so
every perspective has its own recording where the sample folders hold one.
An organ whose noises are one recording for all (older sample folders) plays
them through a route of their own, **Noises**: a row of Audio routing like a
perspective, with its own cable, volume and effects.

- **Where they come from.** An organ made from a Hauptwerk definition takes its
  noises with it. For an organ you already have,
  [Noises of a folder](#noises-of-a-folder) reads a folder of noises by the
  names of its folders - nothing else of the configuration is touched.
- **Keys.** The noise of the key that is played; a key without a recording
  takes its neighbour's. With several variants of one key they alternate.
  See [Key noises follow the couplers](#key-noises-follow-the-couplers).
- **Drawknobs.** A stop keeps the noise the definition gives it. A button
  without one (a coupler, a transmission, an extension) gets a free drawknob
  noise of its own - the next one no other button has - and keeps it.
- **Tremulant.** The noise of the running tremulant, while it is on. A tremulant that shakes several divisions
  has its noise on the tremulant of each of them; it is one machine and sounds once, whichever of them run.
- **Buttons of their own.** Blower, zimbelstern and the like stand on the grid
  of their division, under its stops: dragged, MIDI-learned, held by the
  combinations like a stop. None is on by itself, the blower neither. Tutti
  leaves them alone; the general cancel leaves a blower running; PANIC
  switches every one off. Their voicing row has the alias, the Stop volume,
  a box per perspective and, for a noise that loops, *One-shot* (the file
  once, whole, instead of the loop) and *Release xfade* where the loop has a
  release. A release may be the end of the looped file itself: it then plays
  from the file's last marker. Volume, perspective boxes and One-shot are the
  same values as in the Noises window.
  A noise's button has no pipes: it takes no folders and has no
  transmissions (the Stop List shows its row as *Noise*); stops can be
  indented under it.

### The Noises window

The top bar's **Noises** button: one row per noise - the keys of a keyboard, a
tremulant, the drawknobs, the couplers, each button of its own. It looks and
works like the Stop List.

- **The switch at the start of a row** - the Stop List's three places:
  left = the noise is on, middle = off, right (x) = taken out of the organ
  (the files stay on the disk).
- **Division** and **Kind** - where it is and what starts it; change them
  when a folder was read wrong.
- **Volume** - of the noise as a whole. For a button it is the Stop volume of
  its voicing row: one value, shown in both places.
- **One block per perspective** - the organ's own perspectives, as the Stop
  List has them and in the same order (or the one block *Noises* when the
  noises have no perspectives): the folder with the number of its files
  ("+1" = one more folder), the switch of this perspective of the noise
  (on, off, its files taken out) and its volume on top of the noise's.
  An organ made from a Hauptwerk definition comes with these volumes set: the
  level the definition gives the noise in that perspective, less the volume
  of the route it plays through.
  White = it sounds, dimmed = its perspective is not loaded or it is switched
  off, orange = not found on this computer. The switch after a perspective's
  name sets that perspective of every noise.
- **A click on a folder** unfolds the row: the folders and files of the
  noise. Under Drawknobs and Couplers also which button has which free
  noise; choose another there. Under a button that loops: *One-shot* (the
  file once, whole, instead of the loop).
- **A folder dropped from the file manager** onto a perspective of a row
  becomes that perspective's files; dropped anywhere else it is read as new
  noises and added.
- Below, on one row with the **?** (this chapter): [Noises on](#noises-on), the volume of all
  ([Noises volume](#noises-volume)),
  [Key noises follow the couplers](#key-noises-follow-the-couplers),
  *Free drawknob noises: a random one at every press* (instead of each
  button keeping its own) and *Add folder...*
  ([Noises of a folder](#noises-of-a-folder)), which adds to the noises the
  organ has.

Save Voicing and Load Voicing carry these switches and volumes; so do the
combinations when [Combinations hold the voicing of the stops](#combinations-hold-the-voicing-of-the-stops)
is on. Merging another organ adds its noises; only what the loaded organ
already has is left out.

Nothing clicks while an organ loads.

## 6.7 MIDI hardware

A console of your own with stop tabs and LEDs, a panel of tabs with displays,
a status display, a Novation Launchpad: the top bar's *MIDI hardware* opens
the window. The display and status messages are Hauptwerk compatible, in the
encoding Tabula Magna reads - hardware built for either works here.

**The console is described once, for this computer** - never organ by organ.
The window shows it as it stands:

- At the left the buttons that **add**: a card of switches, of continuous
  controllers, a display, a signal, a keyboard - or **ready-made hardware**
  (a Tabula Magna, a Novation Launchpad) as one card, drawn as it stands;
  nothing is added to that or taken from it.
- At the right the **cards**: every part of the console is one, and you drag
  it by its heading to where it stands. Every heading ends the same way:
  **MIDI**, the fold sign, and the **red cross** that removes the card
  (*Undo* at the left brings back what was removed last). Cards never lie
  over one another; *Cards: compact* makes them small.
- **The ports are the card's own.** A click on *MIDI* unfolds them under the
  heading - MIDI in, MIDI out, the kind of LEDs - and a click on a line
  chooses. Grey: they are fine; orange: one is missing. A card's MIDI in is
  found by itself when its first switch is learned, its MIDI out by the
  port's name. When another MIDI interface takes the place of the old one,
  the port's menu changes it *for all cards that use it* at once. *Any
  device* as a card's MIDI in takes its messages from every MIDI input (for
  hardware whose port changes with the USB socket); a switch of a particular
  input always goes before it.

Three modes (the button, or a right click; a click beside ends one). Outside
them nothing moves. The buttons that add hardware are always there and
switch *Build the console* on by themselves:

**Build the console** - the hardware. *+ Switches ...*:
say how many in a row and how many rows (or draw the shape on the free
console), then press the switches one after another: each press fills the
next place; a click on a waiting place skips it. On the card: *In a row*
with - and + (counted by columns: *In a column*), the arrow counts by rows
or by columns, *+ Learn more*; pull the card's right edge, bottom edge or
corner and its switches are laid out to that shape; the red cross of a
switch removes it; a switch is dragged to another place or card, or onto the free console,
where it begins a card of its own. A double click on a heading names the
card.

- *+ Continuous controllers ...* - pedals, rollers, faders, knobs, a pitch
  wheel: as with switches, say how many in a row and how many rows (or draw
  the shape), then move them one after another; the card's edges and corner
  are pulled the same way. Each shows its message and follows your hand at once;
  click one to say what it moves: the crescendo, a swell, the master, a
  slider of the top row, a division's volume, tremulant or wind - or
  nothing; *It also moves* puts further things beside. *Inverse* is for a
  pedal that sends its highest value when closed. *Learn its ends* is for a
  pedal that never reaches 0 or 127: move it fully both ways and let it
  rest - that travel is its whole way from then on (a controller learned by
  a right click on the organ's console has the same in its menu). A card is
  drawn as knobs or as faders (the heading's box).
- *+ Keyboard* - a physical keyboard: press its lowest key, then its highest;
  its MIDI in, the channel and the range are taken. Then click **plays** on
  its card and choose the divisions - as many as you like, a console has
  fewer keyboards than an organ has divisions; a division may stand on
  several keyboards too. They are remembered for each organ. The
  cross removes a keyboard. Notes outside a division's compass stay free for
  switches on the same channel.

**Mark what the switches hold.** Drag the mouse over any switches - in any
shape; Shift adds, a click takes one - release, and choose: the stops and
tremulant of a division, the couplers of a keyboard, the combinations 0, 1,
2 ... (or going on after the ones there are), the
[divisional combinations](#divisional-combinations) of a division, the
functions (Set, Cancel, <<, >>, the bank, Tutti, the pages, HR), tremulants,
noises, anything, nothing - and whether *each press flips* (buttons that
send presses only). The marked switches get an outline and the colour of
what they hold, with a small tag; a card may hold several things. The box
**Holds** in a card's heading marks all its switches at once. **Cards that
hold the same thing continue one another across the whole console**,
whatever ports they are on: the upper card first, of cards in one row the
left one.

A console whose every tab sends the same two controllers - one for on, one
for off, the value saying which tab - is learned like any other: press the
tab and let it go (or switch it on and off). The switch then reads
`cc 7 73=4/74`: on by controller 73 with the value 4, off by controller 74
with the value 4.

A mark is the hardware's - *For every organ*, a full outline - or, with
*Only this organ* chosen under the mode's button, the loaded organ's own: a
dashed outline, tagged "this organ". The other organs keep the hardware's
mark. That is for an organ of another size: on a two-manual organ the jamb
marked for III may hold more stops of I. The menu's first line takes an
organ's own mark away again.

**Place the stops** - which stop stands on which switch for the organ that
is loaded. Load any organ and the console shows it by itself: the switches
fill with that organ's stops, couplers and tremulants, the LEDs follow what
is on - whoever switched it, the crescendo included. An organ with more than
the switches hold is shown in pages - of the whole console: < and > in the
headings of the cards the organ fills, or two switches with the functions
*Page -* and *Page +*. For one organ you may put things
elsewhere: drag a stop onto another switch, of any card; with Shift or the
right button it stands there *as well*. The red cross takes it off its
switch, a click on a free switch offers the list. A stop put on a switch
that is marked for something else - another division - gives that switch a
mark of this organ's own (dashed); the hardware's mark stays for every
other organ. *Automatic order* takes the places and those marks back.

**Learning on the organ's own console builds the hardware too.** Right-click
a stop, a coupler, a combination, a swell - *Learn* - and press the switch
or move the pedal: when the message is a switch of a card, the thing is
put on it for this organ; when it is not, the switch is added to the card
*Learned on the console* of the MIDI in it came from, holding what it was
learned for, its LED answered.

**One switch, several things; everything of the program.** A click on a
switch in *Mark what the switches hold* offers *This one switch is* - a
function, a combination, or *Of the program*: every button of the top bar
(Shut down PC, PANIC, Record ...), the next or previous temperament, a
temperament - and *It also operates*: further stops, couplers, functions or
program buttons that go with the switch (the LED stays the first thing's; a
small "+2" in the switch's corner counts them; they are listed ticked - a
click takes one away). Learning a second thing onto
a button by a right click adds it the same way; only a stop learned onto a
stop tab takes that tab's place. An LED that two switches or signals name is
lit while any of them is on.

*List view...* shows the same hardware as lists - messages typed by hand,
switches added by their numbers.

*Save to a file ...* writes the whole description of the console into one
file - a backup, or for another computer with the same console; *Load from
a file ...* replaces what is described now with such a file (what was there
is kept beside the settings as `MidiPanels before the last load.json`).

**A switch never takes a key.** A switch that holds nothing passes its
message on; a switch whose note is a key of a keyboard is ignored and marked
red, and such a note is refused when you learn it. The cure, the best first:
set the scanner of the switches to a MIDI channel no keyboard uses; or learn
the switch on another note; or, if the keyboard has no such key, narrow its
compass.

**Text displays.** *+ Display* adds one; it takes the MIDI out of the card
clicked last (*MIDI* in its heading changes it). A Tabula Magna's five panel
displays stand on its own card, along the
bottom. A display's card reads what the display reads now, every line a row
of its own with what it shows at its right. Click a line and tick what it
shows - the organ's name or the loading in per cent,
the combination, the temperament, the crescendo or a swell as per cent or as
a bar, the polyphony, a text of your own. Several things ticked: the line
shows the one that changed last - Swell I and Swell II on one display, the
crescendo and the combination on another. *What changed last* shows what the
player moved last - a swell, the crescendo, the combination, the bank;
*Swell pedal moved last* any swell pedal. A click on the card's heading sets
what kind of display it is and its number. A display sends nothing, so it is
not learned: *Display numbers* makes each one read its own number for six
seconds - on the hardware and on its card - and a line's menu does it for
one display. The cards read what the displays would read also while they
have no MIDI out. A display of two lines has one colour for both: of
the line that changed last.
*Combination: the number alone* and *Bank: the number alone* are for
displays that show nothing else; the combination reads as on the console -
"314", and "31-" while no button of bank 31 is chosen yet.

**Roman Sowa's displays** (midi-hardware.com) are kinds of a display: *MiDisp*
(two lines of sixteen; its backlight takes the colour sent), *MiDisp3 /
MiDisp3C* (a small colour label), and *KWIKAMO* - eight lines, set by its
first address (it takes four in a row), with eight marks at its sides, each
lit by a MIDI note and telling a state: everything ready, recording, Set,
clipping. They hang on his master controller (MRG2, MIDI128, MBBS) with its
MIDI merger switched off (#972); a display with the ID 00 has the address 1.
The kind *Sowa gen. 2* speaks the message of his second generation: choose how many
lines the display shows, a font size (1 to 5) for every line, and each line
takes the colour of the thing it shows; a bar item (swell, crescendo,
loading, level) is a bar the display draws itself - so far the large display
only - of the *bar size* set in the *List view*.

**Numbers.** A continuous controller may also be shown as a number by a
MIDI message - an LED bar, a number display, a motor fader (*List view*:
*Shown as a number on*).

**Colours.** A name or a text is sent with one of eight colours, by function:
one for each division (its stops and its swell), for couplers, tremulants,
noises and buttons, and on the displays for the crescendo, the combination,
the organ's state and other texts. The card *Colours* holds them all: click a
dot. Switches are outlined in the colour of what they hold, and that colour
is set there too (the menu of what they hold > *The colour of*) - one
setting, whichever way you reach it. LEDs and names that can show a colour take it; a display
takes the colour of the thing it shows that changed last.

**Novation Launchpad.** Its button at the left adds it as one card, drawn as
it stands: the 64 pads for the organ, the top row for <<, >>, the bank, Set,
cancel and the pages, the right column for combinations 0 to 7. A pad has no
LED but a colour: that of what it holds, bright when it is on, dim when it
is off, dark when it holds nothing. Launchpad X, Mini Mk3 and Pro are put
into their programmer mode by the program; their *MIDI* port is the one, the
second of the two, not *DAW*. The first Launchpads (Launchpad, S, Mini) have
red, green and amber alone.

**Signals: amplifiers, lamps.** Every MIDI out in use gets the status message
"everything ready" when the organ is loaded and the audio runs, and "not
ready" as the very first thing when the organ or the program goes. A relay
or a lamp that listens to a switch instead has a card of its own (*+
Signal*; its MIDI out is chosen by *MIDI* in its heading - a relay may have
an output of its own): the console's first one is the
**Amplifiers** - it comes with `note 16 127`; click *sends* to choose
another usual message or to
write the switch as the other organ program of that console sends it,
`note 5 99`: it goes on when everything is ready and off when the organ is
unloaded or the program ends. Or write raw messages in hex, one for each
moment: `94 63 7F` under *sends*, `84 63 00` under *at the end*. Further
signals are on while a state lasts that you choose (*ON while*: recording,
Set, the crescendo, clipping, loading, a new message, the program runs, an
organ is loaded, an error waits). The card's lamp shows
the state now; *ON now* and *OFF now* try it.

Nothing has to be switched on first: when a port appears, or with
*Refresh LEDs and displays*, everything is sent anew (hardware that shows
the right state already does not change). The details of the messages:
[The MIDI panels on the wire](#1014-the-midi-panels-on-the-wire).

### The MIDI monitor

*MIDI monitor* (in the MIDI hardware window) lists every MIDI message that
comes in and goes out, in hex or decimal, with its meaning and with what the
program did with it - "nothing" shows a switch nobody listens to. *Keys* and
*Displays and status* thin the list out; the last messages go into a problem
report.

---

# 7. Filled pipes

## 7.1 What a filled pipe is

Every rank is completed to the full keyboard: pipes it does not have are
played from neighbouring real pipes, transposed - the extra octave of an
extension, missing top or bottom keys, gaps inside the compass. Only the
pipes a stop can be asked to play are filled (its division's compass and
every transmission's shifted compass). A filled pipe has everything a real
pipe has (voicing slider, detune, wind, tremulant, releases) and costs
nothing while silent. *Missing pipes: neighbours borrowed as a group* (12 by
default) makes every missing pipe the octave transposition of a real one, so
the rank keeps its chromatic variety; in a sparse rank the neighbouring
filled pipes take turns between the real pipes within reach. A pipe switched
off in the voicing row is never filled.

Percussion and bell-like stops (Chimes, Glockenspiel, Celesta, Harp) have
inharmonic partials: a pipe of theirs transposed sounds plainly wrong, and
so does the stop once retuned. Leave such a stop at transposition 0, keep its
tuning as recorded, and switch off the keys it does not have instead of
filling them.

## 7.2 The transposition methods

*Filled pipes: transposition method* (Configuration Editor > Advanced global
audio > Filled pipes). The default *Pitch shift + time stretch* suits most
stops; compare on the lowest keys of a reed extension.

- **Resampling**: the sample played faster or slower, like a tape. Exact,
  nothing to build - but an octave down lasts twice as long and the timbre
  moves fully with the pitch. (An upward resampled pipe loses 0.1 dB of
  level and treble per semitone to sound like a pipe of its pitch.)
- **Pitch shift**: a copy built in the background - resampled with the best
  filter, the formants moved back by the stop's *Formants* value, loops on
  whole periods, loudness matched, the release's decay laid out to the
  source's duration. The attack still speaks at the resampled speed.
- **Pitch shift + time stretch**: the same copy, the attack (downwards) and
  the release stretched back towards the source's duration. Large shifts
  downwards can fray the attack: lower the attack stretch or use the plain
  pitch shift for such a stop.
- **Phase vocoder**: keeps every length and loop point; excellent within an
  octave, but it wobbles slightly upwards, loses body two octaves away and
  often breaks the loops (*Filled pipes: loop crossfade* hides the seam).

Until a pipe's copy is ready it plays by resampling; the stop buttons show
the build (a dark track filling orange). The settings of the methods are
their own options in [Filled pipes](#7-filled-pipes) of the reference; the per-stop
*Formants* is in the voicing row.

## 7.3 The cache

*Filled pipes: keep the generated copies on disk (cache)* (on by default)
writes every copy to a file, so the next load of the same stops with the
same settings reads them instead of building them: seconds instead of
minutes. One file per rank and tree; a file built with other settings is
replaced. *Empty the cache*, *Remove them* (the files of stops not loaded
now) and *Choose...* (another folder, the files moved there) are in the same
section.

---

# 8. Configuration Editor reference

*Configuration Editor* (top bar) holds every setting in one scrolling dialog:
Engine, Global sound, Advanced global audio (with its Filled pipes
subsection), Console (with Top bar), Folder name patterns, and one section
per division. Collapsed sections open with a click on their title; the
folding is remembered. Every change applies and saves at once; double-click
a slider for its default. The "?" beside an option opens this manual at the
option's chapter. At the top: *About & licences...* (this manual, the
messages, the licences), *Report a problem...*, *Show settings.json*,
*Refresh values* (reads every control again, after a MIDI-learned change for
example) and, on Linux, *Install menu entry and icon*.

## 8.1 Engine

Settings of this computer: a portable configuration carries none of them.

### This computer

The processor, its physical cores and logical CPUs, the RAM. Information.

### Render threads

How many threads render pipes for ASIO and Windows Audio routes, the driver's
thread included. Default and best: *All physical cores* - on a two-core
laptop as well. Hyper-threads render a tutti slower and with higher peaks
(measured on 16 cores: never use the "logical" choices); fewer threads leave
room for other programs. A hybrid processor (performance and efficiency
cores) offers *Performance cores only*. The workers run at audio priority on
every system ([The render pool and the threads](#1011-the-render-pool-and-the-threads)).

### Interpolation kernel

The code that renders every pipe. *Automatic* takes the best this processor
runs: AVX2 (current x86-64), SSE2 (older x86-64 - on a Core 2 Duo Mac 2500
voices against 1700 scalar), NEON (Apple silicon, Linux arm64). Pick one to
compare; the change takes effect at once and the measurement report names
the kernel it ran with.

### Currently active

The threads rendering now and the kernel in use. Information.

### Full kernel from (sounding pitch)

Pipes whose sounding fundamental lies at or above this frequency play through
the finer (16-tap sinc) kernel for their whole length, which keeps a retuned
high tone free of the foreign tone the plain kernel leaves under it. Default
3000 Hz on a processor with AVX2 (a few per cent of extra work), 20000 Hz
(off) without it, where the finer kernel doubles the cost of every voice it
touches. 0 gives it to every pipe. Logarithmic slider, effect for the next
notes ([Retune buses and the full kernel](#109-retune-buses-and-the-full-kernel)).

### Render threads for Aggregated WASAPI

Windows. The threads of a route on the Aggregated WASAPI device. Every such
route is a stream with its own thread, so ten routes render on ten threads
already: the default 1 is right for that. Raise it when one or two routes
carry the whole organ. A route never gets more than cores / aggregated
routes lanes.

### Sample storage in RAM

*32-bit float* keeps the samples as read; *16-bit* halves the RAM
with a little hiss; *16-bit, releases at half the rate* stores the
releases - a large part of a set - at half the rate: a quarter of their RAM,
nothing above 12 kHz, and voices (they play through the sinc kernel).
Effect at the next load; the load box asks it before every load and
saves it with the organ. What each choice costs, measured:
[RAM: the storage options measured](#107-ram-the-storage-options-measured).

### Compress samples in RAM (lossless)

Off by default. The samples are packed in RAM like FLAC packs a file: every
frame comes back exactly and a set takes a third less RAM; float storage is
packed as 24-bit integers (a 32-bit float file is rounded to 24 bits - half
a step at most). The price: every voice unpacks what it plays before every
block, so about half the polyphony goes (a big organ: two thirds), and the
load takes about 2.5 times as long. Use it when an organ does not fit the
memory otherwise.

**Automatic** packs only what does not fit. The organ loads unpacked; when
the memory runs short, the samples loaded so far are packed in the memory
itself (nothing is read from the disk again), the least played first: the
recordings with a tremulant, the pedal, then the keys of the manuals from
both ends inwards. The middle of
the keyboards stays unpacked longest, so the polyphony pays least. The
Messages say how much was packed. With packing *Off*, a load the memory
stopped offers the same in its box: *Pack what is needed and load the rest*.

### Sample rate on loading

*Resample everything to 48 kHz* (default): every file converted once with a
high-quality filter. *36 kHz* / *32 kHz*: what lies above 17 or 15 kHz goes -
pipes carry next to nothing there, and hearing past fifty rarely reaches 17
kHz - and the RAM drops by a quarter or a third at the same cost per voice.
*Keep each file's own rate* loads faster and plays by interpolation.

### IR processing

How the IR reverbs are convolved. *Full*: every route with its impulse
response as it is - heavy on memory traffic; an old laptop cannot render
pipes beside six long true-stereo IRs. *Light*: the convolution at a quarter
of the rate, the IR trimmed where it has fallen 60 dB, a true stereo IR
reduced to its direct channels - a fraction of the work, the same room.
*Automatic* (default) measures every reverb when it is built and chooses
Light when the reverbs would take more than 18 % of a render thread (35 %
for a single route) or fall behind while playing. Routes with the same device,
channels, IR and settings share one convolution ("(shared)" in the caption).

### IR reverbs now

What the reverbs cost now. Information.

### Maximum polyphony

The voices that may sound at once (64 to 500 000, default 30 000); the oldest
are faded out beyond it. Set it below what the computer renders, so that an
overload fades old voices rather than crackles. It belongs to the organ
(routes, IRs, drivers, buffers all change it) and is saved with the
configuration; *Measure the maximum polyphony* finds it. By hand: full
registration of a wet set, many quick staccato notes over many keys, watch
*DSP* and *PEAK*, note the peak when the sound breaks, enter a little less.

### Measurement limit of DSP power

How much of its period the longest callback of the busiest device may take
before the measurement counts a level as broken (60 to 100 %, default 85).
85 leaves headroom for what the computer does besides; 100 counts a level
as broken only when the driver really called late - the limit it finds breaks
up on the first callback that runs a little longer.

### Measure the maximum polyphony

*Measure Polyphony* runs the procedure above with the loaded organ and its audio
routes as they are: the sound turned down to -52 dB, every stop engaged, keys
struck on every division faster and wider until the voices stop rising, the
target raised in steps and held four seconds each, the first breakup
narrowed down by keys, rate and stops. *Maximum polyphony* is set to the
most that stayed clean, the registration restored, the level returns within
seconds. The report says what to change - the routes, the buffer, the loading
options of the organ and what each costs in voices (the packing roughly half,
the halved releases and the full kernel their share through the sinc) - and
keeps the figures (where the time went: the render cores, the pool, the
kernel, the cost per voice, the device thread) under *Advanced analysis*,
folded; it never forecasts other buffer sizes. One to two minutes; *Cancel*
restores everything. Pressed while
the filled pipes are still being built, the window waits for them and the run
starts by itself. Save the
configuration afterwards; measure again after a change of routes, IRs,
buffer or samples. The same button sits in the header of
[Audio routing](#audio-routing). Details: [The polyphony measurement](#108-the-polyphony-measurement).

### Output discontinuity detector: count the clicks in the program's own output

On by default. The program counts every click between two blocks of its own
output, logs it with the route and stage and shows "!N" in orange in the DSP
cell. A few microseconds per period
([The discontinuity detector](#1010-the-discontinuity-detector)).
## 8.2 Global sound

Every slider has a checkbox that shows it on the main panel too; all are
MIDI-learnable there.

### Master volume

The whole organ, -60 to +12 dB (default -18). Lower it when a full
registration clips.

### Global pitch

-200 to +200 cents (default 0) on top of the temperament, for playing with
instruments tuned elsewhere than a1 = 440 Hz.

### Sustain fade-out on key release

How long the sounding pipe fades when its key goes up and the release takes
over (default 110 ms). Set for the sounding c1; pipes below it get 1.25 times
as much per octave (138 ms on the small c, 172 on the C of an 8' rank, 215
on a 16' C, 269 on a 32' C), because a big pipe cannot stop as fast.

### Release sample fade-in

How long the release sample fades in (default 110 ms), scaled by pitch like
the fade-out. The two together shape the join between the note and its
release.

### Release sample volume

All release samples, -20 to +10 dB (default 0); "-inf" silences them.

### Release cutting

Releases are faded out over this share of their length and end there (5 to
100 %, default 100). Shorter releases free polyphony sooner and dry a wet set.

### Release played from

Every release is played from this many milliseconds into its file (0 to 300,
default 0), skipping a start that begins too aggressively. A release shorter
than the setting is not played at all - the key ends with the sustain fade
alone. Heard at once.

### Attack minimum time

The shortest time a pipe sounds once started (0 to 500 ms, default 80): even
the briefest touch lets the chiff be heard. It is also the shortest breath the
wind model sees (50 ms at the least): the wind reacts to the pipe, not to the
key, so a longer value lets staccato shake the wind more.

### Attack minimum delay

A small pause between the key press and the pipe's start (0 to 500 ms,
default 2), varied at random so that a chord's pipes do not all speak in the
same instant; fast repetitions stay crisp.

## 8.3 Advanced global audio

### Swell: harmonic filter

A closed swell box also takes the brilliance: a high shelf above about 3 kHz
following the shutters, this much loss with the box closed (0 to 12 dB,
default 8). The three harmonic filters (swell, wind, tremulant) add up,
capped at 12 dB; at 0 dB they cost nothing.

### Wind: harmonic filter

The same shelf following the wind sag: this much loss at the full sag
(default 4 dB).

### Wind: volume change per cent of sag

How much quieter a pipe gets per cent the sag lowers its pitch (0 to 0.6 dB,
default 0.2).

### Wind: sag ratio per octave

How much more the pipes of a key an octave higher follow the sag - in pitch,
level and tone - counted from c1 of the keyboard (1 to 2, default 1.3: the
pipes of the lowest C follow about half as much as those of c1, c3 about 1.7
times as much). 1 makes every key follow alike. The sag itself still comes from the low keys and the
stops drawn.

### Wind: one stop's share of the full sag

The sag a single engaged 8' stop produces, relative to many stops (2 to
100 %, default 20); smaller footages count less.

### Wind: one pipe's share of the full sag

The sag with one key held, relative to many (default 50 %). The shares also
size the strokes: the first key on an empty keyboard shakes the wind by its
share, a second key only by the difference of the shares (50 and 60 %: a
fifth), a chord struck together counts as one step. The registration scales
the strokes too: a full organ draws more wind and shakes more than a single
stop.

### Wind: two pipes' share of the full sag

The sag with two keys held (default 50 %); from three keys on the rest closes
gradually.

### Wind: maximum wind model effect

The strength of the whole wind model, 0 to 100 % (default 100); every key
stroke shakes the wind with a random 40 to 100 % of it. 0 switches it off.

### Tremulant: harmonic filter

The shelf following the tremulant: this much loss at the bottom of its dip
(default 4 dB).

### Tremulant: harmonic filter steady loss

The part of that loss that stays all the time the tremulant runs (0 to 3 dB,
default 0.5): the dip swings on top of it.

### Tremulant: harmonic filter phase

How far the tone oscillation lags the volume oscillation (0 to 360 degrees,
default 90).

### Tremulant: volume change per cent of pitch

The level modulation per cent of pitch modulation (default 0.187 dB).

### Recorded tremulant: crossfade

A tremulant switched while keys are held: the stops with
[recorded tremulants](#recorded-tremulants) cross over between the plain
samples and the recording in this time (default 180 ms, up to 1 s), in phase,
without striking the notes again. Travels with the organ.

### Recorded tremulant: crossfade curve

The shape of that crossfade. *Linear* (default): the level stays even where
the two recordings are in phase - the program puts them in phase. *Equal
power*: even where they are not, up to 3 dB louder in the middle where they
are. *Between the two*: half of each. Travels with the organ.

### Recorded tremulant: model on its releases

The release of a sample recorded with a tremulant is often flat: this share
of the tremulant model's depth moves it (default 40 %; an ordinary release
gets 60 %; 0 = as recorded). Travels with the organ.

### Key velocity: full strike from velocity

From this velocity up a stroke is a full one (2 to 127, default 80); the two
settings below ramp from velocity 1 to here.

### Key velocity: fade-in at the lowest velocity

A gentle stroke on a stop without velocity layers starts with this fade-in at
the lowest velocity (default 100 ms), shrinking to nothing at the full
strike. [Velocity layers](#35-velocity-layers).

### Key velocity: treble cut on the attack at the lowest velocity

The chiff of a gently struck key is blunted by this much high-frequency loss
at velocity 1 (default 9 dB), less for firmer strokes.

### Key velocity: treble cut opens over

How long that cut takes to open after the key goes down (5 to 1000 ms,
default 180).

### Velocity layers: an unticked _128 never plays

Off by default: with nothing ticked in a stop's velocity boxes the plain
files play. On: such a key is silent.

### Treble per key: shelf start frequency

The *Treble per key* sliders act above this frequency (120 to 5000 Hz,
default 1800); a pipe whose fundamental lies higher starts there.

### Celeste beats: top of compass vs bottom

Celeste stops beat this many times faster at the top of the compass than at
the bottom (1 to 20, default 12); a1 beats as the voicing says.

### Measure the pitch of every pipe from its sound

On by default: at the load the pitch of every pipe is measured from the
middle of its loops (the sustain), to about a cent. A smpl chunk that differs
from the sound by more than 3 cents (6 under 50 Hz) is replaced by the
measurement, a file without a smpl chunk gets one; the key's note name turns
red in the voicing row and its tooltip says what happened (an orange name
still means "no loop"; red wins when both). Where no pipe sounds at the
chunk's pitch, the same measurement looks up to three semitones around it -
a deep bass pipe whose chunk names the neighbouring note - and takes what it
finds only in a stop whose pipes it can otherwise measure; in a compound stop
the chunk is believed. Off: the smpl chunk alone is
believed, as before, and a file without one sounds at its file number. Takes
effect at the next load. Travels with the organ. The loading takes a second
or two longer on a large organ.

### Diapason of the organ: searched within

How far from a1 = 440 Hz the organ may stand, either way (0 to 12 semitones,
2 by default = 392 to 494 Hz). The program finds the pitch the organ stands
at and judges the footages of the stops and the pipes that are out of tune
from there; an organ further off than this setting is misread (an 8' stop
shown as 9 1/7'). Keep it as small as the organ needs - with a wide search a
lone mutation stop may be taken for another footage. The loaded organ is
analysed again at once. Travels with the organ.

### Retune pipes off by more than

A pipe further off its own rank's tuning than this is pulled to its key, at
the pitch the organ stands at, even with *Equal at 440 Hz* off (default 50
cents, 0 = never); the key's tooltip says so. The organ has one pitch, found
from all its divisions together. Travels with the organ. An attack - the plain one or a velocity
layer - plays as it is recorded; a release whose recorded pitch differs from
the attack that sounded is always tuned to that attack, silently, whatever
this setting says. Keys the organ does not have (a short octave: the bass C#,
D#, F#, G# carry the recording of a neighbouring key) are recognised by
themselves; they are retuned like any pipe off its key, and the program
raises the next setting by itself when they need more.

### Replace pipes off by more than

How far a pipe's recorded pitch may lie from its key before the pipe counts
as a faulty sample (default 200 cents). Beyond it the pipe is switched off
and filled from its neighbours; its thumb turns green and the tooltip says
so. Travels with the organ. A release or a velocity layer whose recorded
pitch lies further than this from its pipe's attack is not believed: it is
tuned like the attack.

### Release tuned to its attack by

Where the smpl chunks of a release and of the attack that sounded disagree,
the program checks their difference against the sound and, when the sound
says something else, follows the sound; the key's note name turns red and its
tooltip gives the figures. In a compound stop the ranks may differ, and one
release has one shift: the lowest rank that sounds clearly in both decides
(*The sound*, default). *The smpl chunks alone*: no measuring. New notes take
the change. Travels with the organ.

### Pipe detune

The share of every pipe's detune that is played (0-400 %, 100 % = as it is):
the scatter recorded in its sample around the tuning of its rank, and the
stop's random tuning error. 30 % is an organ tuned three times as closely,
0 % puts every pipe exactly on its rank's tuning, more than 100 % spreads
the pipes further. The temperament and the pitch of a rank and a celeste's
beat are not touched. New notes take the change. Travels with the organ.

### Pipe coupling: detune left after the pull

With *Allow Pipe Coupling* on, a pipe starting while others sound is pulled
towards its rank's tuning: its detune shrinks within a second or two to a
random share between 0 and this of what it was (default 20 %); a pipe starting
while a unison, octave, fifth, fourth or third of it sounds is pulled towards
the pure interval with those pipes instead (the thirds only a little), and they
move a little towards it. Celeste stops stay out of it. Travels with the organ.

### Pipe coupling: pipes left untouched

The share of starting pipes the coupling passes over - they keep the detune they
started with (default 10 %); 0 % pulls every pipe, 100 % none. Travels with the
organ.

### Pipe coupling: farthest pitch offset to pull

A sounding pipe pulls a starting one only when the pure interval with it lies
within this of where the starting pipe would otherwise settle (default
14 cents); pipes further apart stay apart. Travels with the organ.

### Attack cut fade-in

The fade-in of a pipe whose attack is cut by a negative [Attack per key](#attack-per-key)
value: the sample starts that far in and rises over this time (6 to 150 ms,
default 20). Too short clicks or sounds like an edit, too long softens the
speech. Travels with the organ.

### Attack cut: the cut beginning still sounds

On by default. A cut attack alone loses the chiff of the pipe. With this
switch the cut beginning of the sample is played too, together with the attack
that starts later in it: a third of the cut length in full, the other two
thirds fading to nothing. The chiff stays and the tone comes sooner. The cut is
rounded to whole periods of the pipe (half a period at most) so that the two
do not cancel each other; one more voice sounds for the cut length, and for a
moment the pipe may be louder than it was. Off: the beginning is gone. Travels
with the organ. A single key can go without it: the tick box under its name in
the [Attack per key](#attack-per-key) row.

### Voicing changes glide over

A sounding pipe whose stop volume or volume per key changes - a piston that
[holds the voicing](#combinations-hold-the-voicing-of-the-stops), a voicing
slider moved - glides to the new level over this time (default 150 ms; 0 = at
once). The time is for the sounding c1; a deeper pipe takes 1.5 times as long
per octave below it. Perspectives, attack settings and random tuning apply
from the next key. Travels with the organ.

### Release starts in the phase of its attack

On by default. A release sample starts up to one period of its
fundamental later, where it is in phase with the sounding pipe it fades into -
the two cannot cancel each other during the crossfade (a click or a gap at
the key's release, heard on high, nearly pure pipes). Off: the release starts
at its beginning. Travels with the organ.

### Short releases: crossfade no longer than their decay

On by default. A release that dies away within a fraction of a second (a dry
set) is crossfaded with its pipe in half of its own decay at most; the
*Release fade-out* and *Release fade-in* are made for wet sets. Only for stops
whose *Release xfade* stands at x1. Travels with the organ.

### Filled pipes: resampling quality

How a neighbour's sample is played at another pitch while no copy exists:
*Linear*, *Cubic interpolation* (images 20 dB lower), *Cubic + anti-alias
filter* (default; also removes what folds back on upward shifts, a low-passed
copy per such pipe). Real pipes are never touched.

### Filled pipes: transposition method

*Resampling*, *Pitch shift*, *Pitch shift + time stretch* (default) or *Phase
vocoder*: [The transposition methods](#72-the-transposition-methods). Switching rebuilds the copies (from the
cache when on); the sliders that do not apply are greyed out.

### Missing pipes: neighbours borrowed as a group

This many adjacent real pipes are taken as a group and transposed by the
group's width for the missing ones (1 to 12, default 12: every missing pipe
an octave transposition of a real one). Changing it refills every stop. In a
sparse rank neighbouring filled pipes take turns between the real pipes within
that width.

### Filled pipes: release length (pitch shift)

Pitch shift method: the decay of a filled pipe's release as a share of its
source's duration (25 to 200 %, default 100) - the room does not grow with
the pipe.

### Filled pipes: time stretch of the attack

Pitch shift + time stretch: how far the attack is stretched back from the
resampled length towards the source's (0 to 100 %, default 50, logarithmic).
Higher values fray the attack; lower it for a stop whose speaking turns rough.

### Filled pipes: time stretch of the release

The same for the release, both directions (default 55). Phase vocoder: a
release shifted upwards is stretched towards the resampled length.

### Filled pipes: release played from

A filled pipe's release copy is played from this many milliseconds in (0 to
300, default 140), skipping the start where the methods leave their worst.
Heard at once.

### Filled pipes: loop crossfade

The splice of the copies' loops as a share of each loop (0 to 100 %, default
40): a longer blend hides a seam that is not quite periodic. Raise it when a
held extension pipe bumps at every repeat.

### Filled pipes: release level matched to the source

On: a release copy plays at the level relation the source's release has to
its sustain. Off (default): at its own level.

### Filled pipes: loudness kept when pitch shifting

On (default): every shifted copy is brought to the loudness of its source.

### Filled pipes: keep the generated copies on disk (cache)

On by default: the copies are written to files and read back at the next
load - seconds instead of minutes. [The cache](#73-the-cache).

### Filled pipes cache: Empty the cache

The size of the cache and its folder, with *Empty the cache*: every file
deleted, built again when needed.

### Filled pipes cache: files of stops not loaded now

*Remove them* deletes the files of ranks not loaded now; the loaded organ's
stay.

### Filled pipes cache folder

*Choose...* picks another folder (a big drive); the files are moved there.

## 8.4 Console

### Interface size

Every window, button and text in per cent of the design size (50 to 300 %),
estimated from the screen at the first start; applied when the slider is
released.

### Divisions

How many manuals the console has (1 to 7; the pedal is always there).
Reducing it forgets the removed divisions.

### Combination pistons

The number of pistons in the combination row (0 to 10).

### Program windows

*One window* or *Two windows* ([Two program windows, screens, small
screens](#26-two-program-windows-screens-small-screens)).

### Melody/bass couplers: new extreme key only

On (default): a melody (bass) coupler couples a key only when it becomes the
new highest (lowest) key held. Off: the coupled note always follows the
extreme key.

### Melody couplers: legato grace time

On: the melody coupler waits a moment when the highest key changes in legato,
so a brief overlap does not make the solo stop jump.

### Load the last configuration at startup

Off by default. On: the configuration used last time opens at the start.

### Combinations hold the noise buttons

On by default: the buttons of noises (zimbelstern, birds, bell) are stored
and switched like stops. Off: a combination leaves them alone. The blower is
never part of a combination ([How a combination works](#how-a-combination-works)).

### Combinations hold the couplers

On by default. Off: a combination leaves the couplers alone.

### Combinations hold the tremulants

On by default. Off: a combination leaves the tremulants alone.

### Combinations hold the voicing of the stops

Off by default: a combination switches on and off, as on an organ. On: it
also stores and recalls the voicing of the stops and transmissions that are
on in it - stop volume, attack gain and time, random tuning, release
crossfade, the perspective boxes, volume / treble / attack per key, the
voicing of their recordings with a tremulant, and which rows of a stop folder
are on - so one combination can change
the colour and the strength of the same stops, which no pipe organ can. A
combination stored while this was off holds no voicing and changes none.

### Combinations hold the top row's sliders

Off by default. On: a combination also stores and recalls the global
sliders - master volume, pitch, the fades, release scaling, cutting and
"played from", attack minimum time and delay.

### Combinations hold the swell positions

Off by default. On: a combination also stores and recalls the position of
every division's swell.

### Combinations hold the tremulants' rate and depth

Off by default. On: a combination also stores and recalls the rate and the
depth of every division's tremulant.

### Combinations hold the temperament

Off by default. On: a combination also stores and recalls the target
temperament.

### An empty piston switches everything off

A combination with nothing on is empty. Off by default: an empty one changes
nothing. On: it is a general cancel, like *X* (the blower runs on).

### Show the Tutti button

On by default. Hidden, its MIDI assignment still works.

### Show the HR button

On by default: [HR](#hr---back-to-the-hand-registration) in the combination
row. Hidden, its MIDI assignment still works.

### Divisional combination buttons

*As large as the coupler buttons* (default) or *Small* - the size of the
[divisional combination](#divisional-combinations) buttons in every
division's heading.

### Load the last combinations file with the organ

On by default. The combinations file (all banks of pistons) last loaded or
saved with this organ is read again once the organ is loaded, on top of the
combinations the configuration carries. Off: the configuration's own
combinations only.

### Glow: a pressed button and a dragged stop glow for a moment

Off by default: the golden halo of the instruction video on every pressed
button and dragged stop.

### Tooltips: a hint when the mouse rests on a control

On by default. A hint comes up only while the mouse rests on a control -
never during a click, a turn of the wheel or a drag, and not again until the
mouse has left that place. Off: no hints at all; F1 over a control still
opens its chapter.

### MIDI learn: LEDs of the taught buttons

*On* (default): the state of a button taught by [MIDI learn](#64-midi-learn)
is sent back to the device it was taught from, by the taught message (on =
127, off = 0; a Novation Launchpad: the colour of the pad). *Off*: nothing
is sent - for a device that would play what it receives.

### Hide the top rows

Off by default. On: the top bar and the sliders' row leave the window, so
the combinations and the divisions have their room. A strip with a tab stays
at the top edge: the mouse on it slides the rows out over the console, and
they go again when the mouse has left them; a click on the tab keeps them
out. PANIC and the display stand in the combination row meanwhile.

### Top buttons and sliders in one row when they fit

Off by default: the buttons have a row of their own and the sliders theirs.
On: both share one row whenever they fit the window - switch off the
buttons and sliders you do not use.


### LibreOrgans folder

Where configurations live (`Documents\LibreOrgan\LibreOrgans` by
default): every import and save goes there, Load starts there. *Choose...*
picks another; the path stands after the button.

### Recordings folder

Where *Record* writes its files (`LibreRecordings` beside the LibreOrgans
folder by default). *Choose...* picks another.

### Sample and IR locations

The places the program looks for sample trees and impulse responses - every
folder and archive you ever chose, counted after the button. *Add folder...*
adds one.

### Sample and IR locations: the file

*Show* opens `Locations.txt` (one path per line; edit it with any text
editor, the program reads it at the next load).

### Sample and IR locations: forget the folders

*Forget* drops the folder lines; the archives chosen stay.

### Samples' base temperament

The temperament the samples were recorded in - found by itself when two
thirds of the ranks agree; set it by hand when they disagree or the set has
no pitch data. [Temperaments](#63-temperaments).

### Target temperament

The temperament the organ plays in. [Temperaments](#63-temperaments).

### Window size

The size of the main window, saved by itself. Information.

### Top bar

One switch per top-bar button: PANIC, Record, Stop List, Couplers,
Temperaments, Hide/Show all voicing, Perspective Patterns, Ignored Patterns,
One-shot Patterns, Stop-Merging, Load Voicing, Save Voicing, Load
Configuration, Save Configuration, Shut down PC, Unpack archive, GLOBAL RESET
([Top bar buttons](#21-top-bar-buttons)). A hidden button still fires from its learned MIDI
control. The button beside each switch does the same as the one in the top
bar.

## 8.5 Folder name patterns (one per line)

The three lists travel with the organ and belong to this computer as well:
every pattern you add is kept in `Patterns.json` beside the settings and
merged into every organ you load; a pattern you remove is removed there too.
The "?" of the pattern dialogs opens these chapters.

### One-shot stops (folder contains)

Folders whose name matches play once without looping (chiff, percussion,
bells). Defaults: Chiff, Chimes, Tubular, Celesta, Harp, Glockenspiel. A
pattern without a star matches anywhere, "\*x" the end, "x\*" the start.

### Ignored folders (folder contains)

Folders whose name matches are not loaded. Defaults: "output", "Traktur",
"mustr". A pattern for tremulant recordings ("trem", "\*_tr" of older
configurations) is taken out of the list by itself: those folders are
[recorded tremulants](#recorded-tremulants) now. Changed with an organ loaded, the next *Apply and reload* takes the
matching folders out of their rows.

### Perspective prefixes

One line per perspective: its name first, then its folder prefixes,
separated by semicolons ("Direct;01-dirMk2H-;dir-"). The name is what the
Stop List column and the audio route are called; the prefixes are cut off the
folder names. The order of the lines is the order of the perspectives
everywhere (the Stop List columns, the voicing boxes, the rows of the Audio routing):
reorder them here, or drag a column header in the Stop List. Prefixes found
in a set are added by themselves (prefix by prefix, your own lines are never
replaced; a prefix that means another perspective in this computer's list is
noted in Messages and the organ's own line applies); a perspective renamed in
the Stop List (double-click the column header) renames the line. A Hauptwerk
definition's ranks without a perspective in their names take these prefixes
at the import too. A prefix needs a letter: a number alone ("02-") is never
kept - it would take every folder that begins with it. "such" and
"suchy" in a prefix mean Dry.

## 8.6 Division sections (Pedal, Manual I ... Manual VII)

One collapsed section per division, the same settings as the Divisions
dialog.

### Stops and sample folders

The folder trees of this division and *Stop building...*, which opens the
Stop List.

### Shown in window

Which program window shows this division; *Window 2* opens the second window
when it is not open yet.

### Division alias

The division's own name beside its numeral ("I. Hauptwerk"); empty = the
numeral alone. The same field stands beside the numeral in the Divisions
dialog, and a double-click on the name in the division header edits it.

### Played by

The keyboards that play this division, each learned by pressing a key of it
(the button, or a right-click on the keyboard icon of the header). A division
may have up to five; a key held on several sounds once. A keyboard may play
several divisions. "Any device" - a keyboard's channel from every MIDI input -
is chosen on the keyboard's card in [MIDI hardware](#67-midi-hardware).
A keyboard that the system lists as two MIDI inputs is heard once.

### Keyboard layouts

Which keyboards play which division, stored as a whole - for a player who
wants the Great on the first manual today and on the second tomorrow. Right
click on a division's keyboard icon (or the button *Played by*) > *Keyboard
layouts*: store the present keyboards as layout 1, 2 ... (eight at most),
recall one by its line, or learn a switch that recalls it. In
[MIDI hardware](#67-midi-hardware) a switch can be *Keyboard layout N* or
*Next keyboard layout*; its LED is lit while that layout holds. Nothing else
of the organ changes. The layouts belong to this computer.

### Ignore MIDI velocity (organ keys)

On by default: every key is a full stroke - no velocity fade-in or treble
cut, always the top velocity layer. Off for a stop with velocity layers you
want to play by touch.

### Bass octave layout

*Standard*, *Short octave* (E sounds C, F# D, G# E), *C D D# ...*, *C D E
...* for historic bass octaves.

### Bass octave layout follows MIDI transposition

Off: the layout sits on the keys MIDI 36 to 44 as the keyboard sends them.
On: it moves with the MIDI transposition and sits on the keys that play the
division's lowest octave. No difference with the *Standard* layout or a
transposition of 0; the keyboard drawing of the Divisions dialog shows where
the layout sits.

### Divisional combinations hold the couplers

Off by default: a [divisional combination](#divisional-combinations) leaves
every coupler alone. On: it also stores and switches the couplers played
from this division's keyboard. (How many buttons the division has is the row
*Divisional combinations* above it.)

### MIDI transposition

The keyboard plays this many semitones away from what it sends (-24 to +24).

### Compass

*Compass from* and *Compass to*: the division's lowest and highest key
(defaults: pedal 36 to 67, manuals 36 to 96). Pipes a stop lacks inside the
compass are filled from neighbouring pipes. Keys outside it play nothing on
this division - they are free for another division on the same MIDI channel
(two divisions with different compasses split one keyboard) or for MIDI
learn. The compass counts after the MIDI transposition; the keyboard drawing
of the Divisions dialog shows the keys it takes.

### Swell pedal controller

The controller learned for the swell (right-click the swell bar). Information.

### Swell: maximum attenuation when closed

How much quieter the division is with the box closed (0 to 60 dB, default
13).

### Swell: shutter inertia (settling time)

How slowly the shutters follow the pedal (50 to 2000 ms, default 300).

### Audio and effects

*Audio routing...* opens the [Audio routing](#audio-routing): the sound
cards, the output channels and the [Effects](#53-effects) of the division's
routes (the division volume among them) are set there, nowhere in this editor.

### Random tuning error of pipes

(The Divisions dialog says *Allow Random Tuning Error*.) On: the pipes get
the small random detune set per stop (*Random pitch error*).

### Pipe coupling (detuned pipes pull together)

(The Divisions dialog says *Allow Pipe Coupling*.) On: the pipes of the same
pitch sounding together pull each other into tune a little, as on one chest.

### Tremulant rate

2 to 11 Hz (default 4.4).

### Tremulant: recorded samples

The tick *Recorded tremulant (N Hz)* of the division's tremulant - see
[Recorded tremulants](#recorded-tremulants). On: each stop recorded with this
tremulant plays its recording whenever the rate stands at the speed it was
recorded at (the tick in the Divisions dialog is orange then); at another
rate the model plays. Off: the model plays, the rate stays. Shown only while
the organ holds such recordings.

### Tremulant depth

The pitch modulation, 0 to 50 cents (default 6); the strength wanders between
60 and 100 % of it.

### Tremulant pitch drop

A running tremulant takes wind: the pipes it shakes sound this much lower all
the time it is on (-20 to 0 cents, default -1); the modulation swings around
that.

### Tremulant phase drift between ranks

0 to 360 degrees (default 260): with 0 every stop dips at once, with a large
value a full registration shimmers.

### Wind: depth (maximum pitch sag)

How far the pitch sags with the wind at its lowest (0 to 150 cents, default
15, the pedal 20); 0 switches the wind model off for this division. A stop
draws air by the size of its pipes: a 16' twice an 8', a 32' three times, a
4' nearly as much as an 8', a 2' half - so the pedal and the deep stops shake
the wind most.

### Wind: oscillation frequency

The bounce of the bellows after a key stroke (2 to 15 Hz, default 7.5).

### Wind: number of oscillations

How many die away after a stroke (0 to 20, default 7; 0 = a stroke leaves the
wind without any ringing). The ringing is one swinging of the bellows: a
stroke that lands in its phase strengthens it, one in antiphase cancels it -
a staccato of about half the wind period shakes the most.

### Wind: oscillation strength

The impulse a key stroke gives the wind (0 to 100 %, default 40). A release
kicks back with 75 % of it; a key struck or released while another is held
kicks half; keys struck together are one stroke; the swing never exceeds the
depth - the bellows has its end positions.

### Wind: sag settling lag

How long the pressure takes to settle after stops or keys change (100 to 400
ms, default 255).

### Wind: also affects divisions

The other divisions fed from this wind: they receive half of this division's
sag.

---

## 8.7 Plug-ins (VST3)

### Plug-ins

*Scan* looks for VST3 plug-ins (Audio Units too on macOS) in the system's
folders and the ones you added, behind the playing - nothing waits for it.
Each plug-in file is tried in a process of its own and given 8 seconds: one
that crashes there or does not answer is refused and never loaded into the
program. A file is scanned again only when it changed. What is found is
offered by the **+** of an effects chain
([Plug-ins in the chain](#plug-ins-in-the-chain)).

### Plug-ins: the list

Every effect plug-in found, by maker, and every plug-in file refused, with
the reason.

### Plug-ins: the refused once more

Scans the refused files again and gives each 60 seconds - for a plug-in that
is merely slow at its first start (a licence check, a large collection in
one file).

### Plug-in folders (one per line)

The system's own plug-in folders are always searched. Folders of your own go
into this list, one per line - type them, or use *Add folder...* below it.
Press *Scan* afterwards.

## 8.8 Noises

What they are: [6.6 Noises](#66-noises).

### Noises on

Every noise of the organ on or off. Travels with the organ.

### Noises volume

The level of all noises against the pipes (-30 to +12 dB), on top of the level
the definition gives each of them. Travels with the organ.

### Key noises follow the couplers

Off (default): a key's noise is heard once, on the keyboard that is played.
On: every division a coupler reaches adds the noise of its own key.

### Noises window

Opens [The Noises window](#the-noises-window), as the top bar's Noises button
does.

### Noises of a folder

Without a definition: reads a folder of noises by the names of its folders -
the perspective, the moment (atk / rel, on / off, down / up, pull / push), the
kind (keys, drawknobs, couplers, tremulant; anything else becomes a button
named after its folder) and the division. It is a guess; what the names did
not tell is put right in [The Noises window](#the-noises-window). Drawknob
noises are given to the buttons at random.

What was added is framed in the Noises window, with a line under the table
that says what happened - also when nothing was added, and why. A tremulant's
noise whose folder names no division goes to the first tremulant that has
none; add the folder again for the next tremulant (one recording on several
tremulants sounds once).

### Noises of this organ

*Remove* takes every noise out of the configuration. The files stay on the
disk.

# 9. Messages, the activity log, reporting a problem, licences

## 9.1 Messages

What the program has to tell after an action - a tree found, folders
replaced, what a merge did, what the load left out - no longer interrupts
you with a box: the texts are collected quietly under **Messages** in the
*About & licences...* window (the entry above the manual), and a button
*Messages: N new* in the top bar opens that entry while some are unread. Questions,
warnings and the polyphony report still come as boxes.

## 9.2 The activity log

Everything the program does at a coarse level - devices opened, divisions
loaded, builds of the copies, the memory and disk figures of every load - is
noted in `CrashLogs/activity.log` in the settings folder ([Where the files
are](#14-where-the-files-are)); a crash writes `crash-<date>.txt` beside it, and a window that
answers nothing for eight seconds records where it was waiting.
`settings.json` is the state of the program, `settings-<date>.json` the
snapshot of each of the last seven days; if the program crashes at every
start, move `settings.json` away and it starts clean.

## 9.3 Report a problem

*Report a problem...* at the top of the Configuration Editor asks what
happened - a few words are enough. *Create the report and open GitHub*
writes **one file, `logs.zip`**, into a folder of its own
(`Reports\LibreOrgan-report-<date>` in the settings folder): the activity
log, the crash reports, `settings.json`, the last self-test, `system.txt`
with the computer and every audio route, and pictures of the program's
windows and dialogs, taken by the program itself (the Audio routing always,
open or not) - no samples. *Add screenshot files...* is optional: picture
files of your own, if you have any. Then it opens the GitHub form in your
browser with its fields filled in and the folder beside it.

**Drag `logs.zip` into the field "Logs" and submit.** That drag is the one
step no program can do for you (GitHub takes files only that way); without
the zip a report gives nothing to work from. A free GitHub account is
needed; the report is public. If GitHub lands elsewhere after the sign-in,
*Open the GitHub form* in the program's message opens the form again.

## 9.4 Free software, licences, platforms

LibreOrgan Sampler is free software under the GNU GPL v3; the source is on GitHub
and every release is built there. *About & licences...* shows the program's
licence and those of the software it contains: JUCE (AGPLv3), the Steinberg
ASIO SDK (GPLv3 option; ASIO is a trademark of Steinberg Media Technologies
GmbH), Signalsmith Stretch and Signalsmith Linear (MIT), libarchive and
unarr for the archives. Builds: Windows 10/11 64-bit; macOS 11+ (Apple
silicon) and 10.11+ (Intel); Linux x86-64 with glibc 2.38 or newer.

---

# 10. Technical details

The chapters above link here. Nothing in this part is needed to play.

## 10.1 The smpl chunk and the file names

The smpl chunk is a small block inside a WAV file that samplers use; most
audio editors can write it. LibreOrgan Sampler reads: *MIDI unity note*
(dwMIDIUnityNote, the recorded pitch rounded DOWN to the nearest MIDI note),
*MIDI pitch fraction* (dwMIDIPitchFraction, the offset above it as a fraction
of a semitone, 0 to 2^32-1 for 0 to 100 cents - always positive: an A4 four
cents flat is coded as G#4 plus 96 cents), and *the loops* (the loop list's
start and end in frames; several loops allowed, the type ignored). Unity note
and fraction give the exact recorded pitch, from which the tuning, the
temperament, the footage and the celeste detection follow. The chunk is
checked against the sound and a file without one gets its pitch from the
sound ([Measure the pitch of every pipe from its sound](#measure-the-pitch-of-every-pipe-from-its-sound)); a file without
loops plays to its end and loops as a whole.

File names: the MIDI key number first, optionally a note name (036.wav,
036-C.wav, 059-B3.wav). Several files of one key are round-robin variants
played in turn, whatever else the name carries (`036_1.wav`, `036-C_bis.wav`);
a two- or three-digit suffix after an underscore at the very end is a
velocity layer (`036-C_bis_070.wav`: a variant inside layer 070). The release
folders: `rel500` (also `rel_0500`, `rel-500`, `release 500ms`) for keys held
up to 500 ms, `rel1500` up to 1.5 s, plain `rel` (= `rel99999`) for the rest,
files named like the attacks.

Folder names: the stop's label is built from the folder path; a folder nested
inside a folder of the same name (perspective prefix, footage and an L/R mark
aside: "02-direct-HW_Bl.Flute" inside "HW_Bl.Flute2") adds nothing. A single
L or R right after the footage or at the end ("AB_quintaton16L" +
"AB_quintaton16R") marks the two halves of one stop; a rank count ("Mixtur4x",
"Zimbel3") is no such mark. A mutation written without spaces ("Nasard 223",
"Terz 135") is read as 2 2/3', 1 3/5'; the organ builders' shorthand "3",
"6", "12", "1 1/2" means 2 2/3', 5 1/3', 10 2/3', 1 1/3'. A folder named after
its sibling or parent with "tr" or "trem" appended is the tremmed recording:
no stop of its own in any scan, but a row of the second level under its stop
([Recorded tremulants](#recorded-tremulants)); a folder a Stop List row names
explicitly is loaded whatever its name.

The transposition a folder gets by itself: the mode of (recorded pitch - file
number) over the pipes against the footage in the folder's name, when three
or more samples agree by 70 % and the difference is two semitones or more.
Stops with no footage in the name stay at 0.

## 10.2 How the footage of a stop is measured

The footage shown as "Orig. Pitch" is the first harmonic the lowest pipes
really carry, measured on the audio (65 536 frames from 0.3 s in, the first
harmonic within 34 dB of the strongest). A recording loses the fundamental of
the deepest pipes - a 32' C at 16 Hz has it 50 dB under the second harmonic -
so when the lowest pipe sounds below 45 Hz the pipes 6, 7, 9, 10 and 12
semitones above are asked whether they have a clear fundamental; two of them
suffice and the stop keeps its 32'. A mixture has no fundamental on any pipe
and keeps its first sounding harmonic, hidden breaks included; the higher
pipes never decide the harmonic number.

## 10.3 Where the program looks for folders

A configuration names its trees relative to its library root
(`OrganInstallationPackages/003135/pipe/HW` with the root's name) and an IR by
its path inside the library or by its full path. At a load each is looked for
at the path it had; then under every sample location:
`<location>/<root name>/<path>`, `<location>/<path>`, the last one to three
parts of the old path, and one level around every location (the folder above
and its first subfolders); then beside the configuration file (also the
folder the file was chosen from when a copy is loaded); then, on a computer
with no location yet, by the root's name at the top of every fixed drive,
under every first-level folder and in the Hauptwerk layout
(`<folder>\HauptwerkSampleSetsAndComponents\<root>`). A tree never takes
another's place by its last folder name alone - only by the same path below
the root. What is found is taken silently and the root noted as a location;
the list is `Locations.txt` (the folders, and the archives you chose - only
those are read, never another archive lying beside them).

**You decide which storage wins.** `Locations.txt` has a marker line. Write
your own lines **above** it - folders and `.rar` archives, one per line: they
are looked through from the top before anything else, and the first place
that holds an organ's sample folders is the one it plays from (copy an organ
to a faster disk, put that disk first, and every configuration takes it from
there). A folder line also stands for the archives lying in it, but never for
all of them: only an archive whose name resembles the organ's (or one read
before) is opened, so a folder of hundreds of archives costs nothing. A line
that starts with `!` forbids a place: nothing is ever read from
it. Then come the configuration's own folder, the lines the program remembered
by itself (it writes only **under** the marker and never changes yours) and
the drives - among these the fastest source wins, whatever their order in the
file: unpacked folders on NVMe, then archives on NVMe, then archives on
another SSD, then unpacked folders there, a hard disk, a network folder (on a
computer with few cores unpacked folders come before archives - see
[10.12](#1012-rar-archives-how-they-are-read)); your own lines keep your order. The log names
the place a tree was taken from, its kind of disk and the speed counted on.

A clicked folder ([Sample folders not found](#sample-folders-not-found)) is searched from itself and up
to four ancestors for the longest tail of the missing path that exists under
it; the tree found must hold at least one of the stop folders the rows
expect, else the box refuses it; the other missing trees are looked for at
the same place under the new prefix, then by their tails.

The relocation of a whole library: keep every tree of an organ under one
root; the root's parent is what the program remembers. The LibreOrgans
folder can be moved as a whole: nothing in it points at its own place.

## 10.4 Hauptwerk import rules

LibreOrgan Sampler does not load a Hauptwerk organ definition: nothing of it runs
here, and the program would have no use for it - the organ is built from the
sample folders, exactly as from a tree loaded by hand. A definition is read for
two things only, where the sample folders are and how the stops are arranged in
the divisions. From that LibreOrgan Sampler deduces the microphone perspectives and
the relative volumes of the stops, the divisions and the pipes: that is its
own computation, beyond the definition - Hauptwerk knows neither perspectives
nor relative volumes, it has absolute pipe levels and "stop-ranks" only. The
pipes, their pitch, footage, tuning and loops come from the folders. What
follows is how that arrangement is read.

What the definition gives: the keyboards in their order (the pedal first)
with their key ranges - a division of ours is a keyboard, and every Hauptwerk
division a keyboard's keys reach through the definition's switches joins it
(ventil-conditioned ones included; a division reached from several keyboards
goes to the one with the most keys; a floating division no keyboard reaches
without a coupler is placed stop by stop where the name says); the stops
with their sample folders (stop > StopRank rows > ranks > pipe folders); the
perspectives from the rank names ("Front A (direct): ..." -> Direct, the
folder prefixes learned into the patterns); the compass of every stop from
its own rows (keys outside switched off in the voicing, no fills); the
per-pipe levels, split in three - the median of a division's perspective
becomes the route volume, the median of the rest the stop volume, the
remainder the per-key voicing; the tremulant rate (the middle of its range);
the couplers the definition has that exist in our catalog, and only those
shown; the general crescendo (one stage per Hauptwerk combination "Cresc...",
spread over our steps when more than 60); the stops' places on the jamb page
with the most drawknobs (columns and rows copied).

Ownership: a rank several stops play belongs to the stop whose name it
carries, else the stop playing it straight over the whole division, else the
one with the most keys. A stop with ranks of its own is loaded from them; a
stop with none becomes a transmission of the owner it borrows the most keys
from, with that shift ("P. Tuba 4" = the Tuba 16' shifted). A folder is never
loaded twice. A stop with several ranks in one perspective (a left and a
right component) becomes a stop folder with one child per rank. Ranks
without release samples make a one-shot stop; a stop whose release crossfade
lengths (around A4) are 1.5 times the organ's usual or more gets the voicing's
[Release crossfade](#release-crossfade) multiplier. Tremmed ranks and the noise
ranks (blower, action) are left out; combinations, wind, displays are ignored.
Encrypted sets (.hbw/.hbx) refuse the import.

Names: a row is named after its stop folder as it stands on disk, with the
definition's perspective prefix cut off ("Re_Principal32" becomes
"Principal32" when "Re_" is the Rear prefix; a division mark like "Ped_"
stays); the Hauptwerk stop name becomes the alias, without its footage (the
caption's footage is the sounding one). A configuration whose rows an older
import named with the prefix is renamed the same way when it loads, every
reference along (voicing, grid, combinations, crescendo, MIDI); a note in
Messages says so, and Save Configuration keeps the new names. A capital follows a division mark
("P. Trombone 16", "G.O. Trompette 8", "ped subbass" -> "Ped Subbass").
Transpositions come from the definition's pipe notes against the file names
("024" on key 36 gives -12). The configuration goes into the LibreOrgans
folder as `<organ>.json`; the folder above `OrganInstallationPackages` is
noted as a sample location. An import report with everything the plan
decided is written to `ImportReports` in the settings folder.

## 10.5 The tuning gate of a perspective join

Two folders are the same pipes in two perspectives only when their files
carry the same tuning: the smpl chunks (unity note and fraction) of the
same-named files - eight per folder, spread from the lowest pipe up - must be
equal within 0.02 cent on at least two thirds of them and on three files at
least. A foreign pipe never matches a fraction bit for bit; a producer's
retouch of a few headers does not refuse a real perspective. A folder with a
degenerate smpl (no chunk, few distinct values, every fraction 0) is compared
by its measured pitch instead (the four lowest files, within 2 cents). The
name rule before the gate: the whole stem after the prefix must be equal
("HW_Principal8" is not "Principal8"), the base folder's head a known
perspective prefix, and the new head on three folders at least. The log
says for every pair "Tuning gate: ... the same pipes / NOT the same pipes".

A head is a perspective only when the same stems exist under another head
(and the gate agrees) or when it carries a perspective word (dir, dif, rea,
far, near, close, dry, wet, front, ab, ortf ...); a lone head such as "HW_"
or "Ped_" is a division mark and never becomes a perspective.

## 10.6 Memory and the loading stop

Before every stop (and every 32 files inside a large one) the loader looks at
the memory and stops when any sign says it is short: less free than the
reserve (512 MB or a sixteenth of the installed memory, 2 GB at the most), the
program's footprint within the system's share (up to 16 GB installed: 1.5 GB
or a fifth, 1 GB on 4 GB and less; above: what the system and the other
programs held when the load began, plus the reserve), the program swapped out
by more than 256 MB since the load began (on macOS the compressor growing that
much while less than twice the reserve is free; on Windows 1 GB of the program
taken out of its working set), the macOS kernel reporting memory pressure, or
on Windows the commit limit (RAM and page file together) nearly reached. The
samples never count on the page file: the loading ends while they are all in
the RAM, and on Windows every loaded sample is locked there - the system
cannot move it out of the RAM afterwards. The room the copies of the filled pipes will take is left free while
the samples load, and the copies themselves stop at the reserve. macOS keeps
the sixteenth and the fifth at every size. The stops loaded so far make the
instrument; a stop cut in the middle of its files is dropped whole and named
in the message; the pool keeps them. A stop whose samples the program holds
already (a reload) is adopted whatever the memory says. The copy build of
the filled pipes stops the same way. Before the load the WAV bytes of the
trees are estimated against the free memory and a warning is logged; the
load is never refused.

The "free" figure: Windows' available physical memory, Linux's MemAvailable,
macOS's free and inactive pages. The *RAM GB* cell and the figures of a
portable save are the process (Windows: the larger of working set and
private bytes; macOS: the physical footprint; Linux: resident + swapped).

## 10.7 RAM: the storage options measured

One organ, 53.9 GB of 32-bit float WAV, the whole program with the copies of
the filled pipes:

| Storage | Rate on loading | Releases | Packing in RAM | RAM |
|---|---|---|---|---|
| 32-bit float | 48 kHz | full rate | off | 83 GB |
| 32-bit float | 48 kHz | full rate | on | 29 GB |
| 16-bit | 48 kHz | full rate | off | 49 GB |
| 16-bit | 48 kHz | full rate | on | 15 GB |
| 16-bit | 48 kHz | half the rate | off | 32 GB |
| 16-bit | 48 kHz | half the rate | on | 12 GB |
| 16-bit | 32 kHz | half the rate | on | 8 GB |

A published configuration's README states the least RAM the organ takes with
every saving option (measured when saved so, else estimated from a sample of
the loaded pipes), and INDEX.md lists it. Loading takes markedly longer with
packing (about 2.5 times) and with half-rate releases (every release through
the sinc filter); a cold load runs at the disk's speed (about 500 MB/s from a
SATA SSD), a load from the page cache many times faster - never compare the
two.

## 10.8 The polyphony measurement

What it does: the level down to -52 dB, the limit out of the way, the attack
minimum time and delay off, two seconds of idle listening; every stop
engaged (every button of the grid, transmissions included); keys struck
again and again on every division over its own compass, one key twice a
second at first, more keys and a faster rate whenever the voices stop rising
(up to every key, 16 strikes a second); the target raised in steps of 2000
(a tenth above 20 000), each reached target held four seconds and judged
clean when every callback of the busiest device stayed within the
*Measurement limit of DSP power* and the driver never called late; the first
breakup narrowed down by keys, by rate and finally by the share of stops
engaged, so that the result is what the computer renders, not the last
coarse step. Below 1000 voices the result is taken as measured. When all
keys at the fastest rate produce no more voices and the sound stays clean,
the organ itself is the limit. Afterwards the level glides up at 26 dB/s
after a short hold and the new limit takes effect once the tails are gone.

The report's *Advanced analysis*: the audio routes as they ran, the CPU of
the render cores (16 threads busy on a 32-thread
processor are 100 %), the lane utilisation of the pool, the kernel's
nanoseconds per voice and frame from cache and from RAM with the ceiling
that gives at this buffer, the cost of one voice per block in its parts
(bookkeeping, spans, kernel, tone filter, unpacking), the callback split into
a fixed part per block and a part per voice, and the device thread's own
profile: own render, waiting for the lanes, mixing, IR hand-over,
bookkeeping, the longest route callback of the run and the latest a lane
joined a job. On Linux the CPU governor, on Windows the power plan.

What moves the figure: the buffer size first (two cores: 1000 voices at
256, 2300-2900 at 512, 3100-3800 at 1024; sixteen cores: 49 000 / 64 000 /
74 000 - compare runs at one buffer only); the device path (Linux: measure
on the card's direct ALSA device or JACK, not on PipeWire's default output;
Windows: ASIO or one Windows Audio device for all routes); *Compress samples
in RAM* halves the figure (the unpacking runs with AVX2 where the processor
has it, and the kernel still reads the unpacked pieces slower than a plain
sample); *Full kernel from* on a processor without AVX2
divides it by two to five; two-core laptops scatter by a third between runs
(take the median of three); Aggregated WASAPI renders every route on its own
thread (a big organ over fifteen routes measures like ASIO, the whole organ
on two routes is bound to two cores).

What it cannot see: a dropout made after the program's buffer - the
system's shared mixer with many streams on one endpoint, a USB card starved
by the system, an endpoint's "audio enhancements" boosting every quiet stream
- leaves the run clean and the sound not. Such a case shows in the activity
log as "Audio callback anomaly: ... no callbacks" for a route, or not at all;
the cure is the device layout (one driver for everything, ASIO where there is
one, no unused routes left open on the same endpoint), never the limit. The
DSP cell can read lower than the limit when the run ends: it shows a fading
peak, the judge takes the single longest callback.

## 10.9 Retune buses and the full kernel

A pipe is retuned by its own recorded deviation (its rank's smpl pitches),
the temperament of the played key, the random detune, wind and tremulant,
and the transposition of its transmission - every pipe and every rank for
itself, which is why two perspectives recorded with a real tuning difference
are each pulled to the same pitch with *Set diapason a1 = 440 Hz* on, and
keep their difference with it off. The common part of a large retune (a1 = 440 Hz on an
organ at 409 Hz, a big global pitch) is not played by speeding every pipe up:
the route's voices of that retune are rendered into a bus and the bus is
resampled once with a proper sinc filter into the route's output, so the
pipes keep their recorded speed and the images of the cheap kernel stay
away. Up to three buses per route, joined within 6 cents. The cents that
stay in the pipes themselves (temperament, detune) play through the linear
kernel, or through the 16-tap sinc with phase interpolation above *Full
kernel from (sounding pitch)*; the sinc also serves the first 1.3 s of a
half-rate release and the loop splices of the high pipes. 32 or 36 kHz
storage is no retune: its images stay.

## 10.10 The discontinuity detector

A jump is counted when the step from the last sample of a block to the first
of the next is more than twelve times the mean step of this and the previous
block, above -74 dBFS, and the previous block was not silent (a chord
starting on a silent route is not a click). Counted per route after the pool
render (stage 0, the sharpest: with IR reverb on the route the wet masks a
small dry step at stage 1), after separation, reverb and clip (stage 1), and
per device callback on the driver's buffer, on the route's own channels only.
The log line names the route, the stage and the lanes that rendered without a
scratch buffer; the counters reset after a render gap, a device start or a
mute. It costs a few microseconds per period; a 15-route organ at idle pays
about 7 % of a 512-sample period for it.

## 10.11 The render pool and the threads

The routes of one device are one stream: the driver's callback calls every
route in turn, each route's voices become one job of the render pool, the
device thread and the workers take chunks of it (lanes), the device thread
merges their scratch buffers and mixes. The IR convolution of a route runs as
a pool task posted by the last route of its group and joined by the first
route of the next block, so it takes render time but never piles up on the
audio thread. The workers wake ahead of every period (the cadence is known)
and the device thread takes no more voices at the tail of a job when the
lanes still at work would finish them sooner. The workers and the control
thread (MIDI, attacks and releases, finished voices) run at audio priority:
Windows THREAD_PRIORITY_HIGHEST with MMCSS, Linux SCHED_FIFO when allowed
(the log says "Render worker: SCHED_FIFO" or "REFUSED" with what to allow),
macOS a time-constraint thread; a real-time thread waiting for another never
yields the core (under SCHED_FIFO that starves the window thread). On one or
two cores the device thread yields while it waits and the lanes take small
chunks. On Windows, a processor without hyper-threading (a worker for every
logical processor) keeps an eighth of its processors free of waiting workers
for the sound card's driver and the system: the workers beyond that sleep
between jobs and join the large ones only. And when a job does not close
within 0.6 ms of its last voice being taken - the thread that holds it has
lost its processor - the idle workers stop waiting and sleep, so that it
gets one back at once. The polyphony measurement judges a driver that hands
its blocks over in bursts (ReaRoute behind a program on the Windows sound
system) by the cycle of the bursts, heard in its two idle seconds. The kernels: AVX2 (eight frames a step), SSE2 and NEON (four), scalar;
the self-test (`--kerneltest`) checks every kernel against the scalar code and
prints its speed.

## 10.12 RAR archives: how they are read

The program keeps its own index of every archive you choose (a walk of the
headers, cached under `ArchiveIndex` in the settings folder, keyed by the
first volume's size and date; a minute for 18 000 headers on a hard disk,
seconds on an SSD): the files with their volumes and pieces. A stored file
is read straight from the volumes; a packed one is unpacked from its own
bytes alone, so the loader reads files in parallel (100-120 MB/s per thread
packed, 1 GB/s stored); a solid archive is read in sequence. RAR 4 and RAR 5,
multi-volume sets (.partNN, .r00), recovery records, unicode names;
encrypted archives are refused. Archives packed with PPMd or old filters go
through a second reader (unarr) after the first fails, logged once. A
configuration never names an archive: every path is a disk path, and a folder
that is also on the disk wins over the archive unless your own lines of
`Locations.txt` put the archive first.

**Archives or unpacked folders - which loads faster.** Unpacking is the
processor's work, about 50 MB/s of sound per core, so with a fast disk the
processor is the limit and unpacked folders win. Measured on a 16-core
computer with an NVMe disk, an organ of 66 GB of WAV (94 GB unpacked with
everything, 57 GB as archives), the system's file cache emptied before each
load: from the unpacked folders 51 s (1.36 GB/s), from the RAR archives 80 s
(0.86 GB/s, every processor thread unpacking, the disk nearly idle). A second
load of unpacked folders comes from the system's memory and is faster still;
an archive gains nothing there. From a SATA SSD the same unpacked folders
took 163 s (0.41 GB/s: there the disk is the limit) and the archives 102 s.
Archives pay where the disk is the slower part - on a SATA SSD already, all
the more on a hard disk or a network folder: fewer bytes are read - and
where room is short (about 40 % less). The fastest loading: unpacked folders
on an SSD, and enough RAM for the system to keep the files in memory between
loads. The storage choices of the load box change the RAM an organ takes,
hardly the reading.

## 10.13 Files written by the program

In the settings folder ([Where the files are](#14-where-the-files-are)): `settings.json` (this
computer: devices, MIDI, the editor's machine settings, the last
configuration) with `settings-<date>.json` snapshots; `Locations.txt`;
`Patterns.json`; `ArchiveIndex/`; `FilledPipesCache/` (or the folder chosen);
`CrashLogs/activity.log` and `crash-<date>.txt`; `Reports/`;
`ImportReports/`; `Shutdown rescue configuration.json` after *Shut down PC*
without a file. In the LibreOrgans folder: `<organ>.json` and its
`.json.bak`, `Publish/` with the exports, `../LibreRecordings` by default.
A configuration file holds only what the instrument uses now - the divisions
in use, the routes that exist and their settings; a route no stop plays
through has no tab and no device. Paths are stored with "/"; every path under
the library root is relative, only a tree outside it absolute. The voicing is
saved automatically and with the configuration; *Save Voicing* / *Load
Voicing* exchange it as a file. `MidiPanels.json` holds the MIDI panels of
this computer.

## 10.14 The MIDI panels on the wire

Only what Hauptwerk-compatible hardware already understands is sent - the
names, the "clear" message and the status messages are Hauptwerk's own, as
Tabula Magna and similar hardware read them:

- **A switch's state**, by the message set for its LED: note on / note off,
  control change 127 / 0, or an NRPN as four control changes (99 and 98 the
  number, 6 the value 127 or 0, 38 the value again). It is sent when the
  state changes, whoever changed it.
- **A name**: `F0 7D 01 <address - 1, low 7 bits> <high 7 bits> <colour>
  <32 characters> F7` - two lines of sixteen, plain ASCII (letters with marks
  lose their marks). Colours: 0 off, 1 white, 2 red, 3 green, 4 yellow,
  5 blue, 6 magenta, 7 cyan.
- **Clear every display**: `F0 7D 02 F7`, before everything is sent anew.
- **Status variables**: `F0 7D 1B <id> <value> F7` (0-127), `F0 7D 1A <id>
  <four bytes of 7 bits, high first> F7`, `F0 7D 19 <id> <16 characters>
  F7`. Sent: 0 organ name, 4 combinations file, 7 temperament, 20 combination
  number, 28 pitch in cents, 29 master in tenths of a dB, 30 polyphony limit,
  33 Set, 35 recording, 38 everything ready, 40 loading in per cent, 41 and
  65 master, 47 and 64 crescendo, 48 to 50 level / polyphony / processor
  (0 fine, 1 high, 2 over), 58 crescendo on, 84 loaded, 85 loading, 86 MIDI
  running.
- **Ready for the amplifiers**: `F0 7D 1B 26 01 F7` when everything is ready,
  `F0 7D 1B 26 00 F7` first of all at the end.
- **A Novation Launchpad's pad** (*LEDs* set to its colours): a note on - or
  a control change - on channel 1 whose velocity (value) is the colour.
  Mk2, X, Mini Mk3, Pro: 0 dark, 3 / 1 white, 5 / 7 red, 21 / 23 green,
  13 / 15 yellow, 45 / 47 blue, 53 / 55 magenta, 37 / 39 cyan (on / off).
  The first Launchpads: 16 x green + red + 12 with green and red 0 to 3.
  Before everything `F0 00 20 29 02 <0C, 0D, 0E> 0E 01 F7` (programmer mode
  of X, Mini Mk3, Pro), at the end the same with `00` (live mode).

LEDs go first, then values, names, meters; of two messages for one thing
waiting, the newer replaces the older. With *DIN cable speed* no more than
3125 bytes a second are sent. A message that returns from the panel's own
port is not acted on.

## 10.15 Sample folders retuned on the disk

For the maker of sample folders. The program can write the tuning it plays
into the files themselves - **the files are replaced, keep a copy**. It is
started from the command line, with no other LibreOrgan Sampler running:

- `LibreOrgan.exe --retune "<configuration>"` - a dry run. The configuration
  is loaded, everything is computed and reported, no file is touched.
- `LibreOrgan.exe --retune-write "<configuration>"` - the files of the
  folders the configuration uses are replaced. The program closes at the end.
- `LibreOrgan.exe --retune-bake "<configuration>"` - the same, and the
  voicing goes into the files: the stop's volume, volume and treble per key,
  attack gain and time, attack per key - a cut attack begins that far into
  the sound (with its cut beginning laid over it when
  [Attack cut: the cut beginning still sounds](#attack-cut-the-cut-beginning-still-sounds)
  is on), a delayed one has silence before it, both by the value as set
  (a filled pipe takes its own key's). For files that
  are to sound right outside LibreOrgan Sampler.
- `LibreOrgan.exe --retune-perspectives "<configuration>"` (a dry run) and
  `--retune-perspectives-write "<configuration>"` - another job, see
  [The perspectives of a pipe brought to one pitch](#the-perspectives-of-a-pipe-brought-to-one-pitch)
  below.

The report (`retune.txt`, `files.csv`, `loops.csv`) is written into the folder
`Retune` beside `settings.json`. Look at the dry run first.

**The configuration you name is never written to.** The organ of the new
files is saved beside it as `<name> - retuned.json` (`<name> - retuned,
voicing in the files.json` after `--retune-bake`, with the baked values at
zero). The configuration you named belongs to the files from before - your
copy - and will not take the retuned folders.

- **The target** of a file is what *Equal at 440 Hz* plays it at with the
  temperament selected in *Temperaments*: the file's number in equal
  temperament at a1 = 440 Hz, mutations pure above their key, a celeste with
  its undulation - plus a tenth of a cent, because a smpl chunk whose fraction
  is exactly 0 is garbled by some programs. A file beyond *Replace pipes off
  by more than* is left as it is and listed.
- **Resampling.** Every file is resampled by its own shift and keeps its
  width and kind; a release takes the ratio of the attack of its name. An
  over is repaired - the take and its releases lowered together - and listed.
- **Loops** are not searched anew. Their points go along and their length is
  made a whole number of frames again: the true period of each loop is
  measured to a fraction of a frame, and the half frame a plain rounding
  would leave is taken out by letting the ratio differ by hundredths of a
  cent inside the loop (a few tenths for a short loop, listed). The seam of
  every loop is measured before and after.
  The period of a loop is its end less its start.
- **Filled pipes.** The pipes the organ fills from their neighbours - the
  division's compass; a pipe switched off in the voicing is not filled - are
  built from the retuned files with the method, formant share and timing of
  the configuration, and written as `<number>-<note><suffix>_fill.wav` with
  their releases. Their loops are their source's; a pipe whose source has no
  loop has none and is listed. A built pipe that sounds above MIDI note 127
  (the top keys of a 1' rank) is written with the pitch an octave lower in
  its smpl chunk, and listed.
- **Files without a usable smpl chunk.** A chunk that is off the sound, or
  missing, is replaced by one that says what the file sounds at (the program
  measures the pitch from the sound); a file whose pitch cannot be measured
  goes by what its neighbours are moved by. All of them are listed.
- The configuration is saved at the end, so that it knows its folders again.

### The perspectives of a pipe brought to one pitch

`LibreOrgan.exe --retune-perspectives "<configuration>"` (a dry run) and
`--retune-perspectives-write "<configuration>"`. Nothing is brought to
440 Hz, nothing is filled, no configuration is written. The files of one pipe
in the perspectives of its stop - the same file name in each perspective's
folder - are measured against each other, and **only a file that stands off
the others is written**: resampled to where most perspectives of the pipe
stand (its loops carried along, its releases by the same ratio). Every
perspective of a pipe ends with the same smpl chunk. A file whose sound
agrees but whose chunk says something else gets the chunk alone. Every other
file stays as it is, byte for byte.

- **The measure** is several measures taken together. Single harmonics are
  cut out of the held tone by a steep band-pass 1.2 semitones wide that
  shifts no phase, and each is measured by its period (the band compared with
  itself many periods later). The harmonics taken are the ones the program
  finds sounding: from
  the lowest harmonic of the pipe's pitch that really sounds upwards, up to
  eight steady ones; their mean is the result, a harmonic beside which
  another pipe stands falls out. Beside them the single lines of the spectrum
  of one file are laid on the lines of the other. Where the two agree, the
  mean of both; where they contradict each other, the period of the whole
  sound says which one. A harmonic is one sine of one pipe, so a mixture or a
  cornet is measured as any other stop, each of its layers (the recorded and
  the resynthesised files) by itself. A deep pipe measured by its fundamental
  alone is moved only when it stands off by more than that can tell.
- **The limit** is a quarter of a cent
  (`ORGAN_RETUNE_PERSPECTIVE_CENTS=<cents>` in the environment for another).
- **The smpl chunk by the sound.** Where the chunk of a pipe stands a quarter
  of a cent or more from its sound (`ORGAN_RETUNE_CHUNK_CENTS`), it is set by the
  sound, the same in every perspective; the releases' chunks keep their
  distance to it. The sound is measured in the chunk's own terms: a chunk
  that names the lowest sounding rank of a mixture goes on naming that rank,
  one that names the 8' of the key goes on naming the 8'. The lowest
  harmonic that sounds decides.
- **`--retune-perspectives-layers`** (and `-layers-write`) also brings the
  velocity layers of a key to its plain file - in a fine-tuned mixture the
  resynthesised one, which is always the reference: every layer is moved, all
  its perspectives alike, so that the lowest harmonic that sounds in the
  plain file stands at the same place in it. The releases of such a key go
  exactly as the recorded layer and take the plain file's chunk. A layer that
  stands less than half a cent from its plain file is left
  (`ORGAN_RETUNE_LAYER_CENTS`). Without the switch every layer keeps its own
  tuning.
- **The report.** `retune.txt` begins with the number of files that are
  written and why; then every stop on a line of its own and under it only the
  pipes something is done with, what is done on the same line. The long lists
  are in `details.txt`, every measured figure in `files.csv`.
- **Without a majority** (two perspectives that differ, or two against two)
  the report says so on the pipe's line and which place was taken - read
  these in the dry run.
- Recordings with a tremulant are left as they are.
