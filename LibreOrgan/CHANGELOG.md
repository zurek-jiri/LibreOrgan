# Changelog

All notable changes to LibreOrgan Sampler are recorded here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project uses
[Semantic Versioning](https://semver.org/): MAJOR.MINOR.PATCH, where a new
feature raises MINOR, a fix raises PATCH, and an incompatible change of saved
files or of the way the program is used raises MAJOR.

The version lives in one place per artefact and must be changed together:
`LibreOrgan.jucer` (`version`), `JuceLibraryCode/JuceHeader.h`
(`ProjectInfo::versionString`, `versionNumber`), `Builds/VisualStudio2026/resources.rc`
and the `JUCE_APP_VERSION` defines in `LibreOrgan_App.vcxproj`. The window
title shows the version. Released executables are named `LibreOrgan_<version>.exe`.

## [0.9.228] - 2027-01-01

### Changed
- **A keyboard has the keys it was taught** (MIDI hardware). The lowest and highest key learned on a keyboard's card
  are its keys: notes of its channel outside them play nothing and are free for switches. Before, the range was only
  written on the card and the division's compass decided - a keyboard learned 36-86 still "had" key 87 and the
  switch on it was refused. A card whose keys were not learned (made from what a division listened to) takes every
  note as before and says so: click the card > Learn.
- **Program changes learned in an earlier version are switches of MIDI hardware too** (issue 401): they stand on
  the card "Learned on the console" of their MIDI input and work as before, and like every card they can listen to
  "Any device". A program change is never sent back as an LED.
- **The manual's chapter "MIDI hardware" is rewritten**: "The quick way" first, then one short section for each
  thing.

### Fixed
- **MIDI hardware: a waiting card is not thrown away.** A click on "Mark what the switches hold" or "Place the
  stops" while a card waited for its switches dropped that card without a word; now the mode is not changed and the
  line below says why. With no switch on the console those two modes are not entered.
- **A card without a switch learns in every mode**: click its dashed place and press the switch.
- **The lit mode button says how its mode is left** ("... - click to end").
- A press that was refused as a switch no longer left an empty device behind; "Any device" as a MIDI in no longer
  read "(not there now)".

## [0.9.227] - 2026-12-30

### Fixed
- **The start picture says what the start is doing** (Windows). Its status line stood at "Starting ..." through the
  whole start - the notes (the sound cards being asked, the settings, the devices) were never painted.
- **Linux: the start picture comes at once** on an X11 session - a window of its own with the picture, the name
  and the version, before the program is built (nothing showed until the main window stood). On a Wayland session
  nothing changes.

## [0.9.226] - 2026-12-30

### Changed
- **The default card is found before anything opens, on every system.** Windows: the card of "Use as default for
  new organs", the default card of the last session, then every ASIO card of a real device are asked (in the
  helper process, at the start) and the first that answers is this computer's default card from the first route
  on - the console of a start no longer opens on Windows' output and moves to the ASIO card seconds later. macOS
  follows the rule 0.9.225 gave Linux (the saved default's card first).
- **No report of a missing sound card while no organ is loaded.** The console of a start whose card does not open
  goes to the first card that does, quietly; the box "Audio devices not available" is for an organ whose cables
  wait for a card.

## [0.9.225] - 2026-12-30

### Fixed
- **Linux without a sound server: the default card is one that is there** (#400, a small ARM board whose system
  output is an HDMI socket with nothing on it). ALSA's "Default Audio Device" was listed and taken as this
  computer's default card without ever being asked whether it opens: every start waited six seconds for it and
  said "Audio devices not available", with a USB card beside it. It is asked now like every other output; the
  default card is the card of "Use as default for new organs" when it can be used, else the system's default
  output when it opens, else the first output that opens.
- **"Use as default for new organs" also holds at a start** (Linux): the console of a start without an organ plays
  through that card. It was applied only after an organ was loaded.
- The box "Audio devices not available" named a card that no route asked for any more (a start asks the default
  card first; the configuration loaded right after gave every route its own card).
- **MIDI hardware: a new card of switches was drawn over the Colours card** when it was wider than the visible
  console (eleven in a row). It stands at the first free place now; the console scrolls sideways.
- **A load that stopped for memory on a small computer**: on a board with 4 GB the load stopped at 1.4 GB with 2.2 GB
  free - 1.5 GB were kept "for what comes after the samples", a figure measured on a 128 GB computer. It follows the
  installed memory now (unchanged from 32 GB on). The lines "Automatic packing: level N" say MB, not "0.00 GB".

## [0.9.224] - 2026-12-30

### Changed
- **GLOBAL RESET says what it does, and does it** (#399). The dialog's lines are rewritten: the heading tells what a
  reset without any tick does, "Unload everything" names what it takes with it, every other line names what it
  resets. What belongs to the computer and not to an organ - the MIDI learn, the MIDI hardware, the pattern lists -
  now goes only when its own box is ticked: "Unload everything" no longer clears the MIDI learn.
- New box **Reset MIDI hardware**: every device, card, keyboard, display and signal of the MIDI hardware window and
  every organ's own order on it go (the MIDI learn with them); Undo in that window brings them back.
- "Clear MIDI learn" also removes the stored keyboard layouts and what each organ remembers of its keyboards.

### Fixed
- A reset with nothing ticked emptied, in the memory, the Stop List tables of the organ that stayed loaded, its
  division names (aliases), compass, bass octave, the tremulants' targets and recorded speeds and the number of
  divisional combinations, and cleared the organ's name - the next Save wrote a table made up from what was loaded.
  The organ that stays now keeps all of that.
- Couplers that were on stayed on after a reset unless the couplers box was ticked. Every coupler is switched off.
- The effects: the reset cleared the IR and volume of the routes but not of their perspectives, and left the channel
  separation, the equalizer and the pipe distribution alone; after "Unload everything" the empty console took the
  last organ's IR reverb. Every module of every perspective and route is at its default now.
- The noises: an organ that stays has every noise and every perspective of it on and its volume at 0 dB (the levels
  the organ's definition gave are kept); "Unload everything" takes the noises with the organ (they stayed loaded
  over the empty console).
- The divisional combinations, the hand registration (HR), the banks' annotations and the crescendo's steps were
  not emptied with the combinations.
- After a reset the release fades played at 70 ms while their sliders showed 110 ms.

## [0.9.223] - 2026-12-28

### Added
- **Switches that are told by the value of their message.** Some consoles send the same two controllers from every
  stop tab - one controller says "on", the other "off" - and the VALUE says which tab it is (controller 73 = 4 on,
  controller 74 = 4 off). The program told a controller switch by its number and took a value under 64 for a release,
  so such a tab could not be learned: every tab was the same switch and never "pressed". Now a MIDI learn looks at
  what follows the press: when the next controller message of that keyboard and channel is another controller with
  the same value, the two are learned as one switch (written `cc 7 73=4/74` in MIDI hardware) - on by the first, off
  by the second, "each press flips" as for every switch. In the MIDI hardware window ("Learn in a row") the same
  holds. Nothing is sent back to such a switch unless its LED message is written by hand. Ordinary buttons (127 at
  the press, 0 at the release) are learned as before.
- **Keyboard layouts.** Which keyboards play which division can be stored as a whole and recalled: right click on a
  division's keyboard symbol (or "Played by") > Keyboard layouts > store the present keyboards as layout 1, 2 ... -
  and recall one by its line or by a switch learned for it ("MIDI learn: a switch that recalls it"; in MIDI hardware
  a switch can be "Keyboard layout N" or "Next keyboard layout"). Its LED is lit while that layout holds. Nothing
  else of the organ changes; keys that are held are let go. Up to eight layouts, this computer's.

## [0.9.222] - 2026-12-28

### Fixed
- **A keyboard that the system lists as two MIDI inputs acted twice.** Some keyboards appear as two MIDI inputs that
  both deliver every key (a "MIDI Port" and a second port for a plug-in or a DAW). A right-click MIDI learn took
  whichever of the two delivered the press first, so the learned switches were spread over two devices, and a thing
  learned from both acted twice at every press (Bank down went two banks, Bank up one). Two inputs that send eight
  messages in a row alike at the same moment are now taken for one keyboard: it is heard once, always as the same
  input (the one in use for more things), switches and controllers that were learned from both for the same thing
  stand once, and the Messages say so. The pair is remembered. Inputs that do not send the same messages at the same
  moment are not touched.

## [0.9.221] - 2026-12-27

### Changed
- **One place for everything that was learned.** The MIDI learns of earlier versions - the bindings of the settings and
  the divisions' own swell pedals - become switches and controllers of MIDI hardware by themselves (the cards *Learned
  on the console* of the MIDI input each came from), with what they had: each press flips, inverse, the ends of the
  travel, the LED. They work as before. A learn whose MIDI input is not there now is taken over when it is; a
  Launchpad's pads stay as they are (their colours).
- Every swell pedal is learned the same way: *Start MIDI Learn*, move the pedal fully both ways and let it rest.
- GLOBAL RESET with *MIDI learn* removes what was learned on the console from MIDI hardware too.

## [0.9.220] - 2026-12-27

### Added
- **Several controls for one thing - everywhere.** Every learn ADDS to what operates a thing; nothing that was
  learned before is replaced. A stop, coupler, tremulant, combination or button may have several switches, a slider,
  the crescendo or a swell several controllers, a division several keyboards (five at most). *Clear MIDI assignment*
  of every right-click menu unfolds into what was learned - a click on a line takes that one away. The lines name
  the switches and controllers of MIDI hardware too.
- **Several keyboards for a division.** The boxes *MIDI device* and *MIDI channel* of the Divisions dialog and of the
  Configuration Editor are one box, *Played by*: it names the keyboards learned and opens the keyboard icon's own
  menu (learn one more by a key, take one away). In MIDI hardware a division may be ticked on several keyboard cards.
  A key held on several keyboards sounds once and ends when the last one lets go.
- **Any device.** A card's *MIDI in* menu in MIDI hardware has *Any device*: the card - a keyboard, switches,
  controllers - takes its messages from every MIDI input (hardware whose port changes with the USB socket). A switch
  of a particular input goes before a card on any device.
- One more swell pedal (*MIDI Learn one more pedal...*) and every newly learned continuous controller become
  controllers of MIDI hardware (card *Learned on the console*), beside what moved the thing before.

### Changed
- A keyboard's device and channel are no longer chosen from lists in the Divisions dialog and the Editor: a keyboard
  is learned by pressing a key of it.
- MIDI hardware, a switch's menu: the further things it operates are listed ticked - a click takes one away.

## [0.9.219] - 2026-12-27

### Fixed
- **The pipe coupling pulled pipes out of the organ's temperament.** What the coupling shrinks is a pipe's own
  detune - but the figure it took held the rank's temperament too. On an organ tuned unequally (St. Michel en
  Thierache: every F 12 cents above equal temperament, every F sharp 12 below) a coupled pipe was pulled to equal
  temperament while the pipes the coupling left alone stayed where the organ has them: two stops on one key up to 15
  cents apart, chords out of tune (measured: Montre 8 + Bourdon 8 on the key F, +11 / +15 cents as recorded with the
  coupling off, both at -3 with it on). The coupling, and the random detune's count of what a recording already
  has, now take the pipe's distance from where its rank's tuning AND temperament put the key. Organs in equal
  temperament are not affected.
- A pipe pulled to its key (*Retune pipes off by more than*) goes where the rank's temperament puts that key, at the
  organ's pitch - not to equal temperament.

## [0.9.218] - 2026-12-27

### Changed
- **The organ has one pitch.** The pitch an organ stands at was found for every folder tree by itself (the pedal of
  Palma 405.8 Hz beside the manuals' 403). It is now found once, from every division together, when the load ends,
  and every later look at a part of the organ uses it.
- **A pipe off its rank is pulled to its key at the pitch of the organ**, no longer to the middle of its own rank - a
  rank with several bad pipes has that middle in the wrong place (Palma's pedal Contres: 15 cents under the
  manuals). Which pipe is off is judged against its own rank as before (*Retune pipes off by more than*).
- **Keys the organ does not have follow the ordinary rules** (0.9.216 gave them a rule of their own: "always,
  whatever the settings say"). They are retuned like any pipe off its key. So that none of them is replaced,
  the program raises *Replace pipes off by more than* by itself to what the farthest of them needs (Palma: from 200
  to 260 cents); the setting shows the new value, a save keeps it, the Messages say so. The program never lowers it.

## [0.9.217] - 2026-12-27

### Fixed
- **Folders loaded without a definition were transposed by the organ's pitch.** The automatic transposition (the
  footage in a folder's name against the pitch its files have on their own numbers) rounded the difference to
  semitones before the organ's pitch was known: an organ 1.5 semitones and more from 440 Hz had every such stop
  "transposed" by two semitones (the key C played the file of D), and files numbered an octave off on an organ at
  409 Hz by 13 semitones instead of 12. The difference is now read as whole octaves of numbering plus the organ's
  pitch: what is left beside the nearest whole octaves, when it lies within *Diapason of the organ: searched
  within*, is the organ's pitch, and the files move by the octaves alone - or not at all. Any other difference is
  handled as before.

## [0.9.216] - 2026-12-27

### Added
- **Keys the organ does not have are recognised** (a short octave: no C#, D#, F#, G# in the bass; the sample folders
  give those keys the recording of the key below). Two or three neighbouring keys whose files hold the same
  recording - the same pitch and the same length - are one pipe; the key that stands in its place is the pipe, the
  others borrow it. A borrowing key is no mistuned pipe any more: it always plays its pipe a semitone higher (with
  whatever correction the pipe itself gets, in both tuning modes), it is never replaced from a neighbour however far
  its file lies from its key, and it takes no part in the pitch of the organ or of its stop - four such keys of a
  twelve-key pedal had pulled Palma's pedal a quarter of a semitone low. The key's tooltip in the voicing says so.

## [0.9.215] - 2026-12-27

### Fixed
- **A few mistuned pipes in a row were taken for a break to a seventh.** Palma's pedal Contres has its C and D pipes
  65 and 146 cents flat, and their short-octave copies stand on C# and D#: three keys in a row lay nearer to a seventh
  footage than to 16', the stop read "17 7/9'" and its four lowest keys were pulled to that footage (about a whole
  tone low). A break now leads to an octave, a fifth or a third only. A seventh or a ninth is the footage of a rank
  that is one: most of its pipes stand there, or at least an octave of them in a row (such a rank may still break to
  a fifth or an octave at the top). Anything less is mistuned pipes: they are judged against the rank's usual footage
  and retuned or replaced by the two "pipes off by more than" settings.

## [0.9.214] - 2026-12-26

### Added
- **"Diapason of the organ: searched within"** (Configuration Editor > Advanced global audio, before *Retune pipes
  off by more than*; 0 to 12 semitones, 2 by default; travels with the organ). The program looked for the pitch an
  organ stands at within 1.4 semitones of 440 Hz only. An organ further off - Palma, St. Agusti at 403 Hz, a
  semitone and a half low - fell out of it, and its stops were read as footages of the seventh or the third
  (*Flautat 4 4/7'*, *Octava 2 2/7'*, *Nazart 1 3/5'*, a principal "broken" at the bottom into 9 1/7'), with the
  bass pipes pulled to the wrong notes. Now the pitch is found by a vote of all pipes anywhere within the range
  set, and such an organ's footages and faulty pipes are judged from where it stands. Organs within 1.35
  semitones of 440 Hz are analysed exactly as before.
- **A "chiff" tick box under every key of the *Attack per key* row** (stops and transmissions): a key whose attack
  is cut plays its cut beginning beside the attack (ticked, as it was) or the cut attack alone (unticked). The box
  can be clicked only for a key whose attack is cut. Saved with the voicing, Save / Load Voicing and the
  combinations that hold the voicing; the retune tool's bake follows it.

## [0.9.213] - 2026-12-26

### Changed
- **MIDI hardware without "devices".** You see buttons, pedals and displays on a console, not devices - so the
  window no longer has any. The left column only adds: a card of switches, of continuous controllers, a display, a
  signal, a keyboard, or ready-made hardware (Tabula Magna, a Launchpad) as one card. **The ports are every card's
  own**: *MIDI* in its heading (grey when they are fine, orange when one is missing) unfolds MIDI in, MIDI out and
  the kind of LEDs; a click on a line chooses. A card's MIDI in is found by itself when its first switch is learned.
  When another MIDI interface takes the place of the old one, the port's menu changes it for all cards that use it.
- **Every card ends the same way, always**: *MIDI*, the fold sign, and the **red cross** that removes it - no mode
  and no right click needed (the crosses of single switches stay in *Build the console*). An empty card goes at
  once, one that holds learned things asks first; ready-made hardware goes whole. Every card folds to its heading.
- **Cards that hold the same thing continue one another across the whole console**, whatever ports they are on:
  the upper card first, of cards in one row the left one (it was per device: two jambs on two MIDI interfaces both
  began with the same stops). The pages are the whole console's (< and > in the headings of the cards the organ
  fills), and an organ's own places are kept for the console as a whole. A file of an earlier version opens as it
  is; an organ's own places are carried over.

### Added
- **Undo** in the MIDI hardware window: what was removed last - a card, a switch, a controller, a keyboard - is
  there again.

### Fixed
- **An organ that was never measured took the polyphony limit of the organ loaded before it - and kept it as its
  own.** A limit measured once under special conditions (11 700 at a buffer of 128 samples) so became the limit of
  every organ loaded afterwards. Now only a measured or a typed limit is an organ's own; an organ without one starts
  at the highest limit an organ has on this computer. The limits that were only inherited (one figure standing
  under several organs' names) are forgotten once.
- MIDI hardware: a signal could not be removed outside *Build the console*; the console's first signal alone is the
  amplifiers' (there was one for every device).

## [0.9.212] - 2026-12-24

### Added
- **The ends of a pedal's travel.** A swell pedal or a crescendo roller seldom reaches 0 and 127. *Learn its ends*
  (a controller's menu in *MIDI hardware*, and the right-click menu of a control learned on the organ's console):
  move it fully both ways and let it rest two seconds - what it sent at the least and at the most is its whole way
  from then on; *Its whole range again* takes that back. The card of a controller shows its travel.
- **One switch, several things; one controller, several things.** In *MIDI hardware* a switch has *It also
  operates* (further stops, couplers, tremulants, noises, functions, combinations, buttons of the program) and a
  continuous controller *It also moves*. A second thing learned onto a button by a right click on the organ's
  console is added the same way (it replaced the first before; a stop learned onto a stop tab still takes the tab).
- **Everything of the program from the console.** *This one switch is > Of the program*: every button of the top
  bar, shown there or not - Shut down PC, PANIC, Record, Load Configuration ... - the next or the previous
  temperament, any temperament.
- **Next / previous temperament.** Two buttons in the Temperaments window, MIDI-learnable: they step through every
  temperament of the list, around its ends.
- **Signals: three more states** - *the program runs* (a display's backlight), *an organ is loaded*, *an error
  waits* (a notice waits to be read, a sound card or its driver is gone, a card plays nothing).
- **One LED, several sources.** An LED that several switches or signals of a device name is lit while any of
  them is on.

### Changed
- **A keyboard's card has no tick boxes.** One line "plays: P. I." - a click opens the list of the divisions.

### Fixed
- **Cards of a description without places stood over one another.** A file whose switch cards carry no place and
  are wider than the window put every one of them into the top left corner.

## [0.9.211] - 2026-12-23

### Fixed
- **The perspective's Volume flattened the divisions.** An organ made from a Hauptwerk organ definition carried the
  level of every division in every perspective as that route's volume, all marked LINKED; the first touch of the
  perspective's Volume (or *Set for all perspectives*, or *Reset*) then gave every division the pedal's value and
  the balance of the divisions was gone. Now three volumes add up and none is copied over another:
  **Division volume** (the balance of the divisions; every perspective, the auxiliary and the noises of the
  division), the **perspective's Volume** (every division of it together) and a division's **own volume** in one
  perspective (0 dB by default, relative to the perspective's; no LINKED button). The import puts the definition's
  division levels into Division volume, what a perspective has in common into its Volume, and only the rest into
  the own volume. A file of an older version is converted when it is loaded - every division plays in every
  perspective exactly what it played; its auxiliary and noises' own routes follow the division's volume from now on.
  Files written by this version stay readable by the older ones.
- *Set for all perspectives* reaches the noises' own perspective too (the auxiliary alone is left out).
- A route marked LINKED whose channel separation or equalizer differs from its perspective's is set apart at the
  load instead of being overwritten at the perspective's next change.

### Added
- `--hauptwerk` prints the definition's level of every division in every perspective.

## [0.9.210] - 2026-12-23

### Added
- **Pipe detune** (Configuration Editor > Advanced global audio, before the pipe coupling; 0-400 %, default 100 %,
  travels with the organ): the share of every pipe's detune that is played - the scatter recorded in its sample
  around the tuning of its rank AND the stop's random tuning error. 30 % is an organ tuned three times as closely,
  0 % puts every pipe exactly on its rank's tuning, above 100 % the pipes stand further apart. The temperament
  and the pitch of a rank (the mean of each pitch class), a celeste's beat and the pipes pulled to their keys or
  replaced are not touched; every perspective of a pipe moves by the same amount. New notes take the change.

### Fixed
- After a reload that kept the samples in the memory (Stop List > Apply, a merge), a pipe that had been pulled to
  its key ("Retune pipes off by more than") played as recorded again, and the random tuning error no longer saw
  the pipe's recorded deviation: those values were not carried over with the samples.

## [0.9.209] - 2026-12-23

### Fixed
- **Two footages on a button** ("Contra Salic.16 16'", "Geig. Princip.8 8'"): a footage glued to the dot of an
  abbreviated word was not read as the name's footage, so the measured one was added behind it. The button now
  reads "Contra Salic. 16'" - the dot of the abbreviation stays, the footage follows a space. An abbreviated
  mixture ("Mixt.4") keeps its number: it counts ranks.

## [0.9.208] - 2026-12-23

### Changed
- **Stop order:** parts of 8 against 5 rows count as very different (three rows and about one and a half times);
  the Nasard and the Oboe may then both stand at the left.

## [0.9.207] - 2026-12-23

### Changed
- **Stop order:** where a string stands in for a missing principal, a Viola, Gamba, Violon or Cello comes before a
  Salicional or another soft string. With parts of very different lengths a Nasard may stand at the left where
  the chorus has no Quinte 2 2/3', and an Oboe where the division has no chorus reed.

## [0.9.206] - 2026-12-23

### Changed
- **Stop order: the size comes first, the principals second.** A footage of 8' and lower that has no principal is
  taken at the left by a flute of that footage, else by a string (a Subbass 16' or a Violon 16' under a Quintbass
  10 2/3', a Gedackt 8' under a Prestant 4') - the lowest stop no longer stands at the right while a higher one
  opens the left column. When the two parts are of very different lengths, the rule of the principals is only a
  helper: missing principals of 4', 2' and 1' are stood in for by flutes, and a left part that is still much the
  longer gives its reeds to the right. "Akuta" is a chorus mixture.

## [0.9.205] - 2026-12-23

### Added
- **Stop order.** A division's grid laid out by the kind of stop: the flues from the lowest to the highest, then the
  mixtures and the cornet, then the reeds (again by size) - from the bottom row upwards (AGO) or from the top row
  downwards (BDO). With two or more columns the principal chorus (the pyramid), its mixtures and the chorus reeds
  stand at the left, the other flues, the solo compound stops and the solo reeds at the right; the pedal by the
  same rule. The kinds are read from the stops' names (German, Dutch, French, English, Italian, Spanish, Czech),
  the sizes from the footage on the buttons; the buttons of noises keep their place under the stops. A right
  click on the workspace has one item, *Stop order*, with the two orders, *Upside down* and, after an ordering,
  *As it was before the ordering*; the Stop List's button is *Stop Order* with the same choices for every division.
  Names lie now and then: a stop put wrong is dragged where it belongs, and the activity log says what each
  button was taken for.

## [0.9.204] - 2026-12-23

### Fixed
- **The program could crash when it was quit while an organ loaded.** The loading job's own data (its list of
  folder trees, its status lines) was destroyed first and its thread stopped only afterwards - the thread went on
  reading what was gone (an access violation; it could also happen at a shutdown of the computer or Cmd+Q on a
  Mac in the middle of a load). Now a quit first tells every job that still runs to stop - a load, the search for
  the sample folders, a definition being read, an archive being indexed or unpacked, a retune - and waits for it
  before anything is closed; a load stops at its next stop folder. Every such job also ends its thread before its
  own data goes, wherever it is let go of; none is killed in the middle of its work any more (the timed stop of
  10-60 s did that). The samples of a load stopped by the quit are left to the system, like the loaded organ's.

## [0.9.203] - 2026-12-23

### Fixed
- **Adding a folder of noises showed nothing.** A tremulant's noise whose folder names no division went to
  division 0 and its sounds were put into the pedal tremulant's row, which then played the noise twice; no row
  appeared. Now such a noise goes to the first tremulant that has none (the same folder may be added again for the
  next one - one recording on several tremulants sounds once), a sound whose place in a row is taken is not added,
  the rows that got something are framed in the Noises window, and a line under the table says what happened -
  also when nothing was added, and why.
- **The perspectives of a noise folder were mixed up.** Reading a folder kept only the letters of every
  perspective prefix and took the first pattern line that fitted, and the lines hold the prefixes of every organ
  the computer has seen: `03-difMk2h-...` was taken for Direct, `04-distMk2S-...` for Diffuse. Now the prefixes
  the loaded organ's own stop folders carry decide first, then the pattern prefixes as they are written (the
  longest), then words; two perspectives equally near are no answer, and two folders of one noise never get the
  same perspective.
- One tremulant never plays two running noises in one perspective (a file saved with such a row is put right at
  the load).

## [0.9.202] - 2026-12-23

### Fixed
- **The noise of a general tremulant sat on the wrong tremulant.** A tremulant of a Hauptwerk definition that
  shakes several divisions is put on the first manual it shakes, but its running noise went to the first division
  of the definition's list - usually the pedal - so the general tremulant ran in silence and the pedal's own made
  the noise (Leens). The noise now goes where the tremulant is.

### Added
- **Every tremulant that the machine shakes carries its noise, and it sounds once.** The tremulants of the other
  divisions the definition's tremulant shakes get the noise too (a row each in the Noises window, with its own
  volume). It is one machine: the noise starts with the first of those tremulants that runs and ends when the last
  of them stops - never twice over itself. The same holds for one recording put on two divisions' tremulants by
  hand, and in older files.
- **Further recordings of the noise are dealt among the divisions.** Recordings that lie beside the one the
  definition names, under the same name with another number (`tremulant_noise_2.wav` beside `tremulant_noise_1.wav`,
  in every perspective's folder, looped, with their release), go to the other divisions' tremulants at random, so
  that they do not all sound alike. The tremulant's own division keeps the definition's recording.

An organ imported before keeps its noise where it was until its definition is read again (or the row's division
is changed in the Noises window).

## [0.9.201] - 2026-12-22

### Changed
- **`--retune-perspectives` writes fewer files.** A dry run of a five-perspective organ would have written 2450
  files for their smpl chunk alone, three quarters of them for a change of 0.10-0.25 cent. The chunk is now set from
  a quarter of a cent on, as a file is moved (`ORGAN_RETUNE_CHUNK_CENTS`); a file that is not resampled takes its
  pipe's chunk only when its own stands that far from it. With `--retune-perspectives-layers` a velocity layer is
  brought to its plain file only when it stands half a cent or more from it (`ORGAN_RETUNE_LAYER_CENTS`).
- **A report a person can read.** `retune.txt` begins with the number of files written and why (a perspective moved,
  a velocity layer brought to its plain file, the chunk alone); then every stop on a line of its own and under it
  only the pipes something is done with, what is done on the same line. The long lists of before are in
  `details.txt`, every measured figure in `files.csv`.

## [0.9.200] - 2026-12-22

### Changed
- The manual's section "The perspectives of a pipe brought to one pitch" and the comments of the retune's source:
  wording only. Nothing in the program's behaviour changed.

## [0.9.199] - 2026-12-22

### Changed
- **`--retune-perspectives`: several measures of every pipe, taken together.** All the harmonics that sound are cut out
  and measured (eight steady ones at the most; 0.9.198: three, the middle one taken) and their mean is taken - a
  harmonic beside which another pipe or a hum line stands falls out, each counts by the square of its frequency.
  Beside them the single lines of the spectrum are laid on each other in every pipe, a measure made another way. Where
  the two agree within what they can tell, the mean of both by their certainty is the result; where they contradict
  each other the period of the whole sound says which one. A file is moved when it stands a quarter of a cent or more
  off - and more than three times what its measure can tell (a deep pipe measured by its fundamental alone).
- **The smpl chunk is set by the sound** where it stands a tenth of a cent or more off it - the same chunk in every
  perspective of the pipe, the releases' chunks keeping their distance to it. The pitch is measured **in the chunk's
  own terms**: the harmonics are numbered against what the chunk names, so a chunk that names the lowest sounding
  rank of a mixture goes on naming that rank and a chunk that names the 8' of the key goes on naming the 8' - it is
  never "corrected" by an octave, a twelfth or a tenth. The lowest harmonic that sounds decides; its own overtones
  (those that stand with it within half a cent) are taken into the mean with it.

### Added
- **`--retune-perspectives-layers "<configuration>"` (dry run) and `--retune-perspectives-layers-write`: the velocity
  layers of a key and its releases brought to the key's plain file.** In a fine-tuned mixture the plain file is the
  resynthesised one, with exact harmonics - always the reference. Every velocity layer of the key is moved, all its
  perspectives by the same cents, so that the lowest harmonic that sounds in the plain file stands at the same place
  in it; the releases of such a key (they lie under the plain file's name and are the recording's) go exactly as the
  recorded layer of their perspective and take the plain file's chunk. A layer whose perspectives do not say the same
  of where it stands (several pipes close together in that band) is left where it is. Without this switch every
  layer keeps its own tuning and is only brought together between its perspectives.

## [0.9.198] - 2026-12-22

### Changed
- **`--retune-perspectives`: every pipe is measured by harmonics cut out of its sound - mixtures as any other stop.**
  0.9.197 measured the period of the whole sound and, where there is none (a mixture's recorded layer), compared
  tops of the spectrum and left a file whose tops did not agree. Now single harmonics are cut out of the sound by a
  steep band-pass 1.2 semitones wide that shifts no phase, and each is measured by its period. Which harmonics: the
  ones the program already finds
  sounding - from the lowest harmonic of the pipe's pitch that really sounds upwards, the loudest first, three steady
  ones (a band in which two pipes beat is passed over while steadier ones exist). Where no band of a mixture holds
  one pipe alone - ten lines within six cents around one harmonic, each microphone hearing another as the strongest -
  the single lines of the spectrum are laid on each other. A file that stands off IS moved; both layers of a mixture
  (the recorded and the resynthesised files) are compared between the perspectives each by itself. Left and listed
  is only a deep pipe that stands off by less than its lowest harmonics can tell. The report names for every pipe
  what was measured and the pitch of the pipe it gives.

## [0.9.197] - 2026-12-22

### Fixed
- **Hauptwerk definition: the noises' levels.** A definition gives every noise sample its own level (Leens: the
  organist's perspective +10 dB, the others 0). It was read, but kept out of sight (every noise showed 0 dB in the
  *Noises* window) and it came on top of the volume of the route the noise plays through, which is set from the pipes
  (Leens: organist +6 dB, diffuse -3 dB) - a key noise of the organist's perspective played at +16 dB instead of +10,
  the others at -3 instead of 0. Now the level of the definition less the route's volume is each noise's volume per
  perspective, shown and adjustable in the *Noises* window; what differs from sound to sound stays with the sound.
  An organ imported before keeps its levels until its definition is read again.

### Added
- **`--retune-perspectives "<configuration>"` (dry run) and `--retune-perspectives-write`: the perspectives of every
  pipe brought to one pitch on the disk.** The files of one pipe in the perspectives of its stop are measured against
  each other; only a file that stands a quarter of a cent or more from where most of them stand is resampled to them
  (loops carried along, releases by the same ratio) and takes their smpl chunk; a file whose sound agrees but whose
  chunk differs gets the chunk alone. Every other file stays as it is, nothing is filled, no configuration is written.
  The pitch is measured by the period of the held tone - the sound compared with itself one and several periods
  later - and checked by the partials the perspectives of one pipe share; mixtures go by their partials.

## [0.9.196] - 2026-12-21

### Changed
- **MIDI hardware: a card of continuous controllers is made and shaped as a card of switches is** - *+ Continuous
  controllers ...* asks for *in a row* and *rows* and offers *Draw its shape with the mouse*; its right edge, bottom edge
  and corner can be pulled to another shape.

## [0.9.195] - 2026-12-21

### Changed
- **MIDI hardware: a mark is the hardware's or one organ's own.** What a switch holds is marked *For every organ* (the
  hardware's mark, a full outline) or *Only this organ* (the loaded organ's own mark, a dashed outline tagged "this
  organ") - for organs of another size. A stop dragged onto a switch that is marked for another division now gives the
  switch such a mark of this organ alone; 0.9.194 changed the hardware's mark for every organ. *Automatic order* takes
  those marks back with the places; marks set on purpose stay, and the menu's first line removes one.

## [0.9.194] - 2026-12-21

### Added
- **MIDI hardware: *Save to a file ...* and *Load from a file ...*** - the whole description of the console (devices,
  cards, what the switches hold, displays, signals, keyboards, colours, every organ's own places) as one file: a backup,
  or for another computer with the same console. Loading replaces what is described; that is kept beside the settings
  as `MidiPanels before the last load.json`.

### Changed
- **MIDI hardware**: a stop put on a switch that is marked for another division takes the mark with it (*Place the
  stops*); a card's right edge, bottom edge or corner can be pulled to lay its switches out to another shape; cards never
  lie over one another - a card dropped on another stands at the nearest free place; the buttons that add hardware are
  always there and switch *Build the console* on themselves; a signal comes with a message and offers usual ones to
  choose from (or your own typed); the displays of a Tabula Magna answer the right button and can show their number;
  a ready-made device is named on its card by a double click; tooltips say what each part of a card is.
- *Display numbers* (was *Show the numbers*) also shows the numbers on the cards, and says when nothing went to the
  hardware.

### Fixed
- **Eight switches in a row turned into columns of two** when counted by columns: the number is now how many stand in a
  column then.
- **A device could not be chosen by a click** on its name or its boxes at the left.
- **A display's card stayed empty (grey-white text) while its device had no MIDI out** - it reads what the display would
  read, in its colour.
- The tick boxes under a keyboard's **plays** show a tick.
- *ON now* of a signal that had no message said nothing useful.

## [0.9.193] - 2026-12-21

### Changed
- **MIDI hardware: what the switches hold is marked with the mouse.** In *Mark what the switches hold* drag over any
  switches, in any shape (Shift adds, a click takes one), release and choose - the stops of a division, couplers,
  combinations, divisional combinations, functions, tremulants, noises, anything, nothing. The marked switches get an
  outline, a tag and the colour of what they hold; a card may hold several things. The box *Holds* in a card's heading
  marks the whole card.
- **Ready-made hardware is one fixed card.** A Tabula Magna is drawn as it stands - five rows of eight tabs and its
  five panel displays along the bottom, every line of a display its own row to click; nothing can be added to a
  ready-made device or taken from it. Only custom devices are built.
- **Physical keyboards are hardware**: *+ Keyboard* (lowest key, highest key), the cross removes one, and under
  **plays** you tick the divisions it plays - as many as you like, remembered for each organ.
- **Continuous controllers** (pedals, rollers, faders, knobs, a pitch wheel) come as cards of any number and shape,
  learned one after another, drawn as knobs or faders. A learned one shows its message and follows the hand at once;
  a click says what it moves - now also the sliders of the top row and a division's volume, tremulant and wind.
  Pitch bend and channel pressure are read as controllers.
- **Switches**: a new card by numbers (*in a row*, *rows*) or drawn; on the card *In a row - n +*, by rows / by
  columns, *+ Learn more switches*. Cards fold to one line; *Size* makes them compact.
- The three modes are *Build the console (the hardware)*, *Mark what the switches hold* and *Place the stops (this
  organ)*; the buttons that add hardware show in the first one alone. A display's line shows what it is set to show.
- Every learning and every menu of the window is written into the activity log.

### Fixed
- **A learned pedal looked unlearned** (orange text, a bar that did not move) until its purpose was chosen, and a
  pitch wheel or aftertouch could not be learned at all.
- Menus of the window opened away from the mouse when the interface was scaled.

## [0.9.192] - 2026-12-21

### Changed
- **MIDI hardware is a picture of the console.** At the left the devices, each with its own name, MIDI in, MIDI out
  and LEDs; at the right a canvas of cards that are dragged to where they stand on the console: every group of
  switches, every pedal / roller / fader, every display (it reads what the display reads), the keyboards, the colours.
  Nothing else moves outside two modes, which work as arranging the stop grid does (running frames, dashed free places,
  the red cross, a drag): **Build your console** for the hardware - draw a card's shape and press its switches one
  after another, crosses remove, a switch is dragged to another place or card, a card's corner gives another shape - and
  **Arrange this organ** for which stop stands on which switch: drag a stop onto another switch of any device, with
  Shift or the right button it stands there as well. The older window is still there as *List view...*.
- **+ Add device** makes ready-made hardware whole and as a device of its own: a Tabula Magna, a Novation Launchpad
  (drawn as it stands; its ports found by name). A custom device also makes itself by the first press that comes from a
  MIDI input no device has yet.
- **A right-click MIDI learn on the organ's console builds the hardware**: a message that is no switch of a device
  becomes a switch on the card *Learned on the console* of the device it came from, holding what it was learned for.
- **Signals** are cards: the amplifiers' relay of a device, and further lamps or relays that are on while a state lasts
  (recording, Set, the crescendo, clipping, loading, a new message), each with its lamp and *ON now* / *OFF now*.
- **Colours**: a card of switches is outlined in the colour of what it holds, and that colour can be set on the card
  itself - the same one setting as the dot of the *Colours* card.
- "Pedal, roller, fader" in every text (a knob may not turn).

### Fixed
- **A whole Launchpad added to a device** put its 80 switches into the device's first group and changed that device's
  LEDs (0.9.189). It is a device of its own now.

## [0.9.191] - 2026-12-21

### Fixed
- **MIDI hardware > Signals and colours: the text no longer named the message of the unload** (gone since 0.9.189). It
  says again what goes out when the organ is unloaded or the program ends - the switch off, your own message of the
  second field, and the status message `F0 7D 1B 26 00 F7` - with an example for both fields. Nothing changed in what
  is sent.

## [0.9.190] - 2026-12-21

### Added
- **Divisional combinations.** A division can have its own combination buttons (1 to 10) in a row under the couplers
  of its heading. A divisional combination holds what is on in that division alone - its stops, the transmissions that
  sound in it, its tremulant and, when set so, the couplers played from its keyboard - and a recall leaves every other
  division as it is. Stored with the Set of the combination row (there is no second Set); they follow the bank and are
  saved with the general combinations. How many (Off = none) and the couplers: a right click on the division's name
  or on a button (chosen by a click), the Divisions dialog, or the division's section of the Configuration Editor -
  one setting in three places. Two sizes of buttons: as large as the couplers, or small. MIDI-learnable; a right click
  clears one.
- **HR - back to the hand registration.** A new button beside X: when a combination (general or divisional) or the
  crescendo takes over, the registration set by hand is kept; HR brings it back. MIDI-learnable; Console >
  Combinations > "Show the HR button" hides it.
- **MIDI hardware:** a group of switches may hold the divisional combinations of one division (the buttons under that
  manual), and HR is one of the functions; their LEDs follow.

### Changed
- The Divisions dialog is a little higher (the line of the divisional combinations under the keyboard).

## [0.9.189] - 2026-12-21

A console of its own make (four manuals, 128 stop tabs with LEDs, pistons, swell pedals, a display) was set up with the
program for the first time; this is what it showed.

### Fixed
- **Switches that were never learned ate keys of a keyboard.** "New positions: Notes both ways" gave every switch a
  made-up note; the ones never learned kept it and took the four lowest keys of a pedal on the same channel. A switch
  that holds nothing now takes no message at all, a switch whose note is a key of a keyboard is ignored and marked red,
  and such a note is refused when it is learned - with what to do about it. The preset is gone: a console of its own
  kind is learned.
- **A stop learned by a right click on the console lit no LED** (only a Novation Launchpad got one). Every device gets
  the LED of what was learned from it, by the taught message - also a device described in the window. Configuration
  Editor > Console > "MIDI learn: LEDs of the taught buttons" is On / Off now.
- **"What changed last" on a display showed every stop's on and off and never a swell pedal.** It shows what the
  player moved last: a swell, the crescendo, the combination, the bank - whoever moved it.
- **An archive (.rar) with a LibreOrgan configuration in it, dropped on the console or chosen in Load folder,** was
  searched for a Hauptwerk definition alone; the organ is offered now (Load Configuration read it already).

### Changed
- **"MIDI panels" is "MIDI hardware".** A console is made of devices (a MIDI in and out each); a device has the tabs
  Keyboards, Switches, Pedals and rollers, Text displays, Signals and colours.
- **Switches stand in groups, as on the console** - the left jamb, the buttons under a manual, the general pistons. A
  group has a name and says what it holds: the stops and tremulants of one division or several, the couplers of one
  keyboard, the combinations in their order, functions. "Learn in a row" of a group ADDS a switch at every press.
  "each press flips" is set once for a group. A switch dragged into another group keeps what it holds.
- **A right-click learn on the console and the window are one thing.** When the message is a switch of a device, the
  stop (coupler, tremulant, combination, Set ...) is put on that switch for this organ and its LED follows; what was
  learned on no switch is listed in the window too, the swell pedals and sliders under "Pedals and rollers".
- **The four ticks are gone** (names to the displays, status messages, DIN cable speed, clear first): all of it is
  always on; the output is always paced to what a five-pin cable carries (LEDs first).
- "Send everything again" is "Refresh LEDs and displays" and says what it did.
- The kind of button used last in the right-click menu ("normal On/Off" or "toggle on each press") is remembered.

### Added
- **Keyboards are learned in the window too:** press the lowest key, then the highest - device, channel and compass.
- **Inverse** for everything that is moved: a swell pedal that sends 127 when closed (the tick on "Pedals and
  rollers", and "Inverse MIDI value" in the right-click menu of a swell bar or a slider).
- **The signal for the amplifiers as a switch:** `note 5 99` (or cc, nrpn; raw hex as before) - on when everything is
  ready, off before the end - with "Send ON now" and "Send OFF now".
- "Blink it" lights a switch's LED; "Show the numbers on every display" makes each display read its own number; a
  whole Tabula Magna gets its five extra displays by itself; the display item "Swell pedal moved last".

### Not in this version
- The signal for the amplifiers is not read from another organ program's settings yet; divisional combinations and a
  "back to the hand registration" button do not exist.

## [0.9.188] - 2026-12-19

### Fixed
- **A filled pipe made downwards clicked when its key was released (dry sample sets with short releases).** The
  release of such a pipe is brought to its length by laying it out in windows three periods long. The last windows
  were cut off at the copy's end, so the copy never ended with the release's own end but with half a window taken
  40 to 80 ms before it - in a bass pipe whose whole release lasts a tenth of a second that is still in full sound.
  Since 0.9.182 that piece was no longer cancelled by itself and came as a burst 12 dB over the release's decay.
  The last window of a release (and of a struck sound without loops) is now a whole window laid at the copy's end
  and read from the end of the release, so the copy dies away as the recorded release does. The join of a filled
  pipe's attack with its sustain is laid out as before. The copies kept in the filled-pipes cache are built once
  more.

## [0.9.187] - 2026-12-17

### Changed
- **Wind model: the pipes follow a sag far more unevenly.** Every pipe has its own fixed share of the sag; the
  shares lay between 0.55 and 1.45 of it, so a held chord sank almost as one and stayed in tune with itself. They
  now lie between 0.05 and 1.95: some pipes hardly move, others sink nearly twice as far, and a chord held through
  a sag goes out of tune as on a real wind chest. The level change of the sag follows the same share. The average
  is the same, so the depth as a whole is what it was; which pipe gets which share is as stable as before, and
  every perspective of a pipe gets the same.

## [0.9.186] - 2026-12-17

### Fixed
- **An organ made from a Hauptwerk definition did not always switch to the temperament of its samples.** The
  temperament found in the samples was selected only when two thirds of the ranks agreed on one table; an organ
  whose ranks spread over similar tables (Krzeszow: Ordinaire 23 of 47 ranks, Schlick 9, Valotti 6 ...) stayed at
  whatever had been selected before, and nothing said so. After an import the table with the most votes is now
  taken - at least a third of the ranks and more than the next table - as the organ's base temperament and as the
  selected one, so the organ sounds as recorded. When no table leads, a line in the Messages says that the
  temperament could not be told and which one stays selected. Every other load decides as before (two thirds);
  the vote and its figures are written to the activity log.

## [0.9.185] - 2026-12-17

### Added
- **The Kammerton coupler.** Every division has a new coupler in the *Couplers...* dialog, "I Kammerton": the
  keyboard plays its own division two semitones lower as well (the chamber pitch some organs offer beside their
  choir pitch); with the division's *Unison Off* on, at that pitch alone. It is registration like every coupler
  (combinations, crescendo, MIDI). The two keys at the bottom play the pipes the sample folders hold under the
  compass, a hole between them is a filled pipe as everywhere. A Hauptwerk definition's coupler of a keyboard to
  its own division at -2 semitones (Krzeszow: "Copula 2ct") is shown as this coupler.
- **"Footage" for transmissions and extensions.** The switch that shows or hides the footage on a button
  (voicing row) was there for stops with pipes alone; a transmission or extension now has its own.

### Fixed
- **Hauptwerk definitions whose keyboards play their divisions through ventils alone (Krzeszow):** the stops of
  the Rueckpositiv were placed on the pedal and the first manual stayed empty. A division one keyboard alone
  reaches is that keyboard's, whatever switch stands in the way; only a division reached from several keyboards
  (or none) is placed by its stops' names - and there a division's name is asked before any initials ("RP" was
  taken for the pedal's "Rohrwerk Pedal").
- **Two stops of a definition on one sample folder, read at different keys (Krzeszow's Kammerton pedal stops):**
  the folder went to whichever stop stood first in the file and the other became its transmission at the same
  pitch, so "Subbas 16", "Salicetbass 16" and "Quintadenbass 16" sounded two semitones low like their "ct"
  partners, and "Octavbass 8ct" was not lowered. The folder now belongs to the stop whose files stand on their
  own keys. A stop that is another stop's folders read two keys lower - a Kammerton stop - is left out and its
  division shows the Kammerton coupler instead ("P Kammerton"), so that pedal and manuals in Kammerton play the
  same pipes at the same tuning; the import report names the stops left out. A definition read before must be
  read again.

## [0.9.183] - 2026-12-17

### Fixed
- **A filled pipe carries nothing under its fundamental any more.** Where a filled pipe's speech or its release is
  laid out again in overlapping windows ("Pitch shift + time stretch"), the windows left lines under the fundamental -
  the fundamental less the windows' rate, 25-35 dB over what the recorded pipes have there: a thump at the key and
  dirt in the release. Two causes, both gone: the window was often an odd number of frames long, so two windows half
  a window apart did not add up to one (now always even); and whatever the laying out still makes under the
  fundamental is taken out at the end of every copy - everything under 0.75 x the copy's fundamental, nothing from
  0.9 x on, without any shift of the sound (the loops stay where they are). Where a copy begins or ends in full sound
  (the start of a release) its first twelve periods are left as they are, so that nothing new can arise at the
  moment the key is released. A copy of a pipe that itself has sound under its fundamental is left alone when that
  sound may be a part of the tone. The time stretch of attack and release works as before. The filled pipes are
  built once more (their cache made before this version is not used). Measured on a Gemshorn 8' pipe made from the
  pipe above it: under the fundamental -60 to -69 dB before, -139 dB now (the recorded pipe: -91 to -107 dB).

## [0.9.182] - 2026-12-17

### Fixed
- **A filled pipe made from the pipe above it could carry a break of its waveform right where its first loop
  begins** - heard at every pass of that loop. With "timing kept" the speech of such a copy is laid out again in
  overlapping windows and joined to the sustain; for the last window before the join the place where the previous
  window would have continued was cut off at the end of the piece being laid out, so two windows a fraction of a
  period apart were blended (a GemsHorn 8 pipe: 19 frames, 28 degrees of the fundamental and 140 of its fifth
  harmonic). It happened only when the windows' drift ran past that end - one filled pipe of 424 in the set where
  it was found, nine more within the pipes' own unrest. The filled-pipes cache is built anew once.

## [0.9.181] - 2026-12-16

### Fixed
- **Filled pipes carried a comb of faint foreign tones under their own tone** - 73 to 76 dB under a pipe of 12 to
  17 kHz, spread from a few hundred hertz up, weaker the lower the pipe (93 dB under 1.5 kHz). On the highest
  pipes of a 1' or 2' rank, whose own tone is hardly heard, they were what one heard. The resampler that builds
  the copies took the nearest of its 1024 kernel positions; it now blends the two around the exact position, with a
  kernel twice as long: nothing foreign within 129 dB of the tone. This holds for the filled pipes in the memory
  and for the ones the retune writes into the folders; the filled-pipes cache is built anew once.

## [0.9.180] - 2026-12-16

### Fixed
- **The program ended right after a finished retune of the sample folders** ("bad function call"), as it opened
  the report folder. Everything had been written by then - the files, the report and the new configuration - only
  the closing box was lost. Opening a folder lets Windows messages through, and JUCE's delayed call was run a
  second time from inside itself. A delayed call now runs once (JUCE corrected when the program is built), the
  closing part of the retune runs after its timer call has returned, and every waiting function of the program
  (import, search of the sample folders, unpacking, reading of archives, the tuning gate) lets go of itself only
  after its last call has returned.

## [0.9.179] - 2026-12-16

### Fixed
- **A staccato on a key whose attack is cut rang on after the key was released.** With "Attack per key" below zero
  and "Attack cut: the cut beginning still sounds" on, the cut beginning is played by a voice of its own - and that
  voice always played to its end, whatever the key did: a short note ended later than a long one. The key's release
  now fades it out together with the attack it belongs to, over the same time.

## [0.9.178] - 2026-12-16

### Fixed
- **"Sample folder not found" for a folder that is there.** A configuration told its folder trees by the number,
  names and SIZES of the files in three of their stop folders - one file edited after the save (trimmed, new loop
  points, a tuning chunk written by any editor) and the whole tree was refused at the next load as "a folder of
  that name with other samples", with nothing on the screen saying so but a path the organ had never been at. A
  tree is now told by the STOP FOLDERS the configuration's Stop List plays in it: among the folders of the right
  name the one holding the most of them is taken, and only a folder holding none of them is refused. What is in
  the files is never compared. A tree that is still not found is named in the notice as the configuration names
  it, with the folders of that name that were looked at and why each was not taken.
- **Pipe distribution, By speaker load:** the load is counted per SPEAKER, not per place. A mono pipe loads one
  speaker and a stereo one two, so mono and stereo stops of one perspective see each other on the speakers they
  really share - and so do the pairs of an odd number of speakers, which overlap.
- **Pipe distribution OFF with an odd number of speakers (three, five ...):** a stereo pipe played on a pair that
  wraps around the end had its right channel in a left speaker, and one speaker did not get it at all. The speakers
  are left, right, left ... in the order of the cables; a stereo pipe now always has its left channel in the left
  speakers and its right in the right ones - it stays stereo, nothing is merged - and an odd last speaker plays the
  side it belongs to (left).
- **Pipe distribution OFF with mono and stereo stops in one perspective:** a mono pipe played from the speakers of
  one side only. Every mono pipe now plays from every speaker, whatever else the perspective holds.

## [0.9.177] - 2026-12-16

### Added
- **Pipe distribution** - how the pipes are spread over the speakers of a multi-channel output (an organ output
  with several cables: Shift + drag additional cables from the same organ output in Audio routing). It is the first
  item of the Effects chain, always there and never movable: where a pipe plays is decided when it starts. A mono
  sample plays from one speaker, a stereo one from a pair. Three choices:
  - **By key** - each key has its speaker, in turn: C, C#, D ... (what the program always did).
  - **By key and stop** - as by key, with a speaker offset per stop: each further stop of the division's grid is
    offset by one speaker, so the same key of several stops comes from several speakers.
  - **By speaker load** - every pipe goes to the speaker where the fewest similar pipes sound: neighbouring notes
    are kept apart first (they beat in one speaker), then the same note and its octaves. A single line walks through
    every speaker; a pipe keeps its speaker while it sounds, for its release and four seconds after; every
    perspective of a pipe gets the same place.
  - **OFF**: every speaker plays every pipe.
  With nothing to distribute (stereo samples through one pair of speakers) the module shows OFF, cannot be switched
  on and says how a multi-channel output is made. LINKED, Reset, Set for all perspectives and MIDI learn of its
  switch as with the other modules; saved with the effects (configuration, routing file).

### Changed
- A line of "Organ out" in Audio routing is called an **organ output** in every text (it was "row" here and
  "source" there).

## [0.9.176] - 2026-12-15

### Fixed
- **Several files of one key (takes played in turn) kept their own tuning even with "Equal at 440 Hz".** The tuning
  was counted per KEY - from the mean of the takes' pitches - and every take got that one correction: a key whose
  two files stand 20 cents apart (a Principal 8: 060-C at -54 cents, 060-C_bis at -34) sounded 10 cents under the
  target at one stroke and 10 above at the next; in that stop 10 of 54 keys had takes more than 5 cents apart. Now
  every file carries what brings its own pitch to the key's mean, and with "Equal at 440 Hz" every take sounds at
  the target. Without that mode nothing changes: an attack plays as it is recorded (the rule of 0.9.137).
- **Releases of such keys:** every release file is tuned by its own smpl chunk too (the layer's figure was that of
  its first file, for all of them). With "Equal at 440 Hz" a release lands on the target whichever take was
  sounding; without it the release follows the take that was sounding, as before. A stop with one file a key - and
  the releases tuned by the sound (0.9.142, 0.9.144) - is tuned exactly as it was.
- A filled pipe's copy is tuned as the take it was made of.

## [0.9.175] - 2026-12-15

### Changed
- **A cut attack keeps its chiff.** "Attack per key" below zero started the sample that far in - and the chiff at its
  beginning was gone. Now the cut beginning is played too, by a voice of its own, together with the attack that
  starts later in the sample: a third of the cut length in full, the other two thirds fading to nothing; then that
  voice ends. The tone comes sooner and the chiff stays. The cut is rounded to whole periods of the pipe (half a
  period off the set value at most), since the beginning and the attack are one recording and would cancel each
  other otherwise. One more voice per pipe and perspective sounds for the cut length; for a moment the pipe may be
  louder than it was (the output's limiter guards the sum, nothing is trimmed). The key's release does not concern
  the beginning's voice. Switch: Configuration Editor > Advanced global audio > *Attack cut: the cut beginning still
  sounds*, right after *Attack cut fade-in*, on by default, travels with the organ; off = as before.
- **`--retune-bake`** puts the same into the file: the cut beginning laid over the cut attack with the same fade.

### Fixed
- **The auxiliary route ignored where a voice starts in its sample:** a cut attack began at the file's first frame
  there, and so did a release with "Release played from". The auxiliary copy starts where the voice starts.

## [0.9.174] - 2026-12-15

### Fixed
- **A jump of the wave a few milliseconds after a high pipe begins to speak** (seen by the user in a recording and
  marked there: 5.8 ms after a flageolet's first sound the crest of the wave grew by a third within four frames;
  the source file is smooth). The fine playback kernel needs frames behind its position, so a stretch that begins
  in the first frames of a sample was played by the plain (linear) kernel - and a stretch runs to the end of the
  audio block, so the WHOLE first block of every such voice was linear and the second was not. A pipe near 10 kHz
  comes out of the linear kernel weaker and wobbling whenever it is retuned at all. Measured with a steady sine of
  10.5 kHz as the sample, pulled by 24 cents: before, the first 256 frames stood at 73-86 % of the level and jumped
  to 93 % at the block's end; now the level is even from the first frame. The plain stretch ends after the few
  frames the fine kernel needs. It concerned every voice of the fine kernel since 0.8.164 (pipes from "Full kernel
  from" up, and the first block of releases stored at half the rate).

## [0.9.173] - 2026-12-15

### Fixed
- **A click or a gap when a key of a high, nearly pure pipe is released.** The sustaining sample and its release
  sample are two recordings of one tone that start their crossfade at unrelated phases; a pipe that is little more
  than one sine (the top of a 1' rank: its second partial lies above what a file holds) cancels itself in the middle
  of the crossfade when the two happen to stand in opposite phase - measured in a recording of the program, the
  level fell to 8 % of the sustain within 5 ms and came back to 74 % (a rich pipe only loses a few partials for a
  moment). The option *Release starts in the phase of its attack* existed for this and did nothing there: it refused
  every pipe above 6 kHz (two periods were fewer than its 16 frames), read the sounding sample's position without
  its fraction (at 10 kHz a frame is a fifth of a period: up to 78 degrees off) and took the first sounding voice of
  the pipe as the partner, which may be another route's. Now the phase is read over whole periods (two at least, 48
  frames at least) at the exact position, the partner is the voice on the release's own route (the auxiliary route's
  copy follows the attack's copy there), and the option is **on by default** (a key of its own, `releaseInPhase`: the
  old key was saved as "off" into every configuration while the option could not work). Rendered through the engine,
  flageolet 1' key 88, seven key releases: off - the level dips to 14-23 % in the crossfade; on - it stays within
  97-107 % until the release sample's own decay. What it may read is limited (a route: 32 768 frames a block; the
  control thread: 4 million frames a second), so a release of thousands of pipes at once costs no dropout - the pipes
  beyond the limit start as before.
- **Short releases on the auxiliary route.** The shortened crossfade of a dry set's release (0.9.164) shortened the
  fade-out of the first sounding voice of the pipe alone: the auxiliary route's copy (and a second route's voice)
  went on fading over the long global time while its release came in over the short one - a bump or a gap, and the
  old tone hanging on for a tenth of a second there. Every sounding voice of the pipe is shortened now.

### Added
- **`--retune-bake` also puts "Attack per key" into the files:** a cut attack begins that far into the sound with the
  *Attack cut fade-in*, a delayed one has silence before it (loops and markers move with the sound), a filled pipe by
  its own key's value; the new configuration has those values at zero. The value is baked as set - the random share
  of it (*Randomize*) and the rules for repeated strokes cannot be in a file.

## [0.9.172] - 2026-12-15

### Fixed
- **Foreign tones under high pipes that are retuned while they play.** A pipe of 8-17 kHz pulled by 76-190 cents at
  play (a 1' rank with "Equal at 440 Hz" whose files stand off their rank) carried a comb of lines 52-58 dB under
  the tone, thousands of hertz away from it - in the band the ear hears best, under a tone it hardly hears. Three
  causes, all in the finer playback kernel and the retune bus: the kernel's table was read at fraction x 127 instead
  of x 128, so the read position crept back by up to 1/128 frame within every frame and jumped (the main cause:
  simulated outside the program, 8 and 16 taps alike gave -52..-58 dB with it, 16 taps without it -92 dB); the
  retune bus took the nearest of its 128 rows without blending them; and eight taps were too few for tones so close
  to half the rate. Now: sixteen taps (Kaiser 9), the rows blended at their true fraction in the kernel and in the
  bus.
- **Loops of filled pipes.** A built copy's loop was its source's loop divided by the pitch ratio and rounded to whole
  frames - half a frame of error, 30-60 degrees of phase for a partial of 8-13 kHz, a seam of -5 to -17 dB at every
  pass of the loop (a Carillon's filled pipes). The copy is now laid out once more so that every loop is a whole
  number of frames to a fraction of a frame, as the retune tool does for a written file. The filled pipes cache is
  built anew by itself.

### Added
- **`--retune-bake "<configuration>"`**: the retune with the voicing put into the files - the stop's volume, volume
  and treble per key (the engine's own treble filter), attack gain and time; a filled pipe takes its own key's. For
  files that are to sound right outside the program.

### Changed
- **A retune never writes to the configuration it was given.** The organ of the new files is saved beside it as
  "<name> - retuned.json" ("<name> - retuned, voicing in the files.json" after a bake, the baked values at zero).
  Until now the configuration's fingerprints were taken out before the run and the file saved anew after it.

## [0.9.171] - 2026-12-15

### Changed
- The kind of display for Roman Sowa's second protocol is named as he names it: "Sowa gen. 2" (it read "new
  protocol").

## [0.9.170] - 2026-12-15

### Fixed
- **Filled pipes of compound stops had their ranks out of balance.** The formant filter of a filled pipe drew the
  sound's envelope as if a partial stood at every multiple of the fundamental. A Carillon, a Cornet, a mixture - and
  a stopped pipe with its weak even harmonics - have none at many of them; the envelope fell into every such gap, and
  the filter, moving those valleys, cut some partials by up to 18 dB and raised others by up to 12 (measured on a
  Carillon's pipe filled from a fifth below: the Terz rank 8 dB down, a harmonic of the 4' rank 16 dB up; an Octave 8'
  the same way came out with the smooth slope intended). The envelope now runs over the partials that really sound:
  a gap, or a weak partial between two strong ones, no longer pulls it down; every sounding partial holds its level
  0.6 of the way to the sounding partials beside it (it was: to the next multiple of the fundamental); and the
  lowest partial that sounds is left alone, as the fundamental always was (a Carillon's file is named by its 8' key
  and sounds from the octave up). Measured after it: the Carillon's two ranks within 0.3 dB of each other, a
  Cornet's five ranks an octave up within +3 / -3.5 dB (it was +8 / -16), the Octave 8' exactly as before. What
  stays: a strong partial right before a steep fall of the spectrum is still lowered when the pipe is filled from
  far away (a mixture's 1' rank a fifth up: 6 to 7 dB) - that is the formant rule itself; *Formants* at 100 % switches
  it off for a stop. The filled pipes cache is built anew by itself.

### Added
- **Roman Sowa's displays by the message of his gen. 2** (MIDI panels > Text displays, the kind "Sowa gen. 2"): as many
  lines as the display shows (1 to 8), every line in the colour of the thing it shows and in a font size of its own
  (1 to 5), each line sent by itself when it changes. The bar items (swell, crescendo, loading, level) are bars the
  display draws itself (so far the large display only), their size set on the card. The screen is cleared when
  everything is sent anew. The other kinds of Sowa's displays keep the standard display message.

## [0.9.169] - 2026-12-14

### Fixed
- **Filled pipes went over full scale and were cut off.** The copy built for a filled pipe carried a burst of a few
  frames at its very end (and a release's copy at its start), up to 14 dB over the copy's own sound: the formant
  filter's answer to a file that ends - or begins - in full sound. The copy "went over", was cut off at full scale,
  and anything that looked at its peak took it for a loud pipe. Now the copy is faded to nothing over its last 5 ms
  before the filter (only behind its last loop) and continued past its edges by its own mirror image; and a copy is
  never cut off any more - when its loudness cannot be matched within full scale, it stays just under it. Copies in
  the filled pipes cache keep their old form until the cache is emptied (Configuration Editor).
- **A reed is never taken for a celeste.** Reeds stand off the flues by the day's temperature, one way and more in
  the bass - exactly what the celeste test looks for; a Trumpet 16' and a Vox humana were played with an undulation
  modelled on top when "Equal at 440 Hz" was on. Known by the stop's name (trumpet, posaune, fagot, oboe, krummhorn,
  schalmey, vox humana, regal, dulcian ...).

### Added
- Voicing: the pipe on / off boxes of the per-key row can be switched by a **drag** - press a box and draw over its
  neighbours, they all take the state of the first; the pipes are switched once, when the mouse is released.

### Changed
- Sample folders retuned on the disk (`--retune`): the pipes the organ fills are built at their full level (no over
  to repair any more); a built pipe that sounds above MIDI note 127 (the top keys of a 1' rank) is written with its
  smpl chunk an octave lower and listed; a file without a smpl chunk whose pitch cannot be measured from its sound
  goes by what its nearest neighbours are moved by and gets a chunk; a file whose chunk names another octave than its
  neighbours' is retuned in its own octave; a loop may ask up to half a cent of the pitch inside it for a whole
  length (0.36 cent at the most on 15 000 loops - at 0.05 cent 75 of them had to be rounded, with seams up to 16 dB
  worse); stops can be named plain (no celeste kept) or left out.

## [0.9.168] - 2026-12-14

### Added
- **Sample folders retuned on the disk.** `LibreOrgan.exe --retune "<configuration>"` loads the configuration and
  works out, for every sample file of the folders it uses, what "Equal at 440 Hz" plays it at with the selected
  temperament - the file's number in equal temperament at a1 = 440 Hz, mutations pure above their key, a celeste
  with its undulation - plus a tenth of a cent (a smpl chunk with a fraction of exactly 0 is garbled by some
  programs). That first form is a dry run: everything is computed and reported (`retune.txt`, `files.csv`,
  `loops.csv`), no file is touched. `--retune-write "<configuration>"` replaces the files:
  - every file is resampled by its own shift (a long windowed sinc in double precision; the width and kind of the
    file are kept), a release by the ratio of the attack of its name, an over is repaired (the take and its releases
    lowered together) and listed;
  - the loops are not searched anew: their points go along and their length is made a whole number of frames again -
    the true period of each loop is measured to a fraction of a frame and the half frame a plain rounding would leave
    is taken out by letting the ratio differ by hundredths of a cent inside the loop (a few tenths for a short loop or
    for loops lying over each other - listed with their figure). The seam of every loop is measured before and after
    and reported;
  - the pipes the organ fills from their neighbours (the division's compass; a pipe switched off in the voicing is not
    filled) are built from the retuned files by the program's own copy builder - the method, the formant share and
    the timing of the configuration - and written as `<number>-<note><suffix>_fill.wav` with their releases; their
    loops are their source's;
  - the configuration is saved at the end with the note of what its folders now hold.

### Fixed
- A rank whose files all say "unity note = the file's number, fraction 0" in their smpl chunks - a set tuned exactly
  to 440 Hz - was taken for a rank without any tuning data (no footage, no temperament, no correction). It is a valid
  tuning.

## [0.9.167] - 2026-12-12

### Fixed
- A Novation Launchpad whose pads were taught to stops by MIDI learn stayed dark (#367): a taught button only
  listened, nothing was sent back. The state of every taught button (stop, transmission, coupler, tremulant,
  combination, Set, crescendo) now goes back to the device it was taught from: a Launchpad shows the pad in the
  colour of its division - full when on, dim when off, dark when the organ has no such stop. The first Launchpads
  (Launchpad, S, Mini) and Mk2 / X / Mini Mk3 / Pro are told apart by the name of their MIDI port.

### Added
- Configuration Editor > Console > "MIDI learn: LEDs of the taught buttons": Launchpads (default), Every device
  (the taught message is sent back, on = 127 and off = 0), None.

## [0.9.166] - 2026-12-11

### Changed
- MIDI panels: "Displays and values" is two tabs now. **Text displays**: a display is a card - its address, its
  kind, under "Line 1" / "Line 2" the things each may show ("+" adds one; a line with several shows the one that
  changed last), at the right what the display reads now, and "Show its address" (the display itself reads
  "Display 41" for three seconds). **Pedals, faders, bars**: the same things as a number by a MIDI message - "Shown
  as a number on" for an LED bar, a number display or a motor fader, "Moved by" for a pedal, a fader or a knob,
  with a Learn button (move it).
- The colour of a display belongs to the FUNCTION, no longer to the display: crescendo, combination and bank, the
  organ's state, other texts each have one, a swell takes its division's. A display takes the colour of the thing
  it shows that changed last. A click on a colour dot chooses the colour (the same setting as on "Colours and
  messages").
- The word "lamp" is "LED" in every text.

### Added
- Roman Sowa's displays as kinds of a display: MiDisp, MiDisp3 / MiDisp3C, and KWIKAMO (eight lines over four
  addresses in a row, eight marks at its sides lit by MIDI notes: everything ready, recording, Set, clipping,
  crescendo on, loading, messages).
- Perspective prefixes: "such" and "suchy" in a folder's head mean the perspective Dry and are written into the
  Perspective patterns by themselves, like the other known words (dry, direct, diffuse, rear ...).

## [0.9.165] - 2026-12-11

### Added
- MIDI panels, Displays and values: a line of a display takes several things (the "+" at its end) and shows the one
  of them that changed last - Swell I and Swell II on one display, the crescendo and the combination on another.
  Until anything changes the line shows its first thing; the meters (polyphony, DSP, level ...) never take a line by
  themselves. The explanations of the two lists are rewritten ("Numbers instead of text ...").

### Fixed
- A perspective prefix without a letter ("02-") is never learned and never kept: one such prefix in the line
  "Diffuse" took every folder whose name begins with "02-" (a dry set "02-such-4_..." came up under Diffuse). It
  came from the common beginning of "02-diffuse-" and "02-difMk2H-". Such a prefix is taken out of the lists
  wherever it stands (a configuration, this computer's Patterns.json, the Perspective patterns dialog), logged.

## [0.9.164] - 2026-12-08

### Fixed
- Filled pipes of samples without loops: every such pipe carried a row of foreign partials beside and under its tone
  (a flute's top keys: lines 1200 Hz from a 1746 Hz tone, 48 dB under it, and a rattle of finer ones). A sample
  without loops was taken for a struck sound and the whole of its copy was laid out again in time, in windows of
  three periods; a pipe's held tone does not survive that. A held tone without loops is now treated like a looped
  one: the copy is the resampled pipe, only the speech of a copy made downwards is timed. Struck sounds (a
  harpsichord, chimes) are built as before. The copies of such stops are built anew once.
- A time stamp at the end of a folder's name is no footage: "Octava2-261022_0017" was read as 1/7' ("0017") and the
  stop transposed by 46 semitones; "fletna8-260624_2302" had no footage at all. Blocks of four or more digits with
  a date among them are left out, and a number that begins with a zero is never a spaceless mutation footage.

### Added
- "Short releases: crossfade no longer than their decay" (Configuration Editor, Advanced global audio; on by
  default, travels with the organ): a release that dies away within a fraction of a second - a dry set - is
  crossfaded with its pipe in half of its own decay at most. The release fades of 110 ms are made for wet sets: with
  them the old tone hung on into the next one and the dry release was played only once it was nearly silent. Stops
  whose "Release xfade" is not x1 keep what they were given.

## [0.9.163] - 2026-12-06

### Added
- MIDI panels: Novation Launchpad. "New positions" makes the whole of a Launchpad X / Mini Mk3 / Pro, a Launchpad Mk2
  or one of the first Launchpads (Launchpad, S, Mini): the 64 pads for the organ, the top row for <<, >>, the bank,
  Set, cancel and the pages, the right column for combinations 0 to 7. "Lamps" (above the positions) makes a pad
  show the colour of what it holds - bright when it is on, dim when it is off, dark when it holds nothing; the
  newer Launchpads are put into their programmer mode by the program and back into live mode at the end.

### Changed
- The MIDI panels window no longer names Hauptwerk ("Status messages", plain texts); the manual says that the
  display and status messages are Hauptwerk compatible, in the encoding Tabula Magna reads.

## [0.9.162] - 2026-12-06

### Added
- MIDI panels (top bar): two-way MIDI for hardware with lamps and displays, in the formats Hauptwerk-compatible
  hardware understands. A panel is described once for this computer - its MIDI in and out, its positions (the
  message a switch sends, the message its lamp follows, the address of its display) - and every organ fills it by
  itself in the grid's order: stops by division, couplers, tremulants, noises; in pages when the organ has more
  than the panel holds; the order can be changed by hand for one organ. Fixed positions: combinations, Set, <<, >>,
  bank, Tutti, cancel, Crescendo, page. The stops' names go to the displays (Hauptwerk's 32-character LCD
  messages) with a colour for each division, for couplers, tremulants, noises and buttons.
- Free displays with one thing a line: organ name or the loading in per cent, combination (also the number
  alone, as the console reads it: "314", and "31-" while no button of the bank is chosen), bank (also the number
  alone), temperament, pitch, master, crescendo and every swell as per cent, as a bar or as a number,
  polyphony, DSP, RAM, output level, what changed last, a fixed text. Values (crescendo, swells, master, the
  combination number, the bank number) go out as control changes or NRPN; crescendo, swells and master come in
  the same way.
- Hauptwerk's status variables where they mean the same here; "everything ready" (variable 38) once the organ is
  loaded and the audio runs, and "not ready" as the very first message when the organ or the program goes - for
  hardware that switches the amplifiers; raw messages of the user's own for the same two moments.
- MIDI monitor: every message in and out, in hex or decimal, with its meaning and what the program did with it;
  the last messages are part of a problem report.
- MIDI learn understands NRPN (a switch that sends one was learned as "controller 99" before).
- Tools/MidiPanelMock: a stand-in for a hardware panel, for our own tests (not part of a release).

## [0.9.161] - 2026-12-05

### Changed
- Stop folders: the folder's button switches the folder alone. Every row under it - a stop or a transmission
  indented under the folder - has its own switch (its button under the folder's open voicing) and sounds while the
  folder is on AND the row is on. A row switched off stays in the memory. The rows' switches are saved with the
  voicing of the organ; Tutti, the general cancel, the crescendo, registrations and combinations switch the folder
  alone - a combination brings the rows back too when "Combinations hold the voicing of the stops" is on. In older
  files every row is on.
- Windows: every loaded sample is locked in the RAM (it cannot be moved out of the program's working set any
  more). The floor of 0.9.160 alone did not hold: at idle Windows took 11 GB of a loaded organ out of the working set.

### Fixed
- A stop folder switched by a learned MIDI message lit up and stayed silent: MIDI switched the folder's button,
  the click also switched the rows under it. With the rows' own switches both do the same.
- Tooltips came up right after a click on a button (a click soon after the mouse arrived, or a click that rebuilt
  the row). After any press, release or turn of the wheel no tooltip comes until the mouse has left that place and
  rests again.

### Added
- Configuration Editor > Console: "Tooltips: a hint when the mouse rests on a control" - off: no tooltips at all.

## [0.9.160] - 2026-11-29

### Fixed
- A load stopped as "memory full" with 26 GB free (Billerbeck, 32-bit float, packing Automatic) and left a stop out:
  the rule "the system is taking the program's memory out of the RAM" counted pages Windows had only moved out of
  the program's working set while the organ's own file reading filled the memory with file cache - they were still
  in the RAM. The rule counts only when little memory is left, and on Windows the program now holds its working set
  in the RAM (a floor that follows the load), so the file cache gives way, not the samples.
- Packing Automatic never drops a stop while something is left to pack: a stop the memory stopped in the middle is
  read again after one more level was packed. After the false alarm everything had been packed for nothing.
- The room kept for the copies of filled pipes counts them packed where they will be packed - tens of GB stood
  free while more levels were packed than needed.
- The program ended a minute or more after its window had gone with a big packed organ (the samples were freed one
  by one): the memory is left to the system, which takes it back at once.
- "Searching for the sample folders" took 24 s for an organ lying unpacked on a disk, and the window did not answer
  for half a minute after it, when archives were remembered in Locations.txt: every candidate path of every tree was
  looked up in them and its fingerprint checked again and again. An archive is looked into only when the disk it
  lies on could make it the faster source, and a fingerprint's verdict is kept for the load.
- The load box listed the perspectives in the order an older file's pattern lines had (Diffuse, Direct, Dry, Rear):
  the lines keep their order only when the user made it (a column dragged, the lines written by hand) - else the
  default order (Dry, Semi-Dry, Front, default, Direct, Diffuse, Distant, others, Rear) at every load.

### Changed
- Packing Automatic packs the recordings with a tremulant first (they sound only while their tremulant runs), then
  the pedal, then the manuals from their outer keys inwards.
- The box of a load the memory really stopped names what makes an organ smaller in the load box.

## [0.9.159] - 2026-11-29

### Fixed
- The tick "Recorded tremulant" is a plain switch again: a click on a ticked box unticks it and the rate stays where
  it is (0.9.158 moved the rate to the nearest recorded speed instead when it stood at none). Only ticking an
  unticked box sets the nearest recorded speed.
- The tick is shown by one rule in all three places (Divisions dialog, the right-click Tremulant settings, the
  Configuration Editor): only while the organ holds recordings this tremulant plays. The Editor showed it always.
- A tremulant plays a recording within 0.05 Hz of its speed (half a step of the rate sliders); it was 0.011 Hz, and a
  measured speed such as 6.25 Hz, which a slider shows as 6.2 or 6.3, fell silent at the next touch of a slider.

## [0.9.158] - 2026-11-28

### Fixed
- The tick "Recorded tremulant" still looked as if the program took it off: 0.9.156 showed it unticked whenever the
  rate stood at no recorded speed. It stays as it was set. Its text is white, and orange only while it is ticked
  and the rate stands at a recorded speed - the recordings play. Ticked and white: the model plays, and a click
  sets the nearest recorded speed; a click on the orange one switches it off. (0.9.157 was never given out.)

## [0.9.156] - 2026-11-28

### Fixed
- Recorded tremulants, a stop dragged into another division: its recording kept "Tremmed by" the old division, whose
  tremulant no longer acts on it; and in a division that has recordings of its own at another speed it could never
  play - the tick "Recorded tremulant" went off as soon as the rate left that division's one speed, and ticking it
  put the rate back.

### Changed
- The speed a recording was made at belongs to the recording's row. A stop moved to another division (on the grid
  or in the Stop List) takes "Tremmed by" along: the new division's tremulant, unless the tremulant it named shakes
  that division too; moved back, it finds the tremulant it was recorded with again. A file saved with such a stop
  before is put right when it is loaded.
- One rule for what sounds: a tremulant plays a recording while it runs at that recording's speed; at any other rate
  the tremulant model plays.
- The tick "Recorded tremulant" names every speed its tremulant plays ("4.8 / 6.4 Hz"), is no longer taken off when
  the rate moves, and shows on whenever the rate stands at one of the speeds. A click on the tick that shows off
  sets the nearest recorded speed; a click on the shown tick lets the model play. Divisions dialog, Tremulant
  settings and Configuration Editor alike.

## [0.9.155] - 2026-11-28

### Fixed
- Linux: the Organ catalog said "No" under "Samples on this computer" for every organ on a disk that was not
  mounted - only a load mounted the disks. Opening the catalog (and Refresh) now mounts the disks the lines of
  Locations.txt name, then looks; a disk that cannot be mounted is named in the catalog's status line. The file is
  read anew when the catalog opens.

## [0.9.154] - 2026-11-28

### Removed
- Configuration Editor > Noises: the temporary row "Recorded tremulants of a
  Hauptwerk definition" (it served organs made before the recorded tremulants
  were read; the published organs carry their recordings now).

## [0.9.153] - 2026-11-28

### Changed
- **Combinations are the list of what is on** (#342: no piston lit orange once an
  organ had gained a row - the button of a noise, a stop folder, a recording -
  because the lamp wanted the same number of stops as when the piston was stored).
  A combination now lists what is on and nothing else; a recall switches on what
  it lists and everything else off, also a stop loaded into the organ after it
  was stored, and only the difference is switched; the piston is orange while
  exactly the listed things are on. The blower and the recordings with a
  tremulant are never part of a combination (Tutti and the general cancel leave
  the recordings alone too). A combination with nothing on is empty. Stops that
  are not in the organ now wait in the combination and are named in the piston's
  tooltip and, after a combinations file is read, in the Messages. A stop
  dragged to another division or renamed takes its combinations and crescendo
  steps along; a row remembers where it stood, so an older combinations file
  finds it. Older combination files are read as before.
- A recall no longer builds the whole grid anew (only the lamps change), and
  storing and recalling are written to the activity log.
- The portable export writes ONE file into the Publish folder,
  `<name>.portable.zip`, with the configuration and its README inside (no loose
  `.json` and README beside it; the loose files of an older export go to the
  recycle bin).

### Added
- Configuration Editor > Console > Combinations: what a combination holds -
  the noise buttons, the couplers, the tremulants (on by default), the swell
  positions, the tremulants' rate and depth, the temperament (off by default),
  beside the voicing and the top row's sliders. A group that is off is neither
  stored nor changed nor compared for the lamp; a combination changes a group
  only when it was stored with it. The voicing a combination holds is that of
  the stops that are on in it, with their recordings with a tremulant.
- Voicing row: **Footage** - off, the button shows the name alone (on the
  stop's transmissions too).

## [0.9.152] - 2026-11-28

### Fixed
- **A recorded tremulant follows its stop in everything it has no control
  for.** A recording's own voicing holds its stop volume, its per-key rows and
  its release crossfade; the rest is now its stop's: the perspective boxes (a
  perspective switched off silences the recording's too, at once), the
  velocity-layer boxes, attack gain and time, the random pitch error of each
  pipe, one-shot, the 440 Hz switch, the undulation and the transposition.
  Before, the recording used hidden settings of its own.

## [0.9.151] - 2026-11-28

### Fixed
- **A transmission plays its stop's recorded tremulant.** Which recording
  sounds is decided by the tremulant that shakes the stop's home division -
  the division whose swell, wind and tremulant act on the pipes whichever
  keyboard plays them. It was asked of the division of the pressed key, so
  through a transmission the recording stayed silent.
- **A stop moved to another division keeps its recorded tremulant.** Its
  recording still names the tremulant it was made with (*Tremmed by*); in the
  new division it is played by any tremulant shaking that division that runs
  at the recording's speed, unless another recording of the stop names that
  tremulant. Where none does, the stop plays with the tremulant model and the
  recording's button says *needs trem. at N Hz*; the tick *Recorded tremulant
  (N Hz)* is shown for such a division too and sets the speed.
- A stop folder's child dragged to another division on the grid takes its
  recordings along.

## [0.9.150] - 2026-11-28

### Added
- **Recorded (sampled) tremulants.** Many sample folders hold a stop's pipes a
  second time, recorded with the tremulant running. Such a recording is now a
  row of the Stop List's **second level** under its stop (indented twice;
  "Tremmed" and the division whose tremulant plays it where other rows have
  their transmissions). While that tremulant runs and its tick *Recorded
  tremulant (N Hz)* is on, the recording sounds instead of the stop - through
  the stop's button, its transmissions and the couplers, key by key and
  perspective by perspective (a key or a perspective without a recorded file
  plays the plain pipe with the tremulant model). A stop may have several, one
  per tremulant (its own division's first).
  - The tick stands beside the tremulant's rate in the Divisions dialog, the
    right-click Tremulant settings and the Configuration Editor; the rate is
    set to the recorded speed, moving it unticks (the model plays), ticking
    brings it back.
  - The default of a tremulant's rate (double click, reset) is the speed its
    Hauptwerk definition gives it, with or without recordings; without a
    definition the speed of its recordings.
  - In the stop's open voicing the recording is a row of its own (a tree shows
    the levels) with its own stop volume, volume / treble / attack per key and
    release crossfade; its button puts the samples into the memory or gives it
    back - in place: the grid, the open voicings and every other stop stay as
    they are, held keys cross over. No place in combinations, crescendo or
    Tutti, no alias, no transmissions.
  - A tremulant switched under held keys crosses the pipes over in phase
    (*Recorded tremulant: crossfade*, 180 ms, up to 1 s; *Recorded tremulant:
    crossfade curve*: linear, equal power or between the two); the release of a
    recording gets a share of the model (*Recorded tremulant: model on its
    releases*, 40 %).
  - A Hauptwerk definition's alternate ranks and hidden "(Tremmed)" stops are
    read as these rows, with their tremulant, its division (a general
    tremulant sits on the first division it shakes that has no other, the
    others are its targets) and the per-pipe levels - a tremmed rank that no
    stop row of the definition names (Billerbeck's Rear) is joined to the
    plain rank of the same name and perspective; without a definition the
    folder names decide ("tr" / "trem" + a tag appended, a tree "OWTR" beside
    "OW") and the speed is measured in the samples. A stop with two such
    recordings has two tremulants: the folders do not say where the second
    sits, so it is given the neighbouring division as a guess to correct in
    the Stop List.
  - The load box has the tick *Recorded tremulants* after the perspectives.
  - **For an organ made before:** Configuration Editor > Noises >
    *Recorded tremulants of a Hauptwerk definition* adds them to the loaded
    organ - each recording under the row that plays its stop's folder
    (wherever that row stands now), the tremulant rates as the definition has
    them, each recording with its stop's voicing moved by the definition's
    level difference. Only the recordings are read; nothing else of the
    configuration is touched. (It takes the place of *Noises of a Hauptwerk
    definition*, no longer needed.)
- **Ignored patterns hold no tremulant patterns any more.** The defaults are
  "output", "Traktur", "mustr"; "trem", "\*_tr", "\*trrp" and their like are
  taken out of every list that brings them (an older configuration, this
  computer's Patterns.json). Folders of tremulant recordings and of a
  definition's tremulant waveforms are left out of the scans by what they are.
- **Tremulant pitch drop** (per division: Divisions dialog, the right-click
  Tremulant settings, Configuration Editor; -20 to 0 cents, default -1): a
  running tremulant takes wind, so the pipes it shakes sound a little lower
  all the time it is on - the modulation swings around that.
- **Tremulant: harmonic filter steady loss** (0 to 3 dB, default 0.5): the part
  of the tremulant's tone loss that stays while it runs; the dip of
  *Tremulant: harmonic filter* swings on top of it.
- **Release starts in the phase of its attack** (Advanced global audio, off by
  default): the release begins up to one period later, in phase with the pipe
  it fades into.
- **Set for all perspectives** in a module's header of a perspective's Effects
  dialog: the module copied to every other perspective, never the auxiliary.
- The tree of a stop folder (lines to its children) in the Stop List.

### Fixed
- **A Hauptwerk definition's tremulant speed was 10 % too fast**: the two
  figures are the frequency when engaged and when disengaged - the middle of
  them was taken for the rate.
- **The temperament of an imported organ**: the temperament found in the
  samples became the base one only; the selected one stayed, so the organ was
  retuned. It is selected too now.
- **The load box ordered the perspectives by the alphabet** when the file gave
  them no pattern line (Diffuse, Direct, Rear).

## [0.9.149] - 2026-11-27

### Fixed
- **The open voicing of a noise's button and of a stop folder without pipes
  did not wrap**: they had one line of their own, and in a narrow column (the
  pedal) the last perspective box was cut and the Alias was not there at all.
  Every open voicing - a stop, a transmission, a stop folder, a noise's
  button - is laid out by the one wrapping walk now, in any width: the lines
  beside the button, then lines of the row's whole width under it; a box that
  fits nowhere whole is made narrower, never cut; the perspective boxes wrap
  box by box when one line cannot hold them, and so do the velocity layers.
  A noise's button: Alias, One-shot, Release xfade, the perspectives, then
  its Stop volume.
- A transmission's open voicing kept lines for six sliders although it shows
  two - in a narrow column it was taller than it needed to be.

## [0.9.148] - 2026-11-27

### Fixed
- **The wheel on a voicing slider changed its value and scrolled the workspace
  at once.** A voicing row listens to the mouse of its own sliders (right-click
  = MIDI learn) and so heard every notch on them too - and passed it on to the
  area that scrolls, although the slider had taken it. A notch a row (a
  division header, the Stop List, the hint and glow layers) hears as a
  listener is no longer passed on. Over a slider that did not listen the page
  had scrolled twice as far for the same reason.
- **A slider that "did not catch"** (no orange frame after the 0.4 s, the
  mouse had to come again): a notch on a slider that did not listen yet was
  taken for a scroll, and the slider then waited for a new move of the mouse -
  also when nothing had scrolled (a dialog that fits its window, a page at its
  end). Now only the 0.4 s of rest start anew when the page stood. And a move
  straight onto a slider within 0.3 s of the last notch counts as the user's
  move (12 px or more), not as the hand shaking on the wheel.
- **Tooltips came only while the program was the one in front.** With another
  program having the keyboard (writing elsewhere, the console beside it) the
  mouse resting on a control showed nothing, anywhere - while the sliders took
  the wheel and the buttons lit up. A tooltip now comes wherever the mouse
  rests on a control of the program, in the main window and in every dialog.
  A flag of the tooltip window's own ("a button is down") that could stay set
  after a press whose release never arrived is gone; the system's own state of
  the buttons is asked.

### Added
- Tooltips for the controls that had none: the voicing row's Stop volume and
  perspective boxes, the Divisions dialog's bass octave layouts, MIDI channel,
  wind and tremulant sliders, the boxes of the Couplers dialog, the
  Configuration Editor's top-row sliders and a few of its boxes, Show cables
  of the Audio routing, the Close buttons.
- The activity log says what the wheel and the tooltips do when they do not
  do what is expected: "Wheel over the slider ... before it listened", the
  first tooltip of a session with its place, a tooltip held back for seconds
  with the reason. `ORGAN_TIP_DEBUG=1` logs every tooltip.

## [0.9.147] - 2026-11-27

### Changed
- The README the program writes for a published configuration names no
  version in its text any more ("Load Configuration ... opens the zip as it
  is"); the version stands only in *The configuration* ("LibreOrgan Sampler
  ... or later", "Saved with"). The published READMEs were cleaned the same
  way.
- The list of published configurations (`INDEX.md`) and the Organ catalog
  window have a **Published** column - the day the configuration (its latest
  version) was published - and sort by it.
- The default order of the perspectives: Dry, Semi-Dry, Front, default,
  Direct, Diffuse, Distant, any other one by the alphabet, Rear, auxiliary.
  An organ read from a Hauptwerk definition gets its Perspective prefixes
  lines in that order (it was the order the definition happened to name
  them), and a perspective without a line stands at its place among the
  lines ("default" was always first, others after Rear). Lines keep the order
  you gave them by dragging a column; the published list follows the same
  rule.
- The robot that sorts merged configurations works on the repository as it is
  at that moment and starts again when another merge came meanwhile: several
  configurations merged in a row no longer leave failed runs.

## [0.9.146] - 2026-11-27

### Fixed
- A noise whose release is the end of its own looped file (Altenbruch's
  Cimbelstern and blower: the definition names the same file for the loop
  and for the release) played the whole file again from its beginning when
  it was switched off - the Cimbelstern rang another 30 seconds. The release
  now starts at the file's release marker: the last cue marker in time when
  it lies after the loop, else the end of the loop. A folder read without a
  definition takes the tail of a looped file as its release the same way.

### Changed
- *One-shot* is back in the voicing row of a noise's button that loops (it
  was in the Noises window's unfolded row alone): one value, two ways to it.

## [0.9.145] - 2026-11-27

### Added
- **Organ catalog** (a new top-bar button, and a button on the empty console):
  the organs published in the repository's `libreorgans/` folder, listed in
  the program with the website's columns - organ, divisions, stops, RAM,
  routes - and a sixth one, whether the organ's sample folders are on this
  computer (the search a load does, run quietly): Yes, or - where they are
  not - the link to the page where they are bought or downloaded (the link
  the publisher gave at the save). A click on a header sorts;
  the filter row narrows the list by a word, by RAM or to the organs whose
  samples are here. *Download and load* fetches the organ's zip and hands its
  configuration to the same path as Load Configuration (the load box, the
  copy into the LibreOrgans folder, keep / replace, the merge).
- An organ whose samples are free (the Rural Organ demo) can be fetched with
  them: *Download with its samples* puts the archive into
  `Documents/LibreOrgan/LibreSamples` and loads the organ from it.
- The robot that writes `INDEX.md` writes `libreorgans/catalog.json` from the
  same published zips; `libreorgans/SAMPLES.txt` names the free sample
  archives. The internet is asked only while the catalog window is open.
  Plug-ins of a downloaded configuration come switched off. Linux downloads
  through the system's `curl` or `wget` (no new library is linked).

## [0.9.144] - 2026-11-26

### Changed
- **A release tuned to its attack by the sound follows the lowest rank** that
  sounds clearly in the attack and in the release (within 20 dB of the
  strongest partial of each). The release's loudest rank was a coin toss
  where two ranks of a release are equally loud (Schorndorf Siebenquart, key
  69, long-held release: the upper rank won and the attack's main rank jumped
  by 24 cents). The ear takes the pitch from the lower rank, and on the keys
  whose smpl chunks are right the lower rank's shift is what the chunks say.
  *Release tuned to its attack by* has two choices now: the sound, or the
  smpl chunks alone.

## [0.9.143] - 2026-11-26

### Added
- **A pipe that sounds far from its smpl chunk is found** (the second look of
  the pitch measurement). Until now the measurement looked 43 cents around
  the chunk's pitch and believed the chunk when it found nothing there. Now,
  when no pipe sounds at the chunk's pitch, the same spectrum is searched up
  to three semitones around it: the peaks are read as harmonics of a
  fundamental there, and the sound is taken when two of the harmonics 1-4
  agree and either a third one agrees or the two are the spectrum's strongest
  peaks. The case is the deep bass, where a chunk may name the neighbouring
  note. A well prepared chunk stays believed: nothing is taken within the 43
  cents the first look covers, and nothing in a rank whose pipes the first
  look cannot measure in more than half of the files (a compound stop). The
  log names every such file with both pitches.
- Manual: the subchapter **Fine-tuned mixtures** (why a resynthesised
  compound stop sits beside its original recording as a velocity layer).

## [0.9.142] - 2026-11-26

### Added
- **A release is tuned to its attack by the sound** where the smpl chunks are
  off it (Schorndorf Siebenquart: a resynthesised attack with an honest chunk,
  raw releases whose chunk is one generic figure - the chunks said 35 cents,
  the two ranks stood 51 and 112 cents apart). At the load the partials of
  the release and of each attack of the pipe are paired and the shift between
  them measured; where it differs from the chunks' difference, the release
  follows the sound and the key's name turns red in the voicing (the tooltip
  gives the figures). Samples that carry the same chunk are one recording and
  are left alone; every perspective of a stop takes the same shift.
- Configuration Editor > Advanced global audio > **Release tuned to its
  attack by**: the loudest rank of the release (default), the loudest rank of
  the attack, or the smpl chunks alone. Travels with the organ.

### Changed
- Manual and website: the program measures the pitch of every pipe from its
  sound, so samples need no tuning data (the manual still said a file without
  a smpl chunk "cannot be retuned").

## [0.9.141] - 2026-11-26

### Changed
- **The fastest source wins, archives included**: among the places the
  program finds by itself the folder on the disk and the archive that hold an
  organ are compared by the speed measured for their kind of disk and this
  computer's cores - unpacked folders on NVMe, archives on NVMe, archives on
  another SSD, unpacked folders there, and so on (an archive stood behind
  every folder on a disk before). The log says which was taken and why.

## [0.9.140] - 2026-11-26

### Changed
- **The fastest disk wins** among the places the program finds by itself (the
  configuration's own place and the folders it remembered): NVMe first, then
  another SSD, a hard disk, a network folder - whatever their order in
  Locations.txt. Your own lines above the marker keep your order. The log
  names the place every folder tree was taken from and its kind of disk.

### Fixed
- A remembered folder that holds the packages directly (`<folder>/002704`)
  lost to any folder holding them under the library root's name, even when
  it stood first: for an organ with fingerprints the forms of one folder are
  now tried together.

## [0.9.139] - 2026-11-26

### Changed
- Loading uses every logical processor to decode the sample files (16 threads
  at most before): measured for an organ of 66 GB of WAV on a 16-core, 32-thread
  computer with an NVMe disk - from unpacked folders 63 s -> 51 s, from RAR
  archives 98 s -> 80 s; from a SATA SSD unpacked 163 s either way (the disk
  is the limit), archives 118 s -> 102 s. The manual's technical part (10.12)
  says when
  archives pay and when unpacked folders load faster, with the measured
  figures.

### Fixed
- Archives were not found by their name on Linux: the name sieve read its
  letters from a text already freed, so it matched nothing (an archive was
  taken only when its index had been written before). The log now names the
  folders looked through and the name looked for.

## [0.9.138] - 2026-11-26

### Added
- **A folder of Locations.txt makes the archives in it found** - your own
  lines and the folders the program remembered alike. Never every archive of
  the folder: only the names are listed, and an archive is read when its name
  resembles the organ's (a word of the configuration's or the organ's name) or
  when it was read before; those that hold the organ's folder trees are taken
  and remembered. A folder line of yours above the marker counts its archives
  at the line's place in the order.

### Fixed
- An archive line (or folder line) of Locations.txt took a tree only from an
  archive lying there, not from one elsewhere that happens to hold the same
  path.

## [0.9.137] - 2026-11-26

### Fixed
- **The wheel after a scroll**: a slider under a RESTING mouse listened 0.4 s
  after the scroll stopped - turning the wheel shakes the mouse by a few
  pixels and that counted as "the mouse moved onto it". The hand on the wheel
  (0.3 s after a notch) no longer counts. And a slider listens only 0.4 s
  after the mouse came to rest on it: a small move before scrolling, or
  crossing a slider and turning the wheel at once, scrolls.
- **Locations.txt lost lines**: forbidding a folder with `!` made the next
  write drop the archive lines under it for good. The program now only ever
  adds lines under the marker; what stands there stays (Forget alone takes the
  program's folder lines out).
- **Attack and release (0.9.136's rule corrected)**: an attack - the plain one
  or a velocity layer - plays as recorded; only the RELEASE is tuned, silently
  and always, to the attack that was sounding (0.9.136 tuned velocity layers
  to the plain attack too). With Equal at 440 Hz every sample is tuned by its
  own recorded pitch, as before.

## [0.9.136] - 2026-11-26

### Added
- **You decide which storage an organ plays from.** `Locations.txt` has a
  marker line: your own lines above it - folders and `.rar` archives, in your
  order - are looked through first, before the configuration's own folder, the
  places the program remembered and the drives. A line starting with `!`
  forbids a place. The program writes only under the marker and never changes
  your lines (it rewrote the whole file before: folders first, archives after,
  comments gone). The log says which line a tree was taken from; a tree found
  only in a forbidden place is not taken and the notice says so.
- **Attack per key for transmissions**: a transmission's voicing has the row
  too; its value is added to the parent stop's value of the pipe the key
  sounds (the parent's value was taken by the key, not by the pipe, before).
  Saved with the configuration, the voicing file and the combinations that
  hold the voicing.

### Changed
- **The wheel in anything that scrolls** (Configuration Editor, scrolled
  dialogs, the stops with open voicings): the wheel scrolls, also when a slider
  comes under the mouse. A slider takes the wheel only when the mouse itself
  moved onto it and the page has stood for 0.4 s; it shows a thin orange frame
  then. The workspace scrolls over an open voicing too. A sounding key's
  per-key slider is orange inside only (the frame is the wheel's now).
- **Tooltips** stand under the control they speak of (above it when there is no
  room), never over it.
- Audio routing in a narrow window: with the "?" in place of the help text the
  header's block and the routing buttons stand right beside it, in the visible
  width (they lay out of sight at the right).

### Fixed
- **Releases and velocity layers out of tune with their attack (#266,
  Schorndorf's Siebenquart)**: a sample whose own recorded pitch differs from
  its pipe's attack is now always tuned to that attack. Since 0.9.134 that
  happened only with Equal at 440 Hz, or when the sample lay further off the
  rank than "Retune pipes off by more than" (50 cents by default) - releases
  32-39 cents from their attacks were left as they were.
- F1 over the "?" of a Configuration Editor row opens the row's own chapter
  (it opened the section's); the Editor's Report a problem and licences buttons
  have their chapters.

## [0.9.135] - 2026-11-25

0.9.134 was built for every system but never released (its release step failed); this version carries it whole.

### Added
- **Hide the top rows** (Configuration Editor > Console): the top bar and the
  sliders' row leave the window and the combinations and divisions take their
  room. A strip with a tab stays at the top edge - the mouse on it slides the
  rows out over the console, they go again when the mouse has left them, a
  click on the tab keeps them out. PANIC and the display stand in the
  combination row meanwhile (PANIC at its usual place in the top bar while the
  rows are out).
- **Top buttons and sliders in one row when they fit** (the same section, off
  by default): for those who show only a few of them.

### Changed
- **The sliders of the top row** have their texts at the size of the buttons
  above them (16 px); they shrink only as far as the window's width asks.
- **Combination row in a narrow window**: the "Pistons:" count box goes first,
  the pistons stay; the bank buttons show their arrow alone instead of a
  second line.
- **Numbers under the per-key sliders** have no boxes (9 px, bold, a zero
  greyed); the frame comes while a number is typed.
- **Stop List**: the introduction is wrapped to the window, not to the table.
- **Noises window**: its controls on one row under the table, the help behind
  a "?".

### Fixed
- **Stop names on macOS (and Linux without a UTF-8 locale)**: "Réc. hautbois"
  did not get its capital - letters are told by their code now, not by the
  system's locale.
- **Releases**: the release is made by GitHub's own tool with the reason of a
  failure in sight, a failed release step is tried again by itself, and a
  version can be built for every system before its tag (branch ci-check).
## [0.9.134] - 2026-11-25

### Added
- **Perspectives to load** (#265): the load box lists the organ's perspectives
  as tick boxes, all on. An unticked perspective is not loaded - no memory, no
  loading time, no row in Audio routing; its folders stay in the Stop List,
  dimmed. The choice is saved with the configuration; an organ merged in
  keeps its own.
- **Sliders are bars**: every slider is one element - its name and its value
  written in it, the fill from the default to the value, a bright line at the
  value - instead of a caption, a track with a thumb and a value box. A drag
  moves the value from where it is (a click alone changes nothing), the wheel
  steps, a double click gives the default, ONE click opens the value for
  typing, the right button is MIDI learn. The top row is one row with the
  display: bars and display the same height, the display always wide enough
  for its cells; its sliders keep one line as long as the names fit (they
  shrink first), then all show the name above the value. The per-key sliders
  of the voicing are the same bars upright, 22 px apart instead of 30 (a
  61-key row is a quarter narrower); a sounding key is orange, a replaced pipe
  keeps its green line. Bars, buttons and displays share one rounding.
- **A voicing is never wider than it must be**: with a per-key row unfolded
  it is as wide as that row's keys (a pedal's about 790 px), with all of them
  folded 760 px; the controls above wrap onto as many lines as that needs and
  the pitch information has a line of its own, uncut. Before, an unfolded
  row put all controls on two lines of some 1300 px and the column took the
  whole free width of the window.
- **Apply without a reload when the table only takes away**: rows, folders,
  perspectives removed or switched to *not loaded* are freed at once - nothing
  is read, no loading window, and the routes of the perspectives that stay
  are not closed and opened again. (It went through the whole reload before:
  three seconds of loading window and silence to free one perspective.)
- **A perspective's switch remembers a mixed column**: a column with some
  folders loaded and some not, switched off and on again, comes back as it
  was when the dialog opened; a second click loads all of it. Every click on
  a switch is written to the log.
- **Stop List: loaded, unloaded, taken out**. Beside every folder and every
  perspective's name stands one switch with three places: left = loaded,
  middle = kept in the table but not loaded (dimmed; it leaves the memory),
  right (x) = taken out. Dimmed means *not in the memory* - also after a
  cancelled load, whose missing folders *Apply and reload* now reads (every
  row looked loaded before and only a new load of the organ brought them).
- **The Noises window in the Stop List's look**: the same rows, name field,
  folder cells and three-way switch - at the start of a row for the noise (on,
  off, taken out), in every perspective beside the folder ("TremPE (1) +1" =
  its files and further folders) with the volume as a bar, and after every
  perspective's name for that perspective of all noises. A click on a folder
  unfolds the row. White = sounds, dimmed = its perspective is not loaded or
  switched off, orange = not found.
- **Merge shows the load box**: the right-click merge asks for the added
  organ's storage and perspectives like a load does.
- **Noises follow the loaded perspectives**: the noises of a perspective that
  is not loaded are not read and the Noises window shows them dimmed.
- **Every sample tuned by its own pitch**: a release or a velocity layer whose
  file names another pitch than the pipe's plain attack follows the two
  tuning settings by its own pitch, as a pipe does: with *Equal at 440 Hz*
  it is tuned by its own value; without it, it is pulled to its key when off
  the rank by more than *Retune pipes off by more than*; a difference beyond
  *Replace pipes off by more than* is not believed. Before, one correction
  per pipe served all its samples - sample folders whose attacks were tuned
  afterwards played their releases up to two thirds of a semitone off, and
  lowering *Retune pipes off by more than* could not help.
- **The route "Noises"**: an organ whose noises are one recording for all
  plays them through a route of their own, shown in Audio routing with its
  cable, volume and effects (before: through whichever route of the division
  came first).

### Fixed
- **Noises without their perspective**: the noises of a Hauptwerk definition
  whose perspective is named by a word of its own ("Organist") came in
  without it and the Noises window showed a column "(one for all)" beside the
  organ's perspectives. They take the perspective their stops take; a
  configuration saved so is put right at its load. The Noises window has
  exactly the Stop List's perspectives, in the same order.
- **The Noises window came to the front** when another dialog changed it (the
  Stop List's perspective order): its content is rebuilt where it stands.
- **Windows: the default sound card at once**. The card found is remembered
  and looked for a few seconds after the start - an organ was opened on
  Windows' default output first and moved to the ASIO card after its load.
- **Voicing, per-key rows**: the Treble and Attack rows carry the MIDI numbers
  like the Volume row; a replaced pipe's green thumb and the orange (no loop)
  and red (no pitch) note names show in the Attack row too.
- The lines between the perspectives of the Noises window are the divider of
  the main window's divisions.
- **Noises silent after a merge**: the merged organ's noises (and the loaded
  organ's with them) were not found - "the library root is not known".

## [0.9.133] - 2026-11-24

### Fixed
- **macOS on Apple silicon said the app is damaged** (#267): the release build
  changed the app bundle after it had been signed, so its signature no longer
  fitted. The bundle is signed again as the last step of the build. The app is
  still not notarised by Apple: the first start is allowed in System Settings >
  Privacy & Security > Open Anyway.

## [0.9.132] - 2026-11-24

### Changed
- **The button of a noise is a row with a flag of its own**, written when the
  Noises put it on the grid and saved with the organ - no longer a row
  recognised by its name and its empty folders. It may be renamed, indented
  or moved to another division and stays the noise's button. A file saved
  with 0.9.127 - 0.9.131 gets the flag on its noise rows at the first load.

## [0.9.131] - 2026-11-24

### Fixed
- **A noise's button indented under a stop stayed a noise's button on the
  grid, but the Stop List took it for an ordinary row again** - transmissions
  and folder cells came back and folders moved onto it silenced the noise.
  Indented or not, its row reads *Noise*, takes no folders, has no
  transmissions and keeps its name (the alias is free).

## [0.9.130] - 2026-11-24

### Changed
- **A noise's button takes no folders and has no transmissions.** In the Stop
  List its row reads *Noise* and has no folder cells; folders dragged onto it
  are refused (with pipes on it the row stopped being the noise's button and
  the noise fell silent). A right-button drag of it makes no transmission;
  one made before is removed, said in the Messages. Stops can still be
  indented under it.
- **One-shot of a noise** left its button's voicing row (pressed by mistake
  there) for the unfolded row of the Noises window.
- **The Noises window:** every perspective is one block - box, folder, volume -
  with a line before it; a cell shows the attack (or loop) folder, the release
  only in the list; the columns follow the Perspective patterns at once when
  their order changes, and so do the boxes of a noise button's voicing row.
- A noise button of an older file without a division goes to the manual its
  name's numeral says ("II. ..."), else to the pedal.

## [0.9.129] - 2026-11-24

### Added
- **The voicing row of a noise's button** (blower, zimbelstern ...): a box per
  perspective - the same switches as in the Noises window -, *One-shot* for a
  noise that loops (the file once, whole, instead of the loop) and *Release
  xfade* where the loop has a release file.
- **Every button without a drawknob noise of its own gets its own** (couplers,
  transmissions, extensions): the next free noise no other button has, kept
  with the organ. They all clicked alike before. *Free drawknob noises: a
  random one at every press* in the Noises window is the other way.
- **The Noises window shows the folders and files.** Each perspective of a row
  has its box, its folder with the number of files and its volume; the **+**
  of a row lists the folders and files, and under Drawknobs and Couplers
  which button has which free noise (changeable). A folder dropped from the
  file manager onto a perspective becomes that perspective's files; dropped
  elsewhere it is read as new noises.

### Changed
- *Add folder...* adds to the noises the organ has (it replaced them all).

## [0.9.128] - 2026-11-24

### Fixed
- **A short loop of sound left in the sound card after the program ended.**
  When the program was closed (or a card was closed) while something still
  sounded - a blower noise was enough - the ASIO driver was stopped with the
  last block of sound in its buffers, and some cards (RME Fireface) then
  repeated that block as a short buzz on those outputs whenever the card ran
  again; nothing in the program could stop it. Now every voice ends with its
  fade and the cards get silence before they are closed; the ASIO driver's
  buffers are cleared before the driver is stopped; and when the program
  crashes, the audio callbacks write silence from that moment on.
- **PANIC and Global Reset silence the noises too**: every noise button goes
  off and nothing starts again by itself.
- **A start without a configuration no longer loads the noises of the last
  organ.**

### Changed
- **No noise is on by itself** - the blower neither. Its button is switched on
  by hand (or by a combination).
- **The buttons of the noises stand under the stops of their division**, a free
  row between - never in free cells among the stops.

## [0.9.127] - 2026-11-24

### Added
- **Noises.** The mechanical sounds of the organ: the keys (press and release,
  with their variants in turn), the drawknobs, the couplers, a running
  tremulant, the blower, and the effects with a button of their own
  (calcant bell, rossignol, zimbelstern, drum ...). A noise is played as its
  file is - never tuned, never touched by wind, tremulant or swell - through
  the route of its division and perspective.
  - **The Noises window** (the top bar's *Noises* button, beside Stop List):
    one row per noise - the keys of a keyboard, a tremulant, the drawknobs,
    the couplers, each button of its own - with its switch, its kind and
    division, its volume and the volume of each of its perspectives.
  - **Buttons on the grid.** Blower, zimbelstern and the like stand on the grid
    of their division among the stops (dragging, MIDI learn, combinations).
    Their voicing row has the Stop volume - the same value the Noises window
    shows - and the alias. Tutti leaves them alone, the general cancel leaves
    a blower running, the crescendo never touches them.
  - Save / Load Voicing carry the noises' switches and volumes; so do the
    combinations that hold the voicing. Merging another organ adds its noises.
  - An organ made from a Hauptwerk definition takes its noises with it. The
    definition is not loaded: as with the pipes, it is read for where the
    samples lie and what they belong to.
  - *Configuration Editor > Noises > Noises of a Hauptwerk definition* adds
    the noises to an organ you already have; nothing else of the
    configuration is touched. A drawknob's noise finds its stop by the sample
    folder the stop plays.
  - *Noises of a folder* reads a folder of noises by the names of its folders
    when there is no definition.
  - A key without a recording takes its neighbour's. A button without a
    drawknob noise of its own (a transmission, an extension) takes one of the
    free ones.
  - *Noises on*, *Noises volume*, *Key noises follow the couplers*. A
    published configuration opens with every noise button off.
- **The polyphony limit belongs to the organ.** Every organ keeps its own limit
  on this computer; it is taken back when the organ is loaded. It never
  travels in a configuration file.

### Fixed
- **Uncompacted Hauptwerk definitions could not be imported** ("no stops with
  sample pipes" - St. Guilhem Surround and other large definitions): an empty
  table of the definition made the reader skip the table after it.
- **The measurement's report with packing Automatic** no longer says "Compress
  samples in RAM is on" nor advises to load the organ without it.
## [0.9.126] - 2026-11-23

### Added
- **"All" slider in the per-key rows.** Before the first key of *Volume per
  key*, *Treble per key* and *Attack per key* (a transmission's rows too)
  stands one slider with a darker blue thumb. Dragged, it moves every slider
  of its row by the same amount on top of what each one has; released, it
  springs back to 0 and the keys keep their values. A slider that reaches the
  end of its range stops there, the others go on.

## [0.9.125] - 2026-11-22

### Added
- **Every organ may have its own sample storage.** An organ merged into a
  loaded one is held as chosen for it - bit depth, rate on loading, half-rate
  releases, packing - while the loaded organ stays in the memory as it is: a
  Billerbeck at 16-bit 48 kHz takes a Caen at 16-bit 32 kHz beside it. The load
  box's choices, with "Merge it into the loaded organ", are for the added organ
  alone; the configuration remembers the storage of its folder trees.
- **Cancel in "Reading the archives".** The reading stops at once, nothing of
  the archive is kept, nothing is loaded.

### Fixed
- **A merge threw the loaded organ away and read it again** when the box showed
  another storage than the loaded organ's (the added file's own): minutes of
  loading, and a Cancel left a part of the old organ. The loaded organ is no
  longer touched by a merge.
- **The program stood grey for minutes during a merge** of an organ that lay
  on the disk: archives remembered from an earlier try were read on the window's
  own thread, without a window. Now the disk comes first - an organ on the disk
  never costs the reading of an archive -, an archive is never read on the
  window's thread, and when one has to be read the window says which archive,
  which part and how many files so far.
- An archive is remembered (Locations.txt) only after it was read: a reading
  cancelled, or a program closed during it, leaves no line behind.

## [0.9.124] - 2026-11-22

### Added
- **Packing "Automatic": only what does not fit.** A third choice of *Compress
  samples in RAM* (the load box and the Configuration Editor). The organ loads
  unpacked; when the memory runs short, the samples loaded so far are packed in
  the memory itself - nothing is read from the disk again - one step at a time,
  the least played first: the pedal, then the keys of the manuals from both
  ends of the keyboard inwards. The loading goes on where it stood; the middle
  of the keyboards stays unpacked the longest. The Messages say how much was
  packed. The stop at the memory's limit remains for an organ that does not
  fit even when everything is packed.
- **A load the memory stopped offers the way on (packing Off).** The box has
  *Pack what is needed and load the rest*: the loaded samples are packed in the
  memory as far as needed and the stops left out are loaded - no new load of
  the organ. The choice becomes the organ's own (packing Automatic).
- With packing Automatic, copies of filled pipes that find no room (an
  extension made on a full computer) get it the same way.

## [0.9.123] - 2026-11-22

### Changed
- **A big computer's memory is used to the end (#261).** The loading stopped
  when the program held four fifths of the installed memory: 102 GB of 128, with
  a fifth (25.5 GB) "for the system" that really held 8.6 GB. The rule was made
  for 8 GB laptops. Above 16 GB (Windows and Linux) the system's share is now
  what the system and the other programs hold when the load begins, plus the
  reserve; the reserve of free memory is 2 GB at the most (it was a sixteenth:
  8 GB of 128). Up to 16 GB installed nothing changes, up to 32 GB the reserve
  is the same, macOS is as it was. The samples still never go to the page file:
  the loading ends while everything is in the RAM.
- The room for the copies of the filled pipes is left free while the samples
  load, so the copies of the loaded stops fit afterwards: the program remembers
  what the copies of every rank took (`CopyRoom.txt` in the cache folder); a
  rank never loaded here leaves a sixteenth of its own size.
- The estimate "about N GB in memory" of the log was a seventh too high (210 GB
  for an organ that takes about 190): the copies count a twentieth, the program
  itself 0.7 GB.
- The *RAM GB* cell turns orange under 1.5 GB free on computers above 32 GB
  (a tenth of the memory before - 12.8 GB of 128).

### Added
- **The load box says what the choice takes.** For an organ this computer has
  loaded before: "Memory: about 210 GB; 116 GB can be used - it will NOT fit",
  or the figure measured when it was loaded this way before.
- Windows: the loading also stops when the commit limit (RAM and page file
  together) is nearly reached, and when Windows starts taking the program's
  memory out of the RAM.
- After a load the program watches the memory: under the limit (another program
  took it), or Windows moving the organ out of the RAM, is told once in the
  Messages.
- When the memory is full and the copies of some filled pipes cannot be built
  (an extension made on a full computer), a line in the Messages names the
  stops; those pipes play from the plain sample until the copies fit.

### Fixed
- The copies of filled pipes read from the cache ignored the memory reserve
  (only computing new ones looked at it): 5.2 GB of them came on top of a load
  that had just stopped for memory, and a build the memory had stopped was
  started again every five seconds.

## [0.9.122] - 2026-11-22

### Added
- **Voicing changes glide over** (Configuration Editor > Advanced global audio,
  default 150 ms, 0 = at once): a sounding pipe whose stop volume or volume per
  key changes - a piston that holds the voicing, a voicing slider moved - glides
  to the new level over this time. It jumped there within one audio block (5 to
  10 ms) before: a thump on a held bass pipe. The time is for the sounding c1;
  a deeper pipe takes 1.5 times as long per octave below it. Perspectives,
  attack settings and random tuning apply from the next key, as before.
- A right-click on the *Cresc.* button offers *Crescendo settings...* too.

## [0.9.121] - 2026-11-22

### Changed
- **The polyphony measurement no longer ends on a single hiccup (#257).** The
  first time the sound breaks at a level (a late driver callback, one callback
  over its period), the level is played once more; only a second break counts.
  One stray stall of the computer at 2 800 voices ended a run at 3 600 voices
  that reaches 19 000 otherwise.

## [0.9.120] - 2026-11-22

### Changed
- Configuration Editor: *Combination pistons* (the number of pistons shown,
  the same value as the row's own Pistons box) stands in Console >
  Combinations with the other combination options.

## [0.9.119] - 2026-11-22

### Added
- **Configuration Editor > Console > Combinations**: what a piston holds and
  does is your choice.
  - *Combinations hold the voicing of the stops* (off by default): a piston
    also stores and recalls every stop's and transmission's voicing - stop
    volume, attack gain and time, random tuning, release crossfade, the
    perspective boxes, volume / treble / attack per key. One piston can
    change the colour and the strength of the same stops.
  - *Combinations hold the top row's sliders* (off by default): master
    volume, pitch, the fades, release scaling, cutting and "played from",
    attack minimum time and delay.
  - *An empty piston switches everything off* (off by default): a general
    cancel, as on many organs; off, an empty piston changes nothing.
  - *Show the Tutti button*.

### Changed
- **Load Voicing never touches the list of transmissions and extensions**: it
  sets the voicing of the ones that are there (by their identity) and adds,
  removes or moves none. It replaced every stop's list with the file's before.

## [0.9.118] - 2026-11-22

### Changed
- **A combination is ON / OFF and nothing else**: the stops, their
  transmissions and extensions, the couplers and the tremulants. A piston no
  longer stores or sets the master volume, and no longer puts a stop's volume,
  attack gain, attack time or random tuning back to what they were when the
  piston was stored. What an older combinations file carries beyond ON / OFF
  is ignored.
- **Save Voicing / Load Voicing hold the whole voicing row**: added the
  transposition, the formant share of the filled pipes, an undulation set by
  hand and the velocity layers switched off.
- What is unfolded (a voicing row, its per-key rows) is no longer saved
  anywhere: everything comes up folded.

### Fixed
- The voicing row's **One-shot** switch and **Release xfade** were kept in a
  Save Voicing file alone and lost with the next load of the configuration
  (the release crossfades a Hauptwerk import had set too). They are saved
  with the configuration now.

## [0.9.117] - 2026-11-21

### Changed
- **Packed samples cost far less at play time (#254).** A packed 32-bit float
  organ was unpacked by the plain decoder alone - 1.6 of the 3.8 microseconds
  a voice cost per block in the report. The 32-bit decoder now works eight
  values at a step (AVX2), as the 16-bit one does, and both decode a block
  only up to the last frame a voice needs instead of to its end. The result
  is the same bit for bit (the kernel test compares the decoders and a voice
  rendered from packed against unpacked samples). Measured: the decoder 0.71
  against 2.25 ns per frame; the same packed float organ on an ASIO card at
  512 samples 39 800 voices where 0.9.115 gave 21 000, through ReaRoute at
  256 samples 22 900 against 14 600.
- The first line of a polyphony measurement names the packing either way
  ("packing on" / "packing off").
- Manual: "The auxiliary route" says what it is for and what it costs - every
  pipe takes twice the voices, so the same limit is reached with half the
  pipes sounding.

## [0.9.116] - 2026-11-20

### Fixed
- **Linux, another program as the sound card (REAPER on JACK / PipeWire).**
  Such a program makes its ports anew when its own audio settings are applied;
  the connections from this program were then gone, nothing called back, and
  the automatic reopening - like Reopen and the Buffer box - opened the card
  with the channels that were connected at that moment: none, so the card was
  only created, never opened (shown as open, at 1024 frames, silent until the
  program was restarted). A PipeWire card is now always reopened with every
  output it has, and a card none of whose ports is connected is connected
  again within about three seconds, each time it happens.

## [0.9.115] - 2026-11-20

### Fixed
- **Windows, a processor without hyper-threading (#251: 24 cores, 24 logical
  processors, a polyphony limit of 616).** The render workers wait for the
  next job spinning, at audio priority; with a worker for every logical
  processor nothing was left for the sound card's driver (there: REAPER
  behind ReaRoute) and the system, and a thread of ours that lost its
  processor for a moment got none back until a waiting worker's window ran
  out. Every measured second had a route callback of 1.0-2.5 ms, whatever
  the polyphony - the pool's own waiting windows - and the measurement broke
  on it. Now an eighth of the logical processors the program may use (one to
  four) stays free of waiting workers, beside the device thread's; the
  workers beyond that sleep and join the large jobs only. A processor with
  hyper-threading (workers = physical cores) runs exactly as before, and so
  do Linux and macOS, where a waiting worker yields. The log says "Render
  pool: ..." when the rule applies, the measurement report and system.txt
  name the reserve workers. Reproduced with REAPER + ReaRoute and the
  program held on 16 logical processors of a 16-core computer: 37 400
  voices with waits of 2.5 ms for a lane before, 54 500 with waits of
  0.1 ms now.
- **Windows: a job that hangs in its tail.** Wherever a thread carrying
  voices loses its processor all the same (a notebook under a balanced power
  plan showed the 1.0-2.5 ms callbacks with spare logical processors, #253):
  when a job does not close within 0.6 ms of its last voice being taken, the
  idle workers stop spinning and sleep, their processors go idle and the
  waiting thread gets one. Measured alone (the first rule switched off): the
  wait for a lane ends at 0.63 ms instead of 2.5 ms.
- **The polyphony measurement with a driver that works in bursts (#252:
  ReaRoute, REAPER on the Windows sound system).** REAPER asked for the
  256-frame blocks two or three at a time and then paused for its own
  period; every pause was "a late driver callback", a hundred a second with
  no voice sounding, so no level was ever clean and the result was the floor
  of 200 voices on any computer. The driver's cadence is now heard in the
  two idle seconds: such a driver is judged by its cycle - for the lateness
  and for the callback's share of the time - and the log and the report say
  so. Reproduced here: 200 voices before, 27 300 now.
- **Window 2 maximised stays maximised (#234).** Its maximised rectangle was
  saved as an ordinary size, cut to the work area less the margins at the
  next start and shown as a window a little smaller than the screen - the
  maximise button "did not hold". The state is saved now (Windows, macOS)
  and the place to come back to stays the one from before the maximising.
- **The measurement report on the Windows power plan**: the plan is told by
  its identifier, not by its English name - a High performance plan of a
  Windows in another language was advised to switch to High performance -
  and its name is read in the console's code page.

## [0.9.114] - 2026-11-19

### Changed
- **One start picture on every system.** Windows and macOS showed a small
  splash (smaller still with a small interface size) with the start's notes,
  Linux the pipes over the whole window without a word. Now the pipes are
  large everywhere - the splash is seven tenths of the screen's height - with
  the name and the version under them, and the start's notes where the system
  can show them (Windows, macOS). The picture is one of six, chosen at random
  at every start.
- **Combinations: Set with << / >>.** With *Set* on, the stepping buttons
  store the registration at hand in the previous / next piston and go there
  (into the neighbouring bank at the end of the row), as on an organ console.
- **Audio routing: the help text is larger and shorter** and follows *Button
  size*, as do the cards' status lines; Shift is told as what it is (a
  multi-channel output of a division, C side / C# side), Alt as one channel
  (mono). Where the header has no room for the text a "?" stands instead.
  *Save routing...*, *Load routing...* and *Use as default for new organs*
  are a row of the header, as high as the sound card buttons; a line parts
  the header from *Organ out* and *Sound cards*.
- **Linux with PipeWire: the cards' direct ALSA devices can be listed.** The
  unfolded ALSA section has the tick box *Show the cards' direct ALSA
  devices* - not recommended, and mutually exclusive with PipeWire: a card
  opened directly plays nowhere else until every cable is removed from it.
  Off by default; then nothing differs.

### Fixed
- **A driver panel that blocks the program (Realtek ASIO).** Its panel is a
  dialog the program has to wait for; it fell behind the program's windows,
  which went on taking clicks while nothing could work. The panel now stays
  above everything, the program's windows wait for it as for any dialog, and
  the card is opened anew when it closes (it showed "0 Hz" after the driver's
  own restart).
- **Audio routing: the Sample rate box was empty** when the driver ran at a
  rate its own list does not name.
- **Audio routing: a card that is not there** said "drop a perspective here to
  open it"; it says that its cables wait.

## [0.9.113] - 2026-11-19

### Fixed
- **Linux: a buffer change took seconds per card with a large organ loaded.**
  PipeWire's settings are read and set through a small system tool, and each
  start of it copied the memory map of the whole program - about a second
  with many GB of samples. The tool is started without that copy now; a
  change on two cards is done within the same second.
- **Linux: the second card kept the old buffer** when the buffer was changed
  twice within five seconds. A card is reopened whenever its buffer differs
  from the one in force.

## [0.9.112] - 2026-11-19

### Fixed
- **Linux: the buffer of a card could not be changed (#250).** On some systems
  an open card reported 1024 frames while PipeWire ran at 512: the program
  showed 1024, found "512" in force already and changed nothing. The program
  now always sets PipeWire's buffer itself and shows the value it set.
- **Linux: 1024 frames came back at every start.** PipeWire's default size had
  been remembered with every route. The buffer is now one value for the
  computer: the last one chosen in a Buffer box of the Audio routing, 512
  frames until one is chosen.
- **Linux: a card unplugged while it plays.** It was "reopened" as a connection
  to nothing, shown grey at 1024 frames, and stayed that way after the card
  came back. Now its device is closed, its cables wait, and the routes open by
  themselves, at the buffer in force, when the card is there again. A card
  PipeWire does not show is never opened.
- **A silent card on a default route was never reopened** by the automatic
  recovery when it played through a card shared with other routes.

## [0.9.111] - 2026-11-19

### Changed
- **Linux: a card opened later takes the buffer in force.** PipeWire has one
  buffer size and one sample rate for every card. A card opened while other
  cards play no longer brings back the size its route remembers (and with it
  changes the size for all); only the Buffer and Sample rate boxes of the Audio
  routing change it, for every card at once. The first card takes its
  remembered size; when none is remembered and PipeWire has none set, 512
  frames are asked for.

## [0.9.110] - 2026-11-19

### Fixed
- **Linux: two sound cards reopened each other for ever.** After Reopen (or a
  buffer change) on one card while a second card played through PipeWire, both
  cards were closed and opened again about three times a second: no sound,
  everything slow. The program read PipeWire's buffer size through an idle
  client, which reports the default size and not the one in force, so every
  opening looked like a change of the clock. The size in force is read now, a
  reopening caused by a clock change tells nobody, a card is never reopened
  for it twice within five seconds, and such a card takes the new clock.
- **Windows: rounds of questions to the sound cards cannot feed themselves.**
  When asking a card makes Windows report a device again and again, the next
  round waits a minute after three rounds in a row.

## [0.9.109] - 2026-11-19

### Fixed
- **Dialogs vanished under a message box (Windows).** A box is an owned window
  of the main window, and Windows brings the owner forward with it: the main
  window rose over the Audio routing and the Effects, and after the box's OK
  only one of them came back. Every dialog of the program - the plug-ins'
  windows and the manual too - is an owned window of the main window now:
  they stay above it in their own order whatever comes and goes. A dialog can
  no longer be put behind the main window (move it aside or close it).
- **A Windows Audio output is opened with the channels Windows mixes for it**
  (stereo, 5.1, 7.1 - "Configure speakers"), asked from Windows itself. The
  driver's own list is no measure: Realtek's on-board output lists 64, opens
  with 2 to 8 and refuses 64; what is opened beyond the mix format Windows
  folds into the front pair. Replaces the first-pair fallback of 0.9.108.
- **A card whose driver failed comes back** when it answers again (the
  headphones back in): its cables play again with a new instance of the
  driver. A second failure, or a card that does not open again in the
  program, stays out of use until the next start.
- With several sound cards at once the render threads ran short of scratch
  buffers (two thousand lanes a second took no voices - no click, less
  parallel work) and the log got a line every second: twice the buffers, and
  the line only with a real discontinuity.

### Changed
- **Realtek ASIO counts as a real card** in the search for the default card
  (it was listed among the software drivers in 0.9.108).
- **A card that opens is asked for the samples' rate**: 48 kHz, or the rate
  on loading when a card can run at it; nothing with "keep the files' rate".
  A driver that does not take it opens at its own (Realtek ASIO opened at
  44.1 kHz before).
- Divisions dialog: a black key that does not play is a light grey - the dark
  grey could not be told from a working black key.

## [0.9.108] - 2026-11-19

### Fixed
- **Realtek's on-board output never opened (Windows Audio).** Its driver lists
  64 outputs and refuses to open with all of them - which is how the program
  opens every card ("Couldn't open the output device!", every time, also as
  Windows' default output: a fresh installation on such a computer was
  silent). A Windows Audio output that refuses its whole list is opened with
  its first pair, and the Audio routing shows the outputs that are open.
- **A freshly loaded organ always plays (Windows).** An organ that brings no
  audio of this computer (a published configuration, a Hauptwerk import,
  folders on an empty console) tried Windows' default output alone; when that
  did not open, every route stayed silent, nothing tried again and no message
  came. Now the computer's default card is looked for - asked in the helper
  process, never opened in vain on the window thread: the first ASIO card of a
  real device that answers (software ASIO drivers - ReaRoute, ASIO4ALL,
  FlexASIO, the on-board Realtek ASIO - are never taken by themselves), else
  Windows' default output, else any Windows Audio output that opens. When none
  opens a box says so and the search runs again when Windows reports a
  device. A saved "Use as default for new organs" still comes first.
- **The mouse showed the "starting an application" ring every few seconds**
  while the Audio routing was open: a helper process was started for every
  grey card every five seconds, and Windows shows that cursor whenever a
  program starts (measured: 70 % of the time). The helpers start without it,
  and a grey card without cables is asked when Windows reports a device, when
  the dialog opens and by a click - no longer in rounds.
- **A sound card's driver that fails no longer ends the program (Windows).**
  Pulling the headphones out made the on-board card drop its output and the
  thread of Realtek's ASIO driver failed inside the driver - the program went
  with it. A fault on a driver's own thread now stops that thread alone: the
  card is out of use until the next start (grey, its cables waiting), the
  other cards play on, a box says what happened. No guarantee - a driver that
  held a lock when it failed can still halt everything.
- An ASIO card whose callbacks did not match its buffer (ReaRoute while Reaper
  does not run) had EVERY ASIO card reopened with it, again after each device
  change: only that card is reopened now, once.
- Audio routing: the title "Sound cards" ran into the routing buttons when the
  window was narrow or carried many cables; the buttons begin right of the
  title and take a line of their own when there is no room.
- Audio routing: a card left without any output (switched off while its cables
  were on it - Linux) keeps its name white no longer: grey, like a card that
  is not there.

### Changed
- **Audio routing: the cards stand in rows, not in cells.** The cells had one
  width and a wide card took two or three of them; one let go where its cells
  met a neighbour's jumped to the first free place. Now every card is as wide
  as its outputs, the cards of a row stand side by side, and a dragged card
  lands between two cards (an orange line, the others move aside) or in a new
  row (the dashed strip under the last one).

## [0.9.107] - 2026-11-18

### Fixed
- **A faulty plug-in no longer ends the program (Windows).** A fault inside a
  plug-in's own code - while it is loaded, as its window opens, while it works
  on the sound - is caught: the plug-in is switched OFF and left alone, the
  organ plays on, and a message says so (two of MeldaProduction's plug-ins
  fail at random when their window opens). What a plug-in does later in its
  own window cannot be caught.
- The window froze for some six seconds each time a sound card with MIDI
  ports was unplugged: the port of the vanished device is closed off the
  window thread now.

### Changed
- **Sound cards that come and go (Windows, ASIO).** Windows' own report of a
  device coming or going starts the look: a card in use that stops answering
  turns grey within about two seconds, its cables wait and play again when
  the card is back; the ASIO cards that are not in use are asked - in a
  helper process, so nothing freezes and a dead driver cannot harm the
  program - and turn grey or active by themselves. The same question is asked
  the first time the Audio routing opens.
- The dot in the bank display sits two pixels inside the display's frame.

## [0.9.106] - 2026-11-18

### Fixed
- **The program vanished when a sound card with MIDI ports was unplugged or
  switched off while it ran.** Windows takes the card's MIDI port away, the
  list of MIDI devices changes, and a port opened in the middle of that
  change failed inside JUCE - whose Windows MIDI code then ends the program
  (a thread joined that was never started). JUCE's line is corrected (at
  configure time, for every build), and the ports that came are opened only
  a second after the last change of the list.

### Changed
- Saved routings go to `Documents/LibreOrgan/LibreRoutings` by default.
- The manual warns that plug-ins are not made for real-time playing.

## [0.9.105] - 2026-11-18

### Changed
- Audio routing: an ASIO card whose device is not connected is asked before a
  cable moves - the cable goes back, the card turns grey with the driver's
  reason, without six seconds of waiting and without a message box. A grey
  card takes no cable; it is asked again every few seconds while the dialog is
  open and at once when Windows reports a device, so a card connected later
  becomes active by itself (a click on it asks at once).
- The crescendo dialog: the tick box's text fits, Save and Load stand apart,
  Close is 100 x 32; the IR reverb, Swell, Tremulant and Wind settings have a
  Close; the Divisions dialog's value boxes are one size.

## [0.9.104] - 2026-11-18

### Fixed
- A dialog (the Audio routing, for one) vanished behind the main window when a
  message box closed - a cable dropped on a card that is not there brings the
  box "Audio devices not available", and after its OK the dialog was gone. The
  dialog that stood in front is put back in front when the box closes.

### Changed
- One orange, the saturated green on every display, one table for both meters,
  one look of the program's notes; a card dragged in the Audio routing is shown
  as the card itself in the travelling frame.
- The three patterns dialogs have the grey of every other dialog and OK /
  Cancel at the bottom right; Close is 100 x 32 in every dialog and
  Temperaments has one too; two texts of the Global Reset box no longer
  overflow it.

## [0.9.103] - 2026-11-18

### Changed
- **One frame for every arrange mode** - the stops, the couplers, the top bar,
  the effects chain and the Stop List's folder drag drew their dashed frames
  each in its own way (thick or thin, travelling or standing, three speeds).
  Now a thing that can be taken has fine white dashes that travel, everywhere
  the same and at one speed; a free place of a grid has the same dashes
  standing still; the place a dragged thing lands between others is an orange
  line of three pixels. In the Audio routing the cell under a dragged card
  stays orange and thick.
- Audio routing: a dragged card is shown as the card itself (its picture, dimmed)
  in that travelling frame - it was a small orange label.
- One orange everywhere (texts, captions and meters used a second, slightly
  different one); the bank display and LIMIT have the saturated green of the
  other displays; the console's meter and the rows' miniature in the Audio
  routing read one table of thresholds; the notes of the arrange modes and of a
  plug-in being loaded have one look.

## [0.9.102] - 2026-11-18

### Fixed
- A plug-in's own window was slow or stayed white (LiquidSonics Reverberate),
  and the program stalled for seconds while it was open: ten times a second
  every parameter of every instance of the plug-in was compared and written,
  and once a second - and at every save of the settings - the plug-in's whole
  state was asked for. Now only the parameters the user really changed go to
  the other instances, and the whole state is taken when the plug-in reports a
  change of its own (a file it loaded) or its window closes.

### Added
- A plug-in's card warns in bold orange under its status line when the plug-in
  does not suit real-time playing: a delay of 10 ms or more, or a quarter of
  the audio buffer's time taken.
- While a plug-in is being loaded (some take ten seconds an instance) a note
  says which one and for which route.

## [0.9.101] - 2026-11-18

### Added
- Effects: every module (Volume, Channel separation, Equalizer, IR reverb)
  has an **ON / OFF** switch before its name in the chain and in its header -
  OFF, the sound passes untouched and the settings stay. MIDI learn by a
  right-click on the switch. Part of the module's values: a linked route
  follows the perspective's switch.
- Effects: the order of Volume, Channel separation and Equalizer can be
  arranged (right-click the chain > *Arrange the chain*, drag); Division
  volume stays first, the IR reverb last. The order is the perspective's.
  (The first step towards plug-ins in the chain.)

- **Plug-ins in the effects chain**: VST3 on every system, Audio Units too
  on macOS. The **+** under a perspective's chain adds one from the scanned
  list; it works on every route of the perspective (stereo and mono
  plug-ins), has its ON / OFF switch, its own editor window and its place in
  the chain. Its setting travels with the organ; where the plug-in is not
  installed the organ plays without it and the setting is kept.
- Configuration Editor > *Plug-ins (VST3)*: Scan (behind the playing, every
  plug-in file in a process of its own, 8 s each), the list, the refused
  files once more with 60 s, the folders.
- Safeguards against faulty plug-ins: a file that crashes or hangs its scan
  is refused; a plug-in's latency is made up on every other route; a plug-in
  that takes longer than the audio buffer allows is switched off; after a
  crash with plug-ins loaded (or with Shift held at the start) every plug-in
  starts switched off and unloaded, and the one being loaded when the
  program died is named.
- The problem report lists the plug-ins and what each was doing.

### Changed
- With plug-ins in a chain the master volume acts after them.
- The frames of the arrange modes of the top bar and the effects chain are
  white dashes, as in the grid.
- GitHub keeps the release 0.9.100 beside the current one for the time being.

## [0.9.100] - 2026-11-18

### Added
- The order of the top-bar buttons is the user's: right-click a button >
  *Arrange the top bar*, drag the buttons to their places, click anywhere
  else to finish. *Top bar: back to the built-in order* undoes it. The order
  is kept for this computer.

### Changed
- Audio routing: the red segment of a row's meter stays lit for three seconds
  after a clip, and lights also when the sum on the row's card passed the
  limiter while the row sounded.

## [0.9.99] - 2026-11-18

### Fixed
- Clipping that nothing stopped and no meter showed: the limiter and the
  audio meter worked on every route alone, while the routes playing into the
  same outputs of a card are added together after them - eight routes at
  -4 dB each clipped at the card with the meter in the orange. The sum of a
  card's routes is now limited (the card never gets more than full scale),
  and the audio meter and its CLIP show that sum. A recording (the sum of all
  routes) is limited the same way instead of being cut flat.

### Changed
- Top bar: *Audio routing* stands right before *Load Configuration*.

## [0.9.98] - 2026-11-18

### Changed
- Audio routing: the meter of a row is a miniature of the large meter - the
  same eight segments (four green, three orange, one red), 2 px each, without
  a box or gaps.
- Audio routing: the name of a card that is not there now (its cables wait
  for it) is grey like the rest of the card.

## [0.9.97] - 2026-11-18

### Changed
- Linux with PipeWire: an organ without cables of its own (a published
  configuration, a new organ, Global Reset) plays into the card the system
  plays through, as PipeWire's entry of that card - no longer "Default ALSA
  Output" (#248). A Linux without PipeWire keeps ALSA's default.
- Linux with PipeWire: a card switched on or off appears in the open Audio
  routing, or leaves it, within two seconds (#249); opening the dialog again
  reads the lists anew.
- Measure Polyphony says so and does not run when no route plays through an
  open sound card (#247: it "measured" a card that was switched off).
- Report a problem: the pictures in `logs.zip` show every open window, every
  dialog opened in the session and closed since, and the Audio routing always.
  *Add screenshot files...* and "Steps to reproduce" are marked optional.

### Fixed
- A cable of several divisions dropped on a card that does not open asked
  the driver once per division - a slow driver (Realtek ASIO: 3.5 s per
  answer) stopped the window for a quarter of a minute (#244). A card whose
  open failed is not tried again for five seconds.

## [0.9.96] - 2026-11-18

### Changed
- Report a problem: the report folder holds **one file, `logs.zip`** - the
  pictures of the program's windows are always taken and lie inside the zip
  with the logs, the settings and `system.txt`; no switch for them, no other
  file beside the zip. The GitHub form asks for that one file; "Steps to
  reproduce" is optional (a few words are enough).
- Linux with PipeWire: every sound card is played through PipeWire. The Audio
  routing lists each card once, under *PipeWire*; the cards' direct ALSA
  devices - held by PipeWire most of the time - are no longer listed, and
  nothing is "unusable" there. A configuration saved on a direct ALSA device
  moves to the same card's PipeWire entry by itself. A Linux without PipeWire
  keeps the ALSA list as before.

## [0.9.95] - 2026-11-18

### Fixed
- Linux (#242): the program froze for half a minute when cables were dragged
  onto an ALSA card PipeWire still held (the same card had been playing
  through JACK). The open waited up to seven seconds per division on the
  window's thread; now it never waits - the route keeps the card and plays as
  soon as the card is free (checked every 2 s). The route is no longer put
  back on its old card behind the user's back.
- Linux (#242): MIDI devices are never listed among the JACK sound cards
  (*List unusable devices too* used to list the MIDI bridge as well).
- Linux (#242): *List unusable devices too* works at once (the lists are read
  again; it did nothing until the next start), the held cards it adds are
  dimmed with the reason in their tooltip, and the switch stands beside the
  list of the other cards (it lay over the help text). The lists are also
  read again whenever the Audio routing opens - a card held at the start of
  the program was missing until then.
- The auxiliary route is always the last row of the Audio routing; every
  perspective of an organ gets a line in *Perspective prefixes* (the name
  alone when its folders carry no prefix), so its place in the order can be
  set - "Front" of an organ whose perspectives are packages had none.
- Audio routing (#243): the row meter has five parts on the large meter's
  scale - three green, orange from -9 dB, red only at a clip (it went yellow
  at -12 dB and red at -3 dB).

## [0.9.94] - 2026-11-17

### Added
- Audio routing: **Save routing...** writes the cables (sound cards, outputs,
  rate, buffer) and the effects of every route into a file; **Load
  routing...** asks once - *Load cables only* or *Load cables and effects* -
  names the organ the file comes from and warns that the effects carry the
  volumes of the divisions and perspectives.
- Audio routing: **Use as default for new organs** - this computer's default
  cables. An organ that brings no audio of this computer (a published
  configuration, a Hauptwerk import, folders dropped on an empty console)
  gets them by itself: the cables only, never the effects.
- The builds on GitHub start again by themselves when GitHub gave a macOS job
  no runner (the release stayed at the old version until a manual restart).

## [0.9.93] - 2026-11-17

### Added
- Audio routing: *compact* button size for small screens - small squares for
  the outputs, the first ten letters of a channel's name (the whole name in
  its tooltip), low cards.
- Bass octave layout *follows MIDI transposition* (Divisions dialog and
  Editor): the layout sits on the keys that play the division's lowest
  octave instead of MIDI 36 to 44. Off by default.
- The keyboard of the Divisions dialog shows what the division takes: the
  keys outside the compass and the keys a layout leaves out are dark, a moved
  key carries the note it plays.
- Configuration Editor, division sections: *Division alias*, *Compass from*
  and *Compass to*; *Shown in window* is always there (it was shown only with
  two windows already open).

### Changed
- On Windows a device may play through ASIO and Windows Audio at once (the
  card was grey until every cable had left the other driver). Both cards say
  so in an orange line, the *Audio routing* button of the top bar turns
  orange, the Messages and the measurement's advice name it. Linux keeps the
  restriction.
- The audio left the Configuration Editor: the division sections no longer
  carry the output channels, the perspective volume and separation or the
  division volume (they wrote a route's values past its LINKED state) - one
  *Audio routing...* button instead.
- Divisions dialog: the left column is the keyboard's alone (alias, window,
  MIDI device, channel, transposition, Compass from / to, velocity); the two
  *Allow* switches head the second column; the keyboard runs to the right
  edge of the wind column.
- *Output discontinuity detector* moved from Console to Engine.
- Messages, the measurement's advice and tooltips no longer send the user to
  the audio tabs that are gone: they name the Audio routing.

## [0.9.92] - 2026-11-17

### Fixed
- Audio routing: the meters of the division rows under an unfolded
  perspective stayed dark (the perspective's row took the peaks first).
- The polyphony report on routes rendered by their own thread alone
  (Aggregated WASAPI at one lane a route) had no voice profile: "unpacking
  took 0 ns of the 0 ns". The profile is counted there too, and a figure that
  was not measured is not printed.

### Changed
- The report explains the distance from the kernel's ceiling with the run's
  own figures: what a voice of the run cost per frame against the
  benchmark's voice and why, how many voices the render cores carry at that
  cost, and the single longest callback the run broke on.
- The report's lines on the loading options are one short sentence each.

## [0.9.91] - 2026-11-17

### Changed
- The loading options (load box, Editor) say what they cost in a few words:
  "16-bit", "16-bit, releases at half the rate: half the polyphony, a quarter
  of the RAM", "On: a third less RAM, half the polyphony", "36 kHz: a quarter
  less RAM"; their Editor explanations are two sentences.
- Audio routing: the header is a block as high as the audio meter - Measure
  Polyphony and the meter over both rows, Master volume and Show cables /
  Button size in two rows with common edges; a row's meter is one letter-sized
  box of three parts (green, yellow, red); no progress window for a cable or
  two onto an Aggregated WASAPI card (only for three or more routes at once).
- Aggregated WASAPI: one endpoint scan for every aggregate of the program
  (each route's aggregate scanned every endpoint again - the second per
  cable), and a change among endpoints already open only switches channels.
- Every text box (a slider's value box, every text field) has the combo
  box's round corners.
- Divisions dialog: the alias is typed beside the numeral in its size, the
  Window box is as high as the MIDI boxes, the dialog is as wide as its three
  columns (852 px), the learn messages stand between the two buttons.
- The report's kernel sentence: "... the quality sound of the top octaves".

## [0.9.90] - 2026-11-17

### Fixed
- Every slider of the program reacted slowly to the mouse: settings.json
  (hundreds of KB - the crescendo alone was 524 KB of it) was written at
  every mouse event. The settings are now written at most once a second and
  never while a mouse button is held; the crescendo steps are stored as one
  short line per stop and coupler (the off entries stay; an old file is read
  as it is).
- Polyphony with *Compress samples in RAM*: the samples are unpacked with
  AVX2 (eight residuals a step) where the processor has it, bit for bit the
  scalar decoder's result (the kernel test compares them). The sinc kernel is
  untouched.
- The Effects dialog retargeted to another route opens on the module looked
  at last, not on Division volume.
- Audio routing: a drop onto an Aggregated WASAPI card goes route by route
  behind a progress window (the aggregate opened anew per route with nothing
  on the screen for seconds).

### Changed
- The polyphony report leads with what to do (the routes, the buffer, the
  loading options of the organ and their price in voices - packing, halved
  releases, the full kernel); the figures are under "Advanced analysis",
  folded by default.
- Audio routing: the header is one aligned strip - Master volume, the audio
  meter, *Measure Polyphony* (was "Measure...") - with the switches under it;
  the cables take the primary colours first (yellow, blue, red, then green,
  magenta, cyan, orange, white), the auxiliary the next one; a right-click on
  fx resets the row's effects to the default.
- Effects: *Reset* in every module's header and *Reset all effects* (a
  route's module LINKED again, a perspective's module to its default with
  every route following); the equalizer rows are numbered 1-5 like the
  points of the graph.
- Divisions dialog: the Window box as wide as the boxes under it, the MIDI
  transposition right under the MIDI channel, the dialog 80 px narrower,
  Close under the keyboard.
- The load box and the Editor name the price in voices of the halved
  releases.

## [0.9.89] - 2026-11-17

### Added
- Effects (Audio routing): every row of "Organ out" has an fx button (grey
  = everything default, orange = something set) that opens the effects of the
  route or of the whole perspective - Division volume, Volume, Channel
  separation, a five-band parametric Equalizer (low shelf, three peaks, high
  shelf, with a graph) and the IR reverb with its settings, in the order the
  engine applies them. LINKED: a route's module follows its perspective (the
  sliders locked and showing the perspective's values); switched off, the
  route keeps its own values. Every slider has MIDI learn and F1.
- Audio routing: a mini audio meter on every row, and the master volume, the
  console's audio meter and Measure... in the header. The rows are taller,
  with a larger font and dots.
- Wind oscillation frequency up to 15 Hz (was 10).

### Changed
- The Divisions dialog has no audio tabs any more: the sound cards, channels,
  effects and the measurement live in Audio routing, which its new "Audio
  routing..." button opens; the division volume moved to the Effects dialog.
  The guided tour has a step on Audio routing.
- CLIP on the polyphony display in the same font as the other labels; the
  bank display shows "Bank N" alone until a combinations file is loaded.

## [0.9.88] - 2026-11-16

### Added
- A tremulant can shake other divisions too: tick boxes "Tremulant also
  shakes" in the Divisions dialog, in the Tremulant settings dialog of the
  header's right-click and in the Configuration Editor (the own division
  always); the divisions it shakes follow its rate, depth and phase. Travels
  with the organ, swapped with the divisions.

### Fixed
- The "Attack per key" row opened with the other per-key rows folded was
  cut at the bottom (the compact controls layout under a full-height row).
- The macOS builds of 0.9.84 to 0.9.88 did not compile (the colour spread of
  the Audio routing used `jmax<size_t>`, which clang resolves to juce_dsp's SIMD
  overload); the tag v0.9.88 was moved onto the fix, no behaviour changed.

## [0.9.87] - 2026-11-16

### Fixed
- A perspective the Stop List names keeps its audio route (and the route's
  settings) even when a cancelled or memory-limited load left its ranks
  out, and a division whose stops are not loaded shows the table's
  perspectives instead of "default" - the Rear route of a half-loaded Caen
  vanished from the Audio routing and the audio tabs (#238).

### Changed
- The start picture is the same on every platform: the pipes at 384 px as
  on Linux, the name and the start's progress under them on Windows and macOS.

## [0.9.86] - 2026-11-16

### Changed
- Audio routing: a division's alias stands in its rows of "Organ out"
  ("I. Hauptwerk  Front").

## [0.9.85] - 2026-11-16

### Changed
- Audio routing: the titles read "Organ out" and "Sound cards" (orange,
  larger); the cables keep 14 px between them in the gutter and the
  corridors; the colour dot of a source stands at both ends of its row - the
  right one is where the cable is taken.

## [0.9.84] - 2026-11-16

### Changed
- Audio routing: the perspectives stand in the order of the Perspective
  patterns; the cable colours are spread evenly over the colour circle (two
  cables = opposite colours, a division's row a step darker than its
  perspective); the x of a selected cable sits above its source end, off
  the cable (a grab near the output removed the cable); a busy card (its
  hardware open through another driver) takes a drop when the drop moves
  every route off that other card - a WASAPI card's routes go to its ASIO
  version by dragging the card (or its last cable) onto it; every change
  of the routes runs after the mouse event, never inside it.

### Fixed
- A stack overflow on the message thread now leaves a crash file (Windows).

## [0.9.83] - 2026-11-16

### Changed
- Audio routing: a cable is picked up by a press (it leaves its output and
  follows the mouse; let go on an output to plug it there, elsewhere it
  returns); the cards sit on a real grid of cells like the stops (drag one
  onto a free cell or swap with an occupied one; remembered); cables run in
  the aisles between the cards, never across one, side by side 8 px apart;
  the channel names above the outputs are larger; the driver sections
  stand ASIO first (unfolded), then Aggregated WASAPI, then the rest
  (folded) - without ASIO the aggregate is first.
- The bank display: both edit boxes vertically centred, the note from the
  left; the list of annotated banks opens from the small dot at the
  bottom-left corner like the voicing of a stop.

## [0.9.82] - 2026-11-16

### Changed
- Audio routing: "Organ out" and "Sound cards in"; a selected cable can be
  dragged to another output or card; the cards are dragged onto dashed
  slots of the grid (the order is remembered); the other cards are buttons
  sized like stop buttons in collapsible sections per driver, with a
  "Button size" choice; every highlight is orange like a stop switched on;
  several cables into the same outputs stripe the output in their colours
  and clamp it in concentric rings; the buffer size list serves ASIO too
  and a size set in the driver's panel shows within a second.
- Swap divisions exchanges the divisions whole: alias, couplers (II/I
  becomes I/II with state, visibility, order and cell), tremulant, swell,
  wind, volume and the audio routes; only the keyboard stays with the numeral.
- The bank display is rounded like the other displays and has three lines
  (the combinations file, the bank, the annotation), long texts cut with
  "..."; the annotation takes 28 characters.
- The Set of the Crescendo Settings dialog is a latched orange button like
  the combination row's.

## [0.9.81] - 2026-11-16

### Changed
- Audio routing is drawn as cables: the sources (perspectives, unfolded
  into divisions by an arrow) on the left, the sound cards in use with
  their outputs along the bottom edge (the driver's channel names stand
  vertically above them; a card with many outputs grows wide, never tall),
  rate, buffer, latency, Driver panel, Reopen and Test on every card; every
  other card of every driver is a compact label below, a drop opens it. A source dragged
  onto an output glows where the stereo pair will land; Shift adds a second
  pair (C / C# split), Alt takes one channel; a cable is selected by a
  click and removed with Delete. A card busy through another driver is
  grey until freed. No scan of the devices at runtime (the crash of 0.9.79's
  "Add sound card" is gone with it); the cards can be dragged over the grid.
- The division header: the keyboard icon alone learns the keyboard; the
  division's name is the header (double-click = alias, right-click = the
  division menu); the coupler grid has its own right-click menu (Enter or
  leave arrange mode, Couplers..., the manual).
- The bank display is a black panel; a click opens two boxes (the bank
  number, its annotation), the "v" beside it lists the annotated banks.
  No right-click.
- An alias typed on the header appears in the Divisions dialog at once
  (its field follows the model like every other field there).

### Fixed
- The per-key attack box takes "-300" (a smaller font in that box).

## [0.9.80] - 2026-11-16

### Added
- The bank display of the combination row has two lines: the combinations
  file in use ("default" = the configuration's own) and the bank with its
  annotation; right-click annotates the bank or jumps to any annotated bank.
  Combination files have their own folder, Documents/LibreOrgan/LibreCombinations.
- A division's alias (its own name beside the numeral, "I. Hauptwerk"): a
  double-click on the header's name or the field in the Divisions dialog;
  travels with the organ.
- "Attack cut fade-in" (Advanced global audio, 6-150 ms, default 20): the
  fade-in of a pipe whose attack is cut by "Attack per key".

### Changed
- One current release on GitHub again (the previous version kept since
  0.9.77 pushed the Rural Organ demo down the page).

### Fixed
- The coupler rail grows by its spare row when the arranging starts and
  loses the empty row when it ends (the row stayed until the next rebuild).
- The right mouse button on a division's name opens the division's menu too
  (#235: it worked on the header's bare background only).
- The "Attack per key" sliders light green while the key sounds, like the
  other two rows.

## [0.9.79] - 2026-11-16

### Added
- Audio meter (#229) as the first cell of the polyphony display: a vertical
  bargraph of the highest sample of every route and device, measured before
  the limiter, with the CLIP dot that stays lit after a clip until clicked.
  The limiter (the safety clip of every route) is described in the meter's
  tooltip and in the manual.
- "Attack per key" (#228): a third per-key row of the voicing (-300 to
  +300 ms): a delay or a cut of the attack (the sample starts that far in,
  with a short fade-in) per pipe, with a "Randomize" box (30-100 % per stroke
  and the repetition rules; off = exact). The per-stop "Attack delay" slider
  of 0.9.77 is gone; its value fills every key at the first load.
- Audio routing dialog (#236, the top bar's "Audio routing"): every sound card
  a block, its output channels the cells, every route (division / perspective)
  a chip in the cells of its channels; drag a chip to change the channel, copy
  it (Shift or the right button) for one more channel, drag it onto another
  card to move the route there, onto "No sound card" to silence it; "All
  divisions" rows fold the routes every division sends the same way; "Test"
  plays a tone where a route goes; "Add sound card..." for further cards.
  The Divisions dialog's audio tabs stay as the second way.
- The combinations file last loaded or saved with an organ is read again once
  the organ is loaded (#232; Configuration Editor "Load the last combinations
  file with the organ", on by default).
- The coupler rail is a cell grid like the stop grid (#233): every button the
  same size, each keeps its cell, free cells stay free, a spare row while
  arranging; "Button size" (small / normal / large) in the Couplers dialog.
- A division goes to the other program window from the right-click menu of
  its header (#235).
- A start splash with the start's progress on Windows and macOS (#237); the
  filled pipes cache is checked on a thread of its own at the start (it held
  the program 11 s with nothing on the screen).

### Changed
- "Set" of the combination row is a button the size of a piston, latched
  orange while on (#230); the bank number is typed by a click on it (#231).

### Fixed
- The typed name in the "Record" and "Save all combination banks" dialogs
  could not replace the suggested one (the native dialog lost its caret every
  half second to the program's modal-window guard).

## [0.9.78] - 2026-11-07

### Changed
- The stop's own "Attack delay" follows the global Attack minimum delay's
  repetition rules against its own value (a tone finished within half of it:
  no delay; within the whole: half; a series of strikes within it: none) and
  varies between 30 and 100 % at random for every stroke and stop. It still
  adds to the global delay. The self-test probe uses 1000 ms after 1.2 s of
  silence, so the random share cannot fool it.

## [0.9.77] - 2026-11-07

### Added
- Voicing row: "Attack delay" (0-500 ms, after Attack Time) - the stop's
  pipes speak that much later than the key, on top of the global "Attack min.
  delay"; saved with the voicing, MIDI-learnable.

### Changed
- The red note name of a pipe without a trusted pitch is a lighter red (pure
  red was unreadable on the grey).
- The releases page keeps the previous version beside the newest one.

## [0.9.76] - 2026-11-06

### Changed
- Wind model: the strokes twice as strong (the slider defaults unchanged); a
  release kicks back with 75 % (60 before); a 4' stop draws 85 % of an 8'
  (two thirds before), a 2' half; the Divisions dialog's "Wind depth" slider
  goes to 150 cents like the others and its double-click returns the factory
  depth (20 for the pedal, 15 for a manual).

## [0.9.75] - 2026-11-06

### Changed
- Wind model: the depth goes up to 150 cents (was 50); the factory depths
  are 15 cents for a manual and 20 for the pedal (2 to 3 before, inaudible);
  a stop draws air by its footage - a 16' twice an 8', a 32' three times
  (the pedal and the deep stops shake the wind most, no exception for the
  division); the wind's harmonic filter defaults to 4 dB (was 2). Saved
  configurations keep their depths and filter.

## [0.9.74] - 2026-11-06

### Changed
- Wind model, the strokes: the default "Oscillation strength" of 40 % now
  gives what 5 % gave in 0.9.73 (the strokes were far too strong); a release
  kicks back with 60 % of the stroke (90 % before); a key struck while
  another is held, or released while another stays, kicks half; the ringing
  never exceeds the depth (the bellows has its end positions) - before, only
  the output was clipped at 1.25 times the depth.

## [0.9.73] - 2026-11-06

### Changed
- Wind model: the registration scales the strokes as it scales the steady
  sag - a full organ draws more wind, so the same key shakes the bellows more
  (a pleno up to three times a single 8' stop; a single stop as before). The
  old rule did the opposite: from the fourth stop on the strokes were damped
  and averaged per stop, a pleno shook about half as much as a solo stop.
- Every stroke kicks the wind by its key's own weight (0.9.72 kicked by the
  change of the saturated demand, so legato - a key struck while another was
  still held - gave no kick at all); keys struck within 60 ms of each other
  are one chord: the first whole, the rest 10 %. Releases alike.

## [0.9.72] - 2026-11-06

### Changed
- Wind model, the strokes: the wind follows the pipe, not the key - a stroke
  shakes the wind when the pipe really starts (after "Attack min. delay") and
  a release when its pallet really closes (after "Attack min. time", 50 ms
  after the stroke at the least). The ringing is one swinging of the bellows
  (a damped resonator) kicked by every stroke in its current phase - in phase
  it grows, in antiphase it is cancelled - with the kick spread over 30 ms;
  a stroke's size is the change of the saturated demand (the pipe shares: a
  first key fully, a second only by the difference of the shares, a chord
  struck together once), a single key about as strong as two were; the
  steady sag settles exponentially from where it is instead of restarting
  at every key event; the ringing swings both ways (no half-wave clipping);
  a key's random stroke strength (60-100 %) is drawn once and its release
  reuses it; every perspective of a pipe sags in the same phase. Fast
  repeated keys no longer chatter. The 0.9.71 setting "Wind: further
  strokes add" is gone (the shares do its job).

## [0.9.71] - 2026-11-06

### Added
- Wind model: "Wind: further strokes add" (Configuration Editor and the Wind
  settings dialog, 0 to 100 %, default 30 %) - the impulses of keys struck
  together combine saturating: the strongest whole, the next 30 % of itself,
  the third 30 % of that (two strokes 130 %, three 139 %). Before, they simply
  added up: a held treble tone wobbled twice as much under two staccato bass
  keys as under one. 100 % restores the plain sum.

## [0.9.70] - 2026-11-06

### Added
- The pitch of every pipe is measured from its sound at the load (setting
  "Measure the pitch of every pipe from its sound", on by default, travels
  with the organ): a smpl chunk off the sound by more than 3 cents (6 under
  50 Hz) is replaced, a file without one gets a pitch; the key's note name is
  red in the voicing row and its tooltip tells what happened. The Kdousov
  Octavbass E (smpl +0.1 cents, sound -6.5) sounded 8 cents under the
  Superoctavbass whatever the pipe coupling did.

### Changed
- Every sound analysis of a pipe (the sounding footage, the pitch) reads the
  middle of the loop span (the first loop's start to the last loop's end), or
  the middle of the file without loops - not 1.4 s from 0.3 s, inside the
  attack.

## [0.9.69] - 2026-11-06

### Fixed
- Pipe coupling counts from the pitches that really sound: the temperament
  term of each pipe (the selected temperament and, with the original tuning,
  the correction of its own rank's measured table) is part of the deviations
  now. Before, a rank whose own table had absorbed a flat pipe was lifted by
  the temperament and pulled further by the coupling - the Kdousov pedal
  octave E ended 18 cents wide instead of 2.

## [0.9.68] - 2026-11-06

### Changed
- "Wind: sag ratio per octave" counts the octaves of the KEY from c1 of the
  keyboard, not of the pipe's sounding pitch (a 16' and a 2' stop on the same
  key follow the sag alike).

## [0.9.67] - 2026-11-06

### Added
- Wind model: the setting "Wind: sag ratio per octave" (Configuration Editor
  and the Wind settings dialog, 1 to 2, default 1.3) - how much more a pipe an
  octave higher follows the sag in pitch, level and harmonic filter, counted
  from c1 of 8' by the pipe's sounding pitch. Before, the pitch had a fixed
  mild ramp (0.65 at note 24 to 1.35 at note 96, by the sample number, about
  1.13 per octave) and the level and the filter had none. The per-pipe random
  factor and the way the sag arises (the low keys and the stops drawn) are
  unchanged.

### Fixed
- The version number of the CMake project, the website and the demo README
  had stayed at 0.9.64 through 0.9.65 and 0.9.66.

## [0.9.66] - 2026-11-06

### Fixed
- Every perspective of one pipe keeps exactly the same pitch: the random
  detune, the pipe coupling's pull and the wind model's variation are one set
  of values per pipe, shared by its perspective voices (each perspective had
  its own - a flanger under wind or coupling, e.g. Yokota's Mixtur). The
  tremulant keeps its phase drift between perspectives on purpose.

## [0.9.65] - 2026-11-05

### Changed
- Hauptwerk import: a head before the colon that is no perspective word but
  stands on most of the stops (Chemnitz "Difuse") is a perspective (spelt
  right when one typo from a word); a rank whose name gives none takes the
  label of the Perspective Patterns line whose prefix its folder carries.
- Perspective patterns are merged by prefix: a prefix learned from an organ
  joins its label's line in Patterns.json, nothing is replaced; a prefix that
  means another perspective there is left out for the organ and noted in
  Messages. The by-label merge overwrote a hand-written line.
- Hauptwerk import: a leading division numeral of another division is cut
  from the alias (Chapelet "A: I. Nasardo 1 3/5" on the second manual).

## [0.9.64] - 2026-11-05

### Fixed
- Stop List: an alias edited in the table came back as it was after Apply and
  reload. There is one alias per stop now: the table's column is a view of it,
  filled from the stops when the dialog opens and written back onto them at
  Apply (an empty cell clears the alias); the voicing row's Alias box edits the
  same one.

## [0.9.63] - 2026-11-05

### Changed
- Captions: a footage glued to the folder's name ("Quinta3", "Quint113",
  "Flauta8") reads "Quinta 2 2/3'", "Quint 1 1/3'", "Flauta 8'"; mixture words
  ("Cornetbas3" = ranks) stay. The caption only - tuning and transposition
  never read a glued number.
- Hauptwerk import: a division mark every stop of a division carries as its
  first word ("HW:", "Ped:", "2.") is cut from the aliases.

### Fixed
- A second instance started with a developer switch (--hauptwerk, --selftest)
  no longer hands the file on its command line to the running program.

## [0.9.62] - 2026-11-05

### Added
- Voicing row: "Release xfade" box (x0.5 to x10) - the stop's multiplier of the
  global sustain-release fade-out and fade-in, for bells and chimes that need a
  crossfade of a second; saved with the voicing. The Hauptwerk import sets it
  from the definition's release crossfade lengths around A4 where a stop asks
  for 1.5 times the organ's usual or more (Hildesheim Glocken: x9).

## [0.9.61] - 2026-11-05

### Fixed
- Arranging the coupler buttons of a division header ends with a click anywhere
  else in the window, not only on that header's background.

## [0.9.60] - 2026-11-05

### Added
- Configuration Editor, Advanced global audio: "Pipe coupling: farthest pitch
  offset to pull" (0-50 cents, default 14; travels with the organ) - a sounding
  pipe pulls a starting one only when the pure interval with it lies within this
  of where the starting pipe would settle; pipes further apart stay apart.

### Changed
- "Pipe coupling: pipes left untouched" ranges 0-100 % (100 % = no pipe pulled).

## [0.9.59] - 2026-11-04

### Added
- Configuration Editor, Advanced global audio: "Pipe coupling: pipes left
  untouched" (0-50 %, default 10; travels with the organ) - the share of
  starting pipes the coupling passes over; 0 % pulls every pipe.

## [0.9.58] - 2026-11-04

### Fixed
- Pipe coupling in a dense chord detuned the thirds by a full pure third (every
  G sharp of an E major chord 14 cents flat): the interval's strength was only a
  weight among the partners, not the size of the pull. Now every pipe is pulled
  to its rank's own tuning first and the sounding partners displace it from there
  by the interval's strength - a unison all the way, an octave most of it, a
  fifth about a cent, a third two or three cents, never more.

## [0.9.57] - 2026-11-04

### Changed
- Pipe coupling pulls between all the pipes sounding from a keyboard that stand
  in a small ratio to the pipe that starts - unison, octave, fifth, fourth, major
  and minor third - towards the pure interval, with the strength of the harmonic
  they share (unison the most, thirds only a few cents) and a random share each
  time; the sounding pipes are pulled a little towards the new one in turn, the
  lower pipe least. A celeste stop neither pulls nor is pulled.

## [0.9.56] - 2026-11-04

### Added
- Configuration Editor, Advanced global audio: "Pipe coupling: detune left after
  the pull" (0-100 %, default 20; travels with the organ) - the share of a
  pipe's detune the coupling leaves, a random share between 0 and the setting.

### Changed
- Pipe coupling without an octave partner pulls the pipe's whole detune - the
  recorded deviation from its rank too, not the random part alone - so the
  pipes pull together with the original tuning as well.

## [0.9.55] - 2026-11-04

### Changed
- Random tuning error: the detune the recording already has for a pipe counts
  first - the drawn value is a ceiling for the pipe's total detune, only the
  excess is added (nothing with "Equal at 440 Hz" off on a pipe already that far
  from its rank).
- Pipe coupling: a pipe starting while its octave (or double octave) of the same
  rank sounds is pulled towards the pure octave with it, the recorded detune of
  both counted - so the coupling works with the original tuning too, not only at
  440 Hz; without such a partner the pipe's random detune shrinks as before.

## [0.9.54] - 2026-11-04

### Changed
- Random tuning error: the detune of a pipe is drawn uniformly over the whole
  range set (it leaned towards the large values before).
- Pipe coupling: 9 pipes of 10 pull together (was 5 of 6) and the pull ends at
  0-20 % of the pipe's random detune (was 0-33 %).

## [0.9.53] - 2026-11-04

### Fixed
- The green thumbs of the per-key voicing lit the key pressed, in every division:
  with an octave coupler the pipe that really played stayed dark. They follow the
  notes routed to each division after the couplers now - unison and octave
  coupler together light both keys, "Unison Off" only the coupled one, a
  transmission's row the keys of its own division.

## [0.9.52] - 2026-11-04

### Fixed
- Windows: after choosing an IR (or any file) from the Divisions dialog, the
  dialog fell behind the main window - the file chooser's hidden placeholder
  window had been made an owned window of the main window, and its closing
  activated the main window over the dialog. Only the program's own boxes are
  owned now.

## [0.9.51] - 2026-11-04

### Fixed
- A perspective prefix matched the start of a folder name without a separator
  ("su_" took the "su" of "subbass16"): a prefix written with a separator must
  stand in the folder name as written; one written without must be followed by
  a separator - any character that is no letter or digit - or by the name's end.

## [0.9.50] - 2026-11-04

### Changed
- Compact voicing row (per-key rows folded): the controls come in the order
  Transposition, Alias, One-shot, then the perspective boxes as one group on one
  line (the group wraps whole), then the rest.

### Fixed
- A transmission of a stop whose caption carries the measured footage (a mixture
  reading 2') showed another footage, or none at all in the Stop List rows when it
  had an alias from a Hauptwerk definition ("P. Mixtur"): the transmission's footage
  now counts from the footage the stop's own button shows, and the Stop List rows
  and the dump use the same caption as the button.
- A footage typed into an alias is kept as typed, on stops and transmissions alike -
  the way to override what the program measured.

## [0.9.49] - 2026-11-03

### Fixed
- Hauptwerk definition: a perspective must be shared by the majority of the
  organ's stops. A word in a parenthesis after a stop's name ("(sw)",
  "(Tr. ML)", "(disc)" - Den Haag) made a perspective of a few stops; such a
  label is dropped and its ranks stay in the plain perspective (the log says
  so). A real perspective word (Direct, Rear ...) stands whatever its share.

## [0.9.48] - 2026-11-03

### Changed
- Measure... while the filled pipes are still being built opens the measuring
  window at once and waits in it ("Waiting for the filled pipes to finish
  building (N stops still building) - the run starts by itself"), as the early
  versions did; a silent notice refused the run before.

### Fixed
- The Configuration Editor's Measure... button follows the loading like the
  Divisions dialog's: an Editor open while an organ loaded kept the button grey
  for good (its state was read once when the Editor was built).

## [0.9.47] - 2026-11-03

### Changed
- "Set these channels for all divisions" (the audio tab) with an aggregated
  device shows the same progress window as the device's "set for all": the
  divisions are set one at a time and the window names the one being set - an
  aggregated device opens anew for its new endpoints, up to a second per
  division, and nothing said so before.

## [0.9.46] - 2026-11-03

### Fixed
- macOS and Linux: Global Reset put every division on the device type "Windows
  Audio", which does not exist there - the program waited for a device that
  could not come and showed "Audio devices not available" although the sound
  card was there all along. The reset uses the platform's own type (CoreAudio,
  ALSA) now, as a fresh start does.

## [0.9.45] - 2026-11-03

### Fixed
- Linux: the 0.9.44 build did not start at all on Debian 13 and the like (no
  window, no log). GitHub's `ubuntu-latest` runner had moved to Ubuntu 26.04
  overnight and the binary asked for glibc 2.43; the Linux build is pinned to
  Ubuntu 24.04 (glibc 2.39) again.
- A Hauptwerk organ definition read from an archive: after the "Reading ..."
  window closed, the sample folders of every tree were scanned on the window
  thread - seconds from an archive with nothing on the screen. The scan runs
  behind the same window now, naming the tree it reads.

## [0.9.44] - 2026-11-03

### Fixed
- The archives beside an organ that hold its missing sample folders (a set sold
  as several separate archives, the one dropped or chosen holding the
  definition) are now found and read BEFORE the organ loads, in the "Searching
  for the sample folders" phase: the organ loads once, with all of them, and the
  Messages name every archive taken and the folders found in it. Up to 0.9.43
  the search ran after the whole load and loaded the organ a second time - on a
  slow computer two long loads, and the second one started by itself after the
  user had cancelled the first (#183). Nothing loads by itself after a Cancel
  any more; the missing folders stay missing until asked for (the notice's menu
  item "Look for the missing folders in the archives beside this organ...").
- Global Reset crashed on macOS (#182): the audio reset closed and deleted the
  shared audio hosts before the divisions' device selectors built on them were
  replaced - a selector's destructor touched a dead device manager. The
  selectors go first now.
- A sample folder on a drive that is not there (X:\...) made the search for the
  archives beside the organ loop for ever (a drive root is its own parent).

## [0.9.43] - 2026-11-02

### Fixed
- The grid is built without the per-key voicing controls of the rows whose
  voicing is closed. Every row used to construct two sliders, three labels and
  a tick box for every key of its compass whether the voicing was open or not:
  some 25 000 components and over 30 000 queued messages (a label's text is
  set through a message) for every rebuild of a 70-row organ, and the grid is
  rebuilt several times during a load. On a two-core computer each rebuild
  took seconds and the message queue then drained for the best part of a
  minute - the frozen window after a load on the Core 2 Duo Mac and the
  AntiX laptop (#175, #176, #180: the message thread drowning in its queue).
  Found on Windows with a histogram of the message posts per call site. An
  open voicing builds its key rows as before (every opening rebuilds the grid).
- macOS build error of 0.9.42 (an ambiguous string concatenation in the
  thread sampler).

## [0.9.42] - 2026-11-02

### Changed
- The stall samples of the activity log (macOS and Linux) show every thread
  of the program, not only the message thread: #180 proved the message
  thread drowning in its own queue (every message taken from a queue of tens
  of thousands moves the whole array), and the thread that posts them is the
  one to catch.

## [0.9.41] - 2026-11-02

### Fixed
- The automatic IR processing choice no longer flaps between Full and Light
  every five seconds on a computer where Full costs about the limit (the
  two-core Mac: 17-19 % of each render thread measured, 11.6 % estimated
  from Light): a Full that was measured above the limit stays Light while
  the routes stay. A polyphony measurement that happened to run with Full
  gave a third of the figure (#177-#179) - not a regression of the engine.

## [0.9.40] - 2026-11-02

### Changed
- macOS: the message thread's stack in the activity log (a stall of 2 s or
  more) is taken the way `sample` takes it - the thread suspended, its
  registers read, the frame chain walked - instead of backtrace() in a signal
  handler, which stopped at the first system function (#175: every sample
  of 0.9.37-0.9.39 was empty beyond that). The log of a frozen Mac now says
  where the thread really is.

## [0.9.39] - 2026-11-02

### Fixed
- Tooltips no longer ask the window system for the mouse position eight times
  a second (JUCE's own tooltip poll reads the live pointer position: an X11
  round trip on Linux, a window-server call on macOS - on the two-core laptops
  the window thread waited for it, #172, #173). The tip is now looked for
  once a second from what the mouse events already told the program, appears
  once the mouse has rested on a control for a second or two, a little
  farther from the pointer, stays seven seconds at most and comes back only
  after the mouse has left the control.
- The Divisions dialog's "Measure polyphony" button stayed grey when the
  dialog was opened while a load was still being finished (#171-#173): it
  follows the program's state now.
- The four MIDI keyboards of the Divisions dialog repainted whole twenty
  times a second for their velocity badges; they repaint only when the newest
  key or its velocity changed.
- The activity log says how long the loader's release waited after
  "Compiling the Stop List: done" (16-55 s on the two-core laptops, 0 s on a
  Ryzen) - the figure the next report is read by.

### Changed
- Messages: a button "Messages: N new" in the top bar while messages are
  unread (a click opens the Messages tab); no strip, nothing periodic.

## [0.9.38] - 2026-11-02

### Fixed
- Two-core Mac and Linux laptops froze and thawed since 0.8.232 (#169, #170,
  #171): the F1 help polled the window system for the key state sixteen
  times a second (an IPC on macOS, two X11 round trips on Linux), and with
  the real-time audio threads busy the server answered late - the window
  thread waited for it. macOS and Linux now take F1 from a key listener on
  every window; Windows keeps its plain poll.
- On macOS a browser that was in full screen when the problem report opened
  it kept that mode when placed beside the Finder window (black around it,
  the Finder hidden): its full screen is left first.

### Removed
- The "Messages (N new)" strip at the bottom left. A message goes into the
  Messages entry of the manual window only (the user's rule).

## [0.9.37] - 2026-11-02

### Fixed
- Two-core Mac and Linux laptops (#167, #168): the threads that build the
  copies of filled pipes no longer run at a lowered priority on one or two
  cores - starved behind the real-time audio threads, a lowered thread that
  held a lock the window needed kept the window silent for seconds.
- The watchdog on macOS and Linux writes the window thread's stack into the
  log when the thread has been silent for two seconds (Windows did so already),
  so a freeze can be read in the log.

## [0.9.36] - 2026-11-02

### Changed
- An open voicing with both per-key rows folded takes half the width of the
  workspace instead of the whole: its controls (transposition, One-shot, the
  perspective boxes, alias, rank count, the pitch line, the sliders and the
  velocity layers) wrap onto more lines. Unfold "Volume per key" or "Treble
  per key" and the row widens as before.

### Fixed
- The "Messages" strip at the bottom repainted itself twice a second for ten
  seconds after every message; now only when its text changes (#165, the
  Core 2 Duo Mac).
- The log notes a stall of the window's thread between 1 and 8 s when it
  ends ("a short stall"); before, only stalls over 8 s were written.

## [0.9.35] - 2026-11-02

### Fixed
- A folder tree whose stops carry two perspective prefixes with the same word
  ("03-Diffuse2S-" and "04-DiffuseSen-" on every stop of Adlington Vol0) put
  both prefixes on the one line "Diffuse", so every stop came out twice. A
  line now takes at most one prefix of a tree; the next one becomes a
  perspective of its own ("DiffuseSen").
- GLOBAL RESET with "Unload everything" no longer clears this computer's
  pattern lists unless "Also reset the pattern lists" is ticked.

### Changed
- The default ignored patterns gain "Traktur" (action-noise folders) and
  "mustr" (a producer's sample folders); a computer's Patterns.json takes a
  new default once, a default removed by the user stays removed.

## [0.9.34] - 2026-11-02

### Fixed
- GLOBAL RESET with "Unload everything" crashed (seen as a frozen program): the
  voicing rows still pointed at the stops just handed to the freeing thread and
  the reset read them. The rows are rebuilt right after the unload, and a row
  of a stop the engine no longer holds is left alone.
- The reset no longer runs in one go on the window's thread: it runs in steps
  (unloading, the controls and divisions, the audio devices, the grid and the
  save), a box names the step that runs, the log ends with the time of each
  and the Messages tab keeps the summary.
- The portable save logs how long the RAM estimate of the loaded samples took.

## [0.9.33] - 2026-11-02

### Fixed
- Linux: a clean first start (no remembered sample location) with the sample
  disk not mounted found nothing - 0.8.224 mounted a disk only for a path the
  program already knew. Now, when folder trees are still missing after the
  search, every data disk that is not mounted (never a recovery, EFI, reserved
  or swap partition) is mounted through udisks once per session and the search
  runs again; the log names each disk.
- Loading a configuration searched for its sample folders on the window's own
  thread before the loading window came up: seconds of a dead window after the
  load box (more with disks on a slow file system). The loading window now
  comes at once and the search runs behind it, saying what it does
  ("Searching for the sample folders", the tree, "Mounting the disk ...", the
  trees found so far); the organ is applied from its answers without asking
  the disks again.
- A folder tree is no longer refused when a stop folder of its fingerprint is
  spelt with other capitals on a case-sensitive disk (a file saved on Windows,
  the samples on Linux).

## [0.9.32] - 2026-11-01

### Fixed
- macOS (and Linux): 0.9.29's guard against a modal box lost behind the main
  window ran on every platform, and on macOS the main window counts as
  active even while a modal box has the keyboard - so the box was brought to
  the front every half second, the console repainted each time, a Core 2 Duo
  Mac froze and thawed, the polyphony measurement's message thread fell
  silent and its callbacks ran over 100 % at a hundred voices (#160, #161).
  The guard is Windows-only now and touches a box only when it really lies
  behind the main window.
- A folder loaded by Load folder or a drop gives every new stop an alias from
  its folder name (as the Stop List's "Aliases from folders" does) - the
  buttons no longer show the path-like row names; a stop folder made of two
  halves takes the stem's name.

## [0.9.31] - 2026-11-01

### Added
- Video script: `dropfiles DIVISION|PATH` - the cursor drags a drawn folder
  or archive icon from the edge of the screen onto the division's column
  (framed orange as a real drag) and drops it; the instruction video opens
  with an organ assembled from a sample folder and a packed set before the
  prepared configuration is loaded. The narration is spoken locally by
  Kokoro (voice Lewis) with pauses of our own; the mix has no ducking, no
  compressor and no limiter, the voice 3 dB softer; a recording with any
  discontinuity is refused; the video lasts to the end of the last sentence.

### Fixed
- Recording: holes of a millisecond of silence (zeros) inside the sound after
  an audio device had restarted during the recording (a division reloaded,
  a route changed) - a route that came back started right at the writer's
  edge, with none of the writer's 300 ms margin left, and any jitter made
  the writer flush frames the route had not written yet. A route now starts
  at the wall-clock position, the margin whole. The glitch heard in the last
  video was this.

## [0.9.30] - 2026-11-01

### Fixed
- An undulating rank tuned by the same number of cents over the whole compass
  (Caen's Unda Maris: +16 cents against the organ on every pipe) was not
  recognised as a celeste - the test wanted the detune to shrink towards the
  treble - and "Equal at 440 Hz" pulled its undulation straight. Now a
  one-signed audible offset counts as a celeste when it shrinks towards the
  treble OR when the stop's name says so (Unda Maris, Celeste/Céleste, Voix
  céleste, Vox angelica, Schwebung, Piffaro, Bifara, Suavial); a rank tuned
  at another pitch without such a name is left as it is. The tuning log shows
  the test's figures (offset, share of one sign, treble trend) and why a rank
  was not taken for a celeste.

## [0.9.29] - 2026-11-01

### Fixed
- A modal box (Save Configuration, the load box, a question) left open while
  another program was used fell behind the main window on the way back
  (Alt+Tab lands on the main window, the box is not in the task switcher): the
  box kept the modal state and the main window took no input. Whenever the
  main window becomes the active one while a modal box exists, the box comes
  to the front with the focus - at once and every half second.

## [0.9.28] - 2026-11-01

### Fixed
- Merge: a stop of the added configuration (a definition) whose folders the
  organ plays in ANOTHER division already - the Recit loaded from its folder
  on II, then the Caen Surround definition with its Recit on III - loaded the
  same folders a second time. Now the added stop wins: the rows playing those
  folders are removed from their division and transmissions of the new stop
  (the ranks of a stop folder under a stop folder of its name) take their
  place once the organ is loaded; their transmissions pass to the new stop.
  A folder is loaded once, never twice.
- The definition import named every stop of a flat set after the division
  folder ("Pedal", "Pedal (2)" ... "Swell (NN)" in Hill, Burton-Berlin): a
  stop folder shared by several stops is passed over and the rank folder's
  name is taken.
- The transmissions a load could make - the rows left out that are no halves,
  and the old places of the joined halves - are asked for in ONE box, not two.

## [0.9.27] - 2026-11-01

### Added
- *Grid upside down* in the right-click menu of the workspace: the rows of
  that division reversed (the stops of the last row come first, the columns
  stay).
- Stop List: *Stop Grid Upside Down* reverses the rows of every division in
  the table (a stop folder keeps its children); *Apply and reload* asks
  whether the grid follows.

### Changed
- When the halves of a stereo stop have been joined and their transmissions
  made, every voicing row is folded: no stop folder is left open.

## [0.9.26] - 2026-11-01

### Added
- When the halves of a stereo stop are pulled together under a stop folder
  in another division, the divisions they left are offered transmissions of
  the joined stop (one box, Make transmissions / No) - under a stop folder of
  the same name there.

## [0.9.25] - 2026-11-01

### Changed
- The transmission offer (and the move of a half) comes right after the
  division has been rebuilt, not ten seconds later.
- Transmissions made from the offer for stops that are the ranks of one stop
  folder (the L and R halves of a stereo stop, the ranks of a Cornet) go
  under a stop folder of that name in the target division, as its children -
  not as separate stops.
- A tree dropped on a division while BOTH halves of its stereo stop are
  loaded in other divisions (one on I, the other on III): the stop folder is
  made in that division all the same and both halves move under it.

## [0.9.24] - 2026-11-01

### Changed
- A half of a stereo stop loaded alone (the folder `FluteTravers8L` as the
  tree) is known as a half: one channel silent and the other half beside it
  on the disk - it becomes a stop folder with that one child.
- A tree whose folder is a half of a stop already loaded elsewhere: the row
  playing that half MOVES under the stop folder its other half makes in the
  division the tree was dropped on (its voicing, transmissions and cells go
  along; a stop folder it leaves empty is removed). Before, the half was left
  out and only a transmission offered.

## [0.9.23] - 2026-11-01

### Fixed
- The two halves of a stereo stop found by the scan (Load folder, a drop, the
  merge of a folder tree) become a STOP FOLDER with a child row per half
  ("Cornet" with "Cornet R" and "Cornet L"), as the definition import makes
  them - not one row with a hidden second folder. The merge of a folder tree
  dropped one half before.
- A start without a configuration carried the last organ's voicing (its grid
  cells by name, pool and retained stops) in voicer.json: a tree loaded onto
  the empty console took the stale cells of its namesakes and the rest filled
  the holes between - gaps on the grid. The voicing now goes with the organ
  and comes back with the configuration that holds it.

## [0.9.22] - 2026-11-01

### Added
- Folders a Load folder or a drop left out because stops of OTHER divisions
  play them already are offered as transmissions of those stops into the
  division the folders were meant for, once the division has been rebuilt
  (one question box: Make transmissions / No; a stop with such a transmission
  already gets none).
- Merge: the transmissions of the added configuration are kept wherever the
  merged organ has a stop playing their folders - an added stop keeps its own
  (a stop-folder master renamed with its row), a stop not added because a
  loaded row plays the same folder hands them to that row, a row replaced by
  a stop folder of the added configuration hands its own to the child that
  took its folder. A transmission the stop has already (same division and
  shift) is not doubled. Before, the transmissions of a shared stop vanished
  with its skipped entry.

### Changed
- The two halves of a stereo stop by a silent channel: each of the first three
  files must hold the full half second with the same channel silent - one
  exception (another verdict, a shorter file, a file that cannot be read)
  cancels the rule.

## [0.9.21] - 2026-11-01

### Fixed
- Load folder (and a drop) of a tree whose folders some stop plays already -
  the package of an organ loaded from its definition, a tree inside or around
  a loaded one - added every such folder again (the Recit of Caen twice). A
  folder a row of any division plays, by its place on the disk, is left out
  now and the Messages name the folders left out.
- The two halves of a stereo stop are recognised by their content as well:
  a folder whose stereo files have one channel silent (under -70 dBFS in the
  first half second) is one half, and a sibling named like it with or without
  a trailing L/R ("quintaton16" beside "quintaton16l") whose files hold the
  other half is the other - the two load as one stop with both ranks, as the
  halves named L and R always did. The merge treats such a joined row as the
  halves it holds.

## [0.9.20] - 2026-11-01

### Changed
- The orange frame over a division while files are dragged carries no
  caption any more (it covered the stops).

## [0.9.19] - 2026-11-01

### Fixed
- Merge: a sample folder already loaded counted as loaded only when the
  added organ reached it through the same folder tree; the Recit of a
  composite Caen, loaded from its own folder and then merged from the
  definition (whose tree is the whole package), came in a second time, and
  the definition's stop folders of two ranks stood beside the halves loaded
  as single stops. A folder is now the same folder by its place on the disk,
  and an added stop folder whose ranks are all loaded as single stops
  replaces those rows: the halves go, the stop folder comes in, the Messages
  say which rows each one replaced.

### Changed
- The empty console says to drag and drop sample folders, RAR archives,
  folder trees or configurations onto a division; the golden sheen and
  arrows over Stop List and Load Configuration are gone. The caption of the
  drop frame sits in the middle of the column, not over the division header.

## [0.9.18] - 2026-11-01

### Added
- Drag and drop onto the console: folders and RAR archives dragged from the
  file manager onto a division's column are loaded there exactly as *Load
  folder...* loads them (the column is framed while dragging; dropped
  outside the columns, the division is asked); a configuration, a published
  zip or a Hauptwerk definition among them goes through Load Configuration
  with its load box, several of them through a choice. A folder without
  sample folders is refused with a message.
- The load box offers, when an organ is loaded, *Load it as a new organ* or
  *Merge it into the loaded organ* - the merge of the right click on Load
  Configuration as a choice of the ordinary dialog (the right click stays).

## [0.9.17] - 2026-10-31

### Fixed
- A ready-made stop added from the pool (Stop List *Add stop...*, the grid's
  free cell) stayed on offer until *Apply and reload* and could be added
  again and again - three "Dulce" rows of the same folders were applied at
  once. A row's folders now count as used from the moment the row exists;
  only after a load that stopped for memory are the rows the engine could not
  load offered again (as before).

## [0.9.16] - 2026-10-31

### Added
- A configuration, a published zip, a RAR archive or a Hauptwerk definition
  dropped on the program's icon (or opened with the program) is loaded as
  Load Configuration would load it - at the start (the last configuration is
  skipped that time) and by a running program (the file goes to the running
  instance; before, only "already running" was said). The Linux menu entry
  takes a file too.

## [0.9.15] - 2026-10-31

### Fixed
- The workspace showed a horizontal and a vertical scrollbar on an empty
  console (and both on a loaded organ whenever the stops reached below the
  window): the division columns were rounded one by one and could exceed the
  window's width by a pixel or two, and they were laid out over the whole
  width even when a vertical scrollbar took part of it. The columns now add
  up to the usable width exactly, and a screen whose content is taller than
  the window is laid out again with the vertical bar's width reserved.

## [0.9.14] - 2026-10-31

A review of the whole changelog against the code (every version since 0.5.0);
what it found is fixed here.

### Fixed
- The first start (no window place saved yet) opened the main window at
  1680 x 900 in the middle of the screen; it now opens nearly as large as the
  screen - the work area with the taskbar free and a margin at every edge -
  and comes back where you left it from then on.
- Tooltips: the Tremulant button, the swell bar, the keyboard icon and the
  division name of a header, every coupler button, every combination piston,
  the combination display and bank label, and every cell of the polyphony
  display (NOW, PEAK, DSP, RAM GB, LIMIT) had none; they have them now.
- The double-click default of "Sustain fade-out on key release" and "Release
  sample fade-in" returned to 70 ms (the default is 110 ms since 0.8.215);
  one constant serves the sliders, the settings and the reset now.
- Manual: the configurations folder is `Documents\LibreOrgan\LibreOrgans`
  (it still said Configurations); quoted chapter names are links; the
  loading-stop, missing-device and full-kernel paragraphs cut to what a user
  needs.

## [0.9.13] - 2026-10-31

### Fixed
- A configuration imported from a Hauptwerk definition wrote its sample folder
  trees relative to the numbered package ("pipe") while naming the library
  root "OrganInstallationPackages" (since 0.8.216): on a computer that had
  forgotten the sample location - the settings wiped, another computer - the
  trees were not found although the set stood in the usual Hauptwerk place.
  The trees are written below the root's name again ("000370/pipe"), so the
  usual place `<disk>\Hauptwerk\HauptwerkSampleSetsAndComponents\OrganInstallationPackages`
  is searched and found without any remembered location.

## [0.9.12] - 2026-10-31

### Added
- A device that opened but gives no audio callbacks (a USB interface after
  a reset: DSP 0 %, silence) is reopened by itself after 4 seconds; when that
  does not bring the audio back, the DSP cell reads "no audio" and the
  Messages name the device. Before, only the log knew.

## [0.9.11] - 2026-10-31

### Fixed
- Release folders named with a separator or a unit ("rel_0100", "rel-250",
  "release_560ms") were skipped without a word: St. Carlo loaded without any
  release. They are read now; a "rel..." folder the program still cannot read
  is named in the log.

## [0.9.10] - 2026-10-31

### Added
- "Retune pipes off by more than" (Configuration Editor, default 50 cents,
  travels with the organ): a pipe further off its own rank's tuning than this
  is pulled to its key even with "Equal at 440 Hz" off - a wrong file or a
  badly mistuned pipe (St. Carlo's bass C#, D#, F#, G# are the neighbouring
  naturals' files, a whole semitone off) - while the rest of the rank plays
  as recorded. The key's tooltip names the correction.

### Changed
- "Retune limit per pipe" is "Replace pipes off by more than": beyond it the
  pipe is switched off and filled from its neighbours, as before.

## [0.9.9] - 2026-10-31

### Fixed
- "Set these channels for all divisions": a division whose open device has
  no such channels (17+18 on a two-channel card) used to get them anyway and
  fell silent until its Divisions dialog was opened. It keeps its own channels
  now, the box unticks and the Messages name the division.

## [0.9.8] - 2026-10-31

### Changed
- Divisions dialog: "Set these channels for all divisions (this perspective)"
  is a tick box like the two other "set for all" boxes; a later change of one
  route's channels unticks it.

## [0.9.7] - 2026-10-31

### Changed
- Every transmission and extension has a permanent identity now (a number
  from its source stop, never reused). The grid cells, the stop pool,
  combinations, crescendo steps, the registration and MIDI bindings name a
  transmission by it. Before they used its position among the stop's
  transmissions into one division, which shifted whenever one was moved
  between divisions or removed, and the layout of the others fell apart
  (moving a stop folder with transmissions from a manual back to the pedal
  reset the manual's grid). A state saved before gets its ids at the first
  load and keeps its layout; it is saved with them from then on. Older
  combinations and bindings are still read by the old position.

## [0.9.6] - 2026-10-31

### Fixed
- Grid: moving a stop folder that holds transmissions to another division
  (or indenting a transmission into a folder of another division) forgot the
  grid cells of EVERY transmission of the same source stop in every division -
  the other extensions of that stop fell into a row. Only the transmission
  that moved loses its old cell now.
- Stop List: in a window narrower than about 1 525 px the Show Trsm. switch
  (and then Swap, Unload folder) vanished; the folder buttons and Show Trsm.
  move to a second row of buttons there.

## [0.9.5] - 2026-10-31

### Fixed
- A folder tree is never taken by its name alone any more: the configuration
  remembers what each tree holds (the WAV file names and sizes of up to three
  of its stop folders) and a load accepts a folder of the right name only
  with the same files. A same-named folder of another organ is refused (the
  log and the Messages say which) - the tree counts as not found instead,
  and the notice under the division offers the right folder. Configurations
  saved before carry no fingerprints yet; one Save adds them.

## [0.9.4] - 2026-10-31

### Fixed
- Grid: dragging the last stop of a division under the others into one column
  re-laid all of them side by side (a rule meant for a layout made in a
  narrow window). The rule now runs once per loaded file, never after a drop,
  only when the file says its cells were made with a single column (the
  column count is saved with the grid), and it keeps the stops' order.

### Changed
- The RAM GB cell shows one decimal place below 10 GB ("9.9"), whole
  gigabytes from 10 on.

## [0.9.3] - 2026-10-31

### Fixed
- A configuration whose folder tree is named like a folder under one of this
  computer's sample locations (a one-stop tree "Principal8" in `F:\temp`, the
  Rural Organ's own `TA\Principal8` under a remembered location) was loaded
  from the wrong folder: the bare "location/name" forms were tried before the
  forms carrying the library root's name. Every form with the root's name
  (over all locations and drives) now comes first, the bare ones last.

## [0.9.2] - 2026-10-31

### Changed
- Filled pipes of a sparse rank (a few real pipes with holes between them):
  when the group's source is a hole, the missing pipe takes one of the real
  pipes within the group's width on either side, the cheapest by
  transposition, and neighbouring filled pipes take turns between them
  (before, a run of missing pipes was one far pipe shifted step by step
  while a nearer one stood unused). Complete ranks are filled as before.

## [0.9.1] - 2026-10-31

### Fixed
- *Clear* of an IR reverb left the convolution running (the caption said
  "IR: none", the room stayed): the cleared route is rebuilt without it.
- *Load IR* starts in the folder of the IR chosen last and *Load folder...*
  where a sample folder or archive was chosen last (both began in the
  configurations' folder); the configuration dialogs keep starting there.
- *Load folder...* with the folder of ONE stop (its WAV files named by key,
  no stop folders below) loaded nothing; it is now a tree of that one stop,
  named after the folder.
- Linux arm64 build (GCC 11): a nested lambda capture in the Stop List's
  apply was taken for const.

## [0.9.0] - 2026-10-31

### Changed
- The program is **LibreOrgan Sampler** (the files, folders and the repository:
  LibreOrgan). Everything carries the new name: the executables and release
  archives (`LibreOrgan-windows.zip`, `LibreOrgan-macos.zip`,
  `LibreOrgan-macos-10.11-intel.zip`, `LibreOrgan-linux-x86_64.tar.gz`), the
  settings folder (`LibreOrgan` in the application-data folder), the
  configurations folder (`Documents\LibreOrgan\LibreOrgans`, its `Publish`
  subfolder for exports), the recordings folder (`Documents\LibreOrgan\
  LibreRecordings`), the Linux menu entry and launcher (`libreorgan.desktop`,
  `libreorgan-start`), the macOS bundle (`org.libreorgan.sampler`), the
  repository `github.com/zurek-jiri/LibreOrgan` with the published organs in
  `libreorgans/`, and the website. Nothing is migrated: an earlier settings
  folder or configurations folder of the old name is simply not read.

### Added
- A Linux arm64 build for the Raspberry Pi 4/5 with a 64-bit OS
  (`LibreOrgan-linux-arm64.tar.gz`, Raspberry Pi OS Bookworm or newer) - a test
  build, not yet tried on real hardware by the project.

## [0.8.254] - 2026-10-30

### Changed
- Crescendo: an empty step is the grey of an empty combination piston under
  the mouse, a touch lighter (the 0.8.250 shade was far too light).

## [0.8.253] - 2026-10-30

### Changed
- Every text about a Hauptwerk organ definition (manual, README, website,
  import report) now states what the program does: it does not load the
  definition - the organ is built from the sample folders; the definition is
  read only for where the sample folders are and how the stops are arranged in
  the divisions. The microphone perspectives and the relative volumes of
  stops, divisions and pipes are LibreOrgan Sampler's own deduction (a definition
  holds neither), and everything else comes from the folders.

## [0.8.251] - 2026-10-30

### Fixed
- Windows: the released LibreOrgan.exe needed the Visual C++ 2015-2022
  redistributable (MSVCP140.dll, VCRUNTIME140.dll) - on a clean Windows it did
  not start. The C and C++ runtime is now linked into the executable; the
  program depends on nothing outside a plain Windows, macOS or Linux.

## [0.8.250] - 2026-10-30

### Fixed
- Opening the Divisions dialog while a route's sound card was switched off
  erased that route's output channels (the empty device had "no channels",
  so every stored channel was dropped as beyond it); the channels had to be
  ticked again once the card was back. The stored channels are kept and
  shown greyed until the device opens.
- The watch for a missing audio device paused while the Divisions dialog was
  open - exactly when the user looks whether the card came back. It runs
  while the dialog is open, probes at once when the dialog opens, and
  reopens every route of the device in one pass (one route per 2 s before:
  43 s for 15 routes).

### Changed
- The audio tab names a device that is set but not open: "NOT AVAILABLE now
  (switched off, unplugged or taken by another program)", tried every 2 s.
- Crescendo steps: an empty step is a shade lighter than the button grey
  (more contrast to the taught ones); a taught step or a stored combination
  with nothing switched on is painted as empty (it still cancels when pressed).
- "Nested folder trees" after a load goes to the Messages tab, not a box.

## [0.8.249] - 2026-10-30

### Fixed
- Linux: the menu entry died when the executable was moved ("Could not find
  the program"). The entry now runs a launcher script that starts the
  executable noted at the last start, else the newest LibreOrgan Sampler found in
  Downloads, Desktop, Applications, bin or .local/bin, else shows a message;
  every start notes its executable and repairs an outdated entry or script.

## [0.8.248] - 2026-10-30

### Fixed
- A first start (no settings yet) opened the window on the screen the
  system calls primary, which on a Linux desktop may be the second monitor
  (the window seemed not to come up), and sized the interface for it. The
  window now opens on the screen under the mouse, else the largest one.

## [0.8.247] - 2026-10-30

### Changed
- Combination pistons and crescendo steps in greys only: a filled piston or
  taught step is the button grey darkened by 40 %, a piston holding the same
  registration as the selected one by 25 %, the selected one orange.

## [0.8.246] - 2026-10-30

### Changed
- Combination pistons: a piston holding the same registration as the
  selected one has more of the orange (22 %) for more contrast to a filled
  one (12 %).

## [0.8.245] - 2026-10-30

### Changed
- The audio tabs of an open Divisions dialog take the perspectives' new order
  at once when a column is dragged in the Stop List or the Perspective
  prefixes are edited (the voicing rows' boxes too).
- Combination pistons and crescendo steps: the filled colour a touch
  stronger (12 % of the orange in the grey; the same registration 18 %).

## [0.8.244] - 2026-10-30

### Fixed
- The Swell, Tremulant and Wind settings dialogs: every slider has its
  tooltip, and F1 over it opens its option's chapter.
- The manual opened by the "?" of a dialog comes up in front of that dialog.

### Changed
- Divisions dialog: the channels button reads "Set these channels for all
  divisions (this perspective)".

## [0.8.243] - 2026-10-30

### Changed
- Combination pistons and crescendo steps share one grey (the steps had a
  darker one); a filled piston or taught step is that grey with a touch of
  the orange, a piston holding the same registration as the selected one a
  shade more of it, the selected one orange.
- Stop List: an empty stop folder keeps its name when stops are indented
  under it (it was renamed after them; the grid never did that).

## [0.8.242] - 2026-10-30

### Fixed
- A start without a configuration showed the last organ's pistons and
  crescendo steps as filled over an empty instrument; they start empty and
  come back with the configuration that holds them.

## [0.8.241] - 2026-10-30

### Fixed
- Loading a configuration without a crescendo or without combinations left
  the previous organ's crescendo steps and pistons in place; they are emptied
  now.

## [0.8.240] - 2026-10-30

### Fixed
- Combination pistons: a filled piston wears the colour of a stored crescendo
  step (0.8.228 made it a darker grey), the pistons holding the same
  registration as the selected one are a lighter shade of it (they were
  nearly black), the selected one is orange.

## [0.8.239] - 2026-10-30

### Changed
- The Couplers dialog, the IR reverb settings and the Swell / Tremulant /
  Wind settings dialogs are modeless like the patterns dialogs: their settings
  act at once, so nothing waits for them; the console, the Stop List and the
  manual stay usable while they are open.

## [0.8.238] - 2026-10-30

### Changed
- The Stop List opens with the rows in the order of the grid (row by row,
  left to right; a stop folder as a block) - an Apply no longer overwrites
  what was arranged on the console.
- The patterns dialogs (Perspective, Ignored, One-shot) are modeless: the
  Stop List and the manual stay usable while one is open.
- A transmission indented under a stop folder on the grid opens the folder's
  voicing, so the result is seen.

### Fixed
- An empty stop folder was named after a transmission's caption when only
  transmissions stood under it; a folder's automatic name comes from stop
  rows alone.

## [0.8.237] - 2026-10-30

### Fixed
- A stop folder dragged into another division arrived empty when what it held
  was a transmission: a transmission indented under a folder is no row of the
  table, it lives in its source stop with the folder's division and name, and
  it stayed behind - and a new folder of the same name in the old division
  took it over. The transmissions indented under a folder now move with it.

## [0.8.236] - 2026-10-30

### Added
- Every control has a tooltip: the top bar, the combination row, the global
  sliders, the stop buttons, the voicing row's transposition, attack gain and
  random pitch error, the division header's Settings, the Divisions dialog's
  MIDI device, transposition, output channels, division volume, velocity,
  random tuning, pipe coupling, swell attenuation and wind settling, the
  crescendo dialog, the temperament dialog, the report dialog, the manual
  window.
- Arrange mode from the right-click menu of the empty workspace ("Enter
  arrange mode" / "Leave arrange mode"), beside the two-second press.

### Fixed
- A tooltip stayed up for as long as the mouse rested on the control: it is
  taken down after seven seconds and comes back only when the mouse has left
  the control and returns to it.
- The loading window's three lines were laid out anew when the reading speed
  first appeared (the window grew with the longer text, the lines had wrapped
  before): the third line is as long from the start.

## [0.8.235] - 2026-10-30

### Fixed
- "For details press F1." appeared on its own over every part of the window,
  at once and all the time, and pushed the real tooltips away (0.8.233 made
  the line up for controls without a tooltip). It is the last line of a
  tooltip that exists, nothing else.

## [0.8.234] - 2026-10-30

### Fixed
- The "?" of a modal dialog (the patterns dialogs, the load box) opened the
  manual behind the dialog and dead to clicks: the manual window joins the
  modal stack while a modal dialog is up; on Linux a manual window already
  open is mapped anew so that Wayland brings it to the top.
- Stop List: a perspective column being dragged is seen - the column as it
  stands follows the mouse half transparent, an orange line marks where it
  lands.

## [0.8.233] - 2026-10-30

### Added
- Every tooltip ends with "For details press F1.".

### Changed
- F1 and the menus point at the element itself: the Tremulant button at "The
  tremulant", the swell bar at "The swell", the wind settings at "The wind
  model" (the manual's 5.2 split into those three, each naming its settings
  with links), a coupler button at "Couplers" (it opened the division
  header's chapter), every top-bar button at its own chapter (Record at
  "Recording", Stop List at "The Stop List", the patterns at their lists,
  Load/Save Configuration at "Saving and loading" ...).
- Manual: the pattern stars are shown ("\*x", "x\*", "\*_tr" - Markdown ate
  them on GitHub and in the program; the manual window reads the escapes);
  the compass defaults (pedal 36 to 67, manuals 36 to 96); the loading window
  described where the loading is (1.6), linked from Step 4, 2.4 and Apply and
  reload; the remove-link sentence dropped; "None of this loads anything
  again" dropped.

## [0.8.232] - 2026-10-30

### Added
- F1 over any control of any window opens the manual at that control's
  chapter (the stop buttons, every slider and box of a voicing row, the
  division header, the top bar, the combination row, the crescendo, the
  global sliders, every row of the Configuration Editor, the Stop List's
  parts, the audio tabs, and every dialog by its title). Every right-click
  menu ends with "Manual: <chapter>".
- The manual on GitHub has live links: the chapter references and the
  contents are Markdown links; the program's manual window reads them as its
  own links.

### Fixed
- Manual: the Divisions box is in the upper left corner (not the right);
  the temperament dialog's button is "Set diapason a1 = 440 Hz (all stops)";
  the Divisions dialog's names of the velocity, random tuning and pipe
  coupling switches are given beside the Editor's; the macOS paragraph
  claims no more than the test machine.

## [0.8.231] - 2026-10-30

### Changed
- The perspectives stand in the order of the "Perspective prefixes" lines
  everywhere ("default" first; names without a line after them) - the Stop
  List columns, the boxes of a voicing row, the audio tabs of the Divisions
  dialog, the routes - instead of the alphabet, which put Diffuse before
  Direct. A column header of the Stop List dragged left or right changes
  that order; the lines follow, saved with the configuration.

### Fixed
- The Stop List showed an orange "Apply and reload" right after a load, and
  the Apply reloaded every division, when the perspectives of the file's
  tables stood in another order than the dialog's sorted union (an organ
  that gained a perspective by a merge): the dialog took its "original" of
  the table before it sorted the lists. The order is no change of the table
  any more.

## [0.8.230] - 2026-10-30

### Fixed
- A stop dragged into a division that already holds a stop of its name takes
  the name "... (2)" there, as before, but its grid cell, the cells of its
  transmissions and its saved voicing now follow the new name; before, the
  cell was written under the old name and displaced the target division's own
  stop, and the transmissions' cells were lost. The same when a stop is
  indented under a folder of another division.
- A MIDI control learned on a stop is stored with the stop's division
  ("stop:<division>:<name>"), so two stops of one name in two divisions no
  longer share a binding; bindings of older files ("stop:<name>") keep
  working and are cleared through the stop's menu as well.
- Merge: a stop added under a taken name gets " (2)" on the name alone when
  only the name collides; its alias keeps its text unless the alias collides
  too (two stop folders "Stop folder" with the aliases "Carillon" and
  "Glocken" keep both aliases).

## [0.8.229] - 2026-10-30

### Changed
- A configuration whose Stop List rows an older Hauptwerk import named with
  the perspective prefix ("Re_Principal32", "05-rea_Pos_Mixtur3") is renamed
  without it when it loads ("Principal32", "Pos_Mixtur3"; a division mark
  such as "Ped_" stays), every reference along: the voicing, the grid cells,
  the pool, combinations, the registration, the crescendo steps and the MIDI
  bindings. A note in Messages lists the rows; Save Configuration keeps the
  new names. A name typed by hand, and a row that would collide with another,
  are left as they are.

### Fixed
- Stop List: a stop folder made on the grid ("Stop folder") with stops
  indented under it showed "(apply first)" in its Transmissions cell and an
  orange Apply right after a load, although nothing had been changed - the
  dialog renamed the row after its children while the loaded organ kept the
  name, and an Apply reloaded the division and lost the folder's alias. A
  stop folder the engine holds keeps its name now.

## [0.8.228] - 2026-10-30

### Added
- The user manual rewritten from the user's point of view: short chapters in
  the order the program is used, one chapter per option of the Configuration
  Editor (the "?" lands on it with the heading at the top), the technical
  details in a part of their own, linked from the chapters.
- The manual window: text can be selected with the mouse and copied (Ctrl+C,
  Ctrl+A, the right-click menu).
- Messages: what the program has to say after an action (folders found,
  what a merge did, what a load left out) goes to a strip in the lower left
  corner of the main window and to the "Messages" entry of the About window
  instead of a message box; questions, warnings and the polyphony report stay
  boxes.
- Stop List: a perspective is renamed by a double-click on its column header
  (the patterns line, the routes and the voicing follow); a perspective added
  with "Add perspective..." gets its line in "Perspective prefixes" at once.
- Stop List: a change of the "Ignored folders" patterns with an organ loaded
  takes the matching folders out of their rows at the next Apply and reload.
- Console: "Recordings folder" (the Record button's files; "LibreRecordings"
  beside the configurations folder by default).
- Global sound: "Release played from" can be shown on the main panel like the
  other sliders.
- Divisions dialog: "Set for all divisions (this perspective)" above the
  channel list copies the ticked output channels to the same perspective of
  every division.
- Configuration Editor: the Filled pipes settings in a subsection of their own
  (sliders together, switches together; collapsed by default), the top-bar
  switches in a "Top bar" subsection of Console, the paths of the cache,
  configurations, recordings and locations rows after their buttons.
- The patterns dialogs have a "?" to the manual.

### Changed
- Hauptwerk import: the rows are named after the stop folders without the
  definition's perspective prefix ("Re_Principal32" -> "Principal32"; a
  division mark such as "Ped_" stays); the Hauptwerk stop name is the alias.
- The crescendo has 40 steps by default (was 30).
- Combination pistons: a piston holding a registration is a shade darker than
  an empty one, the pistons holding the same registration as the selected one
  darker still (never black).
- The output discontinuity detector looks at the route's own output channels
  only (it scanned every channel of the device before: 7 % of DSP at idle on
  15 routes of 18 channels).
- "Measurement limit" is called "Measurement limit of DSP power".
- Linux: the Configuration Editor's switch "Audio devices: list also the ALSA
  devices that cannot be opened" is gone (the Divisions dialog's "List
  unusable devices" is the same setting).

## [0.8.227] - 2026-10-29

### Added
- Global sound: "Release played from" (0 to 300 ms, default 0) - every
  release sample is played from that far into its file, for sets whose
  releases begin too aggressively; a release shorter than the setting is not
  played at all. Saved with the organ.
- Configuration Editor: the output discontinuity detector can be switched
  off ("Output discontinuity detector", this computer's setting, on by default).

### Changed
- The sustain fade-out and the release fade-in grow by 1.25 per octave below
  the sounding c1 (was 1.5): with the 110 ms default the C of an 8' rank gets
  172 ms, a 16' C 215 ms, a 32' C 269 ms (was 248 / 371 / 557).

## [0.8.226] - 2026-10-29

### Fixed
- Clicks at the block edges with the load figures fine (a route's voices
  missing for one block): the render pool's lane counters were reset at every
  job, which could erase a lane that joined late; the poster then merged one
  lane early and that lane's buffer was lost. The counters now count on and
  only their equality matters; a lane that finds no scratch buffer takes no
  voices (it rendered them into nothing before).
- The program ended when an audio interface with a MIDI port was switched off
  while playing: opening a vanishing MIDI port fails inside JUCE's Windows MIDI
  code and that failure terminates the process. Every MIDI port is now tried
  with the system first and skipped while it will not open.

### Added
- Output discontinuity detector: the program counts jumps between two blocks
  of its own output (after the rendering, at the end of every route, and on
  the way to the driver), shows "!N" in orange in the DSP cell for ten seconds
  and writes "Output discontinuities: ..." with the route and the stage into
  the activity log - a click is counted whether or not the load figure moves.

### Changed
- Recordings start in the folder LibreRecordings beside the configurations
  folder (created on demand).
- Wind model: the oscillation frequency goes down to 2 Hz (was 4).
- Release sample volume: up to +10 dB (was +6).

## [0.8.225] - 2026-10-29

### Fixed
- A 32' stop (Billerbeck "P. Grosse flute 32", "P. Bourdon 32") was captioned
  16': the first sounding harmonic is measured on the lowest pipes, and a
  recording loses the fundamental of a 16 Hz pipe (50 dB under the second
  harmonic, whatever the FFT size). Below 45 Hz the pipes +6, +7, +9, +10 and
  +12 semitones up in the same segment are asked whether they have a clear
  fundamental; two of them suffice and the stop keeps the fundamental's
  footage. A mixture never shows a fundamental there, so its first sounding
  harmonic and its hidden breaks stay as they were.

## [0.8.224] - 2026-10-29

### Changed
- Unload folder (Stop List): the rows that had folders of the unloaded tree
  only are removed with their buttons, and a stop folder whose indented rows
  all went that way too - the one case a row leaves the table by itself. Rows
  with a folder of another tree and every other empty row stay as before.
- Linux: a sample location or tree under `/run/media/<you>/<label>` (or
  `/media/<label>`) whose disk is not mounted at a load - the desktop mounts
  such disks only when the file manager opens them - is mounted by the
  program through udisks (`udisksctl mount`, found by the label, no root; an
  internal disk may bring up the desktop's password dialog once) before the
  trees are looked up; the log says "Disk ... mounted" or why not, and the
  "Sample folder not found" notice names a remembered location that is not
  there. The manual says how to mount the disk permanently instead.

## [0.8.223] - 2026-10-28

### Fixed
- Merging a second configuration file froze the program for good when the
  added organ had two stops of one caption (Bergen: "1. Principal" 16' and
  8'): the "(2)" rule of 0.8.220 left a caption that already ended with ")"
  as it was and looped on the collision for ever. The caption is re-suffixed
  from the original at every step and the loop has a ceiling.
- Merging a configuration file kept in the configurations folder found none
  of its folder trees ("0 new tree(s), 0 stop(s) added"): the merge looked
  beside the added file only. It now finds them as Load Configuration does -
  the loaded organ's library root, the remembered sample locations and their
  neighbourhood, the drives.
- The join of a further perspective (0.8.221) needed the perspective prefixes
  in the file's patterns; an organ imported before 0.8.220 had none and the
  Distant set of Bergen op Zoom doubled every stop again. Now the prefixes
  are read off the Stop List tables themselves (the head every folder of a
  perspective's column carries), learned into the patterns at every load,
  import, merge and Stop List apply, and saved with the organ - an older
  file repairs itself at its first load.

### Changed
- Perspective learning in the automatic scan: a head that every stop folder
  of a tree carries and that names a perspective (direct, diffuse, rear, far,
  near, close, dry, wet, front, ab, ortf ...) is learned as one even when
  the tree holds no second perspective to compare with (a package of one
  perspective alone). A lone head without such a word ("HW_", "Ped_") is
  never taken - it would fuse the stops of two divisions.

## [0.8.222] - 2026-10-28

### Fixed
- The tuning gate of 0.8.221 compared the `smpl` chunks bit for bit: the
  Distant set of Bergen op Zoom has five files whose pitch fraction differs
  from the Surround set's by one or two units of 2^32 (0.00000005 cents - the
  last bit of a rewritten header, no tuning at all), so two of its stops
  were refused as another organ's. "The same" is now within 0.02 cent; a
  foreign pipe differs by cents. The rule that two thirds of the compared
  files must be the same stays (each perspective is tuned to 440 Hz on its
  own, so a retouched pipe or two in a later set does no harm).

## [0.8.221] - 2026-10-28

### Changed
- The join of a further perspective (0.8.220) is gated by the TUNING: two
  folders are the same pipes only when the `smpl` chunks (unity note and
  pitch fraction, bit for bit) of their same-named files agree on a clear
  majority - the law of every multi-microphone recording (a producer's
  retouch of a pipe or two in the later set is allowed; a foreign pipe never
  matches bit for bit); a refused folder becomes a stop of its own. Files
  without a usable `smpl` chunk are compared
  by their measured pitch within two cents. Decided folder by folder, so a
  second perspective need not carry every stop (the "four in five" rule of
  0.8.220 is gone); the folder name less the prefix must be the whole name
  of the row's folder less its known prefix. Another organ with the same
  folder names, even at the same a1, is never fused any more. Load folder
  reads the headers on a thread ("Comparing the tuning of the new folders
  with the loaded stops"); the merge does it in place.

## [0.8.220] - 2026-10-28

### Added
- A further perspective set of the same organ merged into the loaded one
  (Bergen op Zoom "Wet - Distant" into "Surround") no longer doubles every
  stop: an added stop with a single folder that shares no folder with the
  loaded rows is matched to the row of its stop - the folder names less one
  new prefix all the added folders share (`06-far__`) against the rows'
  folder names less theirs (`HW_Octava2`), and for a definition the
  Hauptwerk stop names must agree too - and its folder joins that row as the
  new perspective; the prefix is learned into the perspective patterns and
  the summary says "N stop(s) gained the perspective Distant". Stops of
  another organ (other names, no single new prefix) are added as rows as
  before, never fused with yours.
- Load folder... of a tree into a division with rows does the same: the
  folders of a new perspective join their rows instead of becoming new rows.
- Two stops with the same caption (alias) in one division: the added one gets
  "(2)" as a stop of the same name did.

### Changed
- No question after the archive search any more (the box could not be
  answered): the archives beside the chosen one that hold the missing
  folders are taken and the divisions loaded again, and a notice names them;
  an archive without a definition whose neighbours hold one is loaded from
  the definition with all of them at once, a notice lists the archives.
- Hauptwerk import: a definition whose ranks lie flat in `pipes/` under a
  perspective prefix (`pipes/03-ortf_HW_Octava2`) writes the prefixes into
  the perspective patterns too, so a tree of a further perspective is
  recognised by the loader.
- Hauptwerk import into a stop that already has folders of another
  perspective (a merge): the route volume of the new perspective is set, the
  stop's own voicing is left as it was.

## [0.8.219] - 2026-10-27

### Added
- Load Configuration of an archive that holds no definition no longer ends
  with "load its folders in the Stop List": the archives beside it with a
  name like it are read, and when one of them holds the organ definition the
  whole set is offered - every archive that looks like the same organ listed
  - with "Load from the definition" / "Not now"; yes loads the organ from
  the definition with all of them (several definitions: the choice box, as
  with several archives chosen at once).
- The "Remove my configuration" form shows the published organs as a list to
  tick (several at once), written by the robot with INDEX.md; a field to type
  a part of the name stays beside it. The robot removes every ticked organ in
  one go and answers what it removed and what not.

## [0.8.218] - 2026-10-27

### Added
- A set sold as several separate archives (Dom Bedos: bedos1 ... bedos4
  and the definition in its own archive): after a load that left folders
  missing, the program looks beside the chosen archive and the configuration
  for other archives with a name like the organ's, reads the contents of
  those few, and offers the ones that hold the missing folders in one box -
  "Read them too?" - which joins them to the remembered archives and loads
  the divisions again. The same look is in the "Sample folder not found"
  menu. Nothing is taken without the answer; archives of other organs are
  never opened.

### Changed
- The default of "Full kernel from (sounding pitch)" follows the processor:
  3000 Hz with AVX2 as before, 20000 Hz (off) on a CPU without it (Core 2 Duo
  and such), where the sinc kernel doubles the cost of every high voice -
  3 900 voices against 780 on the same Mac. A value set by hand stays.

## [0.8.217] - 2026-10-27

### Fixed
- Message boxes over each other: every plain notice of the program (the
  "Multi-part archive" note, "Nested folder trees", "Audio devices not
  available", a merge's summary ...) now waits in one queue and is shown only
  when no other box is up - never over the load box, the loading window or a
  question, so the box in front is always the one to answer.
- The Dom Bedos set (RAR archives made by WinRAR in 2011) could not be read:
  its organ definition is a PPMd block (what RAR makes of text) and its WAVs
  carry the RAR filters of that WinRAR, and the archive library libarchive
  fails on both ("File CRC error", "Internal error extracting RAR file").
  Such files are now read through a second reader, unarr (LGPL-3.0, C, the
  same on Windows, macOS and Linux; Masterpiece reads them with it too):
  libarchive stays first, and after its first failure the archive is read
  with unarr from then on; a file split over several volumes is handed to
  unarr as one.
- After a polyphony measurement the level stays at -52 dB for five seconds
  after the run ends and the report appears, then glides up as before.

### Changed
- The manual names no program versions any more (every version carries its
  own manual); section 1.5 says concisely where the settings, the
  configurations, the sample folders and the archives are expected and how
  the program learns the places (`Locations.txt`), with the default paths of
  Windows, macOS and Linux.
- `libreorgans/INDEX.md` has a *remove* link on every line: it opens the
  "Remove my configuration" form with the organ filled in - submit it and the
  robot takes the organ off the list.

## [0.8.216] - 2026-10-27

### Fixed
- A save with one package of the organ missing recomputed the library root
  from the trees at hand ("pipe", trees "PE", "UW") and froze the missing
  package's trees as absolute paths into the configurations folder: the
  missing package was never found again, even when put in place, and the
  Stop List's tooltip showed that absurd path. The root this computer holds
  is now taken from the relative paths the configuration already knows (a
  loaded tree minus its relative path), the root's name in the file never
  changes, and a missing tree keeps its relative path.
- Locations.txt remembers the library ROOT of this computer ("D:\rr" standing
  for OrganInstallationPackages), never one package of it, so the next
  configuration of the same library finds its folders there; the tooltip of
  a missing folder names it from its tree on.

## [0.8.215] - 2026-10-27

### Fixed
- A configuration whose samples lie in the normal Hauptwerk place
  (`D:\Hauptwerk\HauptwerkSampleSetsAndComponents\OrganInstallationPackages\...`)
  found nothing on a clean computer: the drive roots were probed for the
  library root's name, but not the folders one level down. Now every
  first-level folder of each fixed drive and the Hauptwerk layout
  (`<folder>\HauptwerkSampleSetsAndComponents\<root>`) are tried as well -
  still one directory test per candidate, never a scan.

### Changed
- Sustain fade-out on key release and Release sample fade-in default to
  110 ms (70 before); a configuration that carries its own values keeps
  them. The manual spells the pitch scaling out in milliseconds.

## [0.8.214] - 2026-10-27

### Fixed
- A configuration downloaded onto the disk that holds its samples found none
  of them on a clean computer when a copy of it already lay in the
  configurations folder: only the copy's folder was searched. The folder of
  the file you chose is searched too, and as a last resort the library root
  is looked for by its name at the top of every fixed drive.
- A configuration none of whose folder trees were on the computer lost its
  grid layout, transmissions, extensions and voicing as soon as the first
  tree was replaced: the voicing state had never been read, and the reload
  began by saving the empty state over it. The state is read even with no
  tree loaded, and a reload never saves over a state the program has not read.
- A missing folder tree took the place of another package's tree with the
  same last folder name ("003135/pipe/PE" for the missing "003136/pipe/PE"):
  the "not found" notice vanished, the Stop List showed folders that do not
  exist, and the tree loaded twice doubled every stop's ranks. A tree is
  taken over only by one with the same path below the library root; the pool
  never holds one folder twice; a missing tree stays missing.
- The crescendo and the combinations switched nothing for a stop loaded
  without the perspective its saved entry named (a missing package): stops
  are matched by name and division.

### Changed
- Where samples live is one readable text file, Locations.txt beside the
  settings: the sample folders and the RAR archives you chose, one path per
  line, editable. Nothing is written beside a configuration any more
  (ArchiveFolders.txt there is read once and taken over); the Configuration
  Editor's "Sample and IR locations" shows both and opens the file.
- Stop List: a folder cell whose folder is not on this computer is orange
  with a "NOT FOUND" tooltip (the tooltip of a folder that is here is white),
  the line below the table counts the missing trees, "Load folder..." offers
  to replace each missing tree with a folder of this computer and "Unload
  folder..." marks them so they can be dropped; the "Replace ... with another
  folder" lines of "Unload folder..." and the "Sample folders found" box are
  gone. A stop folder of a division whose first tree is missing is built
  with the first tree that is here (Stralsund's Cornet [III] and Vox Humana
  Cornet [V] were left out with the Rear package missing).

## [0.8.213] - 2026-10-26

### Fixed
- The one-shot, ignored and perspective patterns the user added were lost
  when an organ was reloaded or another one loaded: the loaded file's lists
  replaced them. The three lists now belong to this computer as well -
  `Patterns.json` beside the settings keeps every pattern ever added here,
  each loaded organ merges its own lists with it, and the lists in force are
  written back at every load and unload. An edit in the Patterns dialogs or
  the Configuration Editor sets the file as the list stands (a removed
  pattern is removed there too); the manual says so (8.5).
- The manual opened seconds after the first "?" of a session: its text was
  built into a text editor that laid the whole text out again at every
  paragraph. The manual is now its own text component, laid out block by
  block and prepared a few seconds after the program's start, so it opens at
  once; the orange progress strip of the filled-pipes build no longer stays
  on the last stops built.

### Added
- The manual's text can be made larger or smaller: "A-" / "A+" beside the
  Find box, or Ctrl + the mouse wheel over the text; the size is remembered
  on this computer.
- The guided tour has a step on Load Configuration (the right click merges
  another configuration into the loaded organ), and its stop-folder step
  points at the Cornet [III] of the second manual.
- The manual says that percussion and bell-like stops (Chimes, Glockenspiel,
  Celesta, Harp) sound wrong once retuned or filled by transposition, and
  what to do about it (7.1).

### Changed
- The glow of a pressed button / a dragged stop is off by default
  (Configuration Editor "Glow ...").
- A portable export's zip holds the README as well: the GitHub form takes
  the one zip (the README beside it stays for reading); the robot takes the
  README out of the zip and publishes README.md + the zip with the
  configuration alone, as before. Older exports (zip + README attached) are
  still accepted.

## [0.8.212] - 2026-10-26

### Fixed
- The manual opened several seconds after a "?" or a tour link: its whole text
  was built anew for every chapter (thousands of coloured inserts), twice at
  the first opening. The text is built once, the chapter's heading is
  highlighted instead of repainted, and the manual window is kept - a second
  "?" shows it at once.
- Guided tour, division header step: tells of the right click on the Tremulant
  and on the swell bar for their settings.
## [0.8.211] - 2026-10-26

### Changed
- A stop indented under another on the grid: the master's voicing opens at
  once and the new child stands under it (it vanished under a folded master
  before, and only the "[II]" in the caption told).
## [0.8.210] - 2026-10-26

### Fixed
- Guided tour: the caption box stands above the element when there is room, so
  an opened voicing row or the ranks of a stop folder below it stay in view; the
  stop-folder step tells how a folder is made on the grid.
- Making a stop folder on the grid: the orange bar under the stop rested on
  appears after half a second (was 0.8 s) and a pull of 8 px arms it; a drop
  over a stop's button without the gesture is explained in the activity log.
  Dev hook ORGAN_TEST_INDENT; every refused indent is logged with its reason.
## [0.8.209] - 2026-10-26

### Changed
- The instruction video begins with the loading of the organ (Load
  Configuration, the load box, the loading window), shows the two-second press
  that enters arrange mode, the narration sits 6 dB lower under the organ and
  is never cut at the end; the transmission is described as a right-button or
  Shift drag, as the manual has it.
## [0.8.208] - 2026-10-26

### Fixed
- A recording (the Record button, the instruction video) came out shorter than
  the time it covered: while the audio device restarted (a division reloaded,
  a route or device changed) nothing was written and the sound after the pause
  followed the sound before it at once - the video's organ ran seconds ahead
  of its picture. The file now keeps wall time: such a pause is silence in it.
- The instruction video re-made with the recording in step with the picture,
  the Alias box glowing when the alias is typed.
## [0.8.207] - 2026-10-26

### Fixed
- A configuration loaded straight from a RAR archive (the Rural Organ demo
  downloaded into Downloads, loaded "from its own folder") found none of its
  sample folders: the archive just chosen was remembered beside the
  configuration open at the time only, and the load of the configuration
  inside the archive rebuilt the list of serving archives without it. The
  chosen archive is now remembered in the program's own list as well, so it
  serves this configuration and every later one.
- The impulse responses of such a configuration are read from the archive
  too (they showed "FILE NOT FOUND").

## [0.8.206] - 2026-10-26

### Added
- A guided tour of a teaching organ (the Rural Organ demo, or any configuration
  with "guidedTour": true): ten steps with an arrow to the element and a link
  to the manual chapter - a stop and its corner button, the voicing row, a stop
  folder, a transmission, arranging, the division header, the couplers, the
  Stop List, the temperaments, saving. It starts by itself after the load; a
  "Guided tour" button in the top bar brings it back; "Don't show this tour
  again for this organ" keeps it away.
- The instruction video is made by the program itself (ORGAN_VIDEO_SCRIPT,
  Tools/video_stralsund.txt + Tools/make_video.ps1): a drawn cursor goes to
  every element and presses it - a missing sample folder found through the
  notice, its menu and a folder chooser, stops drawn and played, the voicing
  row with alias, the stop volume and one pipe's slider dragged while they
  sound, ranks dragged into a stop folder, a transmission dragged into the
  pedal and transposed an octave, couplers ticked in the Couplers dialog, a
  combination, the swell shutters, the tremulant, the general crescendo, the
  temperaments chosen in their window under a held chord, the Stop List; the
  frames are the program's own windows with captions, the sound is the
  engine's own recording with a spoken narration; ffmpeg joins them. The
  website shows the video as a tab beside the screenshots.
- Glow on the console: a button pressed with the left mouse button and a stop
  being dragged glow for a moment, as in the video. Configuration Editor:
  "Glow: a pressed button and a dragged stop glow for a moment" (on; off
  brings the console as it was).

### Fixed
- The orange progress strip of the last stop whose filled pipes were built
  stayed half-way on its button until a mouse-over repainted it.
- Loading another organ: the picture of the old stops kept over the workspace
  is composed per division under the new organ's coupler rows (the new
  couplers and the old stops showed through each other).
- A configuration whose library root is named otherwise than the folder on
  this computer (an old "haupwerk" root): its trees are found one level
  around every sample location by their path alone.

## [0.8.205] - 2026-10-26
### Added
- The loading window has a third line, "Reading from the disk at N MB/s",
  refreshed every 5 seconds from the bytes of sample files read (the user's
  wish: to see that the disk is the limit). Always three lines: nothing jumps.

## [0.8.204] - 2026-10-26

### Fixed
- The "Sample folders found" box (0.8.202) came up together with the loading
  window and the two flickered over each other (#105): it comes once the
  reload is over.
- Loading another organ with a different number of divisions: the picture of
  the old stops kept over the workspace while the new organ loads showed the
  old division columns through the new ones (#105: a 3-division Adlington
  over a 5-division Ashton). The old stops are laid out in the new organ's
  division columns before the picture is taken.

## [0.8.203] - 2026-10-26

### Fixed
- The folder found for a missing tree (0.8.202) and the place remembered:
  a pool path saved on Windows and read on Linux or macOS ("F:\Samples\...")
  is one component there, so the other missing trees of the same place were
  not found beside it and the tree itself was noted as the sample location
  instead of the folder above the library. Both are counted in parts of the
  path now; the location is the folder above the library root (the common
  folder of the missing trees' parents), as the portable save notes it.

## [0.8.202] - 2026-10-26

### Added
- "Sample folder not found": the folder you choose may be ANY folder of the
  set - the tree itself, a folder above it (the numbered package, the whole
  library) or a neighbouring tree. The program finds the tree from there
  (the longest end of the missing path under or around the chosen folder),
  checks that it holds the stop folders the Stop List expects there (a
  folder with none of them is refused with a box instead of being loaded
  blindly, which gave the stops nothing and took the notice away), looks for
  every other missing tree of the organ around it and loads them all at
  once; the folder above the library is remembered as a sample location.
  The same for "Load folder..." with a folder of a missing tree's name and
  for the Stop List's "Replace ... with another folder".
- A load also looks one level around every remembered sample location (the
  folder above it, its subfolders) for the missing trees.
- Manual chapter "1.6 The usual ways to an organ": a bought RAR set, a
  configuration from GitHub, folders not found, an installed Hauptwerk
  organ, a set without a definition, moved samples, a second volume,
  sharing - linked from the chapters concerned; the website and the
  configurations README say the same.

## [0.8.201] - 2026-10-25

### Fixed
- The voicing row of a division with a small compass (a pedal) cut the
  Alias box and everything after it off: the division's expanded width is
  sized for the whole first line again (the transposition box, the one-shot
  and rank-count switches came after that sum was last changed), and the
  pitch text shrinks to what is left of the line, its tooltip keeping the
  whole text.
- An alias changed in the voicing row was lost by the next load of the saved
  configuration (Arnstadt): the file carried the new alias in the voicing
  state and the old one in the Stop List table, and the table wins at a load.
  Every save now brings the table's aliases up to date from the stops.

### Changed
- A configuration copied into the configurations folder by the load box
  drops the ".portable" of its name: "Arnstadt Surround.portable.json"
  becomes "Arnstadt Surround.json" - the configuration you edit on this
  computer, no export any more (a file of that name already there makes the
  box ask as before).
- The mark of a division or manual in a name the program makes starts with
  a capital too: "ped subbass 16" -> "Ped Subbass 16", "g.o." -> "G.O.", a
  roman numeral whole ("ii." -> "II.").

## [0.8.200] - 2026-10-25
### Changed
- The automatic capital in stop names and aliases comes after a manual's
  mark as well, not only after a division abbreviation: "HW Trombone 8",
  "RW Gedact 8", "G.O. Trompette 8", "Pos Flute 4", "RĂ©c. Hautbois 8" (a
  token of up to five capitals, a known word such as Pos/Rec/Ped/Man/Gt, or
  anything ending in "." or ":"). The kernel self-test checks the rule.

## [0.8.199] - 2026-10-25
### Fixed
- The Save Configuration chooser of a portable save starts in the Publish
  folder with the ".portable" name (it opened in the configurations folder).
- After a portable save the Publish folder opens in a NEW Explorer window
  with the zip selected (Windows); a plain open became a tab of an Explorer
  window already open, behind everything. The log says which windows the
  side-by-side placement found.

## [0.8.198] - 2026-10-25
### Fixed
- A Hauptwerk import keeps the Ignored patterns in force (the user's own
  patterns were reset to the defaults by every import); the defaults are
  added where they are missing.
- Tremmed sibling folders ending in "TRRP" / "trRP" (Altenbruch) are skipped
  by the folder scan like those ending in "tr" / "trem".

## [0.8.197] - 2026-10-25
### Changed
- The export of a portable configuration always goes into the one Publish
  folder of the configurations folder, wherever the file was asked for
  (0.8.194 made a Publish folder beside the chosen file). The log says when
  the Publish folder and the GitHub form were opened.

## [0.8.196] - 2026-10-25
### Changed
- Key velocity: a new setting "full strike from velocity" (default 80) -
  from there up a stroke is a full one, the fade-in and the treble cut ramp
  from velocity 1 to it (to 127 before). New defaults: fade-in 100 ms (was
  40), treble cut opens over 180 ms (was 80). The Key velocity rows of the
  Configuration Editor stand together; the velocity-layer switch follows them.
- The Hauptwerk import report names the tremulants found in the definition
  and the rate set on each division (or says none was found).

## [0.8.195] - 2026-10-25
### Changed
- Load Configuration opens a published .zip as downloaded from GitHub: the
  configuration inside is read as it is, nothing to unpack, and the load box
  copies it into the configurations folder.
- The publishing robot names the uploaded zip and README after the
  configuration inside the zip: GitHub turned an attachment's spaces into
  dots, and the README's download link found nothing (404 on every name
  with a space). The names stay as typed, spaces included.
- The activity log says when a quit was requested and what the unsaved
  changes prompt was answered (a save followed by the quit is no crash).

## [0.8.194] - 2026-10-25
### Changed
- A portable save is an export: <name>.portable.json, its zip and its README
  go into the Publish subfolder of the configurations folder; the ordinary
  configuration (MIDI, devices) is never overwritten by it and stays the
  open file. The window "Publish the configuration" follows, like the one
  after a problem report: "Publish on GitHub" opens the form with the title
  and the organ filled in and the Publish folder beside it.

## [0.8.193] - 2026-10-25
### Changed
- Never a duplicate in the configurations folder, never an unasked
  overwrite: the same file already there is loaded from there; a file of
  the same name with other content makes the load box ask - keep the one in
  the folder and load it, replace it with this file (the old one kept as
  .json.bak), or load this file from its own folder. A Hauptwerk import of
  an organ already in the folder asks the same way: replace it with the
  import, or keep the existing configuration and load it without importing
  (before, the import overwrote it unasked).

## [0.8.192] - 2026-10-25
### Changed
- The Hauptwerk import writes its report - the plan at once, the voicing
  result when it is applied - into ImportReports/<organ>-<date>.txt in the
  application-data folder; the dialog that came minutes after the organ
  played is gone.
- Velocity layers: an unticked "_128" plays again when no ticked layer has
  the note (the 0.8.187 silence left gaps); the switch "Velocity layers: an
  unticked _128 never plays" in the Configuration Editor gives the silence
  to those who want it.

## [0.8.191] - 2026-10-25
### Changed
- The load box offers to copy a configuration loaded from outside the
  configurations folder into it (the default); the copy becomes the open
  file, the original stays.
- Impulse responses are found like the sample folders: at their old path,
  through the library root found for the organ, and under every sample and
  IR location (the root by its name, the IR's path, the tail of its old
  path). The collection of every IR chosen joins the locations by itself;
  the absolute path of an IR stays in a portable configuration as a hint.
  An IR found nowhere says "FILE NOT FOUND - choose it" on its route.

## [0.8.190] - 2026-10-25
### Changed
- One configurations folder per computer (Configuration Editor >
  LibreOrgans folder; Documents/LibreOrgan/LibreOrgans by default):
  the Hauptwerk and RAR imports write there, Save Configuration and Load
  Configuration start there. The imports no longer make an
  OrganLibreOrgans folder beside every sample set.
- Sample locations (Configuration Editor): the folders above the sample
  libraries, filled by the program - at a portable save, at a load, with
  every chosen archive, with every folder given for a missing tree - and by
  hand. A tree a configuration names is looked for under each of them (by
  the library root's name and by its own path) before anybody is asked, so
  a configuration kept away from the samples finds them, and a sample set
  moved within a known location is found by its name.
- The README of a published configuration says to put the file into the
  configurations folder; its diagram shows the folders expected under a
  sample location. Manual: "Where configurations and samples live".

## [0.8.189] - 2026-10-25
### Changed
- The README of a portable configuration: the title is the organ as named at
  the save (a file without a name: its name less "portable"); the RAM is one
  bullet per figure, the figure first, every storage option spelt out with
  the packing - the least (estimated or measured), the measurement at the
  save, the full quality (roughly ten times the least). The robot accepts
  READMEs of this form only.

## [0.8.188] - 2026-10-25
### Changed
- Publishing a configuration: the organ's folder on GitHub is named after the
  organ as named at the save, whatever the file is called, so a new version
  sent with the same form replaces the published one by itself (an older
  folder holding the same organ goes with it); only its publisher or the
  maintainer can send one. The form "Remove my configuration" takes an organ
  off the list by any part of its name; the maintainer's "Remove a
  configuration" workflow takes any part of the name too and lists the
  candidates when several match. The robot checks what is sent: the zip
  must hold a real organ configuration of LibreOrgan Sampler saved portable with
  the organ loaded, and the README must be the one written for it.
- The README of a portable configuration saved at other than the least
  storage carries the measured RAM figure with the options it was loaded
  with beside the estimate of the least.
- Report a problem writes its folder into Reports in the application-data
  folder, not onto the Desktop; the folder is opened as before.

### Fixed
- A configuration without publishing details (organ, producer, link) no
  longer keeps those of the organ loaded before: the Rural Organ saved after
  Stralsund was named "Stralsund" in its README.

## [0.8.187] - 2026-10-25
### Fixed
- No sound after "measure the polyphony, switch the audio driver, measure
  again" (#90, #91, #92, Windows and Linux alike): a measurement started
  within the 1.5 s a device change keeps the audio muted remembered that mute
  and put it back at its end, for good - every callback returned silence and
  the voices froze. A device change's mute is not remembered any more.
- After a polyphony measurement the level comes back at once: 26 dB a second
  from -52 dB, full level two seconds after the report appears (there was a
  4 s hold and 4.5 dB a second, 16 s in all).
- The velocity layer "_128" (the plain files) plays only when it is ticked:
  unticked, its velocities play the highest ticked layer and the plain files
  never; nothing ticked, nothing plays.

### Changed
- A portable configuration is saved with every swell shutter fully open.
- Manual: loading takes markedly longer with packing on and with releases at
  half the rate.

## [0.8.186] - 2026-10-24
### Changed
- A published configuration's README and the list of configurations carry ONE
  RAM figure: the least the organ takes, with every saving option of the load
  box (measured when it was saved so, else estimated), and the note that the
  full quality takes roughly ten times as much. Two figures of the same 7 GB
  stood there before.
- A published configuration opens with everything off: the portable save for
  publishing switches every stop, transmission, coupler and tremulant of the
  registration off.

## [0.8.185] - 2026-10-24
### Fixed
- After a polyphony measurement every key of every division is released in
  the engine itself (#90): keys the strokes had down could stay held there -
  their pipes sounded on for minutes and a key struck on them again was
  silent, "the organ does not play" until a device switch. The log says how
  many voices still sound 20 s after a run.
- The loading window comes up at once on a Load Configuration: the previous
  organ is freed on the loader thread, one stop at a time, under the window's
  "Freeing the previous organ ..." (0.8.184 freed it on four threads at once,
  which held the heap lock against the window for 8 s - it looked frozen).
- The mouse and the window stay responsive while the filled pipes are built:
  the build leaves one physical core alone.
- The one-shot patterns of an older settings file ("Chiff" alone, the default
  before 0.8.135) take the current default: Chiff, Chimes, Tubular, Celesta,
  Harp, Glockenspiel.
- Report a problem: the browser is placed on the left half of the screen even
  when it starts slowly (two more tries, 9 and 15 s after the launch).

### Changed
- Manual, "Sample rate on loading": who hears the difference - 36 kHz past
  fifty, 32 kHz past sixty, nothing audible lost.
- Test hook ORGAN_TEST_NOTE="<manual>|<key>|<seconds>|<hold>": a key through
  the keyboard path, the polyphony logged (the silence after a measurement,
  #90, is reproduced with it).

## [0.8.184] - 2026-10-24
### Fixed
- Load Configuration starts at once: the previous organ's samples are freed on
  a thread of their own (23 GB of packed samples held the window dead for 11 s
  - it looked as if the load waited for the filled pipes), the loading window
  says "Freeing the previous organ ..." meanwhile, and the memory counts of the
  new load wait for that free. The freed memory is given back to the system,
  so the RAM figure of a load no longer carries the previous organ's residue
  (a series of loads in one process read 23 GB where a fresh start held 14).
- Loading no longer slows towards the end of a big organ: the packer reuses a
  buffer per loader thread and makes one allocation of the exact size per
  sample (two multi-megabyte allocations per sample before, whose page faults
  grew dearer as the process grew: 6 to 45 ns per frame over a 23 GB load).
- No build of the old organ's filled pipes is launched again between the
  unloads of a load (each was interrupted by the next unload, and a partial
  cache file written for a stop about to go).

### Added
- The activity log gets one line per load once the filled pipes' copies are
  built: "RAM held after the load (<storage choices>): N GB - the whole
  program with the filled pipes' copies, M pipe(s) of them from the cache;
  free / installed" - the figure of the RAM column, written down.

## [0.8.183] - 2026-10-24
A review of every change since 0.8.156 for regressions; what it found is fixed here.

### Fixed
- Save Configuration: ticking "Portable configuration" shows the four README
  lines in the box (0.8.181 added them, but the box never grew: they stayed
  clipped away).
- The "Rank count [N]" switch of a stop folder's voicing names the real count
  (0.8.180 computed it before the folder's children were known: "[II]" always).
- A transmission's Transposition box went blank after any state update (a load,
  a voicing applied) until its row was rebuilt (since 0.8.158).
- A one-shot stop (chimes, harp, celesta) struck twice on the same key was silent
  the second time until the stop was switched off (since 0.8.158).
- A faulty pipe (beyond the retune limit) played its own sample again after a
  reload that kept the division's samples, and the retune-limit slider no longer
  reached it (since 0.8.165).
- Returning a pooled stop to the grid, or adding a transmission to it, cut every
  held tone of the whole organ (since 0.8.160; only a stop that sounds is cut).
- Load Configuration: a cancelled load box or an invalid file no longer leaves
  the running organ without its own archive search (since 0.8.158).
- Load folder: the path field no longer comes prefilled with the configuration's
  folder ("Load" without browsing took it for a sample tree, since 0.8.157); the
  choosers still start there.

### Added
- Compress samples in RAM works with 32-bit float storage too (#87: it packed
  16-bit samples only): a float sample is packed as 24-bit integers and played
  from the packed form like the 16-bit ones - bit for bit when the files hold
  such integers (24-bit or 16-bit WAV), rounded to 24 bits for real floats
  (32-bit float WAV such as Stralsund's, a sample resampled on loading, a
  filled pipe's copy): half a 24-bit step at most, and the log says how many
  were rounded. The kernel test checks the float path on every platform.

### Changed
- Test hooks: ORGAN_TEST_CLICK finds buttons in every window (dialogs too) and
  ORGAN_TEST_DIALOG_SNAPSHOT pictures the open dialogs; ORGAN_TEST_EXPAND takes a
  delay as its third field.

## [0.8.182] - 2026-10-24
### Fixed
- The "RAM at the least, with every saving option" figure of a published
  configuration scales the memory beside the samples (the copy builds'
  working memory, the heap) with the samples too, above a fixed 0.75 GB: it
  said 22.9 GB for Stralsund where 8 GB was measured with the options on.

## [0.8.181] - 2026-10-24
### Fixed
- The loading window keeps exactly two lines: the division's progress and
  what is loaded or done right now. Long phase texts wrapped into a third
  line that came and went (0.8.180), and before that the second line itself
  came and went.

### Changed
- Save Configuration: ticking "Portable configuration" opens the four lines
  of the published README (organ, producer, link, author) in the same box,
  prefilled; no second box.

## [0.8.180] - 2026-10-24
### Fixed
- The loading window's second line now says which stop is being decoded; it
  appeared only in the short analysis and fill phases of each folder tree,
  so a fast load looked like one line again.
- The copy build of the filled pipes stops when the memory reserve is reached
  (the stop's remaining pipes play the plain sample; the log says so); before
  it went on until the system paged.
- The "Rank count" switch of a stop folder names the count the button shows
  ("Rank count [III]" for a Cornet of three ranks), not "[II]" always.
- The publishing box no longer asks for a "product" - the program knows the
  sample folders itself; it asks for the organ, the producer, the link and
  the author.

## [0.8.179] - 2026-10-24
### Changed
- The golden hint arrows are four times bigger (120 px) and travel twice as far.
- Saving a portable configuration asks once for what the README cannot know
  - the organ, the producer and product of the samples, the link to their
  page, the author - keeps the answers in the configuration and writes the
  README complete: no "(fill in: ...)" places to find by hand any more.
- The Temperaments dialog's expander is the same 18 px "+" at the bottom-left
  corner of the button as on the stop buttons (a 13 px disc bottom right before).
- An expanded voicing row lies on a slightly darker rounded panel, so the
  field of the stop's voicing is plain to see.
- The voicing row's line: the One-shot switch follows the Transposition box
  (what the stop is belongs together); after the alias only the rank count
  switch of a stop folder.
- Configuration Editor, Advanced global audio: the tremulant's volume row
  stands with the other tremulant rows (it stood among the key-velocity rows).

## [0.8.178] - 2026-10-24

### Changed
- The website and the README say what a strong computer may choose for the
  finest listening: 32-bit float storage, every set at its own rate (96 kHz
  stays 96 kHz), releases at the full rate, no packing, the sinc kernel for
  every pipe, a true-stereo impulse response on every route.

### Fixed
- The organ builders' shorthand in a folder name is read as the footage it
  means: "3" is the quint 2 2/3', "6" the 5 1/3', "12" the 10 2/3', "1 1/2"
  the 1 1/3'. "CH RohrNasat 3" was read as 3' and transposed by -14 against
  its files sounding 1 1/3'; it is -12 now, like the other stops of the set.

## [0.8.177] - 2026-10-24

### Changed
- Only the archives you choose are read - in Load folder, Load Configuration
  or a merge, each with its parts - never another archive that happens to
  lie in the same folder, and no longer every archive of the configuration's
  own folder (0.8.157 took every archive of a folder: a definition-only
  package beside the Aeolian-Skinner set served its empty folders). Every
  chosen archive is written into ArchiveFolders.txt as a file line; a folder
  line written by an older version is turned into the lines of its archives
  once, visibly (the log says so), so an organ loaded before keeps working.
  OrganRarPackages beside the configuration still serves with every archive
  in it.

## [0.8.176] - 2026-10-24

### Fixed
- A folder tree loaded from a multi-part RAR set came out with no stops when a
  second archive in the same folder (a definition-only package of 15 MB) held
  the same folder empty: the first archive by name was taken. Now the archive
  with something under the folder wins.
- Any part of a multi-part set stands for the set: choosing part03, or all the
  parts at once, reads the set once from its first part (each part was a set
  of its own before - the one definition inside was offered six times).
- The other parts of a chosen archive are announced once they were found and
  read (a message, once per set and session), and the "Reading the archives"
  window names the part being read ("part 3 of 6").
- The Stop List's golden sheen and arrow on "Load folder..." appear on the
  first opening of the Stop List in a session only.

## [0.8.175] - 2026-10-24

### Changed
- The golden sheen over Stop List and Load Configuration comes with a moving,
  vanishing golden arrow pointing at the button. The Stop List's empty table
  shows the same sheen and arrow on "Load folder..." instead of the orange
  caption and the fixed arrow; the line at the bottom says what to do.
- The website and the README describe the RAM, CPU and disk savings (16-bit
  storage, 32 kHz, lossless packing, half-rate releases, RAR archives read in
  place) and the anti-aliasing of the engine instead of the voice count and
  the 2009 laptop.

## [0.8.174] - 2026-10-24

### Changed
- The website, the README, the release notes and the demo's README say what
  the program does today: RAR archives are read in place (Load Configuration
  opens the `.rar` itself, no unpacking), up to 500 000 voices, the RAM
  savings of the load box. The manual's measurement ceiling is 500 000.
- Test hook `ORGAN_TEST_CLICK` (the named console buttons clicked after the
  start, for dialog tests on a desktop without input synthesis).

## [0.8.173] - 2026-10-24

### Fixed
- Linux (Wayland): the Couplers, Perspective patterns, Ignored patterns,
  One-shot patterns and long-message dialogs opened and vanished at once in
  0.8.172 - the placement hid the whole dialog for a moment, and a hidden modal
  dialog is dismissed by JUCE. Only the window itself is now unmapped and
  mapped again, the dialog stays.

### Changed
- The golden sheen (0.8.172) sweeps every 2.5 s, over one button at a time,
  Stop List and Load Configuration in turn.

## [0.8.172] - 2026-10-24

### Fixed
- Reading an archive the first time (a cold disk, minutes): the "Reading the
  archives" window and the whole program stood frozen, the count of files
  found never moved - the walk held the archive lock the window thread needed
  for its own lookups. The walk now runs outside the lock; the window thread
  gets "no index yet" for that archive meanwhile, other threads wait.
- Every message box without a window of its own is centred on the main window,
  on its display (JUCE centred it on the primary display while the program
  stood on the second one). Linux: the boxes and the dialogs are transients of
  the main window, so a KDE Wayland desktop - which places windows itself -
  puts them centred on the main window too.
- Voicing: a faulty pipe (beyond the retune limit) is shown as a filled key -
  green thumb, the tooltip naming the neighbour's sample and the fault - and
  the open rows follow the "Retune limit per pipe" and "Missing pipes" sliders
  at once (the thumb stayed blue, the tooltip named the own sample).

### Added
- A golden sheen sweeps over "Stop List" and "Load Configuration" now and then
  after the start, until the first click anywhere in the window.

## [0.8.171] - 2026-10-24

### Fixed
- Linux: no small window in the top-left corner at the start any more. The
  window was mapped by the window class itself at its creation, 1 x 1 pixel,
  long before it had its size or anything to show (0.8.169 and 0.8.170 cured
  what followed, not this), and the first paint of 0.8.170 reached the
  compositor only when the message loop ran again. The window is now created
  off the desktop, put there unshown with its place and its saved maximised
  state, shown, painted and flushed at once. A maximised window is left to
  the window system by the on-screen fit (it flapped between two sizes).

## [0.8.170] - 2026-10-24

### Fixed
- Linux: the main window appears at its place and size, painted, and a saved
  maximised state is applied by the window manager as it maps the window. A
  Wayland compositor shows a window from its first painted buffer on; until
  then it showed a placeholder of the smallest frame in the top-left corner
  (0.8.169 cured the 1 x 1 size, the placeholder stayed for the two seconds
  until the first paint) and the window jumped from its saved size to the
  maximised one. Now the maximised state is set on the window before it is
  shown, and the first paint follows the window manager's sizing at once.
  The log notes when the start picture was first painted.

## [0.8.169] - 2026-10-24

### Fixed
- Linux: the main window no longer comes up as a 1 x 1 pixel window with a
  frame in the top-left corner for the first second or two (#78, "a very small
  window with strange content"). JUCE creates every X window 1 x 1 pixel and
  the window manager applies the size asked for a moment later; a saved
  maximised state read that 1 x 1 back at once and made it the window's size,
  and the on-screen fit then "corrected" the window to the same 1 x 1. The
  maximise now waits until the window system reports the window's size, and
  the fit never corrects a window from a read-back of a few pixels (the
  "miniature Configuration Editor" seen on a KDE desktop came from the same
  read-back).

## [0.8.168] - 2026-10-24

### Fixed
- Linux: the picture at the start (0.8.167) hides a second and a half after it
  was first painted, not after the window was built - the window takes a
  second or more to build before anything is painted, so the picture had
  gone before it was seen.

## [0.8.167] - 2026-10-24

### Fixed
- Linux: the first window at the start carries our picture. A separate splash
  window (0.8.165/0.8.166) never appeared on a Wayland desktop, and placing
  the main window before it shows did not change the tiny size the compositor
  maps it at: the picture of the pipes now lies inside the main window
  itself, over the console, for the first second and a half - whatever size
  the window has at that moment, it shows the picture, not a squashed console.

## [0.8.166] - 2026-10-24

### Fixed
- A faulty pipe (beyond the retune limit, 0.8.165) still played its own
  sample: the voice took a pipe with a sample for real before looking at the
  fill map. Now it plays the neighbour's sample it was filled from
  (Adlington's "Ch. Flute" 037 from 038, verified: 103 Hz before, the
  neighbour's pitch now).
- Linux: the start splash of 0.8.165 was never seen - it counted its two
  seconds from its creation and the main window took longer to build; it
  now stays four seconds from the start. The main window is placed once
  before it shows, so the compositor maps it at its real size instead of
  the tiny default (the thumbnail of the console in the corner).

## [0.8.165] - 2026-10-24

### Added
- **Retune limit per pipe** (Configuration Editor > Advanced global audio,
  default 200 cents, travels with the organ): a pipe whose recorded pitch
  (its smpl chunk) lies further from its key than this is a faulty sample,
  not a tuning - it is switched off and played from its neighbours like a
  missing pipe; within the limit the pipe is retuned as before. Adlington's
  "Ch. Flute" has its 035 and 037 recorded a major third low (the files are
  wrong, the smpl chunk is honest): until now they played a third low, or a
  whole tone low with a1 = 440 Hz on, because the correction was silently
  clamped at 200 cents. The key's tooltip in the voicing names the faulty
  sample, how far off it sounds, the limit and the neighbour that plays.
- Linux: the first thing on the screen at the start is our picture (a splash
  that removes itself after two seconds) - a Wayland compositor mapped the
  main window in the top-left corner at its first, tiny size before the
  program placed it, and that tiny window with its unfinished content was
  what showed first (#78, the scrambled window icon stays to be found).

## [0.8.164] - 2026-10-23

### Added
- **Full kernel from (sounding pitch)** (Configuration Editor > Engine,
  default 3000 Hz, this computer's setting): every pipe whose sounding
  fundamental lies at or above it plays through the 8-tap windowed-sinc
  kernel for its whole length, loop splices included, instead of the
  two-point linear one. The linear kernel leaves an image of a retuned high
  tone below its fundamental - 48000 x (ratio - 1) Hz under it, -26 dB: a
  foreign tone, heard when Equal at 440 Hz or a temperament retunes a high
  pipe by 10-20 cents; the sinc puts it below -44 dB (measured on a pipe at
  8.8 kHz retuned by 20 cents: the tone 511 Hz under it from -25 dB to
  nothing). 0 gives the sinc to every pipe (three to five times the work per
  voice - the kerneltest prints this CPU's figure -, for a computer with CPU
  to spare), 20000 switches it off; the
  slider is logarithmic so the low end is reachable. The sinc kernel is
  vectorised (AVX2, SSE2, NEON; the kerneltest compares each with the
  scalar one) and its phase table is interpolated, which also improves the
  heads of the samples stored below the route's rate.

## [0.8.163] - 2026-10-23

### Fixed
- A large retune - "Equal at 440 Hz" on an organ standing far from 440 Hz
  (Adlington at a1 = 409 Hz: +127 cents) or the global Pitch slider - no
  longer leaves the images of the playback interpolation on the bright
  pipes (heard as aliasing on the top octaves). The common part of the
  retune (the global pitch and the organ's own pitch brought to 440) is
  taken out of the voices and applied once to their mixed output with a
  16-tap windowed-sinc resampler per route ("retune bus"); the voices play
  at their recorded speed and only the few cents of temperament and
  detune remain in them, as without the retune. Measured: the images at
  5.7 and 13.1 kHz (-26 dB) of a filled pipe four times the pitch of its
  source are gone, the pipe's own partials stay. A shift under 25 cents
  takes no bus and plays exactly as before; the cost of a bus is one
  resampling of the route's output, nothing per voice.

## [0.8.162] - 2026-10-23

### Fixed
- Merge of the same organ in volumes no longer switches "Equal at 440 Hz"
  on: Adlington Vol. 1 over Vol. 0 stands at the same a1 = 409 Hz, and the
  retune of every pipe by +128 cents made the images of the linear
  interpolation audible on the bright filled pipes - heard as aliasing on
  the top octave of a transposed Principal (a copy four times the pitch of
  its source has its fundamental at 8.7 kHz; retuned by 7.7 % its image
  lands at 5.7 kHz, -26 dB). Two different organs still get the retune.
  Measured through the whole program path (a new recording hook) against the
  engine alone: with the retune off the same pipe is clean.

## [0.8.161] - 2026-10-23

### Fixed
- Filled pipes shifted up more than two octaves aliased: the anti-alias
  kernel of the copy build had a fixed length (191 taps), whose transition
  band is wider than the whole pass band at a ratio of 16 (an 8' stop with
  +24 and a +24 extension on top). The kernel now grows with the ratio
  (191 taps up to a ratio of 4, four times as many at 16), so the stopband
  sits under the folding limit.
- Merge of the same organ in volumes (Adlington Vol. 1 over Vol. 0): a
  division where the added stops share folders with the loaded rows takes
  the added volume's page as the layout of the whole division - the shared
  rows take its cells too and nothing is shifted, so no empty rows stand
  between the old and the new stops. Another organ (Beziers into Caen) keeps
  its block right under the last row, as before.

## [0.8.160] - 2026-10-23

### Fixed
- Two components of one stop: folders named alike with a single L and R
  right after the footage or at the end of the name ("AB_quintaton16L" +
  "AB_quintaton16R", "AB_glockentonL" + "AB_glockentonR") are ONE stop whose
  two folders play as its ranks (the Stop List cell says "+ half"); a rank
  count after a number ("Mixtur4x", "Zimbel3") is not such a mark. Before,
  every half was a stop of its own and the Re perspective of such a set
  could not be paired with them.
- The stop name is the last folder's alone when its parent folder carries
  the same name - the perspective prefix, the footage and an L/R mark aside
  ("02-direct-HW_Bl.Flute" inside "HW_Bl.Flute2") - for folders read out of
  RAR archives too.
- "Load which one" (several configurations or definitions in the chosen
  archives) is a dialog of its own in the middle of the screen, closed only
  by Load or Cancel; the small list that vanished on a click beside it (and
  loaded nothing) is gone.
- Hauptwerk import: every stop takes its place on the grid from the jamb
  page (#80). The definition cuts an image's name at 32 characters ("GO.
  Flute a cheminee 8 (NonPhoto"), so 14 of Bellevue's 74 stops were not
  found on the page and took the first free cells instead of their own.
- Hauptwerk import: a sample folder two stops play directly (Adlington's
  "Bl. Flute Bass" and "Bl. Flute Treble") is loaded once; the second stop
  is a transmission of the first with the keys of its own rows.
- Merge another configuration from a Hauptwerk definition or a
  configuration inside a RAR archive found "nothing new to add": the sample
  folders inside the archive were not taken for folders. Adlington Vol. 1
  merged into the Demo adds its seven stops now.
- Stop List: "Unload all folder trees" opens the table again (it stayed
  closed); "Remove empty stops" can be applied without any tree loaded
  (*Apply and reload* stayed grey, so the empty rows came back with the next
  folder); closing the window with changes not applied asks Apply / Discard /
  Cancel; the x that removes a perspective stands right after its name in
  the column header, not at the far right.
- Transposition found from the samples needs a difference of two semitones
  or more, agreed by most of the pipes: an organ a semitone low as a whole
  (a1 = 409 Hz, folder 002707) got +1 on Principal 4 and Flute 4.
- No crash on a transposition change while the stop sounds: the voices are
  killed and the stop starts no new voice until its samples are back (a
  voice started between the kill and the swap read freed samples).

## [0.8.159] - 2026-10-23

### Fixed
- Hauptwerk import: a division played by several keyboards belongs to the
  keyboard with the most keys (Adlington: the 25-key "Pedal" keyboard and the
  "2. manual" both play the division "Pedal" - the manual owns it, the pedal
  keyboard is a pull-down and P. stays empty; before, the organ came out as
  P. + I. instead of I. + II.). Several definitions in the chosen archives:
  the user picks one (Load folder..., Load Configuration, Merge), never the
  first one by itself.
- Hauptwerk import: every stop plays the keys of ITS OWN rows in the
  definition - a rank folder used by a bass stop and a treble stop is loaded
  whole and each stop's other keys are switched off in its voicing (an
  extension's too); before, the rows of every stop using the folder were
  united, so nothing was ever limited.
- Tuning analysis: a footage break needs at least three pipes in a row, at
  the start and the end of the compass as well, and a pipe far off (more than
  50 cents) never enters the recorded temperament. Adlington's "Ch. Flute"
  carries pitches a third low on its bottom B and C#; they were taken for a
  break that swallowed the C between them, so every C came out a semitone
  off and the temperament was not recognised.
- Transposition boxes (a stop's and a transmission's) offer every semitone
  from -24 to +24 again, each a pure interval of the harmonic 8' written as
  the fraction it gives (the minor second 16/15 = 7 1/2', the minor third
  6/5 = 6 2/3', the fourth 6', the tritone 7/5 = 5 5/7', the major sixth 5/3
  = 4 4/5' ...), never a decimal; the retune of such a transposition is that
  pure interval too (tempered before). 0.8.158 had cut the list down.
- Perspective prefixes are learned again when the stops come as L and R
  halves ("AB_glockentonL" + "AB_glockentonR" against "Re_glockenton"): the
  halves count as one stop for the comparison.
- Merge another configuration takes RAR archives (what is inside is merged,
  archive after archive when an organ comes in several); Load Configuration
  and Merge accept several archives at once, the paths then look into all of
  them.
- The loading dialog shows two lines: the division's percentages stay on the
  first, what the program does right now on the second (#79).

## [0.8.158] - 2026-10-23

### Added
- **Transposition** of a stop: the voicing row's box right after the button
  (and the Stop List column "Transp.") - the stop's transposition against its
  sample files on their own numbers, as a pure interval with the footage each
  step gives: "0 -> 8' (as the original)", "-12 -> 16'", "+12 -> 4'",
  "+7 -> 5 1/3'" (both this box and a transmission's offer only the steps
  that give an organ footage, never a 14.25'). The caption's footage follows,
  and the stop's transmissions and extensions add their own transposition on
  top. It is the "Files vs keys" of 0.8.155 under its musical name, and the
  program sets it by itself where it can: from a Hauptwerk definition as
  before (Doesburg's stops read "-12"), and for a folder loaded on its own
  from the samples' pitch against the footage in the folder's name
  ("quintaton 16" whose files sound 8' on their numbers gets -12; the log
  says so). Clearing the Stop List cell lets the program find it again. The
  Orig. Pitch line shows the real footage of the files (8' there), the
  caption the transposed one (16').
- **One-shot** switch in every stop's voicing row, after the alias: the stop
  plays each sample once through whenever the key is released (chimes, harp,
  celesta); it starts as the One-shot Patterns say and overrides them for
  the stop. The key going up no longer cuts or fades a one-shot stop.
- *Load Configuration* takes a `.rar`: a configuration or a Hauptwerk
  definition inside is loaded straight from the archive. The folder of every
  archive chosen (there or in Load folder...) is remembered in
  `ArchiveFolders.txt` beside the open configuration, and `OrganRarPackages`
  beside `OrganConfigurations` is always looked into: a sample folder not on
  the disk is found in those archives by the tail of its path.

### Changed
- The configuration of a Hauptwerk import is written OUTSIDE the Hauptwerk
  folders: `OrganConfigurations` beside the folder that holds
  `HauptwerkSampleSetsAndComponents` (`D:\OrganConfigurations` for the usual
  `D:\Hauptwerk\...`), the same place for an unpacked and an archived set;
  files written beside OrganDefinitions by earlier versions keep working.
- A Hauptwerk import writes the definition's stop names without their
  footage: the footage shown is the sounding one and follows a transposition.
- "Rank count [II]" is shown on stop folders only, after the alias.
- The manual follows the program again: master volume default -18 dB,
  "Melody/bass couplers: new extreme key only" on by default, Hide all
  voicing (it only folds), the Stop volume slider, the combination row's bank
  buttons, Tutti and X, the Measurement limit and the Linux ALSA switch of the
  Engine section, Show settings.json / Refresh values, the Divisions dialog's
  own captions; two stale tooltips in the program fixed (-52 dB, "Fletna").

## [0.8.157] - 2026-10-23

### Added
- Samples straight from RAR archives: *Load folder...* in the Stop List is
  one window that takes a folder tree or the `.rar` file(s) of the sample
  folders (RAR 4 and RAR 5, multi-volume sets by their first part, several
  archives at once). An archive is read as the folders it holds - its
  top-level folders become folder trees beside the archive, and a
  configuration names those folders as if they were unpacked, so one
  configuration serves the packed and the unpacked layout alike (an
  unpacked copy on the disk always wins). A Hauptwerk organ definition found
  inside is offered for import: the whole organ read from the archives.
  "Unpack the archives into a folder first" (off by default) does what the
  Unpack archive button did; that button is now hidden by default (the
  Configuration Editor's Console shows it again).
- The contents of an archive are indexed once by the program's own walk of
  the headers (seconds on an SSD, a few minutes for a 60 GB set on a hard
  disk - with a progress window) and kept under the settings folder; every
  file is then read on its own, so the loader decompresses files in parallel
  (Caen demo, 6.5 GB packed: 7 s from the page cache against 47 s read in
  sequence). Stored (uncompressed) files are read without decompression.
  Solid archives are read in sequence; encrypted ones are refused.

### Fixed
- libarchive, used for the reading, was found to miss the signature of the
  next volume when it fell on a 512-byte chunk edge (an index of a 14-part
  set ended after 27 of 61 GB and the rest was read through for nothing) and
  to stop on the padding after the end block of a RAR 4 volume with a
  recovery record ("Bad RAR file"). The program's own header walk feeds
  libarchive only the bytes of the file being read, so neither can happen.

## [0.8.156] - 2026-10-23

### Fixed
- Changing "Files vs keys" while the stop sounded crashed the program (the
  voices read the samples being replaced): every voice is stopped first, as
  removing a stop does.
- A folder with more keys than the division's keyboard (six octaves on a
  five-octave manual) is voiced whole: the per-key rows of a stop cover the
  compass and every key the folder holds, and a coupler reaches those keys -
  the engine no longer silences a note beyond the compass (the compass
  applies to the physical key alone, in the keyboard routing).
- Every key's tooltip in the voicing names the sample file it plays, pipes of
  their own included ("Files vs keys" made the number in the name and the key
  two different things).

## [0.8.155] - 2026-10-22

### Added
- "Files vs keys" (Stop List, a column after the alias; the voicing names it
  on the stop's line): the sample files' numbers minus the keys they play on.
  Doesburg names the file of key 36 "024" on every stop (-12); the number in
  a file name was always the key, so the organ sounded an octave high and its
  lowest octave lay off the keyboard. The loader puts every file on its key
  and loads every file of the folder whose key fits 0-127 (six-octave folders
  for the octave couplers included); a Hauptwerk import reads the offset of
  every stop from the definition (pipe notes against file names) and writes
  it into the rows (the plan says how many stops have one). Organs imported
  before: load the definition again, or type the offset into the column.

## [0.8.154] - 2026-10-22

### Fixed
- Merging a second organ put its stops many empty rows under the loaded
  ones (Beziers eleven rows under Caen, out of sight without scrolling): the
  "last row" counted every cell ever stored for the division, stale ones of
  stops long gone, pooled or indented under a folder included. It now counts
  the rows the grid shows, and the added organ's first row follows right
  under it.
- Dragging a stop to another division ended the arrange mode (a leftover
  from the days the move reloaded both divisions; the move is in place). It
  goes on, like every other arrangement.
- While a merge or a reload builds the new instrument, the grid no longer
  goes blank: a dimmed picture of the grid as it stood stays over the
  workspace until the new one is built.
- The log names every drop on the grid ("Grid drop: ... -> division N cell
  c,r (free | occupied by ... | below the last row)").

## [0.8.153] - 2026-10-22

### Fixed
- A new stop folder created on the grid (arrange mode, "New stop folder here")
  never appeared: since 0.8.144 every stop folder without children was left
  off the grid, meant for folders whose children a load stopped for memory
  had left out - and a fresh folder is empty by nature. The rule now applies
  after such a load only.
- The "Rank count [II]" switch of 0.8.146 was never shown: its visibility was
  decided in the row's constructor, before the row knows its children. It now
  stands right after the stop's button on every expanded stop (enabled where
  the button can carry a count: a stop folder, or a stop with items indented
  under it), no longer behind the alias where a long pitch text pushed it past
  the band's edge.
- "Report a problem" on a 1280 x 800 screen (macOS, Linux laptops): the 0.8.146
  size cap of 480 px left the buttons a negative height ("tiny buttons"). The
  buttons and the file row are laid out first with fixed heights, the two text
  fields share the rest; the texts are shorter.
- Packing the samples in RAM is 2.2 times faster (15 -> 6.7 ns per frame and
  channel on the Ryzen: one pass measures the three predictors, the bits go
  into a pre-sized buffer; the format is unchanged, `--kerneltest` checks it),
  and the "Packed samples" log line names the thread time it took. What a
  load costs beyond the disk: packing about a tenth, 32 kHz on loading about
  four times the decoding (the sinc resampler), measured on the Doesburg
  demo from the disk cache.
- Development hooks for the grid: `ORGAN_DUMP_GRID=1` logs every button and
  free cell in screen coordinates, `ORGAN_TEST_DROP="<manual>|<stop>|<target
  manual>|<column>|<row>"` drops a stop on a cell as the mouse would,
  `ORGAN_TEST_NEW_FOLDER="<manual>|<column>|<row>"`, `ORGAN_TEST_EXPAND=
  "<manual>|<stop>"` and `ORGAN_TEST_SNAPSHOT=<png>` (the grid and the expanded
  row as pictures). The drop between divisions and the new folder are verified
  by them on the Rural Organ.

## [0.8.152] - 2026-10-22

### Fixed
- The least-RAM estimate of 0.8.151 counted the first rank of every stop alone
  (the other perspectives live in the stop's ranks): Doesburg Surround counted
  2.3 GB of its 7.2 GB. The configuration's `measuredRamStorage` now carries
  the whole storage signature ("16-bit, 32 kHz, releases at half the rate,
  packed"), not the bits alone, and INDEX.md's "RAM min" shows the measured
  figure for an organ saved with the saving options already in force.

## [0.8.151] - 2026-10-22

### Added
- A portable configuration carries the least RAM the organ can take
  (`estimatedMinimumRamBytes`): the RAM with every saving option of the load
  box - 16-bit, 32 kHz on loading, releases at half the rate, packed samples -
  estimated at the save from a share of the loaded samples brought into that
  form (about 160 of them, the first three seconds of each, resampled, halved
  where the loader's treble rule allows and packed; the ratio of their bytes
  applied to all the sample bytes, the fixed part of the process kept). The
  README's RAM line names both figures and `libreorgans/INDEX.md` gets a
  sortable "RAM min" column with the explanation in its head - a reader is not
  put off by the figure of the full storage when a third of it would do.

### Fixed
- Linux on Wayland (KDE): the KWin placement of 0.8.150 never ran - gdbus
  prints the script id as "(7,)" and the program looked for "int32 7", took
  every answer for a refusal and fell back to the X11 way, which finds
  nothing on Wayland. A script of ours still loaded from an earlier run is
  unloaded first; the log keeps the KWin note when the fallback runs.
- Website: the console screenshot shows Doesburg Surround (64 stops in five
  divisions) instead of the Rural Organ.

## [0.8.150] - 2026-10-22

### Fixed
- Linux on Wayland (KDE): the report windows are placed through KWin's own
  scripting - the X11 list holds the XWayland windows only, so Dolphin and a
  Wayland browser were never found ("file manager not found"), and a window
  of ours cannot move itself there either: KWin put the report box in the top
  left corner. The script puts the browser left, the file manager right and
  the box at the bottom; X11 sessions keep the X11 way.

## [0.8.149] - 2026-10-22

### Fixed
- The box after a report ("Open the GitHub form / Open the report folder /
  Done") is a window of the program's own, modeless and always on top. The
  modal box it replaces kept the keyboard from a second Report a problem
  (#58), sat invisible behind the main window on KDE while blocking every
  click in the middle of the screen (#67), and on macOS was resized by the
  placement script meant for the browser - its buttons shrank to nothing
  (#64). The macOS script never touches a window of ours any more.
- Linux report windows: a manager with EWMH gets the move message alone (the
  plain X11 move on top of it left KWin's frames and windows at odds); the
  file manager is found by its class when its title does not carry the
  folder; the log names the windows seen (#58).
- The Hauptwerk import spells the rank folders as the disk does ("Ped", not
  the definition's "ped"), so the configuration loads on Linux too (#57).
- The sinc kernel of the halved releases runs only for releases with treble
  (energy above a quarter of their rate louder than -40 dB): a dull release
  has nothing to mirror and keeps the cheap linear kernel. On the Core 2 Duo
  Mac every release through the sinc cost half the polyphony (#64).
- The "Audio levels" log line names the master volume (and the measurement's
  level when it is in force): two sessions compare (#63).
- A reload of the organ with other choices in the Load box (storage, rate,
  halved releases, packing) decodes the samples anew. Before, the reload
  adopted the samples the division held - packed and halved from the load
  before - and the measurement of "16-bit, 32 kHz" measured the packed organ
  (#62). The measurement's summary names the storage in force.

## [0.8.148] - 2026-10-22

### Fixed
- Aggregated WASAPI: a route gets at most cores / aggregated routes lanes
  whatever "Render threads for Aggregated WASAPI" says. Fifteen routes with
  sixteen lanes each kept sixteen workers spinning for fifteen posters and
  starved the endpoint threads - the sound broke at one pipe, clean with one
  lane (#59, #60).
- The windowed-sinc kernel of 0.8.147 ran for every sample stored below 80 %
  of the route's rate - the whole organ at the 32 kHz storage - and Doesburg
  fell from 45 000 to 16 000 voices on ASIO (#61). It serves the halved
  releases only (below 60 % of the rate), as meant.
- A route whose device was closed ("no stop plays through the division's own
  route - remembered as none") went on logging "Audio callback anomaly: no
  callbacks" every minute under its old device's name; the log read as five
  dead devices on the endpoint. Nothing to report without a device.

## [0.8.147] - 2026-10-22

### Changed
- After a polyphony measurement (finished or cancelled) the level stays at
  the measurement's -52 dB for four seconds while the release tails die, then
  rises 4.5 dB a second - in decibels, about twelve seconds to normal. The
  linear "three seconds" of 0.8.146 was at -20 dB after a third of a second:
  a jump into thousands of tails.
- Samples stored below the route's rate (releases at half the rate, 36 and
  32 kHz storage) play their first 1.3 seconds through an eight-tap
  windowed-sinc kernel: the images the two-point linear kernel let through at
  7-11 dB below the signal (the "digital ringing" at the start of a reed's
  release) are 40-50 dB down. Linear after that, where the treble has died.
  With that, only a release whose treble above 11 kHz is louder than -18 dB
  of the whole keeps the full rate (the -30 dB rule of 0.8.146 kept too many).
- A Hauptwerk import's crescendo switches the extensions it makes (the
  transmissions standing for the definition's extension stops) as the
  definition's stages draw them; before, a stage drawing "Tuba 8" switched
  nothing.

### Fixed
- A configuration made on Windows loaded on Linux with "13 folder trees not
  on this computer" although they were there: the file said "002293/ped",
  the disk had "002293/Ped" (#57). A missing folder is now looked for by its
  name ignoring the case of the letters, part by part.
- A second Report a problem right after the first took no typing: the box
  left by the first report (modal) kept the keyboard (#58). The dialog closes
  that box first.
- The user manual has a section of advice on the polyphony measurement: what
  moves the figure (buffer, the device path, the packing, two-core laptops),
  what the measurement cannot see (a shared-mode mixer's dropouts).

## [0.8.146] - 2026-10-22

### Added
- Load Configuration asks, before the samples load, how they are to be held:
  the sample storage (32-bit float, 16-bit, 16-bit with the releases at half
  the rate), the lossless packing and the rate on loading - shown with the
  configuration file's own values (else this computer's last choice), saved
  with the configuration. The same choices stay in the Configuration Editor.
  A Hauptwerk import asks the same way.
- A stop folder's voicing has "Rank count [II]": whether the button carries
  the Roman numeral of the ranks that sound with it (on by default).
- The ceiling of the Maximum polyphony is 500 000 voices (300 000 before).

### Changed
- The end of a polyphony measurement (finished or cancelled) lets the release
  tails of the run ring out and brings the level up over three seconds from
  that moment, report or no report. Nothing is killed any more and the new
  (or the restored) polyphony limit is applied only eight seconds later, once
  the tails are gone: the limit falling from the run's ceiling to a few
  thousand while thousands of tails sounded stole them at once - the sound
  stopped dead.
- A route whose device stops or changes drops its voices at once (JACK to
  ALSA right after a measurement played every tail and kill fade of the run
  at once when the next device started).
- Releases at half the rate: a release whose first second carries treble
  above 10 kHz (louder than -30 dB of the whole: reeds, bright treble pipes)
  keeps the full rate. Played by linear interpolation at twice the rate, the
  halved file rang with the images of what was cut (Caen Clairon 4': images
  in 12-16 kHz only 20 dB under the signal). The log counts both kinds.
- The "Not enough memory for this organ" message box is gone (the estimate
  cannot know the packing, the half-rate releases or the storage rate for
  sure); the loading still stops itself when the memory runs short and says
  which stops were left out.

### Fixed
- Report a problem with two screens: the box and the browser/file manager
  pair go to the screen the main window is on (they went to the primary
  one). Linux: the file manager and the browser get room for their frames (a
  file manager given the whole height lost its title bar above the screen).
  macOS: the box sits higher, above the browser's "Create issue" button.
- A dialog that came up far smaller than it was given (the Configuration
  Editor as a miniature in a screen corner on a KDE desktop) is set to its
  size again by the placement check that follows every dialog.

## [0.8.145] - 2026-10-21

### Added
- Configuration Editor > Engine > "Compress samples in RAM (lossless)", off
  by default: the 16-bit samples packed the way FLAC packs a file (a
  predictor per block of 256 frames, the residuals with the bits they need).
  Every frame comes back exactly, loops and voicing untouched, about a third
  less RAM (the log says how much: "Packed samples: ..."). The price is
  stated where it is switched on: every voice unpacks the piece it plays
  before every block - a third to a half of the polyphony is gone (the
  self-test's tutti took 40 % longer per block). The polyphony report shows
  the unpacking as its own figure; `--kerneltest` checks the packing and the
  packed render against the raw one on every platform.

### Fixed
- The Linux build of 0.8.144 did not compile (Xlib's Font and Time against
  JUCE's): the X11 window placement is a JUCE-free file now.
- The user manual had the "Sample rate on loading" section twice.

## [0.8.144] - 2026-10-21

### Fixed
- The polyphony fell by a third on the two-core laptops and by four fifths
  on a notebook with eight routes (#48-#50): the workers' wake-ahead of
  0.8.143 took the gap between the routes of one callback for the period and
  woke the workers every few hundred microseconds. The period is now the
  device's own (a job after a gap of more than 0.3 ms starts a new one), and
  a two-core computer does not wake ahead at all.
- A stop folder with nothing under it (its children left out of the load
  for memory) stood on the grid as an empty button: not on the grid, its row
  stays in the Stop List.
- Every configuration file, portable or not, leaves the settings of this
  computer alone (render threads, sample storage and its rate, window
  places, the measurement limit): a file saved with other ones switched them
  back behind the user's back, and the notebook refused Caen for memory.
- Hauptwerk import: a keyboard whose own division its keys reach only under
  a condition switch gets that switch as its Unison Off coupler (Ashton).
- Hauptwerk import: the window stays while the organ is worked out
  (divisions, stops, folders, couplers, the jamb) - it reads the sample
  folders from the disk, seconds on a big library, and the program looked
  stuck meanwhile. The import's report no longer says the couplers were
  ignored.
- The "Nested folder trees" notice comes once per tree and session, not
  from settings.json and the configuration file both.
- Linux: the report's file manager and browser are placed side by side
  through X11 itself (wmctrl is rarely installed): the file manager on the
  right half of the work area, the browser on the left, both un-maximised
  and raised.
- "Render threads for Aggregated WASAPI" says what it is: the lanes of each
  endpoint thread; 1 lets the threads render their routes in parallel.

## [0.8.143] - 2026-10-21

### Added
- Sample rate on loading: 36 kHz and 32 kHz besides 48 kHz - every file
  stored at that rate (what lies above 17 or 15 kHz goes; organ pipes carry
  next to nothing there), a quarter or a third less RAM, the kernel
  interpolates from the coarser grid at the same cost. A filter alone saves
  nothing; the coarser grid does.
- Sample storage in RAM: "16-bit integer, releases at half the rate" - the
  release samples take a quarter of the RAM they would, nothing requantised.
- The polyphony report tells how late a lane joined a job after it opened.

### Changed
- The render workers wake ahead of every period (the cadence is known from
  the jobs) instead of being woken by the job, and the device thread takes
  no more voices at the tail of a job when the lanes still at work finish
  them sooner. The 2-2.5 ms peaks that limited a 16-core computer at 55 000
  voices (#46, #47) were the device thread rendering alone while the workers
  woke up.
- A folder tree inside another loaded tree (the library and one of its
  sub-folders both loaded) is dropped from the pool: its stops point into the
  outer tree, a message after the load names it, the configuration is saved
  without it. The same folders twice made every stop appear twice.

### Fixed
- Hauptwerk import: the grid cells come from the "Simple" jamb page whenever
  the definition has one (the sister pages, photorealistic and simple, carry
  the same drawknobs); the most-populated page only without a simple one.
- Hauptwerk import: an extension's shift is taken relative to the owner's
  own mapping of the rank (the owner is not always at increment 0).
- The message of a loading stopped for memory says the stops left out are
  offered as ready-made stops under "Add stop" (not "in the pool").

## [0.8.142] - 2026-10-21

### Added
- Hauptwerk import: the stops take their places on the grid from the
  definition's jamb page (the page with the most drawknobs, "Simple Jamb"):
  within every division its drawknob columns and rows become the grid's
  columns and rows. A division laid out too wide or too tall stays in the
  table's order.

### Fixed
- Hauptwerk import: the console shows exactly the definition's couplers -
  every other coupler of the catalog is hidden (before, the ones not listed
  kept the visibility of the organ loaded before: Ashton showed I/P 16', 4'
  and others it does not have).
- An extension's button carries the definition's name of it ("P. tuba 4");
  before, the owner's name was shown with its footage shifted, and a
  division prefix ("4. Tuba 8") was taken for the footage, so the caption
  came out wrong.
- A stop left out of the load for memory keeps its row and is offered in
  the pool of its division (#44); taking it reloads the division with that
  row, no second row is made.

## [0.8.141] - 2026-10-20

### Fixed
- A route set to ASIO without a driver name opened a host with no device and
  was reported as "not available" after the wait (#34: "ASIO default"): it
  takes the ASIO driver already running in the program, else the first one
  installed.

## [0.8.140] - 2026-10-20

### Added
- Render threads: "Performance cores only" on a hybrid processor (Intel P + E
  cores, Windows): the render workers run on the performance cores. A worker
  on an efficiency core renders several times slower and the device thread
  waits for it (#34: the longest callback 2.6 ms, of it 2.4 ms waiting for
  the lanes). The polyphony report names such a processor and the choice.

### Fixed
- Hauptwerk import: the bass couplers of a definition (Doesburg "bass_1" to
  "bass_4": the manual's lowest key plays the pedal) become our bass couplers
  to the pedal; before they were left out.
- Report a problem: the program's own message comes first and the file
  manager and the browser after it, both brought to the top side by side -
  the folder window went behind the program when the browser opened. On
  macOS the browser is placed through its own scripting (Safari, Chrome,
  Edge, Brave), System Events only where that fails.

## [0.8.139] - 2026-10-20

### Added
- Configuration Editor: "Measurement limit" - how much of its period the
  longest driver callback may take before the polyphony measurement calls a
  level broken (85 % by default, up to 100 %, with the warning that a limit
  measured at 100 % breaks up on the first longer callback).
- The loading dialog has a Cancel button: the loading stops at the next
  stop, the instrument is built from the stops loaded so far, the rest is
  named in the message and stays in the pool.
- Report a problem puts the browser on the left half of the screen and the
  report folder on the right half, side by side (Windows; macOS through
  AppleScript, Linux through wmctrl where present).
- Couplers "downwards" in the catalog: a keyboard pulling a lower manual
  (I/III, II/III ...) at 8', 16', 4', as a melody or bass coupler, listed
  after the usual ones and hidden until shown; the Hauptwerk import maps the
  definition's couplers of that kind onto them.

### Fixed
- A reload of the same organ reported stops as "not loaded" for memory while
  they were in memory all along (#33): the memory check ran before the
  decision that the new load adopts the samples the program already holds.
  A stop that adopts its samples is loaded whatever the memory says.
- The measurement does not start while the filled pipes are still being
  built (#32: a run right after the load broke at 328 voices beside the
  building), and the building and loading worker threads run below the
  window thread, so a message box answers while they work.
- The report says when the measurement ran out of keys and strikes before
  the computer did (#31, #34: the limit is what was reached).

## [0.8.138] - 2026-10-20

### Added
- Hauptwerk import: the couplers of the definition (its KeyAction rows: the
  keys of one keyboard playing another keyboard or a division, shifted by 0,
  12 or -12 semitones, or the top note only) become the couplers of ours that
  exist for them - a keyboard pulling a higher division at 8', 16', 4' or as
  a melody coupler, itself at 16' and 4', I from II - and the console shows
  only those. The general crescendo takes them too: a stage that draws a
  coupler's drawstop switches it on in that step. A coupler of the
  definition LibreOrgan Sampler has no coupler for (one to a division without a
  keyboard of ours, a 24' coupler) is named in the import's report.

### Fixed
- Report a problem: GitHub answered the filled-in form link with an error
  after the sign-in it asked for when the link was long (a computer with
  twenty routes). The link carries the routes only while it stays under
  6000 characters, else their number; the whole list is in system.txt of
  logs.zip. The report folder itself opens in the file manager (macOS
  opened its parent), and the program's message sits at the bottom of the
  screen instead of over the browser and the folder.
- The operating system of a report names its version: "Windows 11 (24H2,
  build 26100)", "Linux Mint 22, kernel 6.8".
- The device-thread profile of the polyphony report also gives the longest
  route callback of the run with its own rendering and its wait for the
  lanes: the first reports with the profile (#27-#31) showed the callbacks
  at a third of the period on average while the longest driver callback took
  87 % of it - the sound breaks on a peak, never on the average, and the
  average could not show it. The per-second log line carries the peak too.
- The message of a loading stopped for memory goes into the activity log
  ("Load message: ..."): the reports did not carry what the dialog said.

## [0.8.137] - 2026-10-20

### Added
- The polyphony report profiles the device thread: per route callback, in
  microseconds, this thread's own rendering of voices, the wait for the other
  lanes with the merging of their output, the mixing (block context, harmonic
  shelf, channel separation, safety clip), the IR hand-over (and of it the
  wait for the convolution task) and the bookkeeping (voices in and out,
  recording, load statistics), with the period for scale and the share of the
  time the device threads spent inside the callbacks. The per-second log line
  of the measurement carries the same figures. On a computer whose render
  cores are not full when the sound breaks (the two-core laptops), this says
  where the time goes before anything is changed.

## [0.8.136] - 2026-10-20

### Fixed
- The pool of the Stop List listed every stop of a tree that lies inside
  another loaded tree a second time (Testing organ: "Samply" holds
  "Samply/testy/III", a tree of its own; #23): a folder is matched by its
  place on disk now, whatever tree a row reaches it through, and a tree's
  scan leaves the folders of a nested tree to that tree.
- The memory stop counted a stop once per perspective folder ("35 stops"
  of a division of 15, #22); a stop with one perspective loaded and another
  skipped stood on the grid and in the pool at once - it is dropped whole
  now. The message no longer names one tree for a count taken over the
  whole load.
- macOS: the loading stopped at 2 GB with 3.4 GB free because the system's
  compressor had grown by 0.3 GB (#22, #25) - that growth is macOS squeezing
  other programs, which is what it should do; it counts only when less than
  twice the reserve is free.
- The polyphony report said "the system pages samples out" after the program
  itself had stopped loading to keep it from paging (#25, #26): it now says
  the loading stopped on purpose, and names paging only when the program is
  swapped out (Linux) or macOS reports memory pressure.
- The report's processor line "34 % on average, 100 % at the peak; the whole
  computer 17 %" (#24) is one figure: how busy the render cores were on
  average over the run. The lanes figure says what it means.
- The measurement counted a second with no driver callback measured as clean
  (#24: seven seconds at 90 000 voices with "callback 0 %" after the stream
  stopped gave a limit of 93 700): such a second counts as nothing.
- The Stop List did not scroll past its table with the mouse wheel: at the
  table's edge the wheel now scrolls the window, so the row of buttons comes
  into view.
- The Hauptwerk import's summary opens in a window with scrollbars; the
  alert box cut long ones.
- Linux: the window icon is the hand-tuned 48 px one (the window manager
  scaled the 1024 px picture to a blur); "Install menu entry and icon" also
  writes the 48 px icon into ~/.local/share/pixmaps for window managers
  without an icon-theme lookup (antiX).

### Changed
- The "save first?" question is the usual one: "The configuration has unsaved
  changes. Save them before loading another configuration / quitting?" with
  Save / Don't Save / Cancel (Save As... for an instrument with no file).

## [0.8.135] - 2026-10-20

### Fixed
- Hauptwerk import: a rank several stops play belongs to the stop whose name
  it carries ("Rear: GO. Bombarde 16" to "GO. Bombarde 16"), else to the one
  playing it straight over the whole division, then to the one with the most
  keys - no longer to the first stop in the file (Bellevue: the pedal came
  first and "owned" the Great's Bombarde, Violonbasse and the Positif's
  Doucaine, which then became transmissions of the pedal). A stop with ranks
  of its own is loaded from them whatever it borrows besides (Billerbeck's
  Tuba 16 and Tuba 4 are stops again); a stop with no rank of its own is a
  transmission of the owner it borrows the most keys from (Tuba 8 of the
  Tuba 16, "P. Flute 16" of the "Grosse flute 32", "5. Tuba Ped. 2" of the
  Tuba 4 - before, such a stop was dropped as "borrowing in several ways").
- Hauptwerk import: a floating division - one no keyboard reaches without a
  coupler (Bellevue's "Chamade", played from every keyboard through
  "Bom-Ped/Gt/Pos/Rec 8") - is placed stop by stop where the stop's name says
  ("GO. Trompette en chamade 8" on the Great, "Ped. ..." on the Pedal, "5. ..."
  on V); before, all of them landed in one division.
- The pool of the Stop List listed every stop a second time for sample sets
  whose tremmed recordings lie in sibling folders named after the stop with
  "tr" or "TREM" appended ("02-suchy_Pos_Bourdontr" beside
  "02-suchy_Pos_Bourdon", "HW_Gedackt8TREM"): a tree scan now skips a folder
  named after its sibling or its parent plus "tr"/"trem". "output" joins the
  default Ignored Patterns (the "outputsum"/"outputharm" renderings some sets
  keep under a rank stood in the pool too). A folder a row names explicitly
  is loaded whatever its name (Billerbeck's "Grosse flute 32" lives in TREM
  folders only; the import's report says so).
- A stop the memory stop cut in the middle of its files stood on the grid
  with the pipes loaded so far: it is dropped whole now, named among the
  skipped stops, and stays in the pool.
- macOS: the loading stopped at idle on an 8 GB Mac with "paging already
  (0.43 GB swapped or compressed)" - the compressor holds other programs'
  pages; the rule now counts the growth since the load began (#21).
- The Stop List opened after a configuration load showed the organ before
  it (its perspectives and pool) when it had been left open: the window is
  closed by the load now.
- The measurement's verdict goes into the LIMIT box of the polyphony display
  at once, the caret in it or not.

### Changed
- One-shot stops: the defaults are "Chiff", "Chimes", "Tubular", "Celesta",
  "Harp", "Glockenspiel"; a Hauptwerk import adds the folders of every stop
  the definition plays without release samples (a carillon).
- Names the program makes put a capital after a division abbreviation: "P.
  Trombone 16", "3 Geigenpr 8", "Rec: Hautbois 8" - the row names of a tree
  scan, the aliases from folder names and the Hauptwerk import's aliases.
  Names typed by the user are never touched.
- Memory: the reserve of free memory is 512 MB or a sixteenth of the
  installed memory (768 MB until now - too much of a small one); the system's
  share is 1 GB on a computer of 4 GB and less (1.5 GB or a fifth above).
- The polyphony report names the render cores only, no "of all N logical
  CPUs" (the manual rejects the hyper-threads).
- The buttons of the "save first?" question say what happens: "Save it, then
  load" / "Load and keep the file as it is" / "Load and lose these changes".
- The "Configuration from another computer" message box is gone: the
  activity log notes it (it stood over the import's own report and the
  memory warning). The "Report a problem" message is three lines.
- Bug report form: the "Logs" field (logs.zip) is the first field.

## [0.8.134] - 2026-10-19

### Changed
- macOS: the loading also stops when the kernel itself reports memory
  pressure (its level "warning" or "critical"), the one figure that already
  counts what freeing the inactive pages would give - a user program cannot
  force that freeing (purge needs root and drops the disk cache only). The
  reason is named in the log and the message.

## [0.8.133] - 2026-10-19

### Fixed
- The loading stops in time on every system: besides the free memory
  (which macOS keeps high while its compressor already holds the samples,
  and Linux counts the reclaimable cache into), it stops when the program's
  own footprint reaches the installed memory less the system's share (1.5 GB
  or a fifth), or when the system is paging already (Linux: the program's
  swapped pages; macOS: the compressor) - a 7 GB organ loaded whole on an
  8 GB Mac and on a 7.7 GB Linux laptop and swapped (#17, #19). The memory
  figures (free, held, swapped) are one code for the loading, the merge, the
  RAM column and the measurement report (MemoryInfo.h).
- The warning before a load estimates the memory from the files' own
  format (bits, sample rate, resampling) instead of a flat two thirds: a
  16-bit 44.1 kHz set held 6.9 GB for 5.3 GB of files, the flat rule said 3.7.
- Hauptwerk import: the rows of the Stop List are named after the stop
  folders, as the folders are called ("PED_Trombone", "montre16"; a child of
  a stop folder after its rank folder), the Hauptwerk stop name stays the
  alias. The tree scan's names were joined per rank before ("PED Trombone -
  05-reaSen-PED Trombone ATT SE SUMEM / ..."), as the scan did not know the
  perspectives yet.

## [0.8.132] - 2026-10-19

### Fixed
- Hauptwerk import: a perspective is the word the rank name gives it -
  Direct, Diffuse, Distant, Rear, Dry, Close ... - never a class of synonyms.
  "Front C (distant)" and "Rear" were both read as Rear, two ranks landed in
  one perspective, and the import made a stop folder of sub-stops out of a
  plain four-perspective set (Ashton-under-Lyne, Albion Church). And ranks
  of one stop that still share a label but carry different folder prefixes
  (02-dir22-, 03-dif22-, 04-dis2h-, 05-reaSen-) are told apart by the
  prefix: four prefixes are four perspectives, whatever the names say.

## [0.8.131] - 2026-10-19

### Changed
- Loading stops when the memory is full instead of letting the system page:
  before every stop (and every 32 files of a big one) the free physical
  memory is checked against a reserve (768 MB, or a sixteenth of the
  installed memory on a big machine); below it the loading stops there, the
  instrument is built from the stops loaded so far, and a message names the
  stops left out (they stay in the Stop List without samples). Before, the
  whole organ was loaded whatever the memory, and on an 8 GB Mac with a 7 GB
  organ every stroke and every window update stalled for seconds (#17).
- A Hauptwerk import no longer shows the "Configuration from another
  computer" notice (the configuration is made here and now; the import's
  own report follows the load), so two messages no longer land on top of
  each other.

## [0.8.130] - 2026-10-19

### Added
- Loading a configuration warns when the samples will not fit the memory:
  the WAV bytes of its trees (about two thirds held as 16-bit samples) are
  counted against the free memory, and when they do not fit, the log and a
  message say so - the system would page samples out, and every stroke that
  touches them would stall the sound and the window (#16, #17: a 7 GB organ
  on an 8 GB Mac). The load goes on; the count runs on a thread of its own.

## [0.8.129] - 2026-10-19

### Added
- Hauptwerk import: the definition's general crescendo becomes ours. Hauptwerk
  keeps it as one combination per stage ("Cresc.Comb.1" ... "Cresc.Comb.64",
  Doesburg, Schwerin); the stops each stage draws are found through the
  switch linkages and become our steps (every row on or off at each step, the
  hand registration cancelled as there). More than 60 stages are spread over
  our 60 steps; couplers are not taken.

### Changed
- The polyphony display's RAM column shows whole gigabytes rounded up, the
  unit in its label ("RAM GB"): "1.2 GB" did not fit the cell on a small
  display.

### Fixed
- macOS and Linux: the memory figure (the RAM column, the measurement
  report, the configuration's RAM line) counts what the program holds, the
  pages the system has compressed or swapped out included (macOS: the
  physical footprint Activity Monitor shows; Linux: resident + swap). The
  resident size alone showed 995 MB for an organ of several GB on an 8 GB
  Mac - the rest sat compressed, the very state the column should warn of.

## [0.8.128] - 2026-10-19

### Added
- The polyphony display has a RAM column: the memory the program holds,
  orange when less than a tenth of the installed memory is free.
- Hauptwerk import: the compass of every stop from the definition (its
  StopRank rows, a stop of several pieces as their union): the keys of the
  division outside it are switched off in the stop's voicing - a Cornet from
  c1 up gets no filled pipes below c1.
- Hauptwerk import: the definition's tremulant speed (the middle of its
  range) becomes the tremulant rate of every division whose pipes it
  modulates.

### Changed
- The default master level is -18 dB (it was -20), and a configuration
  without a saved master level (a Hauptwerk import, a hand-made file) keeps
  the default: an absent value read as 0 dB was recalled as the master, far
  too loud.
- A stop folder's children get their own tremulant phase, like the ranks of
  a stop (the rank drift of the division), instead of all of them beating
  together.

## [0.8.127] - 2026-10-19

### Fixed
- Linux (and macOS): the program no longer hangs for good during the
  polyphony measurement on a two-core computer (#15). The audio thread and
  the render worker run as SCHED_FIFO and waited for each other with
  sched_yield, which under FIFO hands the core only to threads of the same
  policy: the window thread starved, and as it drives the measurement's
  strokes the keys stayed down, the load stayed, and nothing ever came
  back. Real-time threads now wait with a short sleep outside Windows, a
  worker on one or two cores does not spin after work, and the watchdog
  releases every key when the window thread has answered nothing for three
  seconds during a measurement (the run is abandoned with a note in the log).
- The measurement report tells how much memory the program holds of the
  installed RAM and how much is free, with a warning when it is tight: a big
  organ on a small computer pages samples out, and a block then stalls on
  reading them back when a stroke touches them (#16: a callback of two
  periods at a handful of voices on an 8 GB Mac with 78 stops).

## [0.8.126] - 2026-10-19

### Fixed
- A route set to "none" (no device) no longer receives voices. Every pipe
  was published to its perspective's route whatever the device; on a route
  without one the voices sat unrendered until they were flushed a second
  later, counted as polyphony all the while. The "8000 voices" of a Core 2
  Duo Mac (#14, the default routes on none and the auxiliary ones on the
  device) were half ghosts that never sounded; the same stimulus on the
  default routes gives 2500, which is what that computer renders. The
  polyphony count and the measurement are honest now, and the control thread
  no longer books voices nobody renders.

### Changed
- x86 processors without AVX2 (Core 2 Duo and the like) render with the SSE2
  kernel by default again. What had made those laptops slower in
  0.8.119-0.8.122 was the thread priority and the spin (fixed in 0.8.123),
  not the kernel: measured with the editor's switch on the same routes, SSE2
  gave 2500 voices against 1700 scalar on a Core 2 Duo Mac (#14) and
  benchmarks 5.1 against 7.7 ns per voice and frame on the Linux one (#13).
  The switch stays for comparing.
- Hauptwerk import: the pipe levels are split in three steps - the median
  of a division's perspective becomes that route's volume (the division
  dialog's audio tab; Hauptwerk has no volume per perspective), the median
  of what is left the stop's volume, the rest the per-pipe voicing.

## [0.8.125] - 2026-10-19

### Changed
- Hauptwerk import: a division of ours is a keyboard, so every Hauptwerk
  division a keyboard plays joins it - the ones it plays only with a ventil
  drawn included (Caen St. Etienne: "Pedal" + "PedalAnches", "GrandOrgue" +
  "GrandOrgueAnches" ...; the import follows the definition's switch
  linkages from the keys to the division inputs). Before, only the
  keyboard's primary division came in: Caen lost its four reed divisions,
  23 of 55 stops.
- Hauptwerk import: a stop with several ranks in ONE perspective (Caen: a
  stereo stop recorded as a left and a right rank, two folders for the same
  perspective) becomes a stop folder whose children carry the folders (one
  per rank, matched across the perspectives by name); before, such a stop
  took the whole division folder and its second rank was dropped. Ranks of
  different perspectives stay one stop with one folder per perspective.
- Hauptwerk import: the configuration is written into an
  `OrganConfigurations` folder beside `OrganDefinitions` and
  `OrganInstallationPackages` (made when needed), where all the imported
  organs are found in one place; before, into the organ's numbered package
  folder. The library root stays `OrganInstallationPackages`, reached by a
  relative path.

## [0.8.124] - 2026-10-18

### Added
- Configuration Editor > Engine > "Interpolation kernel": Automatic (what
  the CPU gets: AVX2, NEON, or scalar on x86 without AVX2) or any kernel
  this computer can run - scalar, SSE2 (every x86-64), AVX2, NEON - by name.
  Takes effect at once, no reload; the polyphony measurement run with each
  tells which renders more pipes on this computer, its report names the
  kernel. A setting of the computer, never of an organ; `ORGAN_KERNEL`
  only sets the Automatic choice for one start.

### Changed
- The filled-pipes cache is on by default (it was off: a reload of a big
  organ computed every filled pipe again, minutes even on a 16-core). The
  activity log's "Copy build" lines say when it is OFF.
- The polyphony measurement climbs faster on a strong computer: a level
  held with the driver callbacks far below the limit goes half the way to
  where the limit would lie by proportion (at most doubling), so a 16-core
  reaches 40 000 pipes in five steps instead of twenty.

### Fixed
- The per-voice profile of the measurement report (bookkeeping, span logic,
  kernel) is read from the CPU's cycle counter (rdtsc, cntvct) instead of
  the system clock: on a Linux laptop with an HPET clock source the six
  clock reads per voice cost about a microsecond each and inflated the
  bookkeeping and span figures of the Core 2 Duo threefold (0.8.123, #11),
  and that time went into the measurement itself.

## [0.8.123] - 2026-10-18

### Fixed
- Two cores render on two threads again - "All physical cores" means all of
  them on every computer (0.8.122 had made it one thread on two-core
  machines; nobody is going to pick threads by hand). The real defect is
  fixed instead: on Linux and macOS the render workers and the control
  thread ran at the priority of the window (Windows had audio priority
  from the start), so on a two-core laptop a worker preempted by the sound
  server or the window held every block up. They now run at audio priority
  (Linux SCHED_FIFO, SCHED_RR as the second try, with a note in the log
  when the system refuses it; macOS a time-constraint thread like
  CoreAudio's). On one or two cores the device thread yields the core
  while it waits for a lane instead of spinning on it, the lanes take
  chunks of at most 12 voices, and the workers spin only briefly after
  work.
- The behaviour of the scalar days is back for processors without AVX2
  (Core 2 Duo and the like): the scalar interpolation kernel instead of the
  four-frame SSE2 one, and outside Windows the render workers wait with a
  thread yield again instead of a pause spin. The SSE2 kernel benchmarks
  faster in isolation (the kernel test still shows it beside the scalar
  one), but the two-core laptops measured less polyphony with 0.8.119 to
  0.8.122, and what counts is the measured organ.

## [0.8.122] - 2026-10-18

### Fixed
- One and two cores: the device thread renders alone again. 0.8.119 gave
  the two-core laptops a second render thread (the default of "all
  physical cores"), and a worker spinning between the blocks took the
  second core from the note bookkeeping, the sound server and the window:
  the Core 2 Duo laptops fell from 1 700 to 1 400 voices with breakups
  (#9, #10). The kernel was not the cause - their own benchmark showed the
  SSE2 kernel faster than the scalar one (4.6-4.9 against 6.7-7.1 ns per
  voice and frame). On few cores the workers also spin only briefly after
  work. "All physical cores" means one thread on such a computer; the
  Configuration Editor says so.
- The polyphony report: no forecast of what another buffer would give (the
  measured runs at 128, 256 and 512 samples did not follow one); the small
  buffer paragraph recommends 256 or 512 instead of claiming the sound
  breaks at a few hundred voices (the Ryzen reached 24 900 at 128), and
  the whole report is shorter.

## [0.8.121] - 2026-10-18

### Fixed
- The Linux build of 0.8.120 (an int64 type mismatch in the render pool
  statistics under GCC); no other change. 0.8.120 was never released.

## [0.8.120] - 2026-10-18

### Changed
- The dynamic tone shelf (the treble following swell, wind and tremulant) is
  folded into the interpolation kernels: a voice under it was rendered into
  a private buffer and split in a second pass that cost as much as the
  kernel itself (measured: 880 ns of 2 200 ns per voice and block on the
  Stellwagen tutti - the wind sag of a tutti puts every voice under the
  shelf). Now the kernel puts (1 - k) of the voice into the output and k
  into the wet buffer itself - the same mathematics, one multiply-add more
  per frame, no second pass. Splice and cubic spans and voices with a
  per-key tone keep the private buffer (rare).
- The polyphony measurement profiles the voices while it runs (a few clock
  reads per voice) and the report says what a voice cost a lane per block:
  bookkeeping, span logic, the kernel, per-key tone filtering - measured on
  the lanes, so the next optimisation is aimed, not guessed.
- The measurement waits for a large organ to load as long as it takes (the
  development hook gave up after two minutes).

## [0.8.119] - 2026-10-18

### Changed
- The interpolation kernels for every processor: the AVX2 kernels were built
  by MSVC only, so Linux, Intel Macs and Apple silicon rendered with the
  scalar code; they now compile with GCC and clang as well (x86-64), a
  four-frame SSE2 kernel serves x86-64 processors without AVX2 (the Core 2
  Duo laptops) and a four-frame NEON kernel Apple silicon and Linux arm64;
  the 16-bit AVX2 kernel reads a 16-frame window with one load instead of
  a gather (slow on AMD). The spin-wait hint of the render workers was a
  thread yield (a system call) outside Windows. The self-test checks every
  kernel of the CPU against the scalar one and benchmarks it; the CI runs
  `--kerneltest` on every platform, Apple silicon included. The Configuration
  Editor names the kernel in use (AVX2, SSE2, NEON, scalar).
- The polyphony report measures where the time went instead of guessing:
  the CPU of the render cores (16 render threads busy on a 32-thread
  processor are 100 % there, 50 % in a task manager), how busy the lanes
  were inside the route jobs, the kernel's speed on this computer from the
  cache and from RAM with the ceiling that gives at this buffer, and the
  callback time of the run split into a fixed part per block and a part per
  voice - from which it says what half, twice and four times the buffer
  would give for this organ. The claim that a doubled buffer nearly doubles
  the polyphony is gone (it did not hold: #8). The progress text shows the
  CPU of the render cores and the lane utilisation every second.
- The measurement plays at -52 dB (was -42: a tutti of 30 000 voices was
  still loud).
- Render threads: the default is every physical core on every computer. A
  setting that is not the default and was never chosen in the Configuration
  Editor of this computer (it came in with a portable configuration of an
  older version - "All logical CPUs - 1" on every machine the Rural Organ
  file was opened on, which left the two-core laptops rendering on ONE
  thread) goes back to the default; a choice made in the editor from now on
  carries a flag and stays.
- Footages below one foot read as fractions ("1/8'", "1/6'", never
  "0.12'"); an alias with a bare number at the end gets the foot mark
  ("I. Quintadeen 8" reads "I. Quintadeen 8'"), transmissions included.
- Merging a second organ switches Temperaments > "Equal at 440 Hz" on: two
  organs rarely stand at one pitch.
- The bug report form's operating system is a text field (GitHub did not
  take the dropdown value from the link).

## [0.8.118] - 2026-10-18

### Fixed
- Hauptwerk import: a stop that plays another stop's ranks shifted (a 4'
  playing the 8' rank an octave up - an extension, or a transmission into
  another division) is now made as a transmission of that stop, with the
  Hauptwerk name as its caption; before, the common folder of the two stops
  came out as the whole division and the division's tree as the whole
  installation package, so the pool filled with every folder of the package
  (tremmed copies included) and stops appeared twice. A stop folder is never
  allowed to hold another stop's folder. "I. Zimbell" was taken for a bell
  noise and left out: noise ranks are now recognised by whole words of the
  rank name (noise, blower, calcant, action, tracker, zimbelstern...). The
  tremmed sibling folders ("II_TR") are ignored by pattern (`*_tr` joins
  `trem`). The rows are named after the folders, as any organ built from
  folders, and the Hauptwerk stop name is the alias shown on the button.
- A portable configuration of an older version could carry its maker's
  render threads ("All logical CPUs - 1"), window places and other settings
  of the computer: loading one now always keeps this computer's own (and
  the "Unpack archive shown once" flag no longer travels in portable files).
- The aliases of the Stop List table were applied when a division was
  loaded but not when a whole configuration was: a stop without an alias in
  the voicing state (a fresh Hauptwerk import) showed its folder name.
- Render threads in the Configuration Editor: the presets a computer cannot
  tell apart are no longer listed (without hyper-threading "All logical
  CPUs" is "All physical cores"); "Render threads for Aggregated WASAPI" is
  shown on Windows only.
- JACK (PipeWire): "Reopen device" reopened the route at 512 frames and
  44.1 kHz instead of the buffer size and rate chosen for it - the fresh,
  not yet running client reported no values and JUCE took defaults, which
  then became the server's clock. The route keeps its own values, and a JACK
  device reports the server's clock until it runs. The audio tab's status
  line says "output latency not reported by the driver" instead of
  "0 samples".
- The polyphony measurement reports the CPU use on macOS as well (process
  and system clocks of the Mach kernel); when the clocks cannot be read it
  says so. The advice no longer suggests Light IR processing when it is
  already on, and tells a computer with one or two cores that the buffer
  size decides more than anything else there.

### Added
- A MIDI keyboard plugged in while the program runs is opened at once (and
  one unplugged let go), so MIDI learn and the divisions see it without a
  restart.
- "Report a problem" fills a "System" field of the GitHub form with the
  computer, the render threads, the configuration and every audio route, so
  the facts are in the issue even before the zip is dragged in (GitHub takes
  files only by drag and drop - no program can attach them).

## [0.8.117] - 2026-10-18

### Added
- Merge another configuration into the loaded organ (right-click Load
  Configuration): an LibreOrgan Sampler `.json` or a Hauptwerk organ definition,
  division by division - its stops as further Stop List rows under the
  existing ones, its trees and voicing with them, new perspectives with their
  routes; shared sample folders, perspectives already set up, the MIDI of
  divisions with stops, couplers, combinations, crescendo, temperament and
  the global settings are left as they are and the message at the end lists
  it all. The added sample folders are sized against the free memory first
  and the merge is refused when they would not fit.
- The polyphony measurement reports the CPU use of the program and of the
  whole computer during the run and says what to do when one core is the
  limit (a larger buffer, fewer routes per device, Light IR, the CPU clock);
  on Linux it names the CPU governor, on Windows the power plan. The
  measurement is also started from the audio tab of a division's Settings
  (Measure polyphony, beside Reopen device; the three buttons are narrower
  and taller).

### Changed
- The Hauptwerk import takes the median of a stop's pipe levels as its
  volume, not the mean: most pipes stand at 0 dB, a few voiced ones must not
  pull the whole stop.

## [0.8.116] - 2026-10-18

### Added
- Load Configuration opens Hauptwerk organ definitions
  (`<organ>.Organ_Hauptwerk_xml`): the divisions in keyboard order with
  their key ranges, the stops' sample folders as the divisions' trees, the
  perspectives from the rank names as perspective patterns, and the
  per-pipe level adjustments as the voicing (averaged over the perspectives;
  the mean as the stop's volume, the rest per key). Couplers, combinations,
  tremulants, wind and displays are ignored; tremmed samples are left out;
  encrypted sets (`.hbw`) are refused. The configuration is written into
  the organ's installation package beside the samples and saved again with
  the voicing once the folders are loaded. Every stop of the definition
  becomes a row of the Stop List with its own name and one folder per
  perspective - ranks spread over several installation packages (the rear
  perspective in its own) are the perspectives of one stop. A pedal without
  stops (a demo) keeps division P.; an organ without a pedal leaves it
  empty. Compacted and plain ODFs alike; a development check of a file
  without the GUI: `LibreOrgan Sampler --hauptwerk "<file>"`.

## [0.8.115] - 2026-10-18

### Fixed
- The polyphony measurement counts the real peak: the engine now keeps the
  most voices sounding at once (every change counted), and the measurement
  takes that peak for every second instead of a value sampled at the
  strokes - which missed the moment a stroke's attacks sounded over the
  releases of the last one, the very peak the limit is compared with (a dry
  set showed a PEAK about twice the sampled value). The PEAK field of the
  main window uses the same counter.

## [0.8.114] - 2026-10-17

### Fixed
- Unpack archive: the window is no longer modal, so a file chooser opened
  from it keeps the focus (on Linux the modal window took it back at every
  click; 0.8.113 hid the window meanwhile, which on Windows hid the chooser
  with it). A second press of the top-bar button brings the open window to
  the front.
- Polyphony measurement: a level that breaks up after its clean seconds is
  not clean - the best clean second of the level before it counts, and the
  narrowing down continues between that level and the broken one (a Core 2
  Duo laptop: 610 voices clean for three seconds, then 102 % of the period
  at the same 610; the report called 610 both fine and broken and the run
  stopped there).
- The question whether to save before quitting or loading another
  configuration is tied to the main window and kept on top of it: a window
  manager could leave it behind the main window, unseen.

## [0.8.113] - 2026-10-17

### Changed
- The polyphony measurement gets closer on weak computers: it narrows down
  between the clean and the failing level up to five times by keys while
  the gap is more than a tenth, also when no target was ever held (the clean
  seconds on the way up count), and when the keys cannot be split any
  further it narrows down by stops - a share of the registration at the
  failing number of keys, halved towards the clean side, up to four times.
  When the clean and the failing level differ in the rate (every key was
  down already), the rate between them is split first (4 and 8 strikes a
  second give 6, then 5 or 7). A level whose callbacks stay between 85 and
  100 % of the period for two seconds - not clean, not a breakup - now
  counts as a failure and the run narrows down below it instead of climbing
  on into the breakup (a run that was clean at 2 756 voices and broke at
  3 915 settled for 2 700 without looking between). A result below 1 000
  voices is taken as measured, no longer rounded down to fifties (clean at
  474, broken at 742 used to give 450; the truth may be 625).
- The measurement strikes every division over its own compass (the pedal
  from its lowest key) and uses no couplers any more - the octave couplers
  tripled the voices in one step, too coarse a step on a weak computer; every
  division is struck itself, so none is needed.
- Unpack archive on Linux: the window steps aside while a file chooser is
  open and comes back in front when it closes (it used to push itself in
  front of the chooser at every click).

## [0.8.112] - 2026-10-17

### Changed
- Unpack archive unpacks several RAR archives at once: Browse... selects
  them together (Ctrl or Shift), or their paths go one per line; they are
  unpacked one after another into the chosen folder with one progress bar
  and one report. The top-bar button is shown by default - it is the first
  thing a newcomer needs.
- The release page: one line per system, the unpacking in bold, the demo
  and the organ configurations as links; README starts with the downloads
  (Releases, Rural Organ demo, "Configurations, Organs").

## [0.8.111] - 2026-10-17

### Changed
- "A stop" is every button of the grid - stops, transmissions, extensions and
  stop folders with a sound - wherever stops are counted or switched: the
  polyphony measurement's retreat (half of every division's stops off when
  no second is clean) switched only the stops with samples of their own and
  left the transmissions and extensions playing; it now halves the grid of
  every division. The measurement's summary counts the stops the same way
  and says how many convolutions the IR routes really take (routes of one
  device with the same channels and IR settings are convolved once).
- Unpack archive is one window: the archive at the top (Browse... or a pasted
  path), the folder to unpack into under it (proposed: the archive's folder),
  then Unpack - instead of two bare file dialogs.
- Configuration Editor: a button is never wider than its caption needs (150
  px), and the top-bar switches have their button on the same row.
- Windows and dialogs keep 2 % of the screen's height free above and below
  (the taskbar, dock or panel already taken off), and the fit is checked
  again shortly after a window opens - the title bar stays visible and
  draggable on small screens, a tall dialog is shrunk instead of centred
  off the screen.

## [0.8.110] - 2026-10-17

### Changed
- The releases carry the native archive of each system instead of bare
  executables: `LibreOrgan-windows.zip` (with `LibreOrgan.exe` inside),
  `LibreOrgan-macos.zip` and `LibreOrgan-macos-10.11-intel.zip` (the app
  bundle, as before) and `LibreOrgan-linux-x86_64.tar.gz`, which keeps the
  executable bit - no `chmod +x` after unpacking. README, website and manual
  say so.
- The engine self-test's division swap check expected the old keyboard to
  be silent after the swap; with two or more real divisions it carries the
  stops of division 1, which is right - the check reported WRONG for the
  engine's correct behaviour. It now expects what division 1 had.

## [0.8.109] - 2026-10-17

### Added
- Shared IR processing: routes rendered by the same audio device to the same
  output channels with the same IR settings (file, dry/wet, wet volume, high
  and low cut, pre-delay, decay, fade-out) are convolved once. Convolution is
  linear, so the sum of the routes' wet signals equals the wet of their summed
  dry signals - the sound is the same, the work of the convolution is paid
  once per group instead of once per route (Rural Organ's three divisions on
  one device: six convolutions become two). The first route of a group (by
  route order) owns the engines, the others hand their dry block over to it in
  the device's callback and the last one starts the convolution; the previous
  block's wet of the whole group comes out with the first route. A route
  whose settings differ in anything keeps its own convolution, as before;
  every change of a route's device, channels or IR settings regroups. The
  IR caption of a route that rides on another's convolution says "(shared)",
  its tooltip which route; the Configuration Editor's "IR reverbs now" line
  and the activity log count routes and convolutions.

## [0.8.108] - 2026-10-17

### Fixed
- The CMake builds (macOS, Linux and the CI's Windows build) of 0.8.106 and
  0.8.107 failed: the Windows build lacked `bcrypt` for libarchive's random
  numbers, the Linux build tripped over an explicit `jmax<int64>` that GCC
  resolved to juce_dsp's SIMD overload. The Rural Organ demo is a RAR
  archive now (`RuralOrgan.rar`, about 700 MB, with the configuration saved
  by 0.8.98) - the program unpacks it itself.

## [0.8.107] - 2026-10-17

### Fixed
- Every dialog (Divisions, Stop List, Couplers, Temperaments, Crescendo, the
  reverb tone, the second window) is kept inside the screen's work area like
  the main window: the frame is read back once the dialog shows and shrunk
  or moved until the title bar and the close button are visible. The
  activity log records it.
- Polyphony measurement on a computer where the sound breaks up at the very
  first strike (no clean second at all): the measurement no longer sets
  "half of the failing level" (200 voices after a breakup at 42 made no
  sense). It retreats - the octave couplers off, half of every division's
  engaged stops switched off - and climbs again from one key, up to five
  times (down to a thirty-second of the stops) until a second stays clean;
  the report says with how many stops it measured.

## [0.8.106] - 2026-10-17

### Added
- "Unpack archive" (top bar, hidden by default; Configuration Editor >
  Console shows it or presses it): a RAR archive of sample folders - RAR 4
  and RAR 5, the form most sample folders come in - is unpacked by the
  program into a folder of your choice, with progress and cancel, for the
  computers without an unpacker of their own (macOS). libarchive 3.8.9 (BSD
  licence) does the reading; it is a git submodule, built from source by
  CMake and linked prebuilt by the Visual Studio project. Manual: "Unpacking
  sample archives (RAR)" in chapter 1.4.
- Every top-bar button can be pressed in Configuration Editor > Console as
  well, beside its show/hide toggle - no need to put a button on the top bar
  to use it.

### Fixed
- The README written beside a portable configuration said the default
  route was unused: its device lives at the division level, not in the
  route list.

## [0.8.105] - 2026-10-17

### Fixed
- The main window on a small screen (an old laptop, a 1280 x 800 MacBook):
  it could come up taller than the screen, centred by the window system
  with the title bar and the close button off the top. After placing the
  window the program now reads back where the window system put its frame
  and shrinks and moves it until the whole frame is inside the work area;
  the activity log records the screen, the interface size and the result.
- The automatic switch of the IR reverbs to Light processing is silent:
  no dialog, only the activity log and Configuration Editor > Engine say it.

## [0.8.104] - 2026-10-16

### Added
- IR processing for weak computers (Configuration Editor > Engine > "IR
  processing": Automatic, Full, Light). Full convolves the IR as it is -
  heavy on memory traffic: a 7 s true stereo IR on six routes (Rural Organ
  with its auxiliary routes) streams over 3 GB/s, and an old laptop
  crackled at 48 voices whatever the buffer. Light runs the convolution at
  a quarter of the sample rate (half when the wet high cut lies above
  2.5 kHz), trims the IR where its energy has fallen 60 dB and reduces a true
  stereo IR to its direct channels - a fraction of the work, the same room,
  a little less air in the top. Automatic (default) measures every reverb
  when it is built and chooses Light when the routes' reverbs would take
  more than 18 % of a render thread (35 % for a single route), or when a
  convolution falls behind its period twelve times in a row while playing;
  the choice is remembered for this computer (not in a portable
  configuration) and Full returns when it would clearly fit. The
  measurements and choices are in the activity log; the self-test reports
  the cost (`ORGAN_IR_LIGHT=1` runs it in Light). The choice is made 1.5 s
  after a load and looked at again every 5 s when a reverb was built since.

## [0.8.102] - 2026-10-16

### Fixed
- Polyphony measurement on a computer that never reaches the 2000-voice
  target (issue #4: Core 2 Duo, clean seconds at 1600 voices, breakup at
  1931, limit set to 900): only a held target counted as "clean", so the
  limit fell to half of the failing level. Every clean second on the way up
  now counts - its voices scaled to 80 % of the period when the longest
  callback took more - and the limit is the best of them; below 1000 voices
  the limit is rounded to fifties, not hundreds. The report says which second
  it was and why.

## [0.8.101] - 2026-10-16

### Fixed
- Crash with a device buffer above 1024 samples on a route with an IR reverb
  (issue #3: macOS 10.13, RME Fireface UFX at 2048, Rural Organ): the
  hand-over buffers of the convolution held 1024 samples but received the
  whole device block, which overran the heap - the crash in the convolution,
  and the corrupted heap behind the earlier crashes while loading a
  configuration. The buffers now hold 4096 samples (the engine's maximum
  block); a larger block stays dry, and the audio callback turns blocks
  beyond 4096 samples into silence instead of overrunning anything.

## [0.8.100] - 2026-10-16

### Fixed
- A crash while an audio device was being opened (a buffer size the driver
  cannot take, for example) locked the program out: every start crashed
  again. Now a marker is written while a device opens; if it is still there
  at the next start, that device is opened with the default buffer (512) and
  rate (48 kHz) once, and a message says so.

### Added
- The audio tab shows what the driver really runs: device, buffer size in
  samples and milliseconds, sample rate and output latency ("Running: ...").
- The manual (8.8) says what each build needs (Windows 10/11; macOS 11 or
  10.11 on Intel; Linux with glibc 2.38) and where the settings, the
  activity log and the crash reports are on each system - macOS:
  `~/Library/LibreOrgan`. The website and the release say the same.

## [0.8.99] - 2026-10-16

### Fixed
- Report a problem: when GitHub asked for a sign-in (or a new account) and
  then landed on another page, the filled-in form was lost. The message
  after the report now stays open with *Open the GitHub form* (opens it
  again, filled in, as often as needed) and *Open the report folder*, and
  the folder holds `Report on GitHub.html` with the same link.

## [0.8.98] - 2026-10-15

### Changed
- Publishing a configuration goes through the "Organ configuration" form on
  GitHub (the web upload is for collaborators only): a robot takes the
  attached zip and README from the form, checks them and proposes them as a
  pull request. The README's hidden note, the manual and the website say so.

## [0.8.97] - 2026-10-15

### Changed
- The README written beside a portable configuration starts with a hidden
  note saying what to fill in - the organ, the producer and product of the
  samples with the link to the page where the sample folders are bought or
  downloaded, the author's name - and where to upload the two files.
- Manual, "Portable configuration": publishing needs no Git - the zip and
  the README are dragged onto the repository's upload page, GitHub opens the
  pull request; after the merge the organ gets its folder and its line of
  `libreorgans/INDEX.md` automatically.

## [0.8.96] - 2026-10-15

### Changed
- Saving a portable configuration also writes `<name>.zip` (the `.json`
  inside) for publishing: a zip is downloaded from GitHub with one click, a
  bare `.json` opens as text. The README written with it links to that zip.
  The `libreorgans/` folder takes the zip and the README only; the list
  of all organs is `libreorgans/INDEX.md` (divisions, Stop List rows,
  perspectives), written automatically after each change. Nothing of this
  on the website any more.

## [0.8.95] - 2026-10-15

### Changed
- Organ configurations are downloaded from the website's "Organ
  configurations" section (one zip per configuration with the `.json` and
  its README, packed when the site is deployed), not from a release: the
  release page only links to that section. The README a portable
  configuration is saved with points its Download line there.

## [0.8.94] - 2026-10-15

### Added
- Saving a portable configuration also writes `<name>.README.md` beside it:
  the README for publishing the configuration in the project's
  `libreorgans/` folder, complete but for the organ, the samples and the
  author - the perspectives, the folders the configuration expects, the
  routes, the version and the Stop List table in the order of the grid with
  the buttons' captions (transmissions and extensions included, the rows
  nested in stop folders counted in the folder's numeral).
- Development hooks `ORGAN_DUMP_STOPLIST=<file>` (the Stop List table alone)
  and `ORGAN_LOAD_CONFIGURATION=<file>` together with it or with
  `ORGAN_SAVE_PORTABLE` (loads the configuration first); both wait for the
  loading to finish instead of a fixed 25 s.
- `libreorgans/`: every configuration is attached to the permanent
  release "configurations" on each push, so the `.json` downloads as a file
  instead of opening as text in the browser.

## [0.8.93] - 2026-10-15

### Fixed
- Intel macOS build (10.11+): the start failed on macOS 10.12/10.13 with
  "dyld: Symbol not found: std::__1::bad_function_call::~bad_function_call"
  (earlier: `std::__1::__hash_memory`). The test build had libc++'s
  availability checks switched off, so its headers assumed every symbol of
  the build machine's libc++ in the old dylib. The checks are on again; the
  aligned new/delete still come from `AlignedNew.cpp`.
- macOS icon: the 16 and 32 px entries of the icns were PNG data in the
  `icp4`/`icp5` types, which the Finder of macOS 10.7-10.13 renders as pixel
  garbage. The icns now carries the classic RLE entries with masks for 16,
  32, 48 and 128 px and PNG entries from 128 px up (`Tools/make_icns.py`,
  pure Python).

### Added
- `libreorgans/stralsund-jakobi-wegscheider`: the portable configuration
  of the Wegscheider organ of St. Jakobi, Stralsund (Sonus Paradisi
  recordings, packages 003135 and 003136) with its README.

## [0.8.92] - 2026-10-15

### Fixed
- Recalling a combination, a crescendo step or a configuration's registration
  no longer replaces a stop's transmission list with the snapshot stored in
  it: a combination saved before transmissions were grouped under a stop
  folder wiped them on recall (the Stralsund "Vox Humana Cornet" and "Pedal
  Cornet" folders lost their rows this way). A registration now sets the
  on/off states only; the list belongs to the Stop List and the voicing
  state. The snapshot is adopted only for a stop without any transmissions
  (older files). Differences are noted in the activity log.
- The voicing state keeps the entries of stops the engine could not build
  (folders not found on this machine, a tree not loaded): they are written
  back unchanged on the next save instead of being dropped with their
  transmissions. The Linux load that missed three pedal stops erased the
  "Pedal Cornet" transmissions this way.
- A voicing entry is matched to its stop by name and division; the saved
  primary perspective decides only among several stops of that name, so a
  changed primary perspective no longer leaves a stop unvoiced (and its
  transmissions dropped on the next save).

## [0.8.91] - 2026-10-15

### Fixed
- The mouse wheel scrolls the stop workspace everywhere except inside the
  rectangle of an open voicing (it scrolled nowhere in a division column
  with a voicing open).
- A stop folder's button lights and darkens its children's buttons with it
  (the children played but kept their colour); each child can still be
  switched alone.

### Added
- One snapshot of the settings a day (`settings-YYYY-MM-DD.json` beside
  settings.json, seven kept) and a `.bak` of every configuration file that
  is overwritten, so a lost stop folder or table row can be found again.
- The project's standing rules (icons, versions, paths, releases) written
  down at the repository root for every working session.

## [0.8.90] - 2026-10-15

### Fixed
- Icons: Windows and macOS now get the icon set as drawn per size - the
  hand-tuned small icons (16 to 128: outlines, the smallest with thick
  pipes) and the picture at 256 to 1024 - instead of JUCE's rescaling of
  two of them, which gave Windows a blurred icon and macOS a broken one.
  The Windows .ico and a macOS .icns are in the repository and replace the
  generated ones at configure time; the Visual Studio export copies the .ico
  as well. (0.8.89, which put the old grey artwork back, is withdrawn.)

## [0.8.88] - 2026-10-14

### Fixed
- The macOS builds did not start on macOS 10.12 ("DYLD, Symbol missing"):
  the program imported std::__hash_memory, which Apple's C++ library has
  only from macOS 15. The program brings its own now; this should make the
  Intel build start on 10.11 to 10.14 and the main build on every macOS 11.

### Changed
- Manual, Linux realtime: two more checks (the limits file, and `ps` showing
  the program's realtime thread).

## [0.8.85] - 2026-10-14

### Changed
- Manual, "Audio on Linux": step 3, the realtime permission - why the audio
  thread needs it, how to check (`ulimit -r`, `groups`), and the two
  commands that grant it (the audio group and its rtprio/memlock limits).

## [0.8.84] - 2026-10-14

### Changed
- Linux, ALSA: the audio thread is raised to realtime (SCHED_FIFO) at its
  first callback, as PipeWire's thread under JACK already is; JUCE's ALSA
  thread ran at an ordinary priority, which cost polyphony against JACK on
  the same card. The activity log says whether the system allowed it (the
  audio group's rtprio limit).

## [0.8.83] - 2026-10-14

### Added
- The polyphony report lists every audio route with its driver, device,
  buffer size and sample rate, and says when the routes differ.

### Changed
- Linux: a route can move from JACK to ALSA on the same card - PipeWire
  holds the card for a few seconds after the last JACK client left; the
  ALSA entry stays listed meanwhile and the program waits up to seven
  seconds for the card when it is chosen (so far the choice ended as none).
- macOS: the main build is for Apple silicon on macOS 11 Big Sur or newer,
  the Intel build for macOS 10.11 El Capitan or newer; said so on the
  website, in the README, the release and the manual. The 10.10 experiment
  did not run on a Yosemite Mac and is withdrawn.

## [0.8.82] - 2026-10-14

### Changed
- The macOS 10.10 experiment: the SDK's maximum version is defined beside
  the minimum, which the previous define had silenced. The 10.11 Intel build
  of 0.8.81 compiled and is part of every release.

## [0.8.81] - 2026-10-14

### Changed
- The Intel Mac builds: aligned allocation switched on explicitly for the
  compiler (it refuses it below 10.13 otherwise); the 10.10 experiment keeps
  the project's deployment target at 10.11 for JUCE's helper tool and
  compiles and links the program itself for 10.10.

## [0.8.80] - 2026-10-14

### Changed
- The Intel Mac builds: the program brings its own aligned new/delete on the
  Mac (the system library has them only from 10.13) and the library's
  availability checks are off for those builds; the 10.10 experiment tells
  JUCE's version check 10.11. Both remain untested by the project.

## [0.8.79] - 2026-10-14

### Fixed
- The folder scan of 0.8.60 used std::filesystem, which Apple's library
  offers only from macOS 10.15: on Linux and macOS it now reads directories
  with the POSIX calls (same speed, no stat per file), so the build for old
  Intel Macs compiles. Its target is macOS 10.11, the lowest JUCE allows.

## [0.8.78] - 2026-10-14

### Changed
- Manual 5.6 rewritten per operating system: "Audio on Windows" (ASIO,
  Windows Audio, Aggregated WASAPI), "Audio on Linux" from the user's side
  (what PipeWire does with the cards, the Pro Audio profile step by step in
  KDE, GNOME and pavucontrol, the packages to install with the exact
  commands per distribution, the JACK and ALSA kinds and when to use which),
  "Audio on macOS" (to be continued). The buffer and the sample rate rules
  stay in the common part.
- CI: an untested build for old Intel Macs from macOS 10.12 on
  (`LibreOrgan-macos-10.12-intel.zip`) beside the current macOS build; it
  does not block the release when the toolchain refuses it.

## [0.8.77] - 2026-10-14

### Fixed
- A portable configuration opened its "default" devices at 44.1 kHz: the
  portable file dropped the sample rate and buffer size with the device.
  They travel with the configuration now (they are the organ's, not the
  computer's), and a state without them opens at 48 kHz and 512 samples
  (ASIO keeps its panel's size, JACK the server's clock) - also for the
  Rural Organ package saved earlier.

### Changed
- The Rural Organ is described by what its grid shows: 24 stops.

## [0.8.76] - 2026-10-14

### Changed
- A device opened for the first time, or chosen for a route that had none,
  runs at the loading rate of 48 kHz when it offers it (ALSA opened at
  44.1 kHz); a device that cannot takes its own default. The polyphony
  report asks for a buffer of 512 samples, or 256 at the least.
- Website: the version it shows comes from site/config.js, which had stayed
  at 0.8.49; bumped with every release from now on.

## [0.8.75] - 2026-10-14

### Changed
- Website, README and manual: "one folder per stop, its pipes as WAV files"
  - a pipe may have several files, played in turn (round robin); the old
  "one recording per pipe" denied that.

## [0.8.74] - 2026-10-14

### Changed
- Polyphony measurement: a buffer below 256 samples on any route is now the
  one and only advice - set it to 512 and measure again (at 64 samples the
  sound broke at 200 voices and the report blamed the IRs). 512 samples is
  the default buffer of a device opened for the first time (ASIO keeps its
  control panel's size, JACK the server's shared clock). The manual says why.

## [0.8.73] - 2026-10-14

### Changed
- Pictures: the mouth slit is exactly as wide as the lips (sharp sheet
  edges); the lower lip has no vertical seams, only the soldered rim along
  its rounded bottom.

## [0.8.72] - 2026-10-14

### Changed
- Pictures: the upper lips exactly as rendered (their reflections back, the
  darkening of 0.8.70/0.8.71 withdrawn); the mouth slit - the hole into the
  pipe between the lips - is dark across its whole width, its ends included;
  the lower lip is the rendered plate with its soldered seam, laid over the
  smooth cone of the foot.

## [0.8.71] - 2026-10-14

### Changed
- Pictures: the inside of the mouth cut-out is dark throughout, up to the
  rim's inner line on both sides and up to the apex - no reflections inside
  the mouth. All six pictures and the two largest icons.

## [0.8.70] - 2026-10-14

### Changed
- Pictures: the inside of the mouth cut-out gets no light - the highlight on
  its left inner wall is gone (the wall mirrors the dark right one); the lower
  lip is a flat sheet with only a thin soldered seam on its rounded edge, no
  inward bevel. The flame-shaped lips are built from this base too.

## [0.8.69] - 2026-10-14

### Changed
- Pictures: the upper lip's bevelled rim ends at the top edge of the mouth
  slit; beside the slit the cut cylinder continues bare, with a sharp edge and
  no soldered rim (nothing is soldered around the mouth). The flame-shaped
  lips have their rim drawn in one piece down to the slit, without the seam
  at the shoulders of 0.8.68.

## [0.8.68] - 2026-10-14

### Changed
- Pictures, made anew once more: the upper lip's bevelled rim ends exactly at
  the bottom edge of the mouth slit; below it the lower lip is a raised plate
  with its own edge, laid over the smooth cone of the foot. Six pictures at
  random on the website: the three upper lips as before and three
  flame-shaped ones with the rim's own bevel and the recess's shading, the pipe
  body straight behind them. The two largest icons follow the main picture.

## [0.8.67] - 2026-10-14

### Changed
- Pictures: the three upper lips as they were (the pointed arch and the two
  variants), every foot one smooth cone from the mouth slit to the soldered
  tip, and the raised lower lip with its rounded rim back over the cone, with
  its shadow. The flame-shaped lips of 0.8.65 and 0.8.66 are withdrawn: their
  rims and shading were not photorealistic. The two largest icons follow the
  main picture.

## [0.8.66] - 2026-10-14

### Changed
- Pictures and the two largest icons, made anew: the foot of every pipe is one
  smooth cone from the bottom edge of the mouth slit down to the soldered tip,
  without any edge on it (0.8.65 had narrowed the foot but left the old rim
  and its shadow on the cone, on the middle pipe only). The flame-shaped lips
  no longer show the old pointed lip through them; the pipe body behind every
  lip is straight.

## [0.8.65] - 2026-10-14

### Changed
- Pictures: the middle pipe's foot now starts at the bottom edge of the mouth
  cut-out (the top edge of the lower lip), as a pipe is built; the cylinder
  no longer runs on below the mouth. Done in every website picture and in the
  two largest icons (1024 and 256), which are now the website picture on its
  dark background with rounded corners; the small icons are untouched.
- Website: six pictures at random - three upper lips as before and three
  flame-shaped ones (leaning left, tall and slender, leaning right), the pipe
  body straight in all of them.
- Linux audio tab: the button in the place of "Driver Control Panel" is one
  latching button, "List unusable devices too" / "Unusable devices listed -
  hide them", pressed while the devices that cannot be opened are listed. It
  shows the one shared state on every tab and device type, and rescans at
  once; the checkbox drawn over it in 0.8.64 is gone. Pressed, JACK lists
  every client too.

## [0.8.64] - 2026-10-14

### Changed
- Linux, ALSA: a card that PipeWire holds for one of this program's own JACK
  routes (the probe says "busy" because of us) stays in the list - the
  Komplete Audio 6 vanished from ALSA while a JACK route played through it.
- Linux: the audio tab has the switch "List unusable devices too" where
  Windows has the driver control panel button; it rescans at once. The
  switch in the settings editor stays.
- Website: the pipes picture is one of four at random on every visit - the
  middle pipe's upper lip differs, the fourth is a flame-shaped lip in the
  manner of Tangermuende.

## [0.8.63] - 2026-10-14

### Fixed
- Linux, JACK: a buffer size or rate chosen in the audio tab took five
  seconds (a probe that never saw the new clock) and the client was opened
  twice too early. The client is now opened and its buffer size awaited (a
  fresh client learns it a moment after activation); one that got the old
  size is opened again. Measured: 512 frames on two JACK routes, the other
  route reopened by itself, no stall.

## [0.8.62] - 2026-10-14

### Added
- The settings of a feature by right-click where the feature sits: the swell
  bar's menu has "Swell settings..." (maximum attenuation, shutter inertia,
  harmonic filter), the Tremulant button's menu "Tremulant settings..."
  (rate, depth, drift, volume per cent, harmonic filter and phase), and a
  right-click on a division header's background offers the swell, tremulant
  and wind settings of the division, the Divisions dialog and the
  Configuration Editor. Small dialogs with the same rows as the editor, in
  effect at once; the editor is rebuilt when such a dialog closes.

## [0.8.61] - 2026-10-14

### Fixed
- Linux, JACK through PipeWire: the buffer size and sample rate are chosen in
  the usual boxes of the audio tab (the extra "PipeWire buffer / rate" row of
  0.8.59 is gone). The choice is handed to PipeWire, the program waits until
  the server runs the new clock and opens the route only then; the other JACK
  routes reopen at the new size by themselves. In 0.8.59 the route was
  reopened while PipeWire was still changing its quantum: the client got a
  buffer of 1 frame and millions of empty callbacks a second, which stalled
  the whole computer. A client that reports such a buffer is now thrown away
  and tried again, and an empty callback returns at once.
- Linux, ALSA: instead of hiding every card device while a sound server
  runs, each device is tried when the list is made and only those that
  cannot be opened (held by PipeWire or another program) are left out. A
  card's S/PDIF or HDMI entry that opens with all its channels stays listed.

## [0.8.60] - 2026-10-14

### Fixed
- The Stop List took many seconds to open with the samples on an NTFS disk
  under Linux: the folder scan asked the size and times of every sample file
  (30 000 files, a millisecond each on the FUSE mount), three times over. The
  scan now lists directories and names only; the same scan runs when an organ
  loads.

## [0.8.59] - 2026-10-14

### Added
- Linux, JACK through PipeWire: the audio tab of a JACK route has the row
  "PipeWire buffer / rate": PipeWire's buffer size (quantum) and sample rate,
  the same for every JACK route and every other program; a choice sets them
  with pw-metadata and reopens the JACK devices of all routes.
- Linux: the settings editor's "Audio devices: list also the ALSA devices of
  the cards the sound server holds" (off by default, see Fixed).
- The activity log notes how long the Stop List took to prepare and to show;
  ORGAN_OPEN_STOP_LIST=<seconds> opens it that long after the start.

### Fixed
- Linux, ALSA: the cards' own devices ("Direct hardware device", "IEC958",
  HDMI), which PipeWire holds and which therefore gave no channels or 'none',
  are no longer listed (the settings editor can list them). "PipeWire Sound
  Server" and "Default ALSA Output" offer their two real channels, not 64.
- A device chosen for a route no longer jumps to 44.1 kHz: the route keeps
  the rate it ran at when the new device offers it. "Set for all" copies the
  rate the device really runs at (the manual says so now).
- Configurations saved on Linux or macOS: the library root was computed per
  "drive" with the Windows rule, so every tree was a drive of its own and the
  root became the parent of one tree; the other trees were written relative
  to that wrong root and their stops were gone after a reload (pedal stops of
  the Stop List not on the grid, Apply dropping more). One root for all trees.
- Folder names from a configuration written on Windows are found on Linux
  and macOS regardless of case ("Ped_octave4" against "Ped_Octave4").
- Website: the ring on each pipe foot sits near the tip.

## [0.8.58] - 2026-10-13

### Fixed
- Linux: the menu entry written by "Install menu entry and icon" had Windows
  line endings, which makes a .desktop file invalid - KDE and GNOME ignored
  it. Written with Unix line endings now, the KDE menu cache rebuilt, and the
  message says where the entry is (the application menu, type "Organ";
  Multimedia group).

## [0.8.57] - 2026-10-13

### Changed
- Manual, "Audio on Linux": the "Pro Audio" profile of a sound card (system
  settings) hands every channel of the card to the program as a port of its
  own, unmixed, under the card's name - the setting to make for the interface
  the organ plays through.

## [0.8.56] - 2026-10-13

### Fixed
- Linux: the JACK device list showed PipeWire's MIDI bridges and MIDI devices
  ("Midi-Bridge", "BLE MIDI 1") as if they were sound devices - a route moved
  there ran with a buffer of one frame. Only clients with audio ports are
  listed.
- Linux and macOS: the icon in every size is the hand-tuned image of the
  Windows icon (16-256 px from the .ico, 512 from the original), not a
  downscale; the menu entry, the dock and the macOS bundle use them.
- The activity log lists every audio device type with its devices at start.
- A route with every output channel unticked went on playing through
  channels 1-2 (the engine fell back to them). No channel is none: the route
  is silent.

## [0.8.55] - 2026-10-13

### Fixed
- No configuration carries an absolute path where a relative one exists any
  more - portable or not. The pool of folder trees is stored relative to the
  library root ("Samply", "003136/pipe/HW"), the IRs by their relative paths,
  and both are resolved against the configuration file on load (a tree
  outside the library root, on another disk, keeps its absolute path and is
  tried last). Before, the pool and the IRs kept the paths of the computer
  that saved the file; on Linux and macOS those are no paths at all, so a
  configuration from Windows loaded with an empty pool - the Rural Organ
  package found no stop. The package and the published configurations are
  rebuilt.

## [0.8.53] - 2026-10-13

### Fixed
- Relative paths inside a configuration (the trees below the library root,
  the stop folders of the tables, the IRs) were written with "\" and did not
  resolve on Linux and macOS, where "\" is an ordinary character - a
  configuration from Windows, the Rural Organ package included, found its
  tree but none of the folders in it. Paths are now stored with "/" on every
  platform and normalised when read. The Rural Organ package is rebuilt (its
  zip, made on Windows, had "\" in the entry names as well and unpacked flat
  on Linux).
- Linux: the ALSA device list was drowned in the templates ALSA advertises
  for every card (surround 4.0 ... 7.1, front, rear, dmix), none of which can
  be opened while PipeWire holds the card; they are hidden now.

### Added
- "Replace ... with a folder on this computer..." on the missing-tree notice
  of a division header, and "Replace ... with another folder..." in the Stop
  List's Unload folder menu: a tree is taken from another folder whatever
  its name; its rows keep their folders and the divisions reload.
- Linux: JACK through PipeWire. The program loads PipeWire's JACK library at
  start, so the JACK device type lists every output of every card with no
  separate server; the manual's "Audio on Linux" explains the setup.
- The window carries the program's icon on every platform (Linux title bar
  and task bar, macOS dock), and the Configuration Editor's "Install menu
  entry and icon" (Linux) writes a .desktop entry and the icon in every size
  under ~/.local/share.

## [0.8.52] - 2026-10-13

### Fixed
- A portable configuration dropped the auxiliary routes (and their rear
  reverbs) - wrong: every route that has a device, the auxiliary ones
  included, now plays through the default sound device of the computer that
  loads it, with its reverb; only a route that was none stays none. The
  route states say `deviceType="default"`, which stands for the computer's
  own driver type (Windows Audio, CoreAudio, ALSA), so the same file works
  on every platform. The Rural Organ package is rebuilt with it.

## [0.8.51] - 2026-10-13

### Added
- "For another computer (sharing)" in the Save Configuration box: the
  configuration carries the organ only - no MIDI devices, no audio devices
  or channels (every route on channels 1-2, the auxiliary routes none), no
  render-thread, interface-size, window, cache or measured-polyphony
  settings, no unused folder trees. Loaded elsewhere it plays through the
  default sound device, keeps that computer's own interface and thread
  settings, and a message says what to set up (MIDI, audio tabs, measure,
  save). Published configurations are saved this way.
- Rural Organ: a small demo organ (dry recordings of three divisions with IR
  reverb) with its sample folders and a shared configuration, downloadable
  from the website - the only package that ever carries samples.
- An IR inside the sample library is also stored relative to the library
  root, so it is found wherever the library is (a shared package).

### Changed
- "Aliases from folders" writes the alias with a capital first letter
  ("Fletna 8'"): the labels of a grid look even that way.
- Every build on GitHub is marked pre-release (for testers) until the first
  release the project is satisfied with.

## [0.8.50] - 2026-10-13

### Added
- "Report a problem..." in the Configuration Editor: a dialog for what
  happened and how to reproduce it; the program bundles its activity log,
  crash reports, settings, the last self-test and a description of the
  computer and the audio routes into logs.zip, takes screenshots of its own
  windows (and takes screenshot files of yours), puts everything into a
  folder on the Desktop and opens the GitHub bug report with the fields
  filled in. The report scripts of 0.8.49 are gone.
- "Aliases from folders" in the Stop List: every stop without an alias gets
  the bare name of its sample folder - no parent folders ("TA - fletna"
  becomes "fletna 8'"), no perspective prefix, the footage with its foot
  mark (a mixture's first sounding harmonic as the program measures it).
  Aliases typed by hand stay.

### Changed
- Wording everywhere (manual, program, website, repository): "sample
  folders" and "folder trees" instead of "sample set"; no samples are ever
  part of the program or the repository, they are bought or downloaded
  elsewhere. The configurations folder of the repository takes
  configurations only - a check refuses samples.

## [0.8.49] - 2026-10-13

### Fixed
- A configuration whose sample folder trees are not on this computer (saved
  elsewhere, a drive not plugged in) is never refused any more. Up to 0.8.48
  a folder dialog asked for "the sample-library root" without saying which
  folders were missing, and Cancel dropped the whole configuration. Now the
  configuration loads with the trees that are here; every division that uses
  a missing tree shows an orange notice under its header ("Sample folder not
  found: 003136", the paths and the way out in its tooltip; a click opens the
  Stop List). In the Stop List, "Load folder..." with a folder of the same
  name puts it in the missing tree's place - the stops keep their samples -
  and "Unload folder..." removes the tree with its stops. The notice goes
  when no tree of the division is missing; the activity log lists the
  missing trees at load.

## [0.8.48] - 2026-10-13

### Fixed
- Aggregated WASAPI played through the first two channels of the list
  whatever was ticked: the device opened its first endpoint on its own, and
  only some paths replaced that with the configured channels (the auxiliary
  routes never did when a configuration loaded, so they were silent and the
  organ sounded dry - their IRs never played). The device now opens no
  endpoint by itself; the route's configured channels open exactly their
  endpoints the moment the device starts, on every path (loading, "Set for
  all", a switch of the type, a reopen).
- Unticking every channel of an Aggregated WASAPI route re-ticked the first
  two a second later (the list was rebuilt after each change and an empty
  selection was filled with the device's first pair). An empty selection the
  user made now stays empty: no channel is none, on any device.
- An endpoint the aggregate cannot open (an unplugged interface, a digital
  output without a cable) was silently accepted, so the result depended on
  which endpoint failed. It is refused now: its channels are set to none,
  the list shows them unticked with the reason after their names, and the
  activity log names the refused endpoints and what each aggregated route
  plays through - the same outcome as the Windows Audio type, which refuses
  such a device.
- The summary at the top of the "Measuring the maximum polyphony" window
  overflowed with many routes on many devices. The routes are grouped by
  driver type ("Windows Audio: 2 on "A", 1 on "B"") and the window is sized
  to the text.
- The measurement counted the bursts of a shared-mode stream opened below
  the Windows audio engine's 10 ms packet (an aggregate at 256 gets two
  blocks, then a 20 ms wait, even idle) as late driver callbacks. The late
  rule and the health log's "max gap" count from the packet for non-ASIO
  devices.

### Changed
- Aggregated WASAPI defaults to a buffer of 480 samples (the engine's
  packet; 480 is in the list now). The dry Tábor set, ten aggregated routes
  with 4-channel IRs, measured 300 at 256 (an IR's tail FFT alone exceeds a
  5 ms block) and 34 700 at 512 on the same machine. The report says so
  when aggregated routes run below the packet.
- The report's advice names the aggregated routes in one paragraph and the
  auxiliary routes in another, with their loads, instead of one paragraph
  per route.
- Manual: why an organ spread over several devices can measure more than
  the same organ on one ASIO driver (every device has a driver thread; the
  unshared part of each callback runs on it), that channels on one device
  make no difference, the spread of the measurement between runs, and when
  to raise "Render threads for Aggregated WASAPI" (one or two aggregated
  routes carrying the whole organ; with many such routes 1 is right).

## [0.8.47] - 2026-10-13

### Changed
- Windows Audio like ASIO: all routes on one Windows Audio device share one
  stream and one callback thread, rendered by the whole pool of render
  threads. Before, every route opened its own stream with its own thread: a
  division on one route was bound to a single core (a dry set with 108 stops
  on one division broke up at 2 000 voices whatever the thread setting), and
  with more threads per route ten device threads starved against the
  workers. Routes without a saved device share the system's default output
  instead of opening it once each. The setting "Render threads for Windows
  Audio / WASAPI" is now "Render threads for Aggregated WASAPI" and applies
  to that virtual device only. The divisions' private device managers start
  without a device; a division's own route joins its shared host when the
  settings load.
- The IR reverb convolutions run on the render workers, one block behind the
  dry signal: the callback hands a block's dry output to a worker and mixes
  the wet signal of the previous block. The convolutions of all routes thus
  run in parallel instead of one after another on the callback thread (ten
  routes with a 4-channel 7 s IR cost 3 ms of a 5.3 ms period that way, with
  tail-FFT bursts far beyond it). The block of delay is part of the pre-delay
  (the set pre-delay is reduced by it). Measured on the dry Tábor set, ten
  routes with IRs on Windows Audio: clean polyphony 300 before (one stream
  and one thread per route, serial convolutions) and 10 000 after.
- The measurement gives a level one more chance after a single late driver
  callback while every callback stayed within its period (such gaps come from
  the system as often as not); a second one counts. The progress window and
  the report start with what is under test: the stops, the routes by device
  (type and name) and how many routes carry an IR.

## [0.8.46] - 2026-10-13

### Changed
- The polyphony ceiling is 300 000 voices (was 100 000): it only sizes the
  voice pool and the routes' rings at start-up (about 1.4 KB per voice,
  allocated once), nothing per block grows with it, so a far faster computer
  may use all of it. The maximum polyphony slider goes up to it; the
  measurement puts the limit there for the run.
- The measurement adds keys in proportion to the shortfall (at least one, at
  most half as many again) instead of half as many again at every step, so a
  target is no longer overshot by thousands of voices; the report says what
  ended the climb (a late driver callback, a callback over its period, or the
  four-second hold over 85 %) and why the DSP field may read lower at that
  moment. The activity log notes the voice pool's size at start.

## [0.8.45] - 2026-10-12

### Changed
- Polyphony: the note bookkeeping (MIDI commands, attacks and releases,
  reclaiming finished voices) runs on a control thread of its own instead of
  inside the audio callback, where it took up to a third of the period and
  made single callbacks run over the period while the render was light. The
  audio callback now only renders. Measured on the user's Stralsund (12 ASIO
  routes, buffer 256): clean up to 27 000 voices instead of 20 600, the
  callback at 19 000 voices at 55 % of the period instead of 74 %. The
  bookkeeping holds the control lock for at most 2 ms at a time and wakes
  within a millisecond of a MIDI command or a finished voice.
  `ORGAN_CONTROL_ON_AUDIO=1` keeps the old way for comparison; the self-test
  never starts the thread (its renders expect synchronous bookkeeping).
- The polyphony measurement engages the octave couplers (16' and 4') of every
  division onto itself after all 61 keys, before raising the rate - whether
  they are on the grid or not - and names the heaviest single route with its
  IR in the report (on a dry set the convolutions are the main cost).

## [0.8.44] - 2026-10-12

### Added
- "Measure the maximum polyphony" (Configuration Editor, below *Maximum
  polyphony*): with the loaded organ and its configured audio outputs, every
  stop engaged and the keys of every division struck repeatedly, the limit is
  raised step by step (5 000 ... 100 000 voices, six seconds each) until a
  block exceeds 85 % of its time or an audio callback comes late; the
  maximum polyphony is then set to three quarters of the highest clean limit
  (or to the highest clean limit when the organ never reached it), the
  registration is restored and a report lists every step with advice about
  auxiliary routes over their budget and the ASIO buffer. Nothing is heard
  during the run (rendered, not sent). Greyed out without a sample set: the
  reachable polyphony depends on the number of audio routes, the auxiliary
  routes, the IRs, the drivers and buffers, so it is a value of the organ,
  saved with its configuration. Manual: "Getting the most polyphony",
  "Maximum polyphony", "Measure the maximum polyphony".
- The measurement is a regulator, not a list of limits: the limit is out of
  the way (100 000) and the stimulus grows - one key struck twice a second
  on every division first, then more keys whenever the voices stop rising
  below the target (up to all 61), then a faster rate (up to 16 a second) -
  so a wet set reaches its ceiling with a few keys and a dry set with every
  key hammered. Targets grow by 2 000 voices (a tenth above 20 000), each
  held four seconds and judged by the whole driver callback of the busiest
  device (a device clock: the first route of each driver callback marks when
  the driver really called; render, note bookkeeping and copies together
  within 85 % of the period; a callback more than half a period behind is a
  late one), by every single route's block, and by late driver callbacks.
  The first breakup ends the climb; the run narrows down between the clean
  and the failing number of keys twice, letting the tails die away in
  between. The maximum polyphony is set to the most voices that stayed
  clean; the slider is for adjusting it afterwards. The attack minimum time
  and delay are bypassed for the run, the sound plays at -42 dB from the
  first strike and glides back over two seconds after the report's OK.
- The *DSP* field shows the whole driver callback of the busiest device
  (render, note bookkeeping, copies), not the render alone: with a dozen
  routes on one ASIO driver the render alone said 30 % while the callback
  was at 75 %. The note bookkeeping's budget per period is smaller (65 % of
  the period minus the render, at most 35 %) and its deadline is checked
  after every MIDI command, so a callback no longer runs over the period
  while the render is light.
- Development: `ORGAN_MEASURE_POLYPHONY=1` runs the measurement once the
  instrument is loaded; the audio-health statistics count late callbacks
  (gaps beyond three periods, the rule of the "max gap" anomaly);
  `ORGAN_STRESS_NO_AUX=2` sets the auxiliary routes to none the device-list
  way (`stress_test.ps1 -NoAuxDirect`).

### Changed
- Nothing stale in the configuration, no hidden routes. A division's own
  ("default") route that no stop plays through has no audio tab - it used to
  keep a device open anyway (the Windows default device: six WASAPI streams
  in the user's configuration), load its IR and render in silence. Now its
  device is closed and remembered as none, and its settings are dropped; the
  same for every route of a division beyond the division count. A route that
  no longer exists loses its settings, an auxiliary route without a device
  keeps none (no IR of an old set waiting), and the saved configuration
  carries only the divisions in use and the routes that exist. A loaded file
  resets the divisions it does not carry. The measurement's report is short:
  the result, and advice naming every route on Windows Audio or auxiliary
  route with a device and the share of its period it needed.

### Fixed
- A route set to *none* directly in the device list was saved with its old
  device again since 0.8.43 (that fix only covered "set for all"): the
  remembered state is now written at once whichever way none is chosen, and
  a save without an open device takes the device manager's state only when
  it says "no device" itself. None is none, by any route.

## [0.8.43] - 2026-10-12

### Fixed
- An auxiliary route set to *none* (directly or by "Set for the auxiliary
  routes of all divisions") got its previous device back within seconds. The
  save that follows the change took the route's state from the JUCE device
  manager, which still remembered the closed device, so the remembered state
  said "that device" again and the missing-device watcher reopened it
  ("is available again: reopening ..."). A route without an open device now
  keeps its remembered state (*none*, or the saved device that is not
  available yet) when the settings are saved.

## [0.8.42] - 2026-10-12

### Fixed
- Dropouts while many keys are struck at once ("bashing the keys" on a
  tutti) although the render load was far below 100 %: the note bookkeeping
  (attacks and releases of a strike, thousands of voices) ran once in every
  route callback of the ASIO device, and with a dozen routes (every division
  and perspective) a dozen bookkeeping slices of 1.5 ms each landed in one
  5.3 ms period - the device thread fell 18-30 ms behind. The bookkeeping
  now runs once per device period, with a budget that adapts to the render
  load (what the period leaves free, 20 % kept in reserve). Measured on a
  16-core machine at buffer 256: a bashed tutti of 25 000 voices now plays
  without a single late callback (before: late callbacks every second from
  about 12 000 voices).
- At the polyphony limit, finding a voice to steal scanned the voice pool
  (every step a cache miss) for every new voice; a bashed tutti at the limit
  cost up to 5 ms per key. The scan now reads a compact flag array and stops
  after 1024 steps (nothing left to steal: the start goes ahead, the stolen
  voices free their slots within a few blocks anyway).

### Added
- The stress hook logs the longest rendered block against the block's
  budget (what decides about dropouts) and the route it belonged to, the
  control work per second (ticks, total time, voices started, the longest
  reclaim / MIDI / attack / stale-route phase) and the load of every device
  thread; the audio-health log says how long the longest callback took and
  how much of the longest gap the device thread actually ran.
  `ORGAN_STRESS_BASH=1` strikes every key again every 250 ms instead of
  holding it, `ORGAN_STRESS_THREADS=<n>` sets the render thread count for the
  run, `ORGAN_STRESS_NO_AUX=1` detaches the auxiliary routes for the run.
- Manual: the auxiliary route on a Windows Audio device needs more than one
  render thread at a tutti ("Render threads for Windows Audio / WASAPI").

## [0.8.41] - 2026-10-12

### Changed
- Polyphony: the harmonic filter (the high shelf that follows the swell,
  the wind sag and the tremulant) is no longer computed for every voice.
  Every voice only splits its signal into the share to filter and the rest;
  the route low-passes the sum once per channel. The filter is linear, so
  the sound is the same; the cost of a tutti with the filter active fell by
  a third (measured: 1.14 to 0.78 ms per block for 6832 voices), close to
  the cost with the filter off.
- The level and treble compensation of a filled pipe transposed upwards
  (-0.1 dB per semitone) now applies to plain resampling only; the copies
  of the pitch-shift methods have their loudness and timbre settled when
  they are built.
- Folder-name patterns (ignored folders, one-shot stops) understand a star:
  "*_tr" matches names ending in "_tr", "dir-*" names starting with "dir-";
  without a star the pattern matches anywhere, as before. Underscores now
  count. "*_tr" joins the default ignored patterns (a saved list that was
  still the old default "trem" takes the new default).
- The LIMIT box of the polyphony display gives the caret away on Enter.
- Manual: the first-start steps are sections ("Step 1: Size" ... "Step 7:
  Save") so that references to them are links; the hint about the empty
  window moved to the introduction; output channels are ticked in the list
  of the audio tab (no channel numbers in the text); the upward-fill
  compensation explained with the resampling method; the pattern stars;
  MIDI learn from the keyboard drawing; the measured cost of hyper-threads
  under "Render threads".

### Added
- `ORGAN_SELFTEST_BENCH=1` with `--selftest`: a polyphony benchmark only
  (every stop, every key, ms per 1000 voices, with and without the harmonic
  filter), for comparing builds and settings.
- `ORGAN_STRESS=<seconds>` (development): once the instrument is loaded,
  every stop is engaged and every key of every division held; the polyphony
  and the render load go to the activity log every second - the real
  instrument on the real audio devices. `ORGAN_STRESS_LIMIT` lifts the
  polyphony limit for the run, `ORGAN_STRESS_NO_IR=1` removes the IRs.

## [0.8.40] - 2026-10-12

### Fixed
- The empty-instrument hint sits on a panel of the window's background, so
  the divider between two division columns no longer runs through its text.

## [0.8.39] - 2026-10-12

### Added
- An empty instrument (no folder tree, no stop) shows a hint in the stop
  workspace, "Need help designing your pipe organ?", with a button that
  opens the user manual at "Getting started"; it disappears as soon as a
  folder or a configuration is loaded.

### Changed
- Manual, "What you need": a pre-saved organ configuration saves all the
  building work - load it and the organ is ready, improve it as you like.

## [0.8.38] - 2026-10-12

### Changed
- Manual: do not chase the smallest audio buffer - about 10 ms (512 samples
  at 48 kHz) is absolutely fine for organ playing, even 20 ms is still
  comfortable, and small buffers cut the reachable polyphony dramatically
  (in "Getting the most polyphony", "Maximum polyphony" and the first start).

## [0.8.37] - 2026-10-12

### Fixed
- Crescendo with "may switch off hand-registered stops" on: every step
  switched all stops off and the step's stops on again, so a held chord
  restarted at every step. Now only the difference between the steps is
  switched; the stops, transmissions and couplers the steps have in common
  keep sounding.

## [0.8.36] - 2026-10-12

### Fixed
- A stop folder without pipes of its own made its division open a "default"
  audio route (and show a "default" audio tab) although no folder without a
  perspective prefix existed. A stop folder now adds no perspective; the
  routes of a division come from its sounding stops only.

## [0.8.35] - 2026-10-12

### Fixed
- "New stop here" (a free cell of the grid) and *Add stop...* (Stop List)
  offered every ready-made stop the division did not have, including stops
  already used by another division - adding one made a second copy of the
  same folders. Now only stops that no division uses (none of their folders
  is in any row of the table) are offered.

## [0.8.34] - 2026-10-12

### Fixed
- A copy dragged in arrange mode (right button or Shift: a new extension or
  transmission) could not be dropped onto a stop folder's orange bar: the
  bar lit up, but the drop ignored it and the copy was left where it fell.
  Now the new transmission is created straight under that stop folder, in
  the folder's division, with the transposition of the dragged item.

## [0.8.33] - 2026-10-12

### Changed
- Transmission captions: "(Ext.)" for a transmission in the stop's own
  division (an extension), "(Trsm.)" for one in another division, at any
  footage. An alias now carries the mark too ("Gedekt 8' (Trsm.)"); before,
  an aliased transmission showed no mark at all. The Divisions dialog's
  stop list says "(<stop> ext.)" / "(<stop> trsm.)" accordingly.

## [0.8.32] - 2026-10-12

### Changed
- Voicing: *Attack Decay* is gone; *Attack Time* (0-500 ms, default 150)
  now covers the whole attack envelope - the attack gain holds for the
  first half and fades back over the second. Saved voicings keep their
  values (hold + decay become one time).
- *Filled pipes: transposition method* defaults to *Pitch shift + time
  stretch*; the phase vocoder stays as an option.
- Manual: a full language review; the sample folder chapter as rewritten by
  the author (nested stops and perspectives, the stop label from the folder
  path, the smpl chunk fields with the rounding-down rule of the unity
  note); what the velocity does on a stop without layers (the attack
  softened in volume and colour); a pipe held through several routes takes
  the loudest volume and the highest treble setting and keeps the tuning of
  the key that started it; "engage/disengage" throughout.

## [0.8.31] - 2026-10-11

### Changed
- Manual, *Maximum polyphony*: set it so that DSP never exceeds 100 %, and
  the procedure to find the value (many stops with long releases, bashing
  the keys - palm smearing - for the most releases at once, watch DSP and
  PEAK, enter a little less than the PEAK at which the audio broke up,
  repeat).

## [0.8.30] - 2026-10-11

### Added
- Manual window: a *Back* button returns to the place read before the last
  jump (a link, a chapter, a "?"); the chapter box and the contents show
  the outline with the sections indented under their parts.

### Changed
- Manual: the sections numbered as an outline (1.1, 1.2 ... 8.6) and the
  contents list the whole outline, every entry a link; every reference in
  the text points to the exact section (no more "see part N"); a chapter
  "Sample channels and output channels" (mono and stereo samples spread
  over the route's channels by key number, pairs with an even count,
  circulating pairs with an odd one); a full sample folder tree with
  perspectives, release folders and a one-shot stop; the smpl chunk fields
  the program reads (MIDI unity note, pitch fraction, loops); "Velocity
  layers" as a section of its own; the first-start steps reordered (samples
  before audio, as the perspectives exist only then), the divisions box in
  the main window's corner, resizing the window; "Audio devices not ready
  when LibreOrgan Sampler starts"; "How the sample folders must be organised".

## [0.8.29] - 2026-10-11

### Added
- Hyperlinks in the manual: a chapter named in the text (in quotes or in
  emphasis), "part N" and the contents list are links - a click jumps to the
  chapter; the mouse shows a hand over them.

### Changed
- Manual: the phase vocoder often breaks the loops (the loop crossfade is
  the remedy), and the other methods can worsen a loop's seam too.

## [0.8.28] - 2026-10-11

### Added
- *MIDI transposition* per division (Divisions dialog, last line of the MIDI
  column; Configuration Editor division section; -24 to +24 semitones,
  default 0):
  the keys of the division's MIDI keyboard play that many semitones away.
- Search in the About dialog: a *Find* box above the text (Enter or *Next*
  for the next occurrence, *Previous* for the one before), for the manual
  and the licences alike.

### Changed
- Manual: the auxiliary route explained (a mix of everything, for
  monitoring, irreplaceable as a fake Rear with a different IR on dry sets,
  halves the polyphony - *none* for normal use); a chapter "Audio drivers:
  many sound cards at once" (ASIO, WASAPI, Aggregated WASAPI mixed in one
  organ, and the price in polyphony and latency); the polyphony chapter in
  plain words; folder names without footage, files without smpl, missing
  pipes and loops, a release folder tree and stops without releases; MIDI
  transposition; temperaments (how the base and the target are chosen, the
  automatic base, what a1 = 440 Hz is for); plain resampling plays at once
  while the copies are built; the cache and its three buttons in detail;
  "engage/disengage" for stop buttons; "Audio devices that are not there
  yet" moved to the audio chapter.

## [0.8.27] - 2026-10-11

### Fixed
- Choosing a chapter in the manual's chapter box did not scroll to it (the
  view was moved before the text had its new height).

### Changed
- The manual in the About dialog is laid out for reading: a proportional
  font, headings bold and larger, paragraphs and list items wrapped at the
  window's width with a blank line after each; the licences keep their
  monospaced text.
- Manual text: Sonus Paradisi sets work as they are, other sets follow the
  conventions; round-robin variants (any further name part) and velocity
  layers (the last "_NNN") combine; "rel" counts as "rel99999"; perspective
  prefixes of one perspective on one line, the first entry naming it; the
  audio routes and drivers explained (ASIO for everything on Windows, the
  costs of mixing ASIO and WASAPI); a configuration is the counterpart of
  an organ definition file and none is needed to start - the sample trees
  should live on one disk for relative paths; MIDI learn of a keyboard
  from the keyboard icon in the division header; Shut down PC never asks.
- The tooltip of *Shut down PC* said "after a confirmation": there is none.

## [0.8.26] - 2026-10-11

### Fixed
- The "?" buttons opened the manual at its start: the window was scrolled
  before it had a size. Now the chapter is at the top of the text and its
  heading is painted orange.

### Changed
- The user manual is the first entry of *About & licences...* (now "About
  LibreOrgan Sampler, user manual & licences"), with a chapter box above the text
  that jumps to any chapter. The "?" buttons open that dialog.

## [0.8.25] - 2026-10-11

### Changed
- New defaults: *Filled pipes: release played from* 140 ms (was 50),
  *Filled pipes: time stretch of the release* 55 % (was 70). Saved values
  are kept.
- Every option of the Configuration Editor has a "?" button, and each
  opens the user manual directly at the chapter of that option (never at
  the start of the manual or at a general section).
- The user manual rewritten as a manual: getting started, the main window,
  the stops and their voicing, the Stop List, the Divisions dialog, the
  playing aids, filled pipes and the transposition methods (with the
  weaknesses of each: the phase vocoder slightly wobbles the pitch
  upwards, the time stretch frays the attack downwards), and a reference
  chapter per Configuration Editor option: what it is for, what the values
  do, notes. Developer notes and measurements left out.

## [0.8.24] - 2026-10-11

### Changed
- Formants beyond an octave: every further octave in either direction
  adds 15 points with the resampling methods and 25 with the phase
  vocoder (0.8.23 had taken points away downwards - the wrong way round).

## [0.8.23] - 2026-10-11

### Changed
- Formants: the stop's value holds for shifts up to an octave; beyond it
  every further octave adds points (the phase vocoder is excellent within
  an octave and lost level two octaves away).
- The attack fade-out and release fade-in grow 1.5 times per octave below
  the sounding c1 (was 1.3); a filled pipe counts as the pipe it stands
  for.

## [0.8.22] - 2026-10-11

### Changed
- The copies of a stop's filled pipes are built on every core at once (one
  pipe per worker); before, the whole organ was built one pipe after the
  other on a single core.
- *Filled pipes: release played from* (was "release trimmed at the
  start") and the new *release level matched to the source* (off by
  default) act at playback: changing them rebuilds nothing. The level
  gain is only measured when a copy is built and kept with it.
- The methods renamed: *Resampling*, *Pitch shift (resampling + timbre
  correction)*, *Pitch shift + time stretch (attack and release)*, *Phase
  vocoder (Signalsmith Stretch)*; the sliders *time stretch of the
  attack* / *of the release*.

### Removed
- The Rubber Band method and library: minutes per stop for a result no
  better than the others.

## [0.8.21] - 2026-10-11

### Added
- *Filled pipes: release trimmed at the start* (0-300 ms, default 50):
  every pitch-shift method cuts the first milliseconds of a release copy,
  where the methods leave their worst (a stop transient that no longer
  belongs, a level that does not follow the sustain).
- "?" buttons beside the filled-pipe settings open the user manual -
  embedded in the executable, the program stays one file - at the new
  section "Filled pipes: the transposition methods", which describes every
  method with its weakness.
- The self-test judges every method on a pipe above and on one an octave
  below the compass (a transmission shifted -12, the 32' extension of a
  16' stop) and measures the level step at the key release - the
  sustain's last 50 ms against the release's first 50 ms - which must be
  what the real source pipe shows (within 4 dB).

### Fixed
- A filled pipe's release started at its own level - up to 6 dB away from
  what the source pipe's release has against its sustain, and differently
  in every method (measured by the new self-test) - so the key release
  jumped (HW Tromp 32', D# 039). Every release copy is now set to the
  level relation the source has: the source's release start against its
  sustain, measured after the trimmed part, against the copy's.

### Changed
- The global attack fade-out and release fade-in are set for the sounding
  c1 (MIDI 60 of an 8' rank, the rank's footage counted in); lower pipes
  get 1.3 times as much per octave below it (a 32' C 2.2 times), higher
  pipes the value as set.
- *Release timing kept* applies to the phase vocoders too, upwards only
  (their kept length is too long for a smaller pipe); default 70 % (a
  value saved before is kept). *Attack timing kept* is greyed out unless
  the timing kept method is chosen, *release length* unless the pitch
  shift method is; the labels and tooltips follow the method.
- Tooltips: more room between the lines, a wider box, left-aligned text.

## [0.8.20] - 2026-10-11

### Added
- A fourth transposition method, *Phase vocoder (Signalsmith Stretch, block
  from the pitch; length kept)*: the library's block is sized to eight
  periods of the lower of source and copy pitch (0.1-2 s), so a 32' or 64'
  pipe's harmonics are resolved - with the default 120 ms block it dropped
  harmonics and tremulated on deep tones. The library only keeps the
  envelope in place; the formant move is the same static EQ as in the
  resampling methods (the stop's "Formants" value). Lengths and loop
  points are kept; releases follow *Filled pipes: release length*.
- A fifth method, *Phase vocoder (Rubber Band R3, formants preserved;
  length kept)*: the Rubber Band Library (GPL 2+, bundled as its
  single-file unit in ThirdParty/rubberband) with its finer engine, offline
  mode, high-quality pitch, formants preserved - the stop's "Formants"
  move again by our EQ. Its windows are fixed by the sample rate (the
  longest about 85 ms), so it resolves the harmonics of 8' and 4' ranges
  but not of 32' extensions; the choice is a matter of listening. It is by
  far the slowest method: about seven times real time, minutes for a stop
  (Ped Trompete 8, 124 copies: three minutes), hours for an organ - the
  cache keeps the result. The library's notice and the GPLv2 text are in
  About & licences.

### Changed
- *Pitch shift, timing kept*: the attack timing is given back downwards
  only (where the resampled attack is too slow). Upwards the attack stays
  as resampled - stretching it by repeating its windows made the speaking
  of a pipe waver and detune.
- The join of a timed attack to the sustain lands where the last window
  stands alone at full weight and the material goes on from that window's
  own frames: no jump any more. The first window of a timed part starts at
  full weight (no fade-in), so a release begins as loud as the sustain it
  replaces and a chiff keeps its first milliseconds.
- Pipes already filled keep their source when a stop's compass grows (a new
  transmission): before, the fill rule regrouped them for the wider range
  and every copy already built for them was built again. Only pipes new to
  the map get the rule; a change of the fill group size still starts afresh.
- The tooltip of a filled pipe's key says what sounds there in one line:
  the parent stop, the sample's file name, the shift, and - when this very
  row plays that sample on one of its keys - that key ("HW Tromp 16',
  sample 039-D#.wav, -12 st (from key 51)").

## [0.8.19] - 2026-10-10

### Added
- A third transposition method for the filled pipes, *Pitch shift, timing
  kept*: the same resampling with the timbre correction, but the attack
  (everything before the first loop) and the release get a share of their
  length change back - *attack timing kept* (default 50 %: two octaves down
  the attack is twice as slow instead of four times) and *release timing
  kept* (default 100 %: the source's duration). Done by overlap-add of
  windows three periods of the copy's pitch long, each taken where the
  waveform matches the previous one best (WSOLA): no periodicity is assumed,
  the drifting pitch, the modulations and the noise of a real pipe only move
  the cutting points. The loops are never touched; they shift with the
  attack and are settled to whole periods as before.
- The filled pipes cache folder can be chosen (Advanced global audio,
  *Choose...*); the files already built move along. A button removes the
  cache files of stops that are not loaded now (other configurations, gone
  folders).

### Fixed
- The filled pipes cache doubled on every change of a setting (10 GB for
  a 4.7 GB organ): since 0.8.17 the build parameters were part of the file
  names, so every setting made a new set of files beside the old. One file
  per rank and sample set again, whatever the settings - a set built with
  other settings replaces its file. Files of older cache formats are removed
  when the cache is switched on.

## [0.8.18] - 2026-10-10

### Changed
- Pitch shift, releases: the grains of 0.8.17 are gone (they chopped the
  decaying harmonics, and the join after the first milliseconds was
  audible). The copy keeps the resampled release whole; its measured decay
  rate is turned into the rate of the source's duration by one smooth
  exponential gain - downwards an extra damping and a cut, upwards a slowed
  decay continued, where the material ends, with long crossfaded pieces of
  the release's own late part. See the manual's pitch shift section.
- Pitch shift, formants: shifts upwards follow 30 points more than the
  stop's value (was 40); default 30 % = 60 % upwards. The tooltip and the
  manual say which value a pipe takes when several transmissions ask for it
  (the first transmission in the stop's list).
- The self-test's pitch shift line prints the decay profile of a release
  copy against its source (dB at 25/50/75/95 % of the length).

## [0.8.17] - 2026-10-10

### Changed
- Pitch shift, releases: a filled pipe's release keeps its source's duration
  in both directions. The resampling alone made a release shifted two
  octaves down four times as long (a 32' extension decayed for ten seconds)
  and one shifted up a quarter, and the old "shortened per octave" rule cut
  the upward ones further. Now the decay rate of the resampled release is
  measured and one smooth exponential gain brings it to the rate of the
  source's duration: downwards an extra damping and a cut (the harmonics
  fade sooner, like a release cut), upwards a slowed decay continued, where
  the material ends, with long crossfaded pieces of the release's own late
  part - nothing foreign, no grains. The new slider *Filled pipes: release
  length* (25-200 %, default 100 %) scales the duration.
- Pitch shift, formants: the setting is per stop and per transmission, a
  slider *Formants (filled pipes)* in every stop's voicing row (and in every
  transmission's, for the pipes only it asks for). The global slider is
  gone. The value applies to shifts downwards; shifts upwards follow 30
  points more (default 30 %, so 60 % upwards). A pipe beyond the stop's
  compass takes the value of the first transmission asking for it. Changing
  it rebuilds only the copies of that stop's pipes concerned.
- The filled pipes cache is never emptied by a change of a setting any
  more: the build parameters are part of a cache file's name and a copy's
  formant share is in its record, so copies made with other settings stay
  on disk and are used again when the settings come back. A long build
  interrupted by an operation in the voicing writes the pipes it finished.
  Only *Empty the cache* deletes the files.
- Adding a stop offers the ready-made stops of the loaded folders: the
  free-cell menu of the arrange mode ("New stop here" lists every stop the
  trees hold but the division does not, added whole with all its
  perspectives) and the Stop List's "Add stop..." (per division: an empty
  stop folder or one of those stops).
- Adding a stop folder on the grid, indenting, un-indenting and merging no
  longer leave the arrange mode.

### Fixed
- Crash (bad allocation while painting the grid) when the Stop List was
  applied with the arrange mode on: the reload retired the old stops while
  the grid's rows still pointed at them. The rows are rebuilt right after
  the commit now, before anything paints.
- A Load Configuration or a slider move emptied the filled pipes cache and
  interrupted the running build at every change ("Filled pipes cache
  emptied" dozens of times in the log), so big stops were computed again
  and again.

## [0.8.16] - 2026-10-10

### Fixed
- The loading dialog no longer stands still while the Stop List is compiled
  after Load Configuration (or a division reload). No copy build of filled
  pipes is launched before the last step: the voicing state used to launch
  dozens, and every later step that needs the build lock (a pipe switched
  off in the voicing, a transmission) waited for the running pipe - the
  "voicing state" step took up to seven seconds in one piece. The builds
  start, all at once, when the stop list is complete.
- A division loaded again (Stop List applied, table reset) opens its audio
  routes one per loading step as the startup loading does, so the dialog
  names the route being opened instead of standing at "audio routes".
- Every step of "Compiling the Stop List" that takes half a second or more
  is noted in the activity log with its duration.

## [0.8.15] - 2026-10-10

### Changed
- Nothing expensive is thrown away any more:
  - Indenting a stop under a stop folder, taking it out, making a stop
    folder on the grid, merging stop folders and dragging a stop into
    another division are done in place: the engine keeps the stops with
    their samples and copies (a stop that changes division takes them
    along; only the copies its new compass still misses are built), the
    grouping is metadata. Before, the divisions concerned were loaded
    again, every stop's filled pipes with them.
  - When a division must be loaded again (the Stop List applied with
    changed folders, a reset of the table), stops whose folders the
    division already holds are not decoded again: the new stops adopt the
    samples, velocity and release layers, filled-pipe copies and tuning
    analysis of the old ones. Only folders new to the division are loaded,
    only copies that are missing are built. The activity log says how
    many stops kept their data.

## [0.8.14] - 2026-10-10

### Changed
- Removing a stop on the grid (the red cross of the arrange mode) no
  longer reloads the division: the engine drops that one stop alone - its
  samples, copies and transmissions - and nothing else is reloaded,
  refilled or rebuilt. The arrange mode goes on, so the next stop can be
  removed at once. (Before, the whole division was loaded again and every
  stop's filled pipes were built again.)
- The long press that opens the arrange mode is 2 s (was 3 s).
- The pitch-shift copies are built about three times faster (the sinc
  kernels are tabulated).

## [0.8.13] - 2026-10-10

### Changed
- Pitch shift of filled pipes: a new method replaces the phase vocoder
  (Signalsmith Stretch, 0.7.27 - 0.8.12), which on organ pipes dropped
  harmonics when shifting down an octave or two, modulated the level like
  an LFO and, with the envelope processing, laid a noise floor over the
  tone. The copy is now made the way a pipe is re-pitched: the sample
  resampled with a windowed sinc (every harmonic kept, nothing added, an
  anti-alias filter for upward shifts), its spectral envelope - the
  formants - corrected by one static, zero-phase equaliser according to
  *Formants follow the pitch shift* (0 % keeps the source's envelope in
  place, 100 % leaves it where the resampling put it), the loop points
  scaled with the ratio and refined to whole periods, the loudness matched
  to the source. Nothing in it varies with time, so nothing can modulate
  or hiss. The copy's length changes with the pitch (an octave down lasts
  twice as long); a release is cut to the *release shortened per octave
  up* rule and never longer than the source. The combo box reads *Pitch
  shift (resampling with timbre correction)*. The cache files carry a new
  parameter version, every copy is rebuilt. The vocoder code stays in the
  sources for reference, unused.
- The tooltip of a filled pipe's per-key sliders names the sample it
  sounds: "Sample of <stop> key C2 (36), transposed by -12 semitones",
  with the key's own pipe mentioned in brackets.

## [0.8.12] - 2026-10-10

### Added
- Stop-Merging merges enabled transmissions too. Their samples come from
  the engine: real pipes as loaded, filled pipes from their generated
  copies (pitch-shifted at unity; resampling copies are resampled to the
  pipe's pitch), written as 24-bit WAV with a smpl chunk (the pitch and
  the loop points) and the release layers in "rel" folders, with the key's
  voicing (stop and transmission level, per-key level and tone, attack
  envelope). A transmission alone yields a complete, loadable stop of the
  transposed rank; with stops enabled, its keys mix into theirs. Keys
  still building their copies stop the merge with a message.

### Changed
- Defaults: *Formants follow the pitch shift* 60 % (40 % upwards), *Filled
  pipes: loop crossfade* 40 %.
- The tooltip of a filled pipe's per-key sliders names the key, the pipe it
  plays (on a transmission they differ by the shift) and the pipe whose
  sample it is made from.
- The Stop-Merging progress window is titled "Merging Stops".

### Fixed
- Stop List: an alias typed in the voicing (shown on the stop button) did
  not appear in the alias column when the stop building table had been
  saved before; the rows now take the aliases from the loaded stops.

## [0.8.11] - 2026-10-10

### Fixed
- *Filled pipes: loop crossfade*: a long splice blended the loop end with
  the frames before the loop start, and with a share of the loop's length
  that head reaches into the attack - every pass of the loop mixed the
  chiff in, which is what "changes are still sudden" was. A splice longer
  than the ordinary 50 ms now runs after the jump: from the loop start, the
  continuation past the loop end fades into the loop (the file must have
  that much sustain after the loop; otherwise the share is cut to what is
  there). Self-test: the filled pipe is rendered across two passes of its
  loop and the largest sample-to-sample jump after the attack is compared
  with the source pipe's ("click factor"), at 0 % and 50 % crossfade.

## [0.8.10] - 2026-10-10

### Fixed
- Loops of pitch-shifted copies: the copy kept the source's loop points, but
  its period is another one, so the loop no longer spanned whole periods
  and every pass jumped in phase (the sustain of a filled pipe buzzed or
  clicked). Each loop of a copy now ends at a whole number of the copy's
  periods, refined to the position where the frames before the end match
  the frames before the start best. Self-test: the seam match of the
  copy's first loop is measured against the source's.

### Added
- *Filled pipes: loop crossfade* (Advanced global audio, 0-100 % of the
  loop length, default 0 % = the ordinary 50 ms splice): a longer blend
  for loops that are not quite periodic. Applied to the existing copies at
  once, nothing is rebuilt.

### Changed
- *Formants follow the pitch shift*: shifts upwards follow 20 points less
  than the setting (70 % set = 50 % up).

## [0.8.9] - 2026-10-10

### Fixed
- Transmission captions: the footage in the automatic caption was counted
  from the footage written in the stop's name while the *Transposition*
  box counts from the measured smpl footage, so a "Quinte 3" (pipes at
  2 2/3') shifted +5 read "2 2/7'" on the button and "2'" in the box.
  Both count from the same footage now.

### Changed
- *Filled pipes: formants follow the pitch shift* defaults to 70 %.

## [0.8.8] - 2026-10-10

### Changed
- Pitch shift: the formant setting goes the other way. *Filled pipes:
  formants follow the pitch shift* (Advanced global audio, default 50 %)
  replaces the counter-shift of 0.8.7, which the user found far too sharp
  at anything but 0 %. The harmonics of a shifted copy move to the new
  pitch; the source pipe's spectral envelope stays in place at 0 % (the
  brightest result) and moves with the pitch by this share: at 50 % a pipe
  shifted two octaves down gets its envelope one octave lower, at 100 %
  fully with the pitch (plain transposition, veiled). New settings key
  `transposeFormantFollowPct`; the cache files carry a new parameter
  version, older cached copies are rebuilt.

## [0.8.7] - 2026-10-09

### Changed
- Pitch shift: *Filled pipes: formant counter-shift when pitch shifting*
  (Advanced global audio, default 70 %) replaces *timbre kept*. The
  harmonics of a shifted copy move to the new pitch; the source pipe's
  spectral envelope (the formants) is kept in place and then moved
  against the shift by this much of it: at 70 % a pipe shifted up an
  octave gets its envelope 8.4 semitones lower, one shifted two octaves
  down gets it 16.8 semitones higher. A repitched pipe would otherwise
  sound shrill upwards and veiled downwards. 0 % keeps the envelope where
  the recording had it (the previous behaviour). New settings key
  `transposeFormantCounterPct`; the filled pipes cache files carry the new
  parameter version, so older cached copies are rebuilt. Self-test: the
  same copy is built at 0 % and at 100 % and the spectral centroids must
  differ by at least half of the expected shift.
- Found by that check: the formant settings had never had any effect. The
  base frequency of the formant analysis was handed to the pitch shifter
  in Hz where it expects a fraction of the sample rate, so the spectral
  envelope it worked with was a flat line. "Timbre kept" (0.8.2, 0.8.3)
  therefore sounded exactly like plain transposition. Fixed; the copies
  are rebuilt. The envelope is analysed at twice the pipe's fundamental
  (a coarser envelope): at the fundamental itself it followed single
  partials and a mixture shifted a few semitones lost 8 dB. Measured on
  the Stralsund set (self-test, 0 % against 100 % counter-shift): Pedal
  Trompete 8 shifted an octave moves its spectral centroid by 52 % of the
  envelope shift, Vox humana 50 %, Mixtur 32 %, all at the source's
  loudness.

### Fixed
- Stop grid: a division whose stops had all been placed in one column
  (placed while a voicing was open in another division, which narrows the
  other columns to one grid column, or in a narrow window) stayed in that
  column for ever. Stops are now placed over the division's natural width,
  and a division found with every stop in the first column while two or
  more fit is laid out afresh across the columns.

## [0.8.6] - 2026-10-09

### Fixed
- *Driver Control Panel* (RME): the buffer size chosen in the panel was
  never picked up. The watch that reopens the device after the panel
  closes also took RME's TotalMix window, raised together with the panel,
  for a panel window, and TotalMix stays open for the whole session, so
  the reopen waited for ever. Mixer windows are ignored now; the device
  is reopened 300 ms after the settings dialog closes (activity log:
  "Control panel window detected", "ignoring the window", "reopened").

## [0.8.5] - 2026-10-09

### Fixed
- Polyphony with an ASIO route next to Windows Audio or Aggregated WASAPI
  routes: the render workers of the ASIO route kept spinning across the
  gaps between its short periods on every core, so the device threads of
  the Windows Audio routes (one per route) could not get a CPU in time -
  gaps of 30-40 ms on every route, "DSP" at 400-700 % and crackling at a
  fraction of the usual polyphony. When other device threads render, the
  workers now sleep between blocks and leave those threads their CPUs.
- Choosing "none" as the device of a route that played through a shared
  ASIO driver closed the driver for every route of the division (Diffuse,
  Direct, Rear went silent with it). Only that route is detached now; the
  others keep playing.
- *Set for the auxiliary routes of all divisions* (and *Set for all
  perspectives and divisions*) did nothing when the chosen device was
  "none"; "none" is copied like any device now.
- Aggregated WASAPI: *Set for all ...* copies the selected output channels
  (endpoints) as well, so every route of the scope plays through the same
  endpoints. Other device types keep their channel masks individual.
- A route remembered without a device stays without one at the next start
  (it used to join the division's ASIO driver or open the default device).

### Changed
- The tooltips of the *Set for all ...* boxes say what is copied; the
  manual has a section on getting the most polyphony (auxiliary routes
  double the voices, impulse responses cost per route, mixed ASIO and
  Windows Audio setups share the CPUs).

## [0.8.4] - 2026-10-09

### Fixed
- Filled pipes cache: the cache was emptied at every start ("Filled pipes
  cache emptied" a few seconds after the program opened), so every load
  generated the copies again although the option was on. The settings
  switched the cache on before the transposition method and the other
  copy settings were applied, and each of those setters empties the cache
  when its value changes. The cache is now switched on last. The stop list
  of a large organ (49 stops, about 3500 copies) now loads its copies from
  the cache in about a second.
- The loader's own build of the copies (before the stops were committed)
  had been silently skipped since the background builds came; the copies of
  a newly loaded division are now launched explicitly after the commit,
  and a build that ended before its last pipe (interrupted by a voicing
  change, the pool, a reload) and was not launched again is resumed by the
  stop list's timer within five seconds. The activity log says why a build
  ended early ("interrupted", "the program is closing").

### Added
- A watchdog of the window thread: when the program answers nothing for
  eight seconds, the activity log (`CrashLogs/activity.log`) gets a note
  with the thread's call stack, again every minute while it lasts, and a
  note when the program answers again. Nothing else changes; the note
  shows afterwards where a frozen window was waiting.

## [0.8.3] - 2026-10-09

### Added
- *Filled pipes: keep the generated copies on disk (cache)* (Advanced
  global audio, off by default): the anti-alias or pitch-shifted copies of
  the filled pipes are written to files in the application-data folder
  (`FilledPipesCache`) as they are built, one file per rank and sample
  set, and read from there the next time the same stops load with the
  same settings - the build after loading takes seconds instead of
  minutes. A copy is taken from the cache only when the build parameters
  and the source sample match; changing any setting of the copies
  (transposition method, resampling quality, timbre, loudness, release
  shortening) empties the cache. Switching the cache on when the copies
  are already built writes them all to the cache at once (in the
  background), so the next load finds them. The Configuration Editor
  shows the cache size and has *Empty the cache*. Self-test: a second
  build of the same stop reads every pipe from the cache and yields
  identical samples.
- The loading dialog names the ASIO driver it opens ("opening the ASIO
  driver ... (this takes a few seconds)") as its own step before the audio
  routes; that is the step that used to sit silently at the first route.

### Fixed
- Divisions dialog (JUCE 9): the device's own channel list was visible
  again below the output selector and pushed *Driver Control Panel* and
  *Reopen device* under the window's edge. JUCE 9 replaced the list's
  class; it is now found through its label and hidden as before, the
  dialog looks exactly like the JUCE 8 one (checked side by side, as were
  the Configuration Editor and the Stop List).

## [0.8.2] - 2026-10-08

### Added
- Pitch shift method: *Filled pipes: timbre kept when pitch shifting*
  (Advanced global audio, 0-100 %, default 100 %). The harmonics move to
  the new pitch but the spectral envelope (the formants) stays where the
  recording had it, so an 8' pipe shifted two octaves down for a 32' keeps
  the brightness and body of its source instead of the dull, veiled sound
  of a slowed-down recording. 0 % is the previous behaviour (the envelope
  moves with the pitch, like resampling).
- *Filled pipes: loudness kept when pitch shifting* (default on): every
  shifted copy is brought to the loudness (RMS) of its source sample, so a
  filled pipe is as strong as the pipe it was made from.
- Self-test: the pitch-shift check reports the spectral centroid of the
  copy against its source (timbre kept) and the loudness difference.
- The loading dialog stays for *Compiling the Stop List*: after the
  samples are loaded it reports every step with a percentage (committing
  the divisions, every audio route one by one - "audio route I. / Diffuse
  (3/16)" - from 10 to 35 %, stop folders and grid, voicing state, the
  configuration's registration, temperament and settings) and its bar
  moves, instead of closing and a separate notice appearing in the stop
  area. The same for a division reload.
- Filled-pipe copies being built show their progress: a stop whose copies
  are queued shows a dark track along the bottom of its button (grid and
  voicing alike), the stop being built fills it in orange with the pipes
  done, a finished stop shows nothing. Until then the pipes without a copy
  play resampled.
- Hang fixed: switching a pipe off or on in the voicing (or unloading,
  reloading, swapping a stop) while the copies were being built waited
  for the whole running build - up to a minute of a frozen program. The
  running build now stops at its next pipe (a second at most), the
  operation runs, and the pending builds continue. Self-test: a pipe
  toggle with 11 stops building took 64 ms, the builds finished complete.
- The loading dialog opens each ASIO driver as its own step ("opening the
  ASIO driver RME ... (this takes a few seconds)") before the routes, so
  the percentage no longer sits at the first route while the driver opens.
- Icon: the two smallest sizes (16 and 24 px, the title bar and the task
  bar) are made from the photographic pipes for legibility - pipes twice
  as wide and further apart, a taller black mouth cut, more contrast and
  clearer twist bands (`Tools/make_small_icons.ps1`; the other sizes are
  unchanged). Projucer rewrites `icon.ico` with plain downscales at every
  resave, so the script runs after each resave.

### Fixed
- Quitting took up to a minute and looked like a crash: the engine waited
  for the pitch-shifted copies still being built in the background (a
  whole stop's set at a time). The builds now stop at the next pipe, and
  every window disappears before the audio devices close and the state is
  saved, so nothing greys out.
- Every dialog (Divisions, Temperaments, General Crescendo, Stop List,
  Couplers, IR settings, patterns, licences, ...) sits in a scrolling
  viewport: when the window is smaller than the dialog's design size (a
  large interface size on a small screen, a window remembered at another
  size) scrollbars appear instead of controls vanishing under the window's
  edge. A remembered dialog window is also brought back to its design size
  when the screen allows it.

## [0.8.1] - 2026-10-08

### Added
- *Interface size* (Configuration Editor > Console, 50-300 %): one factor
  for every window, button, slider and text. The first start estimates it
  from the screen so that a Full HD, QHD, 4K or Retina screen shows the
  console as a 2560 x 1440 screen does at the system's 100 % (4K at the
  system's 100 % gets 150 %, Full HD 75 %, never below 70 %); double-click
  returns to the estimate. The slider applies when it is released (or
  shortly after a wheel step or a typed value), never while dragging: every
  open window then keeps its place and size on the screen and only its
  content changes size, so the mouse stays where it was. Settings key
  `uiScalePercent`; the chosen value is kept even when the screen changes.
- The scale is applied per window (the program's windows, their dialogs,
  menus, tooltips, combo-box lists and alert boxes), not through JUCE's
  global desktop scale: with the global one, JUCE 9 converts window
  positions twice on a secondary screen, so a dialog moved to the second
  screen could not be resized. Text and shapes are drawn as vectors at the
  final size, exactly as with the system's own display scaling.

## [0.8.0] - 2026-10-08

### Changed
- Framework: JUCE 9.0.3 (from 8.0.12) on every platform. What it brings:
  Windows painting driven by the system's paint messages and faster
  rendering, fixed window placement and focus on Windows, fixed GUI scaling,
  a new CoreAudio implementation and correct default rate and buffer on
  macOS, ALSA sample-rate and channel fixes and responsive GUIs on Linux,
  MIDI fixes. The audio back-ends are unchanged: ASIO, Windows Audio and the
  aggregated Windows Audio device on Windows, CoreAudio on macOS, ALSA and
  JACK (PipeWire through pipewire-jack) on Linux.
- Window placement uses the framework's fractional display bounds (the
  integer ones are deprecated in JUCE 9).
- Smaller executable: the MP3, Opus and WebP codecs that JUCE 9 enables by
  default are left out; sample sets are WAV (FLAC and Ogg readers stay).
- The Projucer project is saved by Projucer 9; the JUCE submodule and the
  continuous build are pinned to 9.0.3 (Linux adds the XInput2 and EGL
  development packages).
- Not enabled on purpose: Windows MIDI Services (MIDI 2.0). In JUCE 9.0.3
  it still needs a NuGet package at build time and an SDK package installed
  on the user's computer, which would break the single portable executable;
  JUCE falls back to the classic Windows MIDI API, which is what we use.

### Fixed
- *About & licences* dialog in the program's palette: the dark grey dialog
  of every other dialog, the list and the text in rounded boxes with the
  ground and outline of the Configuration Editor's boxes, the chosen entry in the
  orange "on" colour (it had the framework's slate background, light
  outlines and a brown selection).
- Voicing row: the *Velocity layers* boxes wrap onto a third line when the
  column is too narrow for them after the sliders (the row grows by one
  line); before, they were cut off at the row's right edge.

### Notes
- The licence texts in *About & licences* name JUCE 9.0.3. The JUCE licence
  is unchanged: AGPLv3 or the commercial JUCE licence; LibreOrgan Sampler uses the
  AGPLv3.

## [0.7.30] - 2026-10-08

### Changed
- Clean build: the last calls of JUCE interfaces deprecated in JUCE 8 are
  gone (label fonts through `FontOptions`, WAV writers for recording and
  Stop-Merging through `AudioFormatWriterOptions`). Shadowed variable names
  in the engine, the voicing table and the console code are renamed, an
  unused variable removed. The sources now compile without a single warning
  of their own; the two remaining warnings come from the Steinberg ASIO SDK
  and are left untouched. This prepares the move to JUCE 9.

## [0.7.29] - 2026-10-08

### Added
- Free software: LibreOrgan Sampler is released under the GNU GPL v3. *About &
  licences...* at the top of the Configuration Editor shows the program's
  licence and every third-party licence in full (JUCE under the AGPLv3, the
  Steinberg ASIO SDK under its GPLv3 option, Signalsmith Stretch and
  Signalsmith Linear under the MIT licence). The texts are embedded in the
  executable at build time; nothing is read beside it.
- Portable, platform-neutral build: a `CMakeLists.txt` in the repository root
  builds the same sources on Windows, macOS and Linux (JUCE is a git
  submodule, the ASIO SDK and Signalsmith are in the repository). A GitHub
  Actions workflow builds and self-tests every push on all three systems and
  attaches the executables to tagged releases. ASIO, Windows Audio and the
  aggregated Windows Audio device exist in the Windows build only; macOS uses
  CoreAudio, Linux ALSA/JACK. *Shut down the computer* works on every
  platform.
- The Projucer project refers to JUCE, the ASIO SDK and Signalsmith by paths
  relative to the repository; no path on the developer's disk is baked in.
- Stop grid: a right click on a free cell offers *New stop folder here* as
  well as the left click.

### Fixed
- Filled-pipe copies built in the background are counted and awaited when
  the engine closes; a failure in one copy no longer takes the others down.

## [0.7.28] - 2026-10-07

### Added
- Pitch shift method: the release of a filled pipe shifted upwards is
  shortened as well - a small pipe's room decay is shorter. *Filled pipes:
  release shortened per octave up* (Advanced global audio, default 25 %):
  a pipe two octaves above its source decays for half the time. Downward
  fills keep the full release, attacks are never shortened. Signalsmith
  Stretch shifts the pitch and shortens in one pass. Changing the value
  rebuilds the release copies in the background.
- Self-test: the pitch-shift check also verifies the release length of an
  upward fill against the expected shortening.

## [0.7.27] - 2026-10-07

### Added
- Filled pipes (beyond the compass, gaps, extensions): a second transposition
  method, *Pitch shift, length kept* (Configuration Editor > Advanced global
  audio > *Filled pipes: transposition method*). Resampling, the old and
  still default way, plays a neighbour's sample faster or slower, so an
  octave down lasts twice as long, release included. The new method shifts
  the pitch spectrally with Signalsmith Stretch (MIT licence, header-only,
  ThirdParty/signalsmith) and keeps the duration, the loop points and the
  release lengths exactly as recorded: a copy of every filled pipe's attack
  samples (every velocity layer) and release samples is built in the
  background when a stop loads or its compass, group size or a transmission
  changes, like the anti-alias copies, and is played at unity; until a copy
  is ready the pipe plays resampled. No tonality limit, no formant
  correction: a pipe an octave away is a different pipe, its whole spectrum
  moves. Switching the method rebuilds the copies of every stop.
- Self-test: a "Pitch shift, length kept" check (copies built, same length
  as the source, the filled pipe sounds, build time reported).

## [0.7.26] - 2026-10-07

### Added
- Key velocity, second means besides the fade-in: a gently struck key of a
  stop without velocity layers starts with a treble cut on the attack - a
  high shelf above the tone start frequency (the same filter as "Treble per
  key") of *Key velocity: treble cut on the attack at the lowest velocity*
  (default 9 dB) at velocity 1, proportionally less for firmer strokes, none
  at 127 - that opens to nothing over *Key velocity: treble cut opens over*
  (default 80 ms). The chiff is blunted, the level is not. Both sliders sit
  in Configuration Editor > Advanced global audio next to the fade-in.

## [0.7.25] - 2026-10-07

### Changed
- Division Settings: the velocity badge on the keyboard is readable now - a
  black box three keys wide with the number in bold over the key pressed
  last; earlier keys lose theirs (the keyboard keeps its size).
- Voicing: the velocity-layer tick boxes carry the suffix only ("_070",
  "_128"); what they do is in the tooltip and the manual.

## [0.7.24] - 2026-10-07

### Added
- Velocity layers: the plain files (the top layer, "_128") have a tick box
  too ("_128 (plain, 71-127)"). Unticked, the velocities above the highest
  file layer play the highest layer that is ticked (its release too); when
  nothing is ticked the plain files play anyway, a key never falls silent.
- Division Settings: a sounding key of the on-screen keyboard shows the MIDI
  velocity it arrived with as a tiny number at its bottom (127 when "Ignore
  MIDI velocity" is on), so you see what the organ receives.

### Changed
- Self-test: the velocity-layer check judges "every path sounds" and only
  reports whether the layers' levels differ (real sets may keep the same
  level in every layer, the fine-tuned case).

## [0.7.23] - 2026-10-07

### Changed
- Key velocity works like an organ, not a piano: a gentle key never plays
  softer. With velocity layers the velocity picks the layer (at its own,
  normal level); a stop without layers softens a gentle stroke with a short
  fade-in instead - Configuration Editor > Advanced global audio > *Key
  velocity: fade-in at the lowest velocity* (default 40 ms), shrinking
  linearly to nothing at velocity 127. "Ignore MIDI velocity" sends 127, so
  then there is no fade-in at all. Until now the volume scaled with the velocity.
- Stop names with a spaceless mutation footage ("Larigot 113", "Terz 135",
  "Nasard 223", "Quinte 513", "1023") are read as 1 1/3', 1 3/5', 2 2/3',
  5 1/3', 10 2/3' - the last digit is the denominator (3, 5, 7 or 9), the one
  before the numerator - and shown with the real footage; the odd number no
  longer stays in the caption, and no measured footage is appended behind it.
  Only harmonic footages are accepted ("Cymbel 114" is left alone), and a
  bare "113" without a name before it is no footage either.
- Self-test: a "Key velocity" check (same loudness at velocity 1 and 127,
  fade-in at the start) on stops without layers.

## [0.7.22] - 2026-10-07

### Changed
- Velocity layers reach the releases and the filled pipes. Release files
  carry the same "_NNN" suffix: the release of a "_070" attack is the "_070"
  release from the rel folder; a velocity without a release of its own takes
  the nearest one that exists (the one just above, else the one below, the
  plain release counting as the top); a layer unticked in the voicing is
  skipped here too. Filled pipes (beyond the compass, transposed from a
  neighbour) follow the layers as well: every layer gets its own anti-alias
  copies, so the right layer plays at every velocity. (0.7.21 ignored the
  suffix in rel folders and built copies of the plain samples only.)
- Self-test: the velocity-layer check also compares the releases of a soft
  and a loud key and the layers of a filled pipe.

## [0.7.21] - 2026-10-07

### Added
- Velocity layers from the file names: a sample named with "_NNN" after the
  key (and the optional note name), e.g. "060-C_070.wav", plays for key
  velocities up to NNN; above that the plain "060-C.wav" plays, or the next
  layer up ("_025", "_070", "_100" ...). Two or three digits, 1 to 127; a
  single digit ("036_1") stays a round-robin variant. A key that has layers
  but no plain file plays its highest layer for every velocity. The voicing of such a stop shows one tick box
  per layer ("_070 (to 70)"); unticked, those velocities use the next layer
  up or the plain samples. The tooltip explains the special use: plain
  samples as fine-tuned versions (harmonics tuned inside the audio, for
  detuned mixtures) and _070 as the original recordings - untick _070 to hear
  only the fine-tuned ones. Saved in the voicing state (disabledVelocityLayers).
- Stop List > Unload folder...: "Unload all folder trees (N)" - after a
  question every tree leaves the organ, the rows stay as empty stops, every
  division is unloaded.
- Self-test: a "Velocity layers" check (soft key = layer, loud key = plain,
  layer off = plain for the soft key too) on sets that have layers.

## [0.7.20] - 2026-09-24

### Added
- A stop folder can be indented under another stop on the grid (the
  rest-and-pull-down gesture or the open voicing of a folder). Folders have
  one level only, so the folder dissolves: its stops and transmissions become
  children of the target, the folder itself too when it has pipes of its
  own. A question names every item first and can be refused ("Cancel" leaves
  everything as it was). A folder without pipes would be left with nothing,
  so the question says that its button (name and alias) is removed - and it
  is, silently, on "Merge". Until now the grid refused such a drop without a
  word.
- Stop List: dragging a stop folder's row right (under the folder above)
  dissolves it the same way, without a question - the table shows the result
  and the info line says so; an empty folder row is removed by it.

## [0.7.19] - 2026-09-24

### Added
- Stop folders are made on the grid: in arrange mode a click on a free
  (dashed) cell offers "New stop folder here" - an empty stop appears in that
  cell and in the Stop List - and the division's pooled stops and
  transmissions ("Place ... here (from the pool)").
- Any stop becomes a stop folder from the grid: while dragging, let the item
  rest over another stop's button for a moment - a dim orange bar appears
  under that button - then pull it a little down onto the bar, which lights
  up: the drop indents the item under that stop (the stop keeps its pipes and
  sounds as one of the folder's [N]). Pulled back up, the bar dims and the
  drop is the ordinary move or swap. A quick drop never indents, so slow
  dragging cannot group stops by accident. Dropping on the open voicing of an
  existing folder indents at once, as before.
- Stop List: "Remove empty stops" removes every row without folders that has
  no stops or transmissions indented under it (empty folders, stops whose
  tree was unloaded).

### Changed
- Rows without folders are never dropped any more - not on Apply (the "will
  be dropped" question is gone), not on load, not when a folder tree is
  unloaded (its stops stay as empty rows). Empty stop folders therefore stay
  as long as you want them; "Remove empty stops" clears them on purpose.

## [0.7.18] - 2026-09-24

### Fixed
- Loading: after the samples are decoded the progress window no longer sat
  silently at 100 % for seconds. It now reports the remaining phases
  ("Compiling the Stop List: tuning, temperament and footage analysis ...",
  "... pipe fills and anti-alias copies ...") and, once it closes, the main
  window shows "Compiling the Stop List and building the stop grid ..." over
  the stop area until the stop buttons appear. (The box existed since 0.7.17
  but never reached the screen: the Direct2D renderer paints on the next
  vertical blank only, and the commit blocked the message thread at once. The
  commit now waits a few frames.)
- The two notices in the main window ("Waiting for audio devices ...", "Compiling
  the Stop List ...") are drawn like the message boxes - their background, outline
  and text colours, rounded corners - instead of the old yellow-on-olive boxes with
  sharp corners, and both lie in the stop area, one above the other, while the
  stop buttons are not there yet.
- Arrange mode: a stop indented under a stop folder can be dragged out of the
  folder again - dropped on a grid cell of its division it leaves the folder,
  takes that cell and its Stop List row follows the folder's block unindented
  (the division reloads). A transmission indented under a folder leaves it the
  same way. Dropping the child into another division moves it there as before.
- Removing a stop folder that still has indented stops or transmissions (the
  red x on the grid, or the x in the Stop List) is refused with a message that
  lists them: take them out of the folder or remove them first. Until now the
  whole folder with everything under it was destroyed.

## [0.7.17] - 2026-09-24

### Added
- Stop List: "Show Trsm." lists every transmission as a grey row of the
  division it plays in (its caption, "Trsm. of <stop> (<division>)", the source
  stop's folders greyed). Transmission rows are reordered, moved to another
  division and indented under stop folders like stops; their x removes the
  transmission. Apply carries these changes into the engine at once, without a
  reload, and "arrange" lays out stops and transmissions in the table's order.
- Stop folders take transmissions as children: an indented transmission
  switches with the master, sits under its open voicing and counts in "[N]".
- Arrange mode: every button carries a red x (the red of PANIC and GLOBAL
  RESET) that removes the stop or transmission from the organ; a stop with
  transmissions is listed with them in a warning first. A stop or transmission
  dropped on the open voicing of a stop folder is indented under it - an orange
  bar under the master's button shows where, while dragging.
- "Generating the Stop List and the stop grid ..." is shown while loaded
  divisions are committed and the console is built.
- The manual's motto: PIPE ORGAN SAMPLER FOR CREATIVE MINDS. Design your
  console, Build your stop list, Perform ... !

### Changed
- "Shut down PC" asks nothing any more (headless consoles): it saves and shuts
  down at once; without an open configuration the instrument goes into
  "Shutdown rescue configuration.json" beside the settings.
- Any change of one route's effects (volume, channel separation, IR, dry/wet)
  unticks "Set effects for all": the routes no longer agree, tick it again to
  copy the new state to all.
- The Divisions dialog lost its "Stops on the grid" list: the Stop List and
  arrange mode do that now.
- Voicing: the line of a stop folder without pipes sits right beside its
  button; the pitch information is as wide as its text, so the alias follows
  it closely; a stop folder with pipes of its own has its voicing stepped
  right of the tree lines.

## [0.7.16] - 2026-09-19

### Fixed
- A transmission's alias without a footage ("Gedekt" on a transmission of
  Subbass 16' shifted up an octave, "Aeoline" on one of a Salicional) showed
  no footage: the caption now appends the transmission's footage ("Gedekt 8'",
  "Aeoline 8'"). The footage of a transposed transmission counts from the
  footage its stop's caption shows (a "Mixtura 2 2/3'" shifted down an octave
  reads 5 1/3').

### Changed
- Voicing: the fold button in the bottom-left corner is a little bigger; the
  tree lines of a stop folder start right under the master's button.

## [0.7.15] - 2026-09-19

### Added
- Advanced global audio: "Tremulant: harmonic filter phase" (0..360 degrees,
  default 90) - the phase of the tremulant's tone oscillation behind its volume
  oscillation (0 = the tone dips with the level, 180 = against it).

### Changed
- A transmission switches its keys off on its own: the pipe boxes of a
  transmission's voicing row act on that transmission only, and pipes switched
  off on the stop's own row keep sounding through its transmissions (a stop
  can be cut to half its compass while its transmission plays all of it). A
  stop with transmissions keeps its fill map and copies for that reason.
- Arrange mode: an item can be dropped anywhere in a division's column, also
  far below the last row - the cell is computed from the grid, empty rows
  above it are kept, and the item stays there. The copy travelling with a
  duplicating drag already reads "... (Trsm.)".
- Voicing: the fold button of every row (stop, transmission, stop folder) sits
  in the bottom-left corner of its button; the tree lines of a stop folder's
  children reach their buttons; note names of loop-less samples are orange
  (the emphasis colour) instead of green.

## [0.7.14] - 2026-09-19

### Changed
- Arrange mode: every division arranges at once, so stops can be dragged
  from any division to any other. A duplicating drag (right button or Shift)
  leaves the original in place and carries a translucent copy of the button.
- Stop folders: the children under an open master are indented and joined to
  it by tree lines (a trunk with a branch to every child); the master's line
  reads "Stop folder (no pipes of its own). Each subordinate stop in its branch
  is voiced separately below ↓".
- Resampling to 48 kHz is polyphase now (one fixed tap vector per phase,
  about three times faster) and can be switched off in Configuration Editor >
  Advanced global audio > "Sample rate on loading" (files then keep their rate
  and play by interpolation, as before 0.7.12).
- Icon: the pipes are clearly brighter (a tone curve lifts the dark shades
  most), the mouth openings stay black. The multi-size icon is also saved as
  `LibreOrgan_icon.ico` (and a 1024 px PNG) in the project folder.

## [0.7.13] - 2026-09-19

### Fixed
- An empty stop folder (a container without pipes of its own) was dropped
  whenever the settings or a configuration were read, so it vanished after a
  save and restart. Rows without folders now stay whenever children follow them,
  and a container is written into the table derived from a loaded division too.

### Changed
- Arrange mode works across divisions: a stop dragged into another division's
  grid moves there (its Stop List row, its children and its voicing follow;
  both divisions reload), a transmission dragged there is moved as well. A drag
  with the right mouse button (or with Shift) makes a copy instead: a new
  transmission of the stop in the division it lands in, its own included.
- Stop folders: the children's voicings open and close on their own (and their
  key rows too). A child with a folded voicing stays stacked under its master
  as a compact row; the children return to the grid only when the master folds.
- Icon: the pipes of the large and medium sizes are a little brighter, for more
  contrast against the grey background.

## [0.7.12] - 2026-09-19

### Changed
- Every sample is kept at the base rate of 48 kHz. Files recorded at another
  rate (96, 88.2, 44.1 kHz ...) are resampled once, when they are loaded, with
  a Kaiser-windowed sinc kernel (32 zero crossings each side, about 90 dB of
  stop-band rejection, flat to 20 kHz); downsampling lowers the cut-off to the
  new Nyquist limit so nothing folds back, loop points follow the new frame
  grid. Playback therefore never has to decimate a 96 kHz sample or stretch a
  44.1 kHz one; sets of mixed rates sound alike, and a 96 kHz set needs half
  the RAM it did. The self-test reports how many samples were resampled and
  from which rate, and for every rank the level of the spectrum between the
  harmonics (noise, hum, aliasing) of its lowest pipe.

## [0.7.11] - 2026-09-19

### Fixed
- Quitting could drop a whole session silently: after a clean start the name of
  an earlier configuration was still remembered, the program took it for an
  open configuration whose settings had not changed, and quit without a
  question. A configuration counts as open only when it was loaded or saved in
  this session; otherwise an instrument with folders or stops is offered for a
  new configuration file. The same question guards "Load Configuration" and
  "Shut down PC". Opening a voicing or unfolding its key rows no longer counts
  as a change.

### Changed
- Voicing: "Volume per key" and "Treble per key" fold per stop (and per
  transmission), both folded by default, remembered in the voicing state; the
  "Reset to 0 dB" button shows only with its unfolded row.
- A stop folder without pipes of its own shows "Stop folder only ..." and its
  alias instead of the voicing controls (one line).

## [0.7.10] - 2026-09-19

### Changed
- Stop names without a footage show the footage the lowest pipes really sound
  at. The smpl pitch of a mixture names a fundamental its ranks do not produce;
  the sustain of the lowest pipes of every footage segment is now measured
  (FFT, harmonics 1..16 of the smpl pitch) for the lowest harmonic within
  34 dB of the strongest one and 12 dB above the spectrum around it. "Mixtura"
  reads "Mixtura 2 2/3'" when its lowest sounding rank is the fifth. A missing
  fundamental under a complete harmonic series (low reeds) keeps its footage:
  only a series with gaps, as compound stops have, moves it up. The footage is
  the offset above the key, wherever the rank begins.
- Voicing "Orig. Pitch" keeps the smpl footage and the breaks and adds the
  sounding footage in brackets ("8' (2 2/3')"). The self-test reports the
  harmonic levels behind the decision for every rank.

## [0.7.9] - 2026-09-19

### Added
- Top bar: "Shut down PC" (hidden by default, Configuration Editor > Console).
  After a confirmation it saves the open configuration file and the settings,
  quits and shuts Windows down.
- Every top-bar button can be fired from MIDI: right-click it to learn (the
  buttons answer the left mouse button only). A hidden button still fires.
- Global Reset: "Unload everything" empties the instrument completely - stops,
  sample folders, the tree pool and every setting; the other options grey out
  because nothing is kept. No option is ticked beforehand any more.

### Changed
- Starting without a configuration (no "Load the last configuration at
  startup") begins with an empty instrument: no folder trees in the pool, no
  stop tables, an empty Stop List. A development reload keeps the trees.
- Quitting with folders or stops loaded but no configuration file open asks
  whether to save them as a new configuration file (Save to a file... / Quit
  without saving / Cancel).

### Fixed
- Configuration Editor: a division showed separate perspective entries for a
  prefix and the perspective it belongs to ("difMk2H" next to "Diffuse"). Only
  the perspectives the division has now are listed, and the leftovers are
  dropped when the division is rebuilt.

## [0.7.8] - 2026-09-19

### Changed
- Stop names: a stop whose name (or alias) carries no footage shows the footage
  measured from the smpl pitch of its lowest pipe ("Bourdon" -> "Bourdon 16'").
- Stop folders: the caption counts the ranks in Roman numerals ("Plenum [III]"),
  the master's own pipes included; an empty stop folder named after its
  children ends with the same numeral instead of "[+N]".
- Voicing: the children of an opened stop folder are no longer indented.
  Folding the folder's voicing up puts every child into the master's on/off
  state, so no child keeps sounding behind a master that is off.
- Stop List: dragging a stop folder (or choosing another division for it)
  takes its indented children along. An empty table shows a big hint with an
  arrow to "Load folder...".
- Icon: the lower lip is drawn deeper; the 128 and 64 px sizes draw the pipes
  wider so they stay visible, the smaller sizes keep the drawn outline pipes.

## [0.7.7] - 2026-09-19

### Changed
- Application icon: the large sizes (256, 128, 64) show three tin pipes in
  photographic quality - two twisted outer pipes and a taller middle pipe with
  a cross of five bosses right above the labium. The feet join the bodies at
  the mouth cut-out: the lower lip is the top of the foot, the cone continues
  from it and carries its rim just above the tip. The small sizes
  (48 and below) keep the drawn pipes, which are relatively wider so they stay
  readable. The grey rounded background is unchanged.

## [0.7.6] - 2026-09-19

### Changed
- Tree pool: every sample folder tree is loaded once for the whole organ; its
  folders are assigned to any division in the Stop List. A tree used by two
  divisions is scanned and loaded once (one loader job per tree, the folders go
  to their divisions). Divisions no longer own trees; their tree lists are
  derived from the tables for the older code paths. Settings written before
  the pool are migrated (table references remapped); a moved library is
  followed by folder name.
- "Unload folder..." lists the pool's trees with the number of stops built from
  each and, after a confirmation that names the count, drops the tree from the
  whole organ (the rows concerned turn orange while the question is open).
- "Load folder..." asks which division the stops go to, adds the tree to the
  pool once and loads only that tree.

## [0.7.5] - 2026-09-19

### Fixed
- Stop List: a folder cell dropped back where it was turns grey again; indented
  rows have no orange outline (the indent alone marks a child).
- Automatic names follow the folders again: every action used to mark an
  untouched "New stop" as a typed name. A new stop is named after its first
  folder at once; an empty stop folder takes its children's names (all of them
  when short, otherwise the first one and "[+N]").
- Orange text marks only a row just added (until the next action) and, while
  Apply asks about them, the rows that would be dropped - which the question
  now names. Typed names are white.
- Indenting a row under a row of another division is refused with a message
  that closes itself after three seconds: move the stop first, then indent it.
- "Apply and reload" looks like the other buttons until the table needs
  applying, then it turns orange.

### Changed
- Top bar: Stop List sits right after Record, before Couplers.
- Icon: each pipe 2 px thicker, the gaps unchanged.

## [0.7.4] - 2026-09-18

### Fixed
- Stop List: "Add stop..." asks which division the new row goes to (it used to
  land in the pedal). Dragging a row to the right under a row of another
  division moves the stop into that division as its child, so an empty new stop
  can collect stops from anywhere. A division whose table changed is applied
  even when it had no folder tree before (the children bring their trees along);
  an empty stop folder is created with the division's first tree. Rows that
  would be dropped are named before applying.

## [0.7.3] - 2026-09-18

### Fixed
- Divisions dialog: with one program window the "Window" combo always shows
  Window 1; closing the second window (or switching to one window) puts every
  division back into window 1, so nothing stays assigned to a window that does
  not exist. The combo follows later changes while the dialog is open.

## [0.7.2] - 2026-09-18

### Fixed
- Six and seven manuals: the console really shows eight columns now (the
  voicer clamped the count at six).
- The division header shrinks its swell display, Tremulant and Settings
  proportionally in a narrow column instead of losing the Settings button.

### Added
- Stop List: a dragged folder cell turns orange, a translucent copy follows the
  mouse, the vacated cell and the cell it would land in carry a marching white
  border. "Apply and reload" is grey while nothing needs applying (transmissions
  act at once and need no Apply).
- Stop folders are transmitted as a whole: a child sounds through every
  transmission of its master (transposition and volume included). A row without
  folders is kept as an empty container stop when indented rows follow it, so
  a folder can be transmitted whole while its members are transmitted alone.
- Divisions dialog: "Window 1 / Window 2" combo per division (which program
  window shows it) instead of the stop table button. Choosing window 2 while
  the program runs with one window opens the second window.
- Icon: all three pipes a little thicker.

## [0.7.1] - 2026-09-18

### Added
- Stop List: one table for the whole organ ("Stop List" in the top bar, also
  from the Divisions dialog and the Configuration Editor). Each row shows the
  stop's division (a combo box; changing it moves the stop, dragging a row into
  another division's block does the same), transmissions (click: add one into
  any division or remove one; the transmission boxes left the voicing rows),
  name, alias and one folder per perspective. Folder cells are dragged onto
  other cells (empty: move, occupied: swap). "Load folder..." asks which
  division the stops go to; "Unload folder...", "Swap divisions..." (pairs) and
  "Reset division..." are here too. Apply reloads only the changed divisions.
- Stop folders: a row dragged a little to the right is indented under the row
  above and becomes its child - the master's button switches its children too
  and shows "[+N]"; children have no cell of their own and open, each with its
  own button and voicing, under the master's opened voicing. Dragging left makes
  the row a stop of its own again. One level.
- Up to seven manuals plus pedal (was five).
- Every top bar button can be hidden (Configuration Editor > Console); Stop-
  Merging, Load Voicing and Save Voicing start hidden.

### Changed
- The division header is one line: keyboard indicator, name, swell display,
  Tremulant, Settings; the couplers follow right below. The per-division stop
  table and "Load Stops" are gone (the Stop List replaces them).
- Palette: the Stop List uses the program's colours only (orange on/dark grey,
  dark orange Apply); the icon background is dark grey, both side pipes have
  the same width.
- "default" is offered nowhere as a new perspective (it is the route of folders
  without a perspective prefix).

## [0.7.0] - 2026-09-18

### Changed
- One button per division: "Load Stops" opens the Stop building table, which
  now also loads and unloads the division's folder trees ("Load folder...",
  "Unload folder..."), moves a folder tree with its stops into another division
  ("Move folder to...") and swaps the whole stop lists of two divisions ("Swap
  stops with..."). The Configuration Editor's division section shows a "Stop
  building..." button instead of the folder list and the swap combo.
- Stops never placed on the grid by hand are laid out row by row (the first row
  across all columns, then the next) instead of column by column.
- Stop building: rows are reordered by dragging a stop name (double-click edits
  it); on Apply the program asks whether the grid should follow the new order
  (otherwise every stop keeps its cell). The default width of the dialog grew
  and it widens itself to fit all perspective columns. "default" (folders
  without a perspective prefix) is no longer offered as a new perspective; it
  appears only when such folders exist. The downmix route is "auxiliary".

## [0.6.19] - 2026-09-18

### Changed
- Stop building table: larger text (16 px in the name, alias and folder
  cells); a folder cell shows only the last 30 characters of the path after
  "...", the whole path appears in a large tip while the mouse is over the cell.
- Icon: both side pipes are twisted and all three pipes differ in length (the
  right one is a little shorter and narrower than the left).

### Added
- Removing a stop that has transmissions (the x of its row) asks first and names
  them; applying a table that removes or renames such stops warns once more.
  The reload after Apply loads only the folders in the table, so folders and
  stops left out are released from RAM; a folder used again is loaded again.

## [0.6.18] - 2026-09-18

### Added
- Stop building: a table per division ("Stops..." in the division header,
  "Stop building..." in the Divisions dialog) with one row per stop - name,
  alias - and one column per perspective holding the sample folder that plays
  it. The table is filled from the automatic detection; cells pick from the
  free folders of all loaded trees (a folder serves one cell only, the x beside
  a cell frees it), perspectives and stops can be added or removed, names come
  from the folders until typed. "Apply and reload division" builds the division
  from the table (the perspectives of one stop may lie in different folder
  trees); "Reset to automatic" returns to the folder names. The table is saved
  with the settings and the configuration and used at every later load; a tree
  added to a built division joins the table by the automatic rules.
- Development aid: ORGAN_OPEN_STOP_BUILD=<division> opens the table after start-up.

### Changed
- Application icon: three slender tin pipes of realistic proportions (the
  tallest in the middle with the cross of five bosses, a twisted one on the
  left) instead of one wide pipe.
- The loader derives "which folder is which stop" in one place
  (scanTreeAssignments); without a table the result is unchanged.

## [0.6.17] - 2026-09-18

### Added
- Start-up wait for audio devices: a device that does not open (an RME
  interface switches its sample rate first and registers late) is awaited for
  up to six seconds with a "Waiting for audio devices: ..." box in the window,
  checked every second. A device that appears in that time is opened silently;
  the "Audio devices not available" message names only devices still absent.
- New application icon: a single tin pipe with its mouth and a cross of five
  bosses above it on a dark case, drawn for every size from 16 to 256 px.

### Changed
- Default pattern lists: perspectives Direct, Diffuse, Rear; one-shot "Chiff";
  ignored "trem". They apply on first start, whenever a saved list is empty and
  after a Global Reset with the pattern box checked (which no longer empties
  the lists). Perspective prefixes found in folder names join these lines
  ("Direct;01-dirMk2H-").

### Fixed
- The "Audio devices not available" message appeared for a device that was
  merely late; it is now shown only after the wait and only for devices that
  are still missing.
- A substitute device opened at start-up because the saved device was missing
  is no longer adopted as the user's choice; the saved device stays wanted until
  a selector is touched.

## [0.6.16] - 2026-09-18

### Fixed
- Perspective detection handles prefixes with several separators
  ("01-dirMk2H-OW_Flote8"): every cut after a separator run is tried, a prefix
  qualifies when most of its stops (at least two) also appear under another
  prefix, and the shortest qualifying form is used. New perspective lines get a
  readable name ("DirMk2H;01-dirMk2H-").

## [0.6.15] - 2026-09-18

### Changed
- Perspective prefixes are detected only when every stop of the folder tree
  appears under the prefix (the stops under "dir-" are exactly all the stops);
  a prefix on only some stops is part of their names. At least two such
  prefixes are needed, one prefix on everything is a naming style.

## [0.6.14] - 2026-09-13

### Changed
- Extensions transposed upwards lose 0.1 dB of level and 0.1 dB of treble per
  semitone automatically (+12 semitones: -1.2 dB and -1.2 dB); downward
  transpositions and real pipes are unchanged. Release samples follow.
- Voicing: the volume and treble sliders of a pipe switched off are greyed out
  for real pipes too, not only for extensions.

## [0.6.13] - 2026-09-13

### Fixed
- Choosing an audio device: the missing-device check no longer runs while the
  Divisions dialog or any menu is open, so the device list stays put while the
  user browses it. It also does nothing when no device is missing.
- "Audio devices not available" lists every missing device: Windows Audio
  devices that fail to open are reported too (they were not), and the message
  waits until 2.5 s after the last missing device instead of 1.5 s after the
  first.
- The main window returns to its last position (or maximised) and is never
  placed with its title bar off the screen.
- Quitting asks to save the open configuration whenever its settings changed,
  also for a configuration loaded at start-up. "Changed" is now decided by
  comparing the settings (without window and dialog geometry) with their state
  at the configuration's load or save, so every setting the configuration
  holds (it holds all of them) counts and nothing else does.

## [0.6.12] - 2026-09-13

### Fixed
- Removing a division's audio routes (fewer divisions, unload, swap, loading a
  configuration) closes the Divisions dialog of that division first, detaches
  the other dialogs' selectors meanwhile and forgets the routes' managers in
  the test-tone player, the driver-panel watch and the pending Windows Audio
  resumes: no dangling pointers to freed device managers.

### Changed
- Activity log: a persisting audio callback anomaly is written once when it
  appears, then once a minute, and once when it ends (was every second); the
  "Audio levels" line at most every 10 s.

## [0.6.11] - 2026-09-13

### Fixed
- Crash two seconds after start (and on every retry) while a saved ASIO
  device was switched off: 0.6.10 deleted idle ASIO hosts while a device
  selector still listened to them. Hosts are again released only after their
  selectors are gone. The missing-device check now probes an ASIO driver with
  a throw-away manager first; only a driver that really opens makes the route
  reopen, so a switched-off interface causes no muting, no route rebuilds and
  no crash.

## [0.6.10] - 2026-09-13

### Changed
- The Configuration Editor refreshes its values by itself after actions that
  change them (swapping divisions, the second window, loading or unloading
  folders, the number of divisions).
- A missing audio device is checked every 2 seconds (was 5, with a 30 s pause
  after a failed attempt); a device switched on plays again within seconds.
  Attempts still wait while the organ sounds. ASIO hosts left over from failed
  attempts are dropped instead of accumulating.

## [0.6.9] - 2026-09-13

### Fixed
- An unavailable audio device (ASIO hardware switched off) produced the
  "not available" message every five seconds: each device is now reported once
  per session; afterwards the program waits silently, retries a failed device
  at most every 30 s and never while the organ sounds.

### Added
- Configuration Editor > division section: "Swap all stops with" exchanges the
  whole stop lists of two divisions (folders, voicing, grid positions, pool,
  transmissions). The divisions keep their own tremulant, swell, wind model,
  couplers, MIDI and audio; combinations, the crescendo and MIDI bindings
  follow; transmission captions show the stop's new home division. Saved
  combination files can be converted afterwards (rewritten in place).
- Two program windows (Console > Program windows): every division chooses the
  window it is shown in; the divisions of each window share the width by their
  weights (dividers). The second window's position is remembered; closing it
  returns to one window.
- Folder load: perspective prefixes are detected from the folder names (the
  same stop names under several prefixes). A prefix sharing its stem with a
  known perspective (dir ~ Direct, dif ~ Diffuse, rea ~ Rear) joins that line
  of the perspective patterns, an unknown one gets a new line.

## [0.6.8] - 2026-09-11

### Added
- Self-test: the rendered pitch of a detected celeste is measured (key 60):
  with undulation 0 it must sound at equal-tempered pitch, with the detected
  undulation as recorded. Unda 8 of the Tabor set: -0.4 c and -19.3 c
  (recorded -20.4 c). The tuning report also lists the raw recorded pitches,
  the rank folder and the applied correction/undulation.

## [0.6.7] - 2026-09-11

### Fixed
- Switching a pipe off no longer frees the samples of a real pipe (a pipe at
  the edge of the compass came back as an extension instead of its own
  sample). Only an extension's anti-alias copies are freed; switching a pipe on
  plays its own samples again at once.

## [0.6.6] - 2026-09-11

### Fixed
- A device chosen by the user was swapped back to the previously saved one a
  few seconds later: the missing-device watcher compared against the state
  loaded at start-up. The remembered state now follows every device the user
  picks (and is saved right after the change); the watcher only restores a
  device when a route has none open or when nothing was chosen in this session.
- Celeste detection failed on flat (and sharp) ranks with one mistuned pipe
  (a wrong unity note at the top of the compass destroyed the trend
  correlation): such pipes are left out of the trend test. Unda 8 of the Tabor
  set is now recognised (-4.5 beats/s) and its diapason reported correctly.
- A saved undulation of 0 from older states no longer overrides the detected
  celeste; only a value the user set is saved and applied.
- Reducing the number of divisions forgets everything about the removed
  divisions (folders, devices, MIDI, grid, pool); a division added later starts
  empty instead of loading folders remembered from long ago.
- Voicing: the pipe on/off checkbox is centred under the note name.

## [0.6.5] - 2026-09-11

### Added
- Voicing: a checkbox under every note name of "Volume per key" switches the
  pipe off: it stays silent, is never filled from a neighbour (no extension for
  a cornet), and its samples, release samples and anti-alias copies are freed.
  Ticking it again reads the pipe's own samples from disk. Saved with the
  voicing and with Save/Load Voicing.

### Changed
- The mouse wheel scrolls the stop workspace again, except over a division
  column whose voicing is open (there it belongs to the sliders).
- Per-key sliders are 30 px wide (were 32).

## [0.6.4] - 2026-09-11

### Changed
- Stop-Merging: the folder is named after the merged stops
  (`StopMerged_Principal_8_Octava_4`: underscores, no spaces or forbidden
  characters, long lists cut with `_etc`); the rank folders inside carry the
  same name (with the perspective prefix), so the merged stop loads under it.
  No text file is written.

## [0.6.3] - 2026-09-11

### Changed
- Harmonic filter (swell, wind, tremulant): the high shelf now has a defined
  transition band from 1.8 kHz to about 3.6 kHz (fourth-order lowpass at 3 kHz
  behind the level-following mix) instead of the gentle first-order slope
  around 2.2 kHz.
- Stop-Merging writes into the loaded folder tree the enabled stops come from
  (with several trees, the one holding most of them). The completion message
  names the folder and the merged stops.

## [0.6.2] - 2026-09-11

### Changed
- Audio tab: "Set IR for all" became "Set effects for all": impulse response,
  dry/wet, IR settings, perspective volume and channel separation are copied
  and stay linked while the box is checked (a change on one tab changes all).
- Audio tab: both "set for all" boxes have two scopes with clear captions. On
  an ordinary perspective they act on all perspectives and divisions except
  the auxiliary routes; on the auxiliary tab they act on the auxiliary routes
  of all divisions.
- Voicing: the "Treble per key" sliders light up while the key sounds and mark
  filled pipes and loop-less samples like the volume row.
- "Treble per key: shelf start frequency" defaults to 1800 Hz.

## [0.6.1] - 2026-09-11

### Added
- Voicing: a second row of per-key sliders, "Treble per key" (-9..9 dB): a
  high shelf per key whose transition band starts at the tone start frequency
  (Configuration Editor > Advanced global audio, default 700 Hz, 120..5000 Hz)
  or at the pipe's recorded fundamental when that is higher, and ends about an
  octave above. A pipe held through several routes takes the highest setting.
  Saved with the voicing, Save/Load Voicing, transmissions, and rendered into
  Stop-Merging files.
- Voicing: "Volume per key" and "Treble per key" fold under orange section
  headers (folding remembered; volume open, treble folded by default), each
  with a small "Reset to 0 dB".
- Configuration Editor: "Wind: maximum wind model effect" (0..100 %, default
  100). Every key stroke uses a random 40..100 % of it; 0 switches the wind
  model off.

### Changed
- Per-key volume sliders of stops and transmissions now range -9..9 dB and sit
  closer together (32 px).
- Division dialog: no banner line at the top; the settings, wind model and
  "Stops on the grid" columns moved up and gained that space. Learn messages
  appear small beside the division label.

## [0.6.0] - 2026-09-11

### Added
- Wind model: every key stroke (press and release) shakes the wind with a
  random strength between 40 and 100 % of the computed impulse.
- Tremulant: the strength wanders between 60 and 100 % of the set depth, a new
  value every cycle, reached over about half a second; all perspectives of a
  division follow the same wander.
- Division dialog: a small note "Shared with <division>" under the MIDI channel
  when another division listens to the same device and channel.

### Changed
- Audio tab: Perspective volume, Channel separation and the IR reverb section
  share one column of equal width; the device box (type, device, sample rate,
  buffer size) takes only the height its rows need, and Driver Control Panel,
  Reopen device and Set for all sit directly under the buffer size.

### Removed
- The large yellow "NOTICE" about a shared MIDI channel at the top of the
  Division dialog (replaced by the note under the channel).

## [0.5.0] - 2026-09-11

First version with formal numbering. State of the program at this point:

### Added
- Transmissions with transposition (extensions -24..+24 semitones, pure
  intervals following the harmonic series), per-transmission volume and
  per-key voicing, full voicing rows for transmissions, aliases for stops and
  transmissions.
- Missing pipes filled from neighbouring pipes in groups (Configuration
  Editor > Advanced global audio), the smallest possible transposition for the
  last group, cubic interpolation and anti-alias copies for filled pipes.
- Division compass (lowest/highest key), Unison Off per division, celeste beat
  ratio up to 20x.
- Per-route channel separation, an always-present auxiliary (downmix) route per
  division with its own device, channels, volume and IR.
- IR reverb per route: true stereo IRs, dry/wet, high/low cut, pre-delay, wet
  volume, decay, fade-out; caption with a full tooltip.
- General crescendo, combinations saved in configurations, portable
  configurations with relative paths, ASIO host pool (different drivers per
  route), embedded temperaments, harmonic filter (swell/wind/tremulant), wind
  and tremulant advanced settings, release cutting, per-slider main-panel
  visibility.
- Single instance: a second start brings the running one to the front.
- Missing audio devices reported in one message; routes reopen automatically
  when their device appears.
- Option to load the last configuration at startup (off by default).
- Sustained samples without loop points play as a whole-file loop with a 50 ms
  end fade.

### Changed
- Switched-on buttons use a darker orange; hovering darkens one more shade.
- Stop names ending in a bare footage number are shown with the foot mark.
- Division dialog: tremulant and wind model details fold under section
  headers; folding is remembered, as is the folding of Configuration Editor
  sections.
- MIDI Learn of keyboards and swell sliders uses the common menu and dialog.
- Recorded temperament matching equal temperament is reported as "Equal".

### Fixed
- Second folder tree replaced the first (missing append flag).
- Same ASIO driver opened twice; convolution partitioning by device block size;
  IR tails trimmed silently (now never); configuration save refused on mixed
  drive roots; audio tab rows placed relative to the device selector's layout.
