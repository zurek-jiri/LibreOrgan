#pragma once

#include <JuceHeader.h>
#include "SamplerEngine.h"
#include "voicer.h"
#include "HauptwerkOdf.h"
#include "UIControls.h"
#include "UIScale.h"
#include "CardCheck.h"
#include <thread>
#include <array>
#include <atomic>
#include <set>
#include <climits>
#include <deque>
#include <string>
#include <unordered_map>

struct MemorySlot
{
    double masterDb = 0.0;
    juce::Array<juce::var> stopData; // will contain name, enabled, db, gainDb, attackMs, attackFadeoutMs
    juce::Array<juce::var> couplerData;
    juce::Array<juce::var> tremulantData; // { manual, enabled } per division
    juce::var globalSliders;              // 0.9.119: { name: value } of the top row's sliders - a piston stored with that option on
    juce::var noiseUnits;                 // 0.9.127: the noises' units (on, volume, per perspective) - a piston stored with "hold the voicing" on
    // 0.9.153: a COMBINATION holds what is ON, group by group (MainComponent::CombinationGroup bits). -1 = a
    // combination of an older file: the groups are told from what it carries (MainComponent::holdsOf).
    int holds = -1;
    juce::var swell;                      // 0.9.153: { division: position } - stored with "hold the swell positions"
    juce::var tremulantSettings;          // 0.9.153: [{ manual, rateHz, depthCents }] - stored with "hold the tremulants' rate and depth"
    juce::var temperament;                // 0.9.153: the selected temperament's name - stored with "hold the temperament"
};

// A step of "Compiling the Stop List" in the loading dialog: its text, the
// percentage shown while it runs, and the work (one message-loop turn each).
struct LoadStep
{
    juce::String text;
    double progress = 0.0;
    std::function<void()> work;
};

class MidiPanelHost;   // MidiPanel.h

class MainComponent : public juce::AudioAppComponent,
    public juce::FileDragAndDropTarget,   // 0.9.18: folders, archives and configurations dropped on the console
    private juce::MidiInputCallback,
    private juce::MidiKeyboardStateListener,
    private juce::Timer
{
public:
    MainComponent();
    ~MainComponent() override;

    void prepareToPlay(int samplesPerBlockExpected, double sampleRate) override;
    void getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill) override;
    void releaseResources() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    // 0.9.178 dev (LibreOrgan.exe --treecheck "<configuration>", runs beside a running program, writes nothing but
    // its report): where a load would take every folder tree of the configuration from, how many of the tree's stop
    // folders lie there, and the folders of that name it would not take, with what they lack. Folders on the disk
    // alone (no archive is opened).
    static juce::String treeCheckReport(const juce::File& configurationFile);
    // Called when the user closes the application: asks whether changed settings
    // should be saved into the current configuration, then calls proceed().
    void requestQuit(std::function<void()> proceed);
    // Before quitting, loading another configuration or shutting down: unsaved
    // changes are offered for saving (into the open configuration file, or into
    // a new file when none is open); proceed() runs afterwards, never silently over them.
    void askToKeepChanges(const juce::String& title, const juce::String& continueVerb, std::function<void()> proceed);
    // Places the main window where it was last time (or maximised / centred); called by MainWindow.
    void placeMainWindow(juce::ResizableWindow& window);
    // 0.9.16: a file dropped on the program's icon (the command line names it). Main.cpp sets it BEFORE the
    // MainComponent is made: the constructor then skips "Load the last configuration at startup" and loads
    // this file instead, through the same path as Load Configuration (.json, a published .zip, a RAR archive,
    // a Hauptwerk definition). A file given to a running instance goes through openFileFromDesktop.
    static juce::File startupFile;
    void openFileFromDesktop(const juce::File& file);
    // 0.9.18: drag and drop from the file manager onto the console - the same paths as the buttons: folders and
    // RAR archives dropped over a division are loaded into it as Load folder... would (a configuration, a
    // published zip or a Hauptwerk definition among them goes through Load Configuration instead, several of
    // them through a choice); the division column under the mouse is framed while dragging.
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void fileDragEnter(const juce::StringArray& files, int x, int y) override;
    void fileDragMove(const juce::StringArray& files, int x, int y) override;
    void fileDragExit(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;
    void paintOverChildren(juce::Graphics& g) override;
    void takeDroppedFiles(const juce::StringArray& files, int division);   // the drop and the test hook ORGAN_TEST_DROP_FILES
    // 0.9.29 (the user: Save Configuration open, Alt+Tab to the browser and back - the box stayed BEHIND the main
    // window, invisible, holding the modal state: "nelze dělat nic"): whenever the main window is the active one
    // while a modal component exists, every modal window comes to the front with the focus. Called when the main
    // window's active state changes (Main.cpp) and every half second from the timer.
    static void bringLostModalsToFront();
    // 0.9.21: the places on disk (lower-case full paths) of every folder a row of any division plays, the
    // second halves (morePaths) included - a folder loaded again by whatever tree is never a second row.
    std::map<juce::String, std::pair<int, juce::String>> usedFolderPlaces();   // place -> (division, row name) (0.9.22: the row is known for the transmission offer)
    // 0.9.22 (the user: "při zjištění stejných folderů už loadovaných by to mohlo nabídnout možnost přeměnit je
    // na transmise"): the rows of OTHER divisions whose folders a Load folder / drop left out are offered as
    // transmissions into the target division once the load has ended (runWhenLoaded).
    struct TransmissionOffer { int targetManual = -1; juce::String treeName; std::vector<std::pair<int, juce::String>> rows; };
    std::unique_ptr<TransmissionOffer> pendingTransmissionOffer;
    int lostModalDivider = 0;   // 0.9.29: bringLostModalsToFront every 20 ticks of the 25 ms timer
    // 0.9.24 (the user: "raděj B, aby byly skutečně u sebe"): a folder left out that is one HALF (L/R) of a stop whose
    // other half makes a stop folder in the target division - the row playing it is MOVED under that stop folder
    // after the load (indentStopUnder: its voicing, transmissions and cells go along); a stop folder it leaves
    // empty is removed. No stop folder made for it (both halves loaded elsewhere) -> the transmission offer.
    struct HalfMove { int sourceManual = -1; juce::String rowName; int targetManual = -1; juce::String stem; };
    std::vector<HalfMove> pendingHalfMoves;
    // 0.9.28: a merge replaced rows of other divisions (the same folders, loaded there before) by the added
    // stops - transmissions of those stops into the divisions are made once the merged organ is loaded.
    struct MergeTransmission { int manual = -1; juce::String name; int into = -1; };
    std::vector<MergeTransmission> pendingMergeTransmissions;
    void offerTransmissionsForLoadedFolders();
    // 0.9.25/0.9.26: transmissions of the stops into the division, the ranks of one stop folder (the same groupMaster
    // in their division) under a stop folder of that name made there; returns how many were made.
    int makeGroupedTransmissions(const std::vector<Stop*>& sources, int target, const juce::String& why);
    int divisionAtPoint(juce::Point<int> point) const;                    // the division column under a point of this component, -1 none
    juce::Rectangle<int> fileDropHighlight;                                // the framed column while a drag is over it
    int fileDropDivision = -1;
   #if JUCE_LINUX
    void showMainWindow(juce::ResizableWindow& window);   // right after setVisible(true): the first paint at once (0.8.170)
   #endif
    void setUiScalePercent(int percent);   // the interface size (UIScale.h): applied to every open window, saved
    // 0.9.127: a unit of noise as the Noises window shows it (public: the window's content is no member).
    struct NoiseUnit
    {
        juce::String key, name, kind;                               // kind: keys / tremulant / drawknobs / couplers / button
        int division = -1;
        bool on = true;
        double volumeDb = 0.0;
        std::vector<std::pair<juce::String, int>> perspectives;    // name -> its files
        std::map<juce::String, double> perspectiveDb;              // lower-case name -> dB
        std::map<juce::String, bool> perspectiveOn;                // lower-case name -> its switch (absent = on)
        std::map<juce::String, juce::StringArray> files;           // lower-case perspective -> "<moment>: <folder>//a.wav|b.wav" texts
        std::map<juce::String, int> state;                         // 0.9.134, lower-case perspective -> 0 loaded, 1 its perspective is not loaded, 2 its files were not found
        bool held = false, hasRelease = false;                      // it loops while on; it has a release file
        bool oneShot = false;                                       // a button: its loop is played once instead (the stop's One-shot)
    };
    std::vector<NoiseUnit> noiseUnits() const;

private:
    class DivisionAudioCallback;
    SamplerEngine engine;
    std::unique_ptr<Voicer> voicer;

    juce::TextButton selectFolderButton{ "Select Top Folder Containing Stops" };
    // Top-bar buttons answer the left button only: the right button is MIDI learn.
    LeftOnlyTextButton panicButton{ "PANIC" };
    juce::TextButton keyboardsButton{ "Keyboards" };
    juce::Label manualCountLabel{ {}, "Divisions:" };
    juce::ComboBox manualCountBox;
    LeftOnlyTextButton toggleAllVoicingButton{ "Hide all voicing" };
    bool allVoicingVisible = false;
    LeftOnlyTextButton resetButton{ "GLOBAL RESET" };
    LeftOnlyTextButton enableAllButton{ "Enable All Stops" };
    LeftOnlyTextButton disableAllButton{ "Disable All Stops" };
    LeftOnlyTextButton handRegistrationButton{ "HR" };   // 0.9.190: back to the hand registration
    LeftOnlyTextButton saveStopSettingsButton{ "Save Voicing" };
    LeftOnlyTextButton loadStopSettingsButton{ "Load Voicing" };
    LeftOnlyTextButton mergeStopsButton{ "Stop-Merging" };
    LeftOnlyTextButton loadConfigurationButton{ "Load Configuration" };
    LeftOnlyTextButton saveConfigurationButton{ "Save Configuration" };
    // ========== PŘIDANÉ TLAČÍTKO ==========
    LeftOnlyTextButton oneShotPatternsButton{ "One-shot Patterns..." };
    // ========== KONEC PŘIDANÉ ČÁSTI ==========
    // ========== PŘIDANÉ TLAČÍTKO PRO IGNORED PATTERNS ==========
    LeftOnlyTextButton ignoredPatternsButton{ "Ignored Patterns..." };
    LeftOnlyTextButton perspectivePatternsButton{ "Perspective Patterns..." };
    LeftOnlyTextButton couplersButton{ "Couplers..." };
    LeftOnlyTextButton temperamentsButton{ "Temperaments" };
    LeftOnlyTextButton configurationEditorButton{ "Configuration Editor" };
    LeftOnlyTextButton stopListButton{ "Stop List" };   // the table of every division's stops, folders and transmissions
    LeftOnlyTextButton noisesButton{ "Noises" };        // 0.9.127: the table of the organ's noises (their units, volumes per perspective)
    LeftOnlyTextButton guidedTourButton{ "Guided tour" };   // shown on a teaching organ only (0.8.206)
    LeftOnlyTextButton audioRoutingButton{ "Audio routing" };   // 0.9.79 (#236)
    LeftOnlyTextButton organCatalogButton{ "Organ catalog" };   // 0.9.145: the published organs, downloaded and loaded from the program
    LeftOnlyTextButton midiPanelButton{ "MIDI hardware" };        // 0.9.162: two-way MIDI - the hardware panels (MidiPanel.h)
    LeftOnlyTextButton messagesButton{ "Messages" };   // 0.9.39: shown while messages are unread (the top bar's bell; no timer of its own)
    void updateMessagesButton();   // caption from the count; the top bar laid out again only when the button comes or goes
    double compileDoneMs = 0.0;    // 0.9.39: when "Compiling the Stop List: done" was logged (the loader's release is timed against it)
    HintSheen hintSheen;   // the golden sheen over Stop List and Load Configuration until the first click (UIControls.h)
    GlowLayer glowLayer;   // 0.8.206: a pressed button and a dragged stop glow for a moment (setting "consoleGlow")
    UIScale::BarValueTyping barValueTyping;   // 0.9.134: a click on a bar slider (any window) opens a field for its value
    UIScale::WheelGate wheelGate;             // 0.9.136: in a scrolling area the wheel scrolls; a slider takes it only when the mouse moved onto it and the page stands
    bool consoleGlow = false;   // 0.8.213: off by default (the user)
    bool tooltipsShown = true;  // 0.9.161: Configuration Editor > Console > "Tooltips ..." (machine key "tooltips")
    int midiLearnLeds = 0;      // the LEDs of buttons taught by MIDI learn (machine key "midiLearnLeds"): 2 = none; 0 and 1 = every device (0.9.189: 0 was "Launchpads alone" - a learned stop lit no LED on any other console)
    // 0.9.135: the top bar and the sliders' row hidden behind a tab at the top edge ("Hide the top rows"), and the
    // wish to have both in ONE row when they fit ("Top buttons and sliders in one row when they fit"). Machine keys.
    bool hideTopRows = false, topRowsInOneRow = false;
    bool topRowsOut = false, topRowsPinned = false;   // slid out now; kept out by a click on the tab
    int topRowsBottom = 0;                             // where the rows end (the backdrop, the mouse test)
    juce::Rectangle<int> panicInBounds, panicOutBounds;   // PANIC's place in the combination row / in the top bar (hidden rows: it moves with them)
    double topRowsLeaveAtMs = -1.0;
    std::vector<std::pair<juce::Component::SafePointer<juce::Component>, bool>> topRowParts;   // the rows' controls and whether each is shown at all
    TopRowsTab topRowsTab;
    TopRowsBackdrop topRowsBackdrop;
    TopRowsWatch topRowsWatch;
    void applyTopRowsVisibility();
    void setTopRowsOut(bool out);
    void watchTopRows();
    // 0.9.79 (#232): the combinations file last loaded or saved with each organ (configuration file path ->
    // combinations file path; machine-specific) and the Editor switch that reads it again after the organ loads.
    std::map<juce::String, juce::String> combinationsFiles;
    bool loadLastCombinationsFile = true;
    // 0.9.119: Configuration Editor > Console > Combinations (this computer's choices)
    bool showTuttiButton = true;
    bool emptyPistonCancels = false;        // a piston that holds nothing switches everything off (general cancel); off: it changes nothing
    bool combinationsHoldVoicing = false;   // a piston stores and recalls the voicing of every stop and transmission as well
    bool combinationsHoldSliders = false;   // ... and the top row's sliders (master volume, pitch, the fades ...)
    // 0.9.153: the groups of controls a combination holds (Console > Combinations). The stops, transmissions and
    // extensions always; a group that is off is neither stored nor switched nor compared for the lamp.
    bool combinationsHoldNoise = true;              // the buttons of noises (never the blower)
    bool combinationsHoldCouplers = true;
    bool combinationsHoldTremulants = true;         // the divisions' tremulants on / off
    bool combinationsHoldSwell = false;             // the swell positions
    bool combinationsHoldTremulantSettings = false; // the tremulants' rate and depth
    bool combinationsHoldTemperament = false;       // the selected temperament
    void rememberCombinationsFile(const juce::File& file);
    void loadRememberedCombinationsFile();
    bool stopListHintShown = false;        // the Stop List's own sheen and arrow: the first opening of the session only (0.8.176)
    bool ramLogPending = false;            // "RAM held after the load" to be logged once the copies are built (0.8.184)
    bool loadConfigurationAgain = false;   // the test hook ORGAN_LOAD_CONFIGURATION_AGAIN is the file to take now (0.8.184)
    juce::File loadConfigurationAgainFile;
    double ramLogAfterMs = 0.0;
    int copyCacheHitsAtLoad = 0;
    void logRamAfterLoadIfDue();
    // 0.9.123 (#261): what this computer knows about the memory an organ takes - the WAV bytes of its
    // trees ("w" = bytes|bits|rate, counted at every load) and what the program held after a load with
    // each choice of the load box (storageChoiceKey = bytes|1 complete or 0 cut by the memory). The load
    // box says it before the loading starts. Settings key "organMemory" (this computer's).
    std::map<juce::String, juce::String> organMemory;
    // 0.9.127 (#264, the user: "maxpolyphony by měl být klíč varhan ... každé varhany budou mít jiný limit"): the
    // polyphony limit of every organ ON THIS COMPUTER (organ name lower-case, ".portable" dropped -> the limit),
    // settings key "organPolyphony". Written whenever the settings are saved with an organ loaded, taken back
    // when that organ is loaded; an organ without an entry starts with the limit in force. Never in a
    // configuration file: the figure is this computer's (its processor, routes, drivers and buffers).
    std::map<juce::String, int> organPolyphony;
    bool organPolyphonyChecked = false;   // 0.9.213: the inherited limits of older versions were taken out once (settings key)
    juce::String limitCameForOrgan;   // 0.9.213: the organ the limit was set for at its load, and what it was then -
    int limitWhenOrganCame = 0;       // only a limit changed since (typed) or measured becomes the organ's own
    // 0.9.127 THE NOISES (key action, drawknobs, couplers, tremulant, blower, calcant, rossignol ...): the model
    // is the configuration's "noises" object as it is saved (MainComponent.cpp, the last section, says its form).
    // noisesVersionWanted grows whenever the model changes (a configuration read, an import, an edit); the
    // once-a-second noisesTick reads the files on a thread once no organ loads, then arms the engine.
    juce::var noisesVar;
    std::atomic<bool> keyNoisesFollowCouplers{ false };   // configuration key: the key noises of every division a coupler reaches (off: the played keys alone)
    std::atomic<bool> noisesLoading{ false };
    int noisesVersionWanted = 0, noisesVersionLoaded = 0;
    double noisesArmAtMs = 0.0, noisesQuietSinceMs = 0.0, noisesTickAtMs = 0.0;
    static juce::var noisesVarFromPlan(const HauptwerkOdf::Plan& plan, const std::function<juce::String(int)>& refOfStop);
    juce::File libraryRootOnThisComputer() const;
    void noisesChanged(const juce::var& noises, bool followCouplers);
    std::vector<SamplerEngine::NoiseSpec> noiseSpecs(int& unresolved) const;
    void noisesTick();
    void applyNoiseButtons();
    // The UNITS of noise (the keys of one keyboard, the running noise of one tremulant, all drawknobs, all couplers,
    // one button of its own): each on / off, its volume and one more per perspective - the model's "units". A
    // button's volume is the Stop volume of its stop on the grid (Stop::noiseButton), never a second value.
    static juce::String noiseUnitKey(const juce::StringArray& fields);
    Stop* noiseButtonStop(const juce::String& name) const;
    bool isNoiseButtonName(const juce::String& name) const;       // one of the noises' buttons (the Stop List marks its row "Noise")
    juce::DynamicObject* noiseUnitObject(const juce::String& key, bool create);
    float noiseUnitGain(const juce::String& key, const juce::String& perspective) const;
    int setNoiseLevelsFromDefinition(const std::map<std::pair<int, juce::String>, float>& routeDb, juce::String& told,
                                     const std::map<int, float>& divisionDb = {});   // 0.9.197; 0.9.211: a noise outside every route of the definition still passes its division's volume
    void applyNoiseGains();
    void noiseButtonVolumesCheck();
    double noiseButtonVolumesSeen = -1.0;
    std::vector<std::pair<juce::String, juce::String>> noiseLoadedUnits;   // unit key + perspective of every sound the engine holds, in its order
    void setNoiseUnitOn(const juce::String& key, bool on);
    void setNoiseUnitPerspectiveOn(const juce::String& key, const juce::String& perspective, bool on);
    void setNoiseUnitFolder(const juce::String& key, const juce::String& perspective, const juce::File& folder);   // a folder dropped on a unit's perspective
    void setNoiseAssignment(const juce::String& buttonKey, const juce::String& group);   // "<kind>|<ref>" -> a free drawknob noise ("" = dealt anew)
    void setNoiseFreeRandom(bool random);
    std::map<juce::String, juce::String> noiseAssignments() const;
    void pushNoiseOptions();
    void storeNoiseAssignments(const std::map<juce::String, juce::String>& assigned);
    int noiseButtonInfoVersion = -1;                               // the noises' version the grid buttons' rows were told (perspectives, loop, release)
    std::set<juce::String> noiseUnitsUnfolded;                    // the rows of the Noises window that show their folders and files
    void setNoiseUnitVolume(const juce::String& key, const juce::String& perspective, double db);
    void changeNoiseUnit(const juce::String& key, const juce::String& newKind, int newDivision);
    void removeNoiseUnit(const juce::String& key);
    void removeNoiseUnitPerspective(const juce::String& key, const juce::String& perspective);   // 0.9.134: key "*" = that perspective of every noise
    void setNoisePerspectiveOnEverywhere(const juce::String& perspective, bool on);              // ... the perspective's switch of every noise that has files in it
    void syncNoiseButtonStops();
    // The units' settings as a voicing file and a combination that holds the voicing carry them ("noiseUnits").
    juce::var noiseUnitsVoicingNow() const;
    void applyNoiseUnitsVoicing(const juce::var& units);
    std::unique_ptr<juce::DialogWindow> noisesWindow;
    void setNoisesModel(const juce::var& noises, const juce::String& why);
    void setNoisesMaster(bool enabled);
    void setNoisesVolume(double db);
    void removeNoises();
    void addNoisesFromDefinition(const juce::File& odfFile);
    // 0.9.150, temporary: the recorded tremulants of the organ's Hauptwerk definition into the LOADED organ.
    void addTremulantsFromDefinition(const juce::File& odfFile);
    void addTremulantsOfPlan(std::shared_ptr<HauptwerkOdf> odf, std::shared_ptr<HauptwerkOdf::Plan> plan, const juce::File& odfFile);
    // undecidedTremulants (0.9.203): a tremulant's noise whose folder names no division gets division -1 - the caller places it.
    juce::var noisesVarFromFolder(const juce::File& folder, juce::String& summary, bool undecidedTremulants = false) const;
    void addNoisesFromFolder(const juce::File& folder);
    // 0.9.203: what an added folder made is SHOWN in the Noises window - the rows framed for some seconds, a line that says what happened.
    std::set<juce::String> noiseRowsShown;
    double noiseRowsShownUntilMs = 0.0;
    juce::String noisesWindowStatus;
    void showNoiseRows(const std::set<juce::String>& keys, const juce::String& status);
    void showNoisesWindow(bool bringToFront = true);   // false: its content rebuilt where it stands (another dialog changed it - the user stays in that one)
    void refreshNoisesWindow();                         // the open window rebuilt; in front only when the user works in it
    juce::StringArray organPerspectiveNames() const;
    std::vector<std::pair<juce::String, juce::StringArray>> noisePerspectiveWords() const;
    static juce::String noisePerspectiveOfName(const std::vector<std::pair<juce::String, juce::StringArray>>& perspectives, const juce::String& name);
    // 0.9.203: the perspective a noise's folder or file names - the prefixes the loaded organ's own stop folders carry first,
    // then the pattern prefixes as they are written (the longest), then words; two perspectives equally near = none.
    struct NoisePerspectiveRules
    {
        std::vector<std::pair<juce::String, juce::String>> heads, prefixes;   // label, the prefix in lower case
        std::vector<std::pair<juce::String, juce::StringArray>> words;
    };
    NoisePerspectiveRules noisePerspectiveRules() const;
    static juce::String noisePerspectiveByRules(const NoisePerspectiveRules& rules, const juce::String& name, int* score = nullptr);
    void settleNoisePerspectives();
    juce::StringArray loadedPerspectiveNames() const;   // 0.9.134: the perspectives that have a route now
    mutable int noiseSoundsOfUnloadedPerspectives = 0;
    juce::String noisePerspectivesAtLoad;               // what was loaded when the noises were read (a change reads them anew)
    bool noisesOwnRoute = false;                        // the noises carry no perspective: every division has the route "Noises" for them
    void rememberOrganMemory(const juce::String& organ, const juce::String& key, const juce::String& value);
    juce::String organMemoryOf(const juce::String& organ, const juce::String& key) const;
    static juce::String storageChoiceKey(bool asFloat, bool halfRate, bool packed, bool resample, double rate, bool automatic = false);
    // 0.9.124: the memory stop of a load - with packing Off the box offers to pack what is needed IN THE MEMORY and
    // to load the stops left out (no new load of the organ); else the plain notice.
    void packAndLoadTheRest();
    // The watch after a load (once a second): the free memory under MemoryInfo::tightBelowBytes(), or
    // (Windows) the program's memory taken out of its working set - told once in the Messages.
    void watchMemoryAfterLoad();
    juce::int64 trimmedAfterLoadBytes = -1, workingSetAfterLoadBytes = 0;
    bool memoryTightNoted = false, memoryTrimmedNoted = false;
    juce::StringArray copyStopsNoted;   // the stops whose copies the memory stopped, told in the Messages already (this load)
    juce::StringArray volumeSetsAnnounced;   // multi-part archives whose other parts were announced (once per session, 0.8.176)
    LeftOnlyTextButton shutdownButton{ "Shut down PC" };   // saves, quits and shuts the computer down (hidden by default)
    LeftOnlyTextButton unpackArchiveButton{ "Unpack archive" };   // RAR sample archives unpacked by libarchive (hidden by default)
    void unpackArchiveDialog();
    void startUnpack(const juce::Array<juce::File>& archives, const juce::File& destination,
        std::function<void(const std::vector<juce::File>& topFolders, bool ok)> afterwards = {});   // the work (one archive after another) with its progress window, then the report (or 'afterwards')
    // Load folder... of the Stop List (0.8.157): a folder tree, or RAR archives read as
    // the folders they hold (a Hauptwerk definition inside is offered for import), or
    // the archives unpacked first on request.
    void loadChosenIntoDivision(const std::vector<juce::File>& folders, const std::vector<juce::File>& archives, bool unpackFirst, const juce::File& destination, int manual);
    // The archives' indexes built on a thread with a progress window, then 'then' on the message thread.
    void indexArchivesThen(const std::vector<juce::File>& archives, std::function<void()> then);
    void loadIndexedIntoDivision(const std::vector<juce::File>& folders, const std::vector<juce::File>& archives, int manual);
    void loadTreesIntoDivision(const std::vector<juce::File>& trees, int manual);
    bool addTreeToDivisionTable(const juce::File& tree, int manual);   // the tree into the pool and the division's table; false = nothing to reload
    juce::Component::SafePointer<juce::DialogWindow> unpackWindow;   // the Unpack archive window (not modal: a file chooser beside it must keep the focus)
    std::unique_ptr<juce::FileChooser> archiveChooser;
    // Every button of the grid (stops, transmissions, extensions, stop folders
    // with a sound) in grid order - what "a stop" means when stops are counted or
    // switched (never only the stops with samples of their own). From the Stop
    // List when it exists, from the engine otherwise.
    std::vector<Voicer::GridItem> gridStopItems() const;
    void setGridItemEnabled(const Voicer::GridItem& item, bool enabled);   // a stop folder with its children
    // ========== KONEC PŘIDANÉ ČÁSTI ==========
    // Which buttons the top bar shows (Configuration Editor > Console). Missing
    // keys use the defaults: everything on except Stop-Merging, Load Voicing and
    // Save Voicing.
    std::map<juce::String, bool> headerButtonShown;
    bool isHeaderButtonShown(const juce::String& key) const;
    struct HeaderButtonInfo { juce::Button* button; int weight; const char* key; const char* label; bool defaultShown; };
    std::vector<HeaderButtonInfo> headerButtons();
    // 0.9.100: the user's own order of the top-bar buttons (keys; this computer's setting "headerButtonOrder";
    // empty = the built-in order). Arranged by dragging: right-click a top-bar button > "Arrange the top bar".
    juce::StringArray headerButtonOrder;
    struct HeaderArranger;
    std::unique_ptr<juce::Component> headerArranger;
    std::vector<HeaderButtonInfo> builtInHeaderButtons();
    void beginHeaderArranging();
    void showHeaderMenu();                                   // the right-click menu of the top bar's free space
    juce::Component::SafePointer<juce::Button> headerPressed;   // a top-bar button held down (2 s = the arrange mode)
    double headerPressedAtMs = 0.0;
    void moveHeaderButton(const juce::String& key, const juce::String& beforeKey);   // beforeKey empty = to the end

    static constexpr double kDefaultMasterDb = -18.0;   // the master level a fresh start, a reset and a configuration without one get (0.8.128; -20 before)
    static constexpr double kDefaultFadeMs = 110.0;     // sustain fade-out and release fade-in (0.8.215; 70 before) - ONE constant for the sliders' start values, the loadSettings fallbacks, the reset and the double-click defaults (0.9.14: the double-click still returned 70)
    LearnableSlider masterVolumeSlider;
    juce::Label masterLabel{ "Master: -20.0 dB" };
    LearnableSlider pitchSlider;
    juce::Label pitchLabel{ "Pitch: 0 cents" };
    std::unique_ptr<juce::Component> polyphonyDisplay;

    LearnableSlider releaseFadeOutSlider;
    juce::Label releaseFadeOutLabel{ "Sustain fade-out (ms)" };
    LearnableSlider releaseFadeInSlider;
    juce::Label releaseFadeInLabel{ "Release fade-in (ms)" };
    LearnableSlider releaseScalingSlider;
    juce::Label releaseScalingLabel{ "Release scaling (dB)" };
    LearnableSlider attackMinimumSlider;
    juce::Label attackMinimumLabel{ "Attack min. time (ms)" };
    LearnableSlider attackMinimumDelaySlider;
    juce::Label attackMinimumDelayLabel{ "Attack min. delay (ms)" };
    LearnableSlider releaseCutSlider;          // release cutting (% of the release sample length)
    juce::Label releaseCutLabel{ "Release cut: 100 %" };
    LearnableSlider releasePlayedFromSlider;   // every release played from this far into its file (0.8.227/0.8.228)
    juce::Label releasePlayedFromLabel{ "Release from: 0 ms" };

    juce::Component stopsContent;
    NoWheelViewport stopsViewport;
    // A picture of the grid as it was, shown dimmed over the workspace while a
    // load (a merge, a reload) replaces the instrument (0.8.154: the grid went
    // blank for the minutes a second organ took to load).
    std::unique_ptr<juce::ImageComponent> frozenGrid;
    // 0.8.206: the picture is composed per division - the old stops of a division under
    // the NEW header and coupler rows (0.8.204's picture showed them through each other).
    juce::Image frozenPicture;
    std::vector<std::pair<int, juce::Rectangle<int>>> frozenAreas;   // the grid areas of the picture (container coordinates)
    juce::Point<int> frozenViewPosition;
    // The guided tour of a teaching organ (0.8.206, GuidedTour.h): offered when the
    // configuration carries "guidedTour": true (or is the Rural Organ demo).
    std::unique_ptr<class GuidedTour> guidedTour;
    bool guidedTourAvailable = false;
    juce::StringArray guidedTourDismissed;   // configuration names whose tour was closed with "Don't show again" (machine-specific)
    // 0.9.82/0.9.83: the Audio routing dialog's memory (machine-specific): the cards' cells on its grid ("<column>,<row>|<card key>"),
    // the driver sections that are unfolded (default: ASIO alone, else Aggregated WASAPI alone - the user: the rest
    // are "shits"), the button size (0 small, 1 normal, 2 large).
    juce::StringArray audioRoutingCardCells, audioRoutingExpanded;
    bool audioRoutingExpandedSet = false;   // the key was read: an empty list means "all folded", not the default
    int audioRoutingButtonSize = 1;
    void startGuidedTour();
    // ORGAN_VIDEO_SCRIPT (0.8.206): an instruction video's frames and sound, driven by a script file.
    struct VideoScript;
    std::shared_ptr<VideoScript> video;   // shared_ptr: the struct is defined late in the cpp, after the destructor
    void startVideoScript(const juce::File& script, const juce::File& folder);
    void freezeGrid();
    void thawGrid();
    // The empty instrument (no folder tree, no stop): a hint in the stop
    // workspace with a button that opens the user manual; gone once anything loads.
    // The hint sits on a panel of the window's own background colour, so that
    // the dividers between the division columns do not run through its text.
    struct HintPanel final : public juce::Component
    {
        void paint(juce::Graphics& g) override { g.fillAll(getLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId)); }
    };
    HintPanel emptyHintPanel;
    juce::Label emptyHintLabel;
    juce::TextButton emptyHintButton;
    juce::TextButton emptyHintCatalogButton;   // 0.9.145: the Organ catalog from the empty console
    void updateEmptyHint();
    // Sample folder trees of a division that are not on this computer (a
    // configuration from elsewhere): the notice under the division header
    // ("" = none) and its tooltip; the columns are rebuilt when the set changes.
    juce::String missingTreeNotice(int manual, bool detail) const;
    void updateMissingTreeNotices();
    juce::String lastMissingTreeSummary;
    double missingTreeCheckAt = 0.0;
    // Shows the tooltips of every control in the application (there was no
    // TooltipWindow before, so none of the setTooltip texts ever appeared).
    // 0.8.233: a HelpTooltipWindow - every tip ends with "For details press F1."
    std::unique_ptr<juce::TooltipWindow> tooltipWindow;

    LeftOnlyTextButton combinationSetButton{ "Set" };   // 0.9.79 (#230): a button the size of a piston, latched orange - not a tick box
    LeftOnlyTextButton previousCombinationButton{ "<<" };
    LeftOnlyTextButton nextCombinationButton{ ">>" };
    LeftOnlyTextButton bankDownButton{ juce::String(juce::CharPointer_UTF8("Bank \xe2\x96\xbc")) };   // Bank ▼
    LeftOnlyTextButton bankUpButton{ juce::String(juce::CharPointer_UTF8("Bank \xe2\x96\xb2")) };     // Bank ▲
    DisplayLabel bankLabel;   // 0.9.82: the rounded black display like the others; three lines: the combinations file ("default"), "Bank N", the annotation
    std::map<int, juce::String> bankNotes;   // 0.9.80: the banks' annotations (saved with the combinations)
    juce::String combinationsFileName;       // the combinations file in use (empty = the configuration's own, shown "default")
    void showBankMenu();                     // the "v" of the bank display: jump to an annotated bank
    juce::TextEditor bankNumberEditor, bankNoteEditor;   // 0.9.81: shown inside the display while editing (number left, note right)
    juce::TextButton bankListButton{ "v" };
    void beginBankEdit();
    void applyBankEdit();
    void setDivisionAlias(int manual, const juce::String& alias);   // 0.9.80: the header's name / the Divisions dialog
    juce::File combinationsDirectory() const;   // Documents/LibreOrgan/LibreCombinations (created on demand)
    DisplayLabel combinationDisplay;   // same look as the swell bar and the polyphony display
    juce::Label pistonCountLabel{ {}, "Pistons:" };
    juce::ComboBox pistonCountBox;
    juce::OwnedArray<juce::TextButton> pistonButtons;
    LeftOnlyTextButton saveCombinationsButton{ "Save" };
    LeftOnlyTextButton loadCombinationsButton{ "Load" };
    juce::Label couplerRailLabel{ {}, "Couplers:" };
    juce::Viewport couplerViewport;
    juce::Component couplerContent;
    juce::OwnedArray<juce::TextButton> couplerButtons;

    std::unique_ptr<juce::AudioDeviceSelectorComponent> audioSettings;
    // Pool of ASIO hosts: one AudioDeviceManager per open ASIO driver, shared by
    // every route (division or perspective) that plays through that driver. A
    // driver may be opened only once per process, but different drivers (several
    // audio interfaces) run side by side, each with its own host.
    // Since 0.8.47 the pool holds Windows Audio (WASAPI shared mode) hosts as
    // well: every route of one Windows Audio device plays through ONE stream and
    // one callback thread, rendered by the whole worker pool - as on ASIO. Before,
    // every route opened its own stream with its own thread: a division on one
    // route was bound to one core, and ten device threads starved against the
    // workers. Aggregated WASAPI and "none" keep private managers.
    std::vector<std::unique_ptr<juce::AudioDeviceManager>> asioHosts;
    std::array<juce::AudioDeviceManager*, SamplerEngine::maxManuals> manualAsioHost{};   // default perspective of each division: its host, or nullptr
    static bool isSharedHostType(const juce::String& typeName)
    {
        return typeName.equalsIgnoreCase("ASIO") || typeName.equalsIgnoreCase("Windows Audio")
            || typeName.equalsIgnoreCase("CoreAudio") || typeName.equalsIgnoreCase("ALSA") || typeName.equalsIgnoreCase("JACK");
    }
    // The system's own driver type: the default output of this type is where a
    // route without a saved device plays - and every route of a portable
    // configuration (its states say deviceType="default", whatever the platform).
    // Linux (0.9.97, #248): "JACK" - PipeWire's card of the system's output - when PipeWire carries the cards, else "ALSA".
    static juce::String defaultSharedTypeName();
    juce::AudioDeviceManager* findSharedHost(const juce::String& typeName, const juce::String& deviceName) const;
    juce::AudioDeviceManager* sharedHostFor(const juce::String& typeName, const juce::String& deviceName, const juce::XmlElement* state = nullptr);
    juce::String defaultDeviceNameOfType(const juce::String& typeName);   // the system's default output of a type ("" when none)
    std::pair<juce::String, juce::String> savedDefaultCard() const;        // 0.9.225: { type, name } of the saved default routing's card
    void findDefaultCardAtStart();                                         // 0.9.225 (Windows): the default card asked for before the first route opens
    bool anyRouteStillWants(const juce::String& deviceName);              // 0.9.225: a route in use that waits for this card
    juce::AudioDeviceManager* findAsioHost(const juce::String& deviceName) const { return findSharedHost("ASIO", deviceName); }
    juce::AudioDeviceManager* asioHostFor(const juce::String& deviceName, const juce::XmlElement* state = nullptr) { return sharedHostFor("ASIO", deviceName, state); }
    bool isAsioHost(const juce::AudioDeviceManager* manager) const;   // "is a shared host" (any type in the pool)
    int routesOnManager(const juce::AudioDeviceManager* manager) const;
    void pruneUnusedAsioHosts();
    // Choosing another device in a tab of a shared host moves only that route to the device's host.
    void installAsioDeviceInterceptor(juce::AudioDeviceSelectorComponent& selector, int manualIndex,
        const juce::String& perspective);
    void moveRouteToSharedDevice(int manualIndex, const juce::String& perspective, const juce::String& typeName, const juce::String& deviceName);
    void moveRouteToAsioDevice(int manualIndex, const juce::String& perspective, const juce::String& deviceName)
    {
        moveRouteToSharedDevice(manualIndex, perspective, "ASIO", deviceName);
    }
    // The division's own route joins a shared host (type, device, saved state) or
    // keeps its private manager without a device (none).
    void attachDivisionRoute(int manualIndex, const juce::String& typeName, const juce::String& deviceName, const juce::XmlElement* state);
    // Aggregated WASAPI: the route's configured channels become the device's
    // open endpoints - called whenever such a device starts for a route (so every
    // path applies them) and when the user ticks channels. Endpoints that cannot
    // be opened are refused: their channels drop out of the configuration (none,
    // as the Windows Audio type refuses such a device) and the log names them.
    // Returns true when the configured channels had to change.
    bool applyAggregateSelection(int manualIndex, const juce::String& perspective, juce::AudioIODevice* device);
    // "<< none >>" chosen for a route: only this route lets go of its device (a
    // shared ASIO host keeps playing the other routes). The quiet variant does the
    // work without muting, dialog hooks or saving (for "set for all").
    void detachRouteAudio(int manualIndex, const juce::String& perspective);
    void detachRouteAudioQuietly(int manualIndex, const juce::String& perspective);
    std::unique_ptr<DivisionAudioCallback> primaryAudioCallback;
    // Divisions 1.. (the pedal uses deviceManager): one entry per manual.
    std::array<std::unique_ptr<juce::AudioDeviceManager>, SamplerEngine::maxManuals - 1> extraAudioManagers;
    std::array<std::unique_ptr<juce::AudioDeviceSelectorComponent>, SamplerEngine::maxManuals - 1> extraAudioSettings;
    std::array<std::unique_ptr<DivisionAudioCallback>, SamplerEngine::maxManuals - 1> extraAudioCallbacks;
    struct PerspectiveAudioRoute
    {
        int manual = 0;
        juce::String perspective;
        std::unique_ptr<juce::AudioDeviceManager> manager;
        juce::AudioDeviceManager* managerInUse = nullptr;
        std::unique_ptr<juce::AudioDeviceSelectorComponent> selector;
        std::unique_ptr<DivisionAudioCallback> callback;
    };
    std::map<std::string, std::unique_ptr<PerspectiveAudioRoute>> perspectiveAudioRoutes;
    std::unique_ptr<juce::ThreadWithProgressWindow> activeMerger;
    std::unique_ptr<juce::ThreadWithProgressWindow> activeFolderLoader;

    std::array<juce::MidiKeyboardState, SamplerEngine::maxManuals> manualKeyboardStates;

    // ========== PŘIDANÉ: ZAMEZENÍ DVOJÍHO SPUŠTĚNÍ TÓNU ==========
    // processNextMidiEvent() v handleIncomingMidiMessage() vyvolá listener
    // (handleNoteOn/handleNoteOff), který by tón spustil podruhé.
    bool suppressKeyboardStateNotes = false;
    // ========== KONEC PŘIDANÉ ČÁSTI ==========

    struct ManualConfig
    {
        // 0.9.101: a module's ON / OFF (off = the sound passes untouched, the values stay) - part of the module's
        // values: copied with them to linked routes, saved as "effectsOff" ("volume,eq"; absent = all on).
        struct EffectSwitches
        {
            bool volume = true, separation = true, eq = true, ir = true;
            bool distribution = true;   // 0.9.177: Pipe distribution (off = every speaker plays every pipe)
            bool operator== (const EffectSwitches& o) const { return volume == o.volume && separation == o.separation && eq == o.eq && ir == o.ir && distribution == o.distribution; }
        };
        struct PerspectiveAudioConfig
        {
            EffectSwitches on;
            std::vector<int> outputChannels{ 0, 1 };
            juce::String audioDeviceStateXml;
            float volumeDb = 0.0f;
            float channelSeparation = 1.0f;   // 1 = pipes only on their own channel pair, 0 = the same sum everywhere
            juce::String reverbIrPath;     // impulse response WAV of this perspective's IR reverb (empty = none)
            float reverbWet = 0.3f;        // dry/wet ratio 0..1
            SamplerEngine::ReverbTone reverbTone;   // high/low cut, pre-delay, wet level, decay
            SamplerEngine::EqSettings eq;  // 0.9.89: the route's parametric EQ
            // 0.9.89 LINKED (the user's design): a module of the route follows its PERSPECTIVE's settings
            // (perspectiveEffects) while linked - the values above are then copies of the perspective's and the
            // dialog's sliders are locked; switched off, the route keeps its own. New routes are born linked.
            bool linkedVolume = true, linkedSeparation = true, linkedEq = true, linkedIr = true;
            // 0.9.177 PIPE DISTRIBUTION (the first, fixed item of the chain): how the pipes are spread over the
            // route's places - 0 by key, 1 by key and stop, 2 by speaker load (SamplerEngine::setPerspectiveDistribution).
            int distribution = 0;
            bool linkedDistribution = true;
        };
        juce::String deviceIdentifier;
        int midiChannel = 1;
        // 0.9.220 SEVERAL KEYBOARDS FOR ONE DIVISION: deviceIdentifier + midiChannel is the first keyboard, these are
        // the further ones (four at most). The identifier "*" = any device: that channel from every MIDI input.
        struct KeyboardSource { juce::String identifier; int channel = 1; };
        std::vector<KeyboardSource> moreKeyboards;
        static constexpr int maxMoreKeyboards = 4;
        std::vector<KeyboardSource> keyboardSources() const
        {
            std::vector<KeyboardSource> list;
            if (deviceIdentifier.isNotEmpty()) list.push_back({ deviceIdentifier, midiChannel });
            for (auto& more : moreKeyboards) if (more.identifier.isNotEmpty()) list.push_back(more);
            return list;
        }
        bool hasKeyboard(const juce::String& identifier, int channel) const
        {
            if (identifier.isEmpty()) return false;
            if (deviceIdentifier == identifier && midiChannel == channel) return true;
            for (auto& more : moreKeyboards) if (more.identifier == identifier && more.channel == channel) return true;
            return false;
        }
        // False: it is there already, or there is no room for one more.
        bool addKeyboard(const juce::String& identifier, int channel)
        {
            channel = juce::jlimit(1, 16, channel);
            if (identifier.isEmpty() || hasKeyboard(identifier, channel)) return false;
            if (deviceIdentifier.isEmpty()) { deviceIdentifier = identifier; midiChannel = channel; return true; }
            if ((int) moreKeyboards.size() >= maxMoreKeyboards) return false;
            moreKeyboards.push_back({ identifier, channel });
            return true;
        }
        bool removeKeyboard(const juce::String& identifier, int channel)
        {
            if (deviceIdentifier == identifier && midiChannel == channel && identifier.isNotEmpty())
            {
                deviceIdentifier.clear(); midiChannel = 1;
                if (!moreKeyboards.empty()) { deviceIdentifier = moreKeyboards.front().identifier; midiChannel = moreKeyboards.front().channel; moreKeyboards.erase(moreKeyboards.begin()); }
                return true;
            }
            for (size_t i = 0; i < moreKeyboards.size(); ++i)
                if (moreKeyboards[i].identifier == identifier && moreKeyboards[i].channel == channel) { moreKeyboards.erase(moreKeyboards.begin() + (std::ptrdiff_t) i); return true; }
            return false;
        }
        void clearKeyboards() { deviceIdentifier.clear(); midiChannel = 1; moreKeyboards.clear(); }
        bool disableVelocity = true;
        int bassOctaveLayout = 0; // 0 standard, 1 short octave, 2 CDD#, 3 CDE
        int midiTranspose = 0;    // the MIDI keyboard plays this many semitones away (-24..24)
        bool bassLayoutFollowsTranspose = false;   // 0.9.93: the bass octave layout sits on the keys that play the division's lowest octave (after the transposition), not on MIDI 36-44
        juce::String expressionDeviceIdentifier;
        int expressionChannel = 1;
        int expressionController = -1;
        int expressionMinimum = 127;
        int expressionMaximum = 0;
        bool expressionInverted = false;   // 0.9.189: the swell pedal sends its highest value when CLOSED ("Inverse MIDI value")
        int divisionalPistons = 0;          // 0.9.190: how many divisional combinations the division has (0 = off)
        bool divisionalHoldsCouplers = false;   // ... and whether they hold the couplers of its keyboard
        float expressionPosition = 1.0f;
        float expressionMaxAttenuationDb = 13.0f;
        float expressionInertiaMs = 300.0f;
        juce::String folderPath;                     // first folder tree of the division
        std::vector<juce::String> extraFolderPaths;  // further trees loaded into the same division
        std::vector<int> outputChannels{ 0, 1 };
        float divisionVolumeDb = 0.0f;
        bool allowRandomTuningError = true;
        bool allowPipeCoupling = true;
        bool tremulantEnabled = false;
        float tremulantRateHz = 4.4f;
        float tremulantDepthCents = 6.0f;
        float tremulantDefaultHz = 0.0f;         // 0.9.150: the speed a Hauptwerk definition gives this tremulant (0 = none known) - the rate's default
        // The default of the tremulant's rate (double click, the bar's fill, a reset): the definition's speed when
        // there is one, else the speed of its recordings, else the program's own figure.
        double tremulantRateDefault(double fallback) const noexcept
        {
            return tremulantDefaultHz > 0.0f ? (double)tremulantDefaultHz : tremulantRecordedHz > 0.0f ? (double)tremulantRecordedHz : fallback;
        }
        float tremulantPitchDropCents = -1.0f;   // 0.9.150: the whole pitch while the tremulant runs (-20..0 cents): it takes wind
        float tremulantRankDriftDegrees = 260.0f;
        float windDepthCents = 15.0f;   // 0.9.75: 15 cents (the pedal's profile 20)
        float windFrequencyHz = 7.5f;
        float windOscillations = 7.0f;
        float windOscillationStrength = 23.3f;
        float windSmoothingMs = 170.0f;
        uint8_t windTargetMask = 0;
        uint8_t tremulantTargetMask = 0;   // 0.9.88: the OTHER divisions this tremulant shakes (bit = division); travels with the organ
        // 0.9.150 RECORDED TREMULANTS: the rate the organ's tremmed samples were recorded at (a definition's
        // "frequency when engaged", else measured from the files; 0 = not known) and the tick "Recorded tremulant":
        // the rate stands at the recorded one and the stops with a recording play it instead of the model. A rate
        // moved away unticks; ticking sets the rate back. Both travel with the organ.
        float tremulantRecordedHz = 0.0f;
        bool tremulantRecorded = true;
        // Compass of the division (MIDI keys): the per-key voicing sliders cover it.
        // Pedal defaults to 36-67 (set in the constructor), manuals to 36-96.
        int compassLow = 36, compassHigh = 96;
        juce::String alias;   // 0.9.80: the division's own name shown beside its numeral ("I. Hauptwerk"); travels with the organ
        juce::String audioDeviceStateXml;
        std::map<std::string, PerspectiveAudioConfig> perspectiveAudio;
        // Stop building (the table of the Stop building dialog): which sample
        // folder of which tree forms which perspective of which stop. While
        // inactive the division is built by the automatic rules (folder names).
        struct StopBuild
        {
            struct FolderRef
            {
                int tree = 0; juce::String relativePath;   // tree 0 = folderPath, 1.. = extraFolderPaths
                juce::StringArray morePaths;               // further folders of the same perspective in the same tree: the L and R halves of a stereo stop (0.8.160)
                bool unloaded = false;                     // 0.9.134 (#265): kept in the table but NOT loaded (the load box's perspectives, the Stop List's "-"); saved as "unloaded"
            };
            struct Entry
            {
                juce::String name, alias;
                bool customName = false;                      // typed by the user, not derived from the folders
                // 0.9.132 (the user: "řádek ruchu se má poznat strukturálně ... taková věc má mít svůj příznak"): the row
                // is the BUTTON OF A NOISE - the key of that noise's button in the noises' model (never a guess from
                // the row's name or its empty folders). Saved as "noise"; set when the Noises put the button on the grid.
                juce::String noiseKey;
                // 0.9.153: where the row stood before ("<division>|<name>": a drag to another division, a rename, a
                // name taken there) - a combination stored before still finds its stop. Saved as "former".
                juce::StringArray formerKeys;
                void noteFormerAddress(int manual, const juce::String& oldName)
                {
                    const auto key = juce::String(manual) + "|" + oldName;
                    if (oldName.isNotEmpty() && !formerKeys.contains(key)) formerKeys.add(key);
                    while (formerKeys.size() > 12) formerKeys.remove(0);
                }
                bool child = false;                           // indented under the previous non-child row (stop folder)
                // 0.9.150 RECORDED TREMULANTS: a row of the SECOND level - the folders hold the same pipes recorded
                // with a tremulant running. It belongs to the nearest row above that is no such recording, sounds
                // instead of it while the tremulant of division 'tremmedManual' shakes the keys' division, has no
                // button, no alias and no transmissions. 'child' is ALWAYS true with it (every rule for nested rows
                // holds). Saved as "tremmed": <division>; -1 = an ordinary row. Its own flag - never a guess.
                int tremmedManual = -1;
                // 0.9.156: the speed (Hz) this recording was made at, carried by the ROW from the moment it names
                // another tremulant than the one it came with (its stop moved to another division, "Tremmed by"
                // chosen by hand); 0 = the recorded speed of the tremulant it names. Saved as "tremmedHz".
                float tremmedHz = 0.0f;
                bool isTremmed() const noexcept { return tremmedManual >= 0 && trSource.isEmpty(); }
                int sampleOffset = 0;                         // the stop's transposition: the files' numbers minus the keys they land on (0.8.155; Stop List "Transp.")
                bool sampleOffsetSet = false;                 // known ("sampleOffset" in the file: a definition, the user, or found before); unset: the loader finds it from the smpl pitches (0.8.158)
                std::map<juce::String, FolderRef> folders;    // perspective -> folder
                // A transmission shown as a row of its receiving division (Stop List
                // "Show Trsm."): never written into the table, applied to the engine.
                juce::String trSource;                        // the source stop's name (empty = a stop row)
                int trSourceManual = -1;                      // ... and its division
                int trOriginalManual = -1, trOrdinal = 0;     // its identity when the dialog opened (division, ordinal there)
                int trShift = 0;
                juce::String trMaster;                        // the stop folder it was indented under when the dialog opened
                bool isTransmission() const noexcept { return trSource.isNotEmpty(); }
            };
            bool active = false;
            std::vector<juce::String> perspectives;
            std::vector<Entry> entries;
            std::vector<juce::String> legacyTrees;   // the division's tree list as read from the settings (migration to the pool)
        };
        StopBuild stopBuild;
    };
    std::array<ManualConfig, SamplerEngine::maxManuals> manualConfigs;
    // 0.9.89: the effects of a PERSPECTIVE (organ-wide, keyed by the lower-case name): what every linked route of
    // it plays. Saved with the organ ("perspectiveEffects"); an old file without the block takes each
    // perspective's values from its first route, and a route stays linked only where its values agree.
    enum class EffectModule { Volume, Separation, Eq, Ir, Distribution };
    // 0.9.102: a plug-in of a perspective's chain ("vst:<id>" in PerspectiveEffects::chain). What travels with the
    // organ is its description and its state - never the plug-in itself; where it is not installed the slot stays
    // (grey, its state kept and written back).
    struct PluginSlot
    {
        juce::String id;
        juce::PluginDescription description;
        juce::MemoryBlock state;
        bool on = true;
    };
    // A plug-in of a slot at work on ONE route: an instance per stereo pair of the route, and the engine's stage.
    struct LivePlugin
    {
        std::vector<std::unique_ptr<juce::AudioPluginInstance>> instances;
        std::shared_ptr<SamplerEngine::RoutePluginStage> stage;
        double rate = 0.0;
        juce::String error;       // why it is not loaded (not installed here, refused the stereo layout ...)
    };
    std::map<std::string, std::shared_ptr<LivePlugin>> livePlugins;   // "<slot id>|<route key>"
    std::map<juce::String, std::unique_ptr<juce::DocumentWindow>> pluginWindows;   // by slot id; the editor shown belongs to the slot's first instance
    std::set<std::string> routesWithChain;
    bool pluginSafeStartSaid = false;
    int pluginSyncDivider = 0;
    // 0.9.102: the instance whose editor is open, watched: its parameter values at the last look (what changed
    // since goes to the sister instances - never every parameter at every look) and what the plug-in itself
    // reports (a state that is no parameter - a file it loaded -, a latency that changed).
    struct PluginSourceWatch final : public juce::AudioProcessorListener
    {
        juce::AudioPluginInstance* source = nullptr;
        juce::String perspective;
        std::vector<float> last;
        std::atomic<bool> stateChanged{ false }, latencyChanged{ false };
        bool sawStateChange = false;
        double stateCopyDueMs = 0.0, lastStateCopyMs = 0.0;
        void audioProcessorParameterChanged(juce::AudioProcessor*, int, float) override {}
        void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails& details) override
        {
            if (details.nonParameterStateChanged || details.programChanged) stateChanged.store(true);
            if (details.latencyChanged) latencyChanged.store(true);
        }
    };
    std::map<juce::String, std::shared_ptr<PluginSourceWatch>> pluginWatches;   // by slot id, while its editor is open
    std::set<juce::String> pluginStateDirty;                                    // slots whose setting changed since it was last taken into the slot
    void copyPluginStateToSisters(const juce::String& perspective, const juce::String& id);
    PluginSlot* pluginSlot(const juce::String& perspective, const juce::String& id);
    juce::String addPlugin(const juce::String& perspective, const juce::PluginDescription& description);   // returns the slot's id
    void removePlugin(const juce::String& perspective, const juce::String& id);
    void setPluginOn(const juce::String& perspective, const juce::String& id, bool on);
    void showPluginEditor(const juce::String& perspective, const juce::String& id);
    void closePluginEditor(const juce::String& id);
    juce::String pluginStatus(const juce::String& perspective, const juce::String& id, juce::String* warning = nullptr);   // loaded on N routes, latency, time per block - or why not
    void rebuildPluginChains();           // the instances and every route's chain, from the model
    void capturePluginStates();           // the instances' states into the slots (before a save)
    void syncPluginState(const juce::String& perspective, const juce::String& id, bool closing = false);   // withState false: the parameters alone (ten times a second while its editor is open)   // the edited instance's state to its sisters on the other routes
    void watchPlugins();                  // once a second: a plug-in the engine switched off, a route whose rate changed, open editors
    static juce::var pluginsToVar(const std::vector<PluginSlot>& plugins);
    static void pluginsFromVar(const juce::var& v, std::vector<PluginSlot>& plugins);
    struct PerspectiveEffects
    {
        std::vector<PluginSlot> plugins;   // 0.9.102
        float volumeDb = 0.0f, channelSeparation = 1.0f;
        juce::String reverbIrPath; float reverbWet = 0.3f; SamplerEngine::ReverbTone reverbTone;
        SamplerEngine::EqSettings eq;
        int distribution = 0;              // 0.9.177: Pipe distribution (0 by key, 1 by key and stop, 2 by speaker load)
        ManualConfig::EffectSwitches on;   // 0.9.101
        juce::StringArray chain;          // 0.9.101: the order of the movable modules ("volume", "separation", "eq", later the plug-ins); empty = that order. One per perspective: its routes share it.
    };
    static bool& effectSwitchOf(ManualConfig::EffectSwitches& s, EffectModule m);
    static juce::String effectsOffText(const ManualConfig::EffectSwitches& s);
    static ManualConfig::EffectSwitches effectsOffFrom(const juce::var& v);
    bool effectOn(const juce::String& perspective, int manual, EffectModule module);                 // manual < 0: the perspective's
    void setEffectOn(const juce::String& perspective, int manual, EffectModule module, bool on);
    void applyRouteSwitches(int manual, const juce::String& perspective);                             // the route's ON / OFF into the engine
    // 0.9.177 Pipe distribution: the places a route has to spread its pipes over (a speaker for a mono sample, a
    // pair for a stereo one; fewer than 2 = nothing to distribute), and the same asked of a perspective (manual -1:
    // the most of its routes; 'detail' = one line per division for the panel).
    int distributionPlaces(int manual, const juce::String& perspective, juce::String* detail = nullptr);
    juce::StringArray effectChain(const juce::String& perspective);                                   // the movable modules in their order
    void moveEffectInChain(const juce::String& perspective, const juce::String& id, const juce::String& beforeId);
    std::map<std::string, PerspectiveEffects> perspectiveEffects;
    PerspectiveEffects& effectsOfPerspective(const juce::String& perspective);
    void applyRouteEffect(int manual, const juce::String& perspective, EffectModule module);    // the stored values of that module of the route into the engine
    static juce::var eqToVar(const SamplerEngine::EqSettings& eq);
    static SamplerEngine::EqSettings eqFromVar(const juce::var& v);
    void chooseReverbIrForPerspective(const juce::String& perspective);                        // the file dialog for a perspective's IR (every linked route takes it)
    void perspectiveEffectChanged(const juce::String& perspective, EffectModule module);        // copied into every linked route of it, applied, saved
    juce::StringArray setEffectModuleForAllPerspectives(const juce::String& perspective, EffectModule module);   // 0.9.150: this module to every other perspective (never the auxiliary)
    void setRouteEffectLinked(int manual, const juce::String& perspective, EffectModule module, bool linked);   // on = the perspective's values taken
    bool routeEffectLinked(int manual, const juce::String& perspective, EffectModule module) const;
    void unlinkRouteEffect(int manual, const juce::String& perspective, EffectModule module);   // a change of the route's own control (MIDI) ends the link
    bool routeCardClippedSince(int manual, const juce::String& perspective, double sinceMs) const;   // 0.9.100: the SUM on this route's card passed the limiter since then
    bool routeEffectsActive(int manual, const juce::String& perspective) const;                // the fx button is orange: something set apart or off default
    bool perspectiveEffectsActive(const juce::String& perspective) const;
    int routesLinked(const juce::String& perspective, EffectModule module, juce::StringArray* apart = nullptr) const;   // how many of its routes follow (the others named)
    static bool& linkedFlagOf(ManualConfig::PerspectiveAudioConfig& c, EffectModule m);
    static void copyEffectModule(const PerspectiveEffects& p, ManualConfig::PerspectiveAudioConfig& c, EffectModule m);
    static bool effectModuleAgrees(const PerspectiveEffects& p, const ManualConfig::PerspectiveAudioConfig& c, EffectModule m);
    static const char* effectModuleName(EffectModule m);
    // 0.9.211 THE THREE VOLUMES. What a division plays in a perspective = Division volume (the divisions' balance,
    // every perspective, the auxiliary and the noises of the division too) + the perspective's Volume (every
    // division of it together) + the route's OWN volume, which is RELATIVE to its perspective (0 dB by default):
    // PerspectiveAudioConfig::volumeDb holds that relative value from this version on, and its linkedVolume flag
    // stays true for good - nothing is copied over anything, so nothing can flatten the divisions.
    float routeVolumeForEngine(int manual, const juce::String& perspective) const;   // the perspective's + the route's own; under -90 = silent
    struct VolumeSplit
    {
        std::map<int, float> division;                               // per division: its level (the middle one of its perspectives)
        std::map<std::string, float> perspective;                    // per perspective (lower case): what is common to its divisions beyond that
        std::map<std::pair<int, std::string>, float> own;            // the rest, per route (nought when under 0.05 dB)
    };
    static VolumeSplit splitRouteVolumes(const std::map<std::pair<int, std::string>, float>& levels);
    juce::String volumeSplitText(const VolumeSplit& split) const;
    void applyAllRouteVolumes();                                     // every route's volume told to the engine anew
    void showEffectsDialog(const juce::String& perspective, int manual);                        // manual -1 = the perspective's own dialog
    std::unique_ptr<juce::DialogWindow> effectsWindow;                                         // one at a time (modeless)
    // 0.9.90 (the user: "all fx must be switchable off = everything default; right-click reset, and a reset button in the
    // dialog"): a route's module reset = LINKED to the perspective again; a perspective's module reset = the defaults,
    // copied into every route of it (every route linked again). manual -1 = the perspective.
    void resetEffectModule(const juce::String& perspective, int manual, EffectModule module);
    void resetEffects(const juce::String& perspective, int manual);                           // every module
    int effectsDialogModule = 0;                                                               // the module shown last (the dialog opens on it again when retargeted); -1 = division volume, 0 = Volume at first
    // 0.9.90: a drop of routes onto an Aggregated WASAPI card in the Audio routing goes through the "set for all"
    // queue and its progress window (the aggregate opens anew per route, up to a second each - "the user does not
    // know what is going on").
    // 0.9.94: a step may name its own card (a routing file sets many cards in one run; type "" = the queue's card)
    // or take the route's device away (detach).
    struct RoutingAssignStep { int manual; juce::String perspective; std::vector<int> channels; bool changeDevice; juce::String type, name; double rate = 0.0; int buffer = 0; bool detach = false; };
    // 0.9.94 (the user, after four rounds): the ROUTING FILE. Saved whole (the cables: card, outputs, rate, buffer of
    // every route - and the effects: volumes, separation, EQ, IR, LINKED, the division volumes), loaded as "cables
    // only" (the default) or "cables and effects" (a warning: the effects carry the volumes of the divisions and
    // perspectives - another organ's balance). The default for new organs is this computer's own file beside
    // settings.json and brings the CABLES alone, by itself, to an organ that carries no audio of this computer.
    juce::var routingToVar();
    void applyRouting(const juce::var& data, bool withEffects, const juce::String& sourceName);
    juce::File defaultRoutingFile() const;
    void saveRoutingToFile();
    void loadRoutingFromFile();
    void askRoutingLoad(const juce::File& file);   // the one box: cables only / cables and effects / cancel
    void handleMidiFrom(const juce::String& arrivedFrom, const juce::MidiMessage& message);   // the body of handleIncomingMidiMessage (the test hook enters here)
    int midiInputUses(const juce::String& identifier);                              // 0.9.222: how many keyboards, pedals and learned things name that MIDI input
    void midiInputHeardAs(const juce::String& from, const juce::String& to);       // 0.9.222: two inputs are one keyboard - whatever names the one names the other
    void saveDefaultRouting();
    void applyDefaultRoutingIfDue();          // from the timer, once the load is over
    bool defaultRoutingPending = false;       // set when an organ without this computer's audio was loaded
    juce::File lastRoutingDirectory;
    std::unique_ptr<juce::FileChooser> routingChooser;
    bool applyAllRoutingMode = false;
    std::vector<RoutingAssignStep> routingAssignQueue;
    juce::String routingAssignType, routingAssignName;
    double routingAssignRate = 0.0; int routingAssignBuffer = 0;
    juce::StringArray routingAssignDone, routingAssignRefused;
    std::function<void()> routingAssignFinished;
    void beginRoutingAssign(const juce::String& type, const juce::String& name, double rate, int buffer, std::vector<RoutingAssignStep> steps, std::function<void()> finished);
    // 0.9.95 (#242): a route sent to a card that did not open keeps THAT card as its remembered device (the watcher
    // of missing devices then opens it when it answers) - before, the old device stayed remembered and the watcher
    // put the route back on it: the user's move was undone behind his back.
    void rememberWantedRouteDevice(int manualIndex, const juce::String& perspective, const juce::XmlElement& wanted);
    // The device lists of the Audio routing read again (Linux: ALSA and JACK; elsewhere nothing to do).
    void rescanAudioDeviceLists(const juce::String& why);
    void refreshSoundCardsQuietly();   // Linux with PipeWire: the cards that came or went since the last look (the open Audio routing asks every 2 s)
    // 0.9.89: the audio meter's painting and state, shared by the console display and the Audio routing dialog.
    static void paintOutputMeter(juce::Graphics& g, juce::Rectangle<int> area, float meterDb, bool clipNow, bool clipLatched);
    void outputMeterState(float& meterDb, bool& clipNow, bool& clipLatched) const;
    void clearOutputClipLatch();
    // The tree pool: every loaded sample folder tree, once, for the whole organ.
    // FolderRef.tree indexes this list; the per-division folderPath/extraFolderPaths
    // are derived from the tables (syncDivisionTreeLists) for the older code paths.
    std::vector<juce::String> sampleTrees;
    int poolIndexOf(const juce::String& path) const;
    int addTreeToPool(const juce::String& path);           // returns its index
    void syncDivisionTreeLists();
    void dropNestedTrees();   // a tree inside another loaded tree goes: its rows point into the outer one (0.8.143)
    void loadTreeIntoDivision(const juce::File& tree, int manual);   // a new tree: its stops join the division's table
    // The pool tree at that index is replaced by another folder, wherever it is
    // and whatever its name: the table rows keep their folders (relative to the
    // tree), every division that uses it is rebuilt. "Replace ... with another
    // folder" of the Stop List and of the missing-tree notice.
    void relocateTree(int poolIndex, const juce::File& newFolder);
    // 0.8.202: the tree found from ANY folder of the set the user chose (the tree, a folder above
    // it, a neighbour), its content checked against the Stop List rows, the other missing trees
    // looked for around it, all loaded at once, the place remembered as a sample location.
    void relocateTreeSmart(int poolIndex, const juce::File& chosen);
    bool applyTreeRelocation(int poolIndex, const juce::File& newFolder);   // the path replaced in the pool and the divisions, no reload
    juce::StringArray treeRowFolders(int poolIndex) const;                  // the folders the Stop List rows expect inside the tree (relative)
    int treeFoldersFound(int poolIndex, const juce::File& folder, juce::StringArray* missing = nullptr) const;   // how many of them lie under the folder; -1 = no row names one
    void chooseFolderForMissingTree(int poolIndex);                          // the folder chooser of the notice's menu
    void showMissingTreesMenu(int manual);   // the notice under a division header was clicked
    // 0.8.218: the missing trees looked for in the OTHER archives beside the chosen ones / the configuration
    // (a set sold as several separate rars: Dom Bedos): candidates by a shared name part, confirmed by their
    // contents, one box "Read them too?". explicitRequest = from the notice's menu (says so when none is found).
    void offerNeighbourArchives(bool explicitRequest);
    juce::StringArray neighbourArchivesAsked;   // configuration files asked in this session (the automatic offer once)
    // The name sieve (0.8.218): the first-volume rars in 'folders' (not in 'exclude') whose letters-only stem
    // shares >= 4 leading letters with one of 'like' or holds a >= 4-letter word of 'nameWords'; at most 24.
    static std::vector<juce::File> archivesNamedLike(const std::vector<juce::File>& folders, const std::vector<juce::File>& like,
                                                     const juce::String& nameWords, const std::vector<juce::File>& exclude, bool alsoRead = false);
    // 0.8.219: Load Configuration of an archive holding no definition - the archives beside it with a name like
    // it are read; one of them holding a definition is offered: "Load from the definition" with all of them.
    void offerDefinitionBeside(const std::vector<juce::File>& archives, bool merge);
    // Linux: a .desktop entry and the icon in every size under ~/.local/share, so
    // the program has its icon in the menu, the dock and the file manager.
    void installLinuxDesktopEntry(bool silent = false);
    // 0.8.249: the menu entry runs a launcher script that finds the executable (Executable.txt, else the usual
    // folders); at every start the program notes its path and repairs the entry and the script when they lag.
    void refreshLinuxLauncher();
    static juce::File linuxLauncherScript();
    juce::File linuxExecutableNoteFile() const;
    void unloadTreeFromPool(const juce::String& path);     // the tree and every stop built from it, in every division
    void unloadAllTreesFromPool();                           // every tree: the rows stay as empty stops, every division reloads (empty)
    std::shared_ptr<std::vector<SamplerEngine::FolderAssignment>> stopMapForDivisions(const std::set<int>& divisions) const;
    // Stop building helpers (see ManualConfig::StopBuild).
    std::vector<juce::String> divisionTrees(int manual) const;   // the pool trees the division's table uses (or its legacy lists)
    juce::File resolveStopBuildFolder(int manual, const ManualConfig::StopBuild::FolderRef& ref) const;
    // Every stop without an alias gets the bare name of its sample folder as its
    // alias (no parent folders, no perspective prefix); applied to the tables,
    // the loaded stops and the grid at once. Returns how many were filled.
    int fillAliasesFromFolders();
    // "Report a problem...": the dialog that bundles the logs, settings, a
    // description of the computer and the audio devices and screenshots into a
    // folder on the Desktop and opens the GitHub bug report with the fields filled in.
    void showProblemReportDialog();
    // 0.9.102: plug-ins. The folders the user added to the systems' own (this computer's setting "pluginFolders").
    juce::StringArray pluginFolders;
    std::unique_ptr<juce::FileChooser> pluginFolderChooser;
    void startPluginScan(bool everything, int secondsPerFile, bool refusedOnly);
    void showPluginList();
    void showPluginSettings();
    juce::String editorSectionWanted;   // the section the Configuration Editor scrolls to when it opens next
    void showLongMessage(const juce::String& title, const juce::String& body);   // a message that may not fit an alert box: read-only text with scrollbars and OK
    juce::File writeProblemReport(const juce::String& what, const juce::String& steps,
        const juce::Array<juce::File>& extraShots, juce::URL& issueUrl);   // 0.9.96: ONE file in the folder, logs.zip - the window pictures (always taken) inside it
    // After the report: the message with "Open the GitHub form" (again) and "Open the report folder".
    static void showAfterReport(const juce::URL& url, const juce::File& folder, const juce::String& title = "Report a problem",
        const juce::String& message = {}, const juce::String& formButton = "Open the GitHub form", const juce::String& folderButton = "Open the report folder");
    // After a portable save (0.8.194): the same window as after a report - "Publish on GitHub"
    // opens the issue form prefilled and the Publish folder with the zip and the README beside it.
    void showPublishWindow(const juce::File& folder, const juce::File& zip, const juce::File& readme, bool launch);
    static void arrangeReportWindows(const juce::File& folder);   // the browser on the left half of the screen, the file manager with the report folder on the right (0.8.139)
    static const juce::Displays::Display* displayOfMainWindow();   // the screen the main window is on (0.8.146)
    std::shared_ptr<std::vector<SamplerEngine::FolderAssignment>> stopBuildMap(int manual) const;   // nullptr while inactive
    ManualConfig::StopBuild deriveStopBuildFromEngine(int manual) const;   // the table as the loaded stops are
    void extendStopBuildWithTree(int manual, const juce::File& tree, int treeIndex);   // a tree added to a built division (pendingTreeJoin, when set for the tree, says which folders join rows)
    // 0.9.23 (the user: "nevytvořily se stop foldery z L a R"): a half of a stereo stop the scan found (component L/R)
    // goes into a STOP FOLDER of the table - a container row named after the stop and a child row per half
    // ("<stop> L", "<stop> R"), as the definition import makes them - never one row with "+ half" any more.
    static void placeHalfInTable(ManualConfig::StopBuild& build, const juce::String& stopName, const juce::String& component,
                                 const juce::String& perspective, const ManualConfig::StopBuild::FolderRef& ref,
                                 const juce::String& containerAlias = {}, const juce::String& childAlias = {});   // 0.9.32: the aliases from the folder names
    std::set<int> treeJoinedDivisions;   // 0.8.220: the OTHER divisions whose rows the last extendStopBuildWithTree gave a perspective (reloaded too)
    // 0.8.220: folders that are ANOTHER PERSPECTIVE of the division's rows (Bergen op Zoom: the Distant package's
    // "06-far__HW_Octava2" beside the rows' "03-ortf_HW_Octava2" / "04-ab_" / "05-rea_"). The new names share their
    // ending with a row's folder name after a prefix of their own (the ending >= 4 characters, the heads end at a
    // separator and differ); ONE head must carry at least three and four in five of the new folders and must not
    // be a prefix the division knows already - else nothing is joined (a foreign organ stays foreign).
    struct PerspectiveMatch { juce::String head; int candidates = 0, matched = 0; std::map<juce::String, size_t> rowOfFolder; juce::String why; };   // rowOfFolder: lower-case new folder name -> base entry index
    static PerspectiveMatch matchFoldersAsPerspective(const std::vector<juce::String>& newFolderNames, const std::vector<ManualConfig::StopBuild::Entry>& baseEntries,
                                                      const std::vector<juce::String>& knownPatterns);
    // 0.8.221 THE GATE (the user's law: "perspektivy musí mít absolutně stejné ladění v smpl"): two folders are
    // the same pipes from two microphones only when the smpl chunks (unity note + pitch fraction, bit for bit) of
    // their same-named files agree - one difference refuses; a degenerate smpl (few distinct values, no chunk)
    // falls back to the measured f0 of the lowest files within 2 cents. Header reads, no audio otherwise.
    struct TuningGate { int compared = 0, same = 0, different = 0; bool degenerate = false, passed = false; juce::String why; };
    static TuningGate compareFolderTuning(const juce::File& a, const juce::File& b, int maxFiles = 8);
    // A tree offered to "Load folder": the name match and the gate decided before the table is touched.
    struct TreeJoinPlan
    {
        juce::File tree;
        juce::String head, label;
        std::map<juce::String, std::pair<int, size_t>> rows;   // lower-case folder name -> (division, row) confirmed by the gate
        int candidates = 0, named = 0, confirmed = 0, refused = 0, degenerate = 0;
        juce::String why;
        struct Pair { juce::String name; juce::File added, base; int manual = 0; size_t row = 0; };
        std::vector<Pair> pairs;   // the name matches to be gated (filled on the message thread, gated on a worker)
    };
    std::unique_ptr<TreeJoinPlan> pendingTreeJoin;   // consumed by extendStopBuildWithTree
    std::unique_ptr<TreeJoinPlan> planTreeJoin(const juce::File& tree, int manual);   // the name match over every division's rows
    // 0.8.223 (the user's rules): the prefix of a perspective is the head ALL the stops of that perspective carry -
    // read off the Stop List tables (label -> head, perspectives with one folder or no common head left out) and
    // learned into the patterns on every load path; the merge finds the added file's trees as a load does.
    static std::map<juce::String, juce::String> perspectiveHeadsOfEntries(const std::vector<ManualConfig::StopBuild::Entry>& entries);
    void learnPrefixesFromTables();
    juce::File resolveTreeLikeALoad(const juce::var& configuration, const juce::File& configurationFile, const juce::String& relative, const juce::String& absolute) const;
    void gateTreeJoinsThen(std::vector<std::unique_ptr<TreeJoinPlan>> plans, std::function<void(std::vector<std::unique_ptr<TreeJoinPlan>>)> then);
    static juce::String perspectiveLabelForHead(const juce::String& head, const std::vector<juce::String>& patterns);   // "06-far__" -> "Far", or the label whose stem the head holds (dir/dif/rea)
    static std::vector<juce::String> patternsWithHead(const std::vector<juce::String>& patterns, const juce::String& label, const juce::String& head);   // the lines with "Label;head" added
    void applyStopBuild(int manual, const ManualConfig::StopBuild& build, bool arrangeGrid = false);
    // The Stop List table's aliases written onto the loaded stops at Apply (0.9.64): the stop's alias is the one
    // alias, the table a view of it.
    void applyTableAliasesToStops(const std::vector<int>& manuals);
    // The Stop List applies the tables of several divisions at once (one reload).
    void applyStopLists(const std::array<ManualConfig::StopBuild, SamplerEngine::maxManuals>& builds,
        const std::set<int>& changed, const std::set<int>& arrangeGrid, bool removalOnly = false);   // removalOnly: the table only takes away what is loaded - nothing read, no loader (0.9.134)
    void resetStopBuild(int manual);
    // Arrange mode: a click on a free grid cell makes a new empty stop (a stop
    // folder) there; its Stop List row is added and the division reloads.
    void createStopFolderOnGrid(int manual, int column, int row);
    void setStopSampleOffset(Stop* stop, int offset);   // the stop's Transposition from the voicing (0.8.155 "Files vs keys", 0.8.158)
    void takeDetectedSampleOffsets();   // the offsets the loader found from the smpl pitches go into the Stop List rows (0.8.158)
    // RAR archives elsewhere (0.8.158): the folders whose archives serve the
    // configuration's paths - its own folder, the folders in its ArchiveFolders.txt,
    // OrganRarPackages beside it, and the program-wide list in the settings folder.
    void refreshArchiveSearchFolders(const juce::File& configurationFile);
    void registerArchive(const juce::File& archive);   // an archive the user chose: serves paths and is remembered for the next start (0.8.177)
    void loadConfigurationFromArchives(const std::vector<juce::File>& archives, bool merge);   // Load Configuration / Merge given .rar files: one configuration or definition inside them, chosen
    // A choice out of a list in a proper window (centred, modal, Cancel): 'chosen' gets the index, -1 for Cancel (0.8.160).
    void chooseFromList(const juce::String& title, const juce::String& message, const juce::StringArray& items, const juce::String& okText, std::function<void(int)> chosen);
    // A ready-made stop the loaded folder trees hold: its name and the folder of
    // every perspective, as a Stop List row would carry them.
    struct ReadyStop
    {
        juce::String name;
        std::map<juce::String, ManualConfig::StopBuild::FolderRef> folders;   // perspective -> folder
    };
    // The ready-made stops of the loaded trees that no division uses yet - none
    // of their folders is in any row of any division - so that a whole stop,
    // every perspective, can be added once. 'entries' are the rows of 'manual'
    // as they are now (a draft); the other divisions count as saved.
    std::vector<ReadyStop> readyStopsNotIn(int manual, const std::vector<ManualConfig::StopBuild::Entry>& entries);
    // The same with every division's rows given (the Stop List's drafts), by division.
    std::vector<ReadyStop> readyStopsNotIn(const std::vector<std::vector<ManualConfig::StopBuild::Entry>>& allEntries);
    // Adds one of them to a division (its row with the folders, the grid cell when
    // given) and loads the division again - only the new stop is decoded, the
    // others keep their samples and copies.
    void addReadyStopToDivision(int manual, const ReadyStop& stop, int column = -1, int row = -1);
    // Arrange mode, after the question: a stop folder dropped under a stop dissolves
    // into it - its children (and itself when it has pipes) become that stop's
    // children; an empty folder row is removed. The divisions reload.
    void mergeStopFolderInto(Stop* folder, Stop* target);
    // Arrange mode: a stop dragged into another division's grid moves there
    // (its table row, children included, and its voicing follow; both divisions reload).
    void moveStopToDivision(Stop* stop, int targetManual);
    // Arrange mode "x": the stop leaves the organ - a warning lists its
    // transmissions first; its Stop List row goes and the division reloads.
    void removeStopFromGrid(Stop* stop);
    // After a table edit done in place (indent, outdent, folder, move): groups,
    // fills of the named divisions' stops, settings, grid and voicing state -
    // nothing is reloaded, no copy built that exists.
    void finishInPlaceStopEdit(const std::set<int>& manuals);
    // The engine stop named like the table row of a division (nullptr if none).
    Stop* stopNamed(int manual, const juce::String& name) const;
    // Arrange mode: a stop dropped on an open stop folder becomes its child (its
    // Stop List row moves under the master, indented; the divisions reload).
    void indentStopUnder(Stop* stop, Stop* master);
    // Arrange mode: a child dropped on the grid leaves its stop folder (its row
    // follows the folder's block, no longer indented; the division reloads).
    void outdentStop(Stop* stop);
    // Stop List: what happens to one transmission on Apply (identity as when the
    // dialog opened; the new division, master and alias, or its removal).
    struct TransmissionEdit
    {
        int sourceManual = -1; juce::String source;   // the source stop
        int originalManual = -1, ordinal = 0;         // identity at the time the dialog opened ('ordinal' = the permanent id since 0.9.7)
        int newManual = -1; juce::String master, alias;
        bool remove = false;
        juce::String newKey;                          // filled by applyTransmissionPlan: the grid key afterwards
    };
    void applyTransmissionPlan(std::vector<TransmissionEdit>& plan);
    bool stopListShowTransmissions = false;   // Stop List: transmissions listed as rows
    void applyStopGroups();   // Stop::groupMaster of every stop from the tables' indented rows
    // 0.9.150 RECORDED TREMULANTS (rows of the Stop List's second level; Stop::tremmedManual in the engine):
    void setTremmedRowLoaded(int manual, const juce::String& name, bool load);     // its samples into the memory / out of it (the voicing row's button; the row's "unloaded" flags)
    void setRecordingSamplesInPlace(Stop* recording, bool load);                    // ... the engine's stop left where it is: no reload, no grid rebuild
    std::atomic<int> recordingLoadsRunning { 0 };                                   // threads reading a recording's samples (the destructor waits for them)
    void setTremmedRowDivision(int manual, const juce::String& name, int division);   // the division whose tremulant plays it
    bool anyTremmedRows(int tremulantManual = -1) const;                            // a recording played by this division's tremulant (-1: by any) is in the tables
    bool tremmedRowsLoaded(int tremulantManual) const;                              // ... and in the memory
    static void setTremmedRowsLoadedInVar(juce::var& configuration, bool load);    // the load box's tick "Recorded tremulants": every folder of every recording of a configuration var
    static bool varHasTremmedRows(const juce::var& configuration, bool* anyToLoad = nullptr);
    void setTremulantRecorded(int manual, bool recorded);                           // the tick "Recorded tremulant (N Hz)": on = the recordings may play (the rate goes to the nearest recorded speed when it stands at none)
    // 0.9.156: the SPEED belongs to the recording's row, and one tremulant may play recordings of several speeds.
    float tremmedRowSpeed(const ManualConfig::StopBuild::Entry& entry) const;       // the row's own, else the recorded speed of the tremulant it names
    bool tremulantShakes(int tremulant, int division) const;                        // its own division, or one of its targets
    void retargetTremmedRow(ManualConfig::StopBuild::Entry& entry, int division);   // "Tremmed by" set: the row keeps the speed it was recorded at
    bool tremmedRowFollowsItsStop(ManualConfig::StopBuild::Entry& entry, int division);   // its stop stands in 'division' now: named anew when its tremulant does not shake it
    void repairTremmedRowTargets();                                                 // at a load: rows naming a tremulant that does not shake their division
    std::vector<float> tremulantRecordingSpeeds(int manual) const;                  // the speeds of the recordings this division's tremulant plays, ascending
    bool tremulantHasRecordings(int manual) const;                                  // the tick "Recorded tremulant" is shown for this division
    bool tremulantRecordedNow(int manual) const;                                    // the tick as shown: what the user set (never taken off by the program)
    bool tremulantWaitsForSpeed(int manual) const;                                  // ticked, but the rate stands at no recorded speed (the model plays; the tick's text is white - orange while the recordings play)
    void clickTremulantRecorded(int manual);                                        // a click on the tick: a plain switch (on -> off, the rate stays; off -> on, the rate to the nearest recorded speed when it stands at none)
    std::map<juce::uint64, bool> recordingTremulantSeen;                            // Stop::serial of a recording -> a tremulant can play it (captioned on a change)
    void syncTremulantRecorded();                                                   // the ticks and the recordings' speeds to the engine
    juce::String tremulantRecordedText(int manual) const;                           // "Recorded tremulant (4.8 / 6.4 Hz)"
    void reloadDivisionTrees(int manual);   // unloads the division and loads its trees again (with the map when active)
    // onlyTree: load just that pool tree into the divisions (nothing is unloaded first).
    void reloadDivisions(const std::vector<int>& manuals, const juce::String& onlyTree = {}, bool nothingToRead = false);
    void finishDivisionLoad(int manual);    // routes, voicing, buttons after the division's stops changed
    void finishDivisionsLoad(const std::vector<int>& manuals);
    // Its three parts, run as the phases of the loading dialog ("Compiling the Stop List" with a percentage).
    void finishDivisionsLoadRoutes(const std::vector<int>& manuals);
    void finishDivisionsLoadRoutesBegin(const std::vector<int>& manuals);   // the part before the routes are opened
    void finishDivisionsLoadGrid(const std::vector<int>& manuals);
    void finishDivisionsLoadEnd(const std::vector<int>& manuals);
    // The audio routes still missing, one loading step each (opening a device
    // takes up to seconds): the ASIO drivers first, then the routes, then a
    // closing step; their percentages run from 'first' to 'last'.
    std::vector<LoadStep> audioRouteSteps(double first, double last, std::function<void()> afterwards);
    void showStopBuildingDialog(int manual);
    int reopenStopBuildManual = -1;         // the table was open when a load/unload/swap began: open it again after
    std::set<int> pendingGridArrange;       // divisions whose grid follows the table order after the reload
    static juce::var stopBuildToVar(const ManualConfig::StopBuild& build);
    static ManualConfig::StopBuild stopBuildFromVar(const juce::var& value);
    static juce::String stopBuildKey(const juce::String& name);   // comparable form of a stop name
    // 0.8.229: a row's name without a perspective prefix (the patterns' prefixes, or a short head that begins one of the
    // row's perspective words: "Re_" for Rear); the division's mark ("Ped_") stays. The Hauptwerk import and the
    // migration of older configurations at load share the rule.
    static juce::String rowNameWithoutPerspectivePrefix(const juce::String& name, const std::vector<juce::String>& prefixes, const juce::StringArray& perspectiveWords);
    // 0.8.229: the rows an older import named with the perspective prefix are renamed without it in the configuration
    // var, every reference along (voicing, grid cells, pool, combinations, registration, crescendo, MIDI bindings).
    // Returns "old -> new" per row renamed; the names are saved with the next Save.
    static juce::StringArray renameRowsWithoutPerspectivePrefixes(juce::var configuration);
    static juce::String uniqueStopBuildName(const std::vector<ManualConfig::StopBuild::Entry>& entries,
        const juce::String& wanted, const ManualConfig::StopBuild::Entry* except);
    std::unique_ptr<juce::DialogWindow> stopBuildWindow;
    int stopBuildWindowManual = -1;
    // Resets everything remembered about a division (its configuration, column
    // weight, coupler order, grid and pool): used when the console shrinks.
    void forgetDivision(int manual);
    // Exchanges the stops of two divisions (folders, voicing, grid, pool,
    // transmissions, combinations, crescendo, MIDI bindings follow).
    void swapDivisionStops(int a, int b);
    void offerCombinationFileConversion(int a, int b);   // saved combination files name divisions too
    std::unique_ptr<juce::FileChooser> swapFileChooser;
    // Two program windows: divisions choose the window they are shown in.
    bool twoWindows = false;
    std::array<int, SamplerEngine::maxManuals> divisionScreen{};   // 0 = main window, 1 = second window
    class SecondWindow;
    std::unique_ptr<SecondWindow> secondWindow;
    void setTwoWindows(bool on);
    void updateSecondWindow();
    std::array<float, SamplerEngine::maxManuals> divisionColumnWeights{ 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
    std::array<std::atomic<float>, SamplerEngine::maxManuals> expressionTargetPositions;
    std::array<float, SamplerEngine::maxManuals> expressionInertiaStages{ 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
    double lastExpressionInertiaUpdateMs = 0.0;
    int manualCount = 2; // number of manuals in addition to the always-present pedal
    std::vector<std::unique_ptr<juce::MidiInput>> midiInputs;
    std::vector<juce::String> midiInputIdentifiers;
    juce::MidiDeviceListConnection midiDeviceListConnection;   // MIDI devices plugged in or out while running
    void midiDevicesChanged();
    std::atomic<int> listeningManual{ -1 };
    std::atomic<int> listeningExpressionManual{ -1 };
    std::atomic<bool> applicationReady{ false };
    std::atomic<bool> audioMuted{ true };
    std::atomic<bool> outputDiscontinuityDetector{ true };   // 0.8.227: the detector of 0.8.226 switchable (machine-specific key; read by the device callbacks)
    // The polyphony measurement renders everything as usual but hands the
    // devices the sound at -42 dB (the callbacks keep their real timing). The
    // callbacks glide to this target over about two seconds, so neither the
    // start nor the end (after the report's OK) jumps in level.
    std::atomic<float> outputGainTarget{ 1.0f };
    std::atomic<double> outputGainHoldUntilMs{ 0.0 };   // the level stays down until then after a measurement (0.8.147; 0 = no hold since 0.8.187), then glides up 26 dB a second
    // One clock per audio device: the routes of a device are called one after
    // another inside one driver callback, so the first route of each callback
    // marks when the driver really called. A driver callback later than half a
    // period beyond its due time is a late callback (a dropout on ASIO).
    struct DeviceClock
    {
        std::atomic<void*> device{ nullptr };
        std::atomic<bool> asio{ false };                  // ASIO: a callback 1.5 periods late is a dropout; Windows Audio buffers more (3 periods + 2 ms)
        std::atomic<int64_t> lastFirst{ 0 }, lastEnd{ 0 };
        std::atomic<int> late{ 0 };                       // late callbacks by the device type's rule
        std::atomic<int> over15{ 0 }, over2{ 0 };         // gaps beyond 1.5 and 2 periods (diagnostics)
        std::atomic<double> maxGapMs{ 0.0 };
        // 0.9.115 (#252): a driver that hands its blocks over in BURSTS (ReaRoute behind a REAPER
        // whose own device runs a larger buffer: two or three blocks back to back, then a pause of
        // REAPER's period). firsts = driver callbacks begun (counted always); cycleMs = the cycle
        // the polyphony measurement learned from its two idle seconds, 0 = an even cadence. While
        // it is set, lateness and the callback's share are judged by the cycle, not by the block.
        std::atomic<int> firsts{ 0 };
        std::atomic<double> cycleMs{ 0.0 };
        // The longest driver callback (first route in -> last route out, with the
        // note bookkeeping, every route's render, IRs and copies) as a share of
        // the period: the true load of the device thread.
        std::atomic<float> maxCallbackShare{ 0.0f };
        std::atomic<double> periodMs{ 0.0 };
        // 0.9.99: the running SUM of the routes of this device within one driver callback, per output channel
        // (the device thread alone touches it). The driver adds the routes' buffers together; each route limits
        // its own, nobody limited the sum - eight routes at -4 dB into the same two outputs clipped at the card
        // with the meters in the orange. A new cycle begins when a route comes that has already added to this one.
        static constexpr int mixChannels = 64, mixFrames = 4096;
        float mix[mixChannels][mixFrames]{};
        uint32_t mixCycle = 0;
        std::atomic<double> sumClipAtMs{ 0.0 };   // 0.9.100: when the sum last passed the limiter (the rows' red part)
    };
    static constexpr int maxDeviceClocks = 16;
    DeviceClock deviceClocks[maxDeviceClocks];
    DeviceClock* deviceClockFor(void* device, bool asio) noexcept;
    // Late driver callbacks since the last call: ASIO devices and the others separately, with the longest gaps.
    struct DeviceLateness
    {
        int asioLate = 0, asioOver15 = 0, asioOver2 = 0, otherLate = 0;
        double asioMaxGapMs = 0.0, otherMaxGapMs = 0.0;
        float asioMaxCallbackShare = 0.0f, otherMaxCallbackShare = 0.0f;   // the longest driver callback / its period
    };
    DeviceLateness takeDeviceLateCallbacks() noexcept;
    // The cadence of the ASIO drivers over the idle window just measured (the polyphony measurement's two idle
    // seconds; call it BEFORE takeDeviceLateCallbacks): a driver whose callbacks came in bursts gets its cycle
    // (DeviceClock::cycleMs). Returns what was found, for the log and the report; clearDeviceCadence ends it.
    juce::String learnDeviceCadence(double windowMs, double& cycleMsOut, double& blockMsOut) noexcept;
    void clearDeviceCadence() noexcept;
    std::atomic<float> masterGainLinear{ 0.1f };
    // Snapshot of the MIDI routing configuration for the MIDI callback thread.
    // Rebuilt by refreshMidiRouting() whenever settings change, so the MIDI
    // thread never reads juce::Strings that the GUI thread may be rewriting.
    struct MidiRouting
    {
        juce::String device;
        int channel = 1;
        juce::String moreDevice[4];       // 0.9.220: the division's further keyboards ("*" = any device)
        int moreChannel[4] = { 1, 1, 1, 1 };
        int moreCount = 0;
        // which of the division's keyboards this message comes from: 0 the first, 1.. a further one, -1 none
        // 0.9.228: `note` >= 0 - and the note is one of the keys that keyboard has (lowKey..highKey: learned on its
        // card in MIDI hardware; 0..127 when not learned)
        int lowKey = 0, highKey = 127;
        int moreLow[4] = { 0, 0, 0, 0 }, moreHigh[4] = { 127, 127, 127, 127 };
        int keyboardOf(const juce::String& identifier, int messageChannel, int note = -1) const
        {
            if (device.isNotEmpty() && channel == messageChannel && (device == identifier || device == "*")
                && (note < 0 || (note >= lowKey && note <= highKey))) return 0;
            for (int i = 0; i < moreCount; ++i)
                if (moreChannel[i] == messageChannel && (moreDevice[i] == identifier || moreDevice[i] == "*")
                    && (note < 0 || (note >= moreLow[i] && note <= moreHigh[i]))) return 1 + i;
            return -1;
        }
        bool disableVelocity = true;
        int bassOctaveLayout = 0;
        int midiTranspose = 0;
        bool bassLayoutFollowsTranspose = false;
        juce::String expressionDevice;
        int expressionChannel = 1;
        int expressionController = -1;
        int expressionMinimum = 127;
        int expressionMaximum = 0;
        bool expressionInverted = false;
    };
    std::array<MidiRouting, SamplerEngine::maxManuals> midiRouting;
    int midiRoutingManualCount = 2;
    juce::CriticalSection midiRoutingLock;
    void refreshMidiRouting();
    static int mapNoteForLayout(int layout, int note) noexcept;
    // The division's MIDI transposition: -1 when the key lands outside the MIDI range.
    static int transposedNote(int note, int semitones) noexcept
    {
        const int result = note + semitones;
        return result < 0 || result > 127 ? -1 : result;
    }
    // 0.9.93: the division's note of a key as sent (-1: the key plays nothing). The bass octave layout applies to
    // the keys MIDI 36-44 as sent and the transposition comes after it; with `follows` the transposition comes
    // first, so the layout sits on the keys that play the division's lowest octave.
    static int routedNoteFor(int layout, int semitones, bool follows, int note) noexcept
    {
        if (follows)
        {
            const int transposed = transposedNote(note, semitones);
            return transposed < 0 ? -1 : mapNoteForLayout(layout, transposed);
        }
        const int mapped = mapNoteForLayout(layout, note);
        return mapped < 0 ? -1 : transposedNote(mapped, semitones);
    }
    // 0.9.93: one device playing through two drivers at once (ASIO and Windows Audio on one card): allowed on
    // Windows, said on both cards of the Audio routing, on its top-bar button (orange), in the Messages and in
    // the measurement's advice. "" = none. audioHardwareWords: the words of a device name that name the hardware.
    static juce::StringArray audioHardwareWords(const juce::String& name);
    juce::String audioDriverConflict();
    juce::String audioDriverConflictText;
    int driverConflictDivider = 0;
    bool sampleStorageFloat = false;
    bool resampleOnLoad = true;   // samples of other rates are resampled to 48 kHz while loading
    double storageSampleRate = 48000.0;   // the rate the samples are stored at when resampled (48 000 / 36 000 / 32 000; 0.8.143)
    bool releaseHalfRate = false;         // release samples at half the storage rate (0.8.143)
    bool compressSamples = false;         // lossless packing of the 16-bit samples in RAM (0.8.145, off by default)
    bool compressAutomatic = false;       // 0.9.124: packing "Automatic" - only what does not fit, packed in the memory (travels with the organ)
    int pendingMaxPolyphony = 0;          // the limit a measurement decided, set in the engine once the run's tails have died (0.8.146)
    juce::StringArray nestedTreesDropped; // folder trees dropped from the pool for lying inside another (the notice after the load)
    juce::StringArray nestedTreesNoticed; // the ones the user was told about in this session (settings.json and the configuration file both carried the tree: two boxes, 0.8.144)
    // IR processing (Configuration Editor > Engine): "automatic" (Light on a
    // computer that cannot afford Full, see applyIrProcessing), "full", "light".
    // irLightAuto: the automatic choice made on this computer, kept over starts.
    juce::String irProcessing{ "automatic" };
    bool irLightAuto = false;
    bool irLightNoticeShown = false;
    int irEvaluatedRoutes = -1;             // the reverbs the automatic choice last looked at (timer: a new build re-evaluates)
    double irEvaluatedCost = -1.0;
    double irFullMeasuredPerThread = 0.0;   // 0.9.41: Full's measured cost per render thread (ms/s) when Light was chosen; Full is not tried again by the estimate while the routes stay
    int irEvaluateDivider = 0;
    void applyIrProcessing(bool fromLoad);
    juce::String irProcessingStatus() const;
    int renderThreads = 0;                          // custom worker count, 0 = use the preset
    bool renderThreadPresetChosen = false;          // set in the Configuration Editor on this computer (a preset that was never chosen goes back to the default)
    juce::String renderKernel = "auto";             // interpolation kernel: "auto" or "scalar" / "sse2" / "avx2" / "neon" (machine-specific, 0.8.124)
    juce::String renderThreadPreset{ "allMinusOne" }; // all | allMinusOne | physical | physicalMinusOne
    int workersForCurrentPreset() const;
    void applyRenderThreadSetting();
    void showConfigurationEditor();
    // About, user manual & licences: one dialog, a list on the left (the manual
    // first, then every licence text), the text on the right. Everything is
    // embedded (Source/ManualData.h, Source/LicencesData.h). With a manual section
    // the dialog opens on the manual, scrolled to that heading, the heading orange.
    void showAboutDialog(const juce::String& manualSection = {}, const juce::String& fallbackSection = {});
    void prepareManual();   // 0.8.213: the manual's text parsed and laid out (the dialog's content) - a few seconds after the start, or at the first "?"
    std::unique_ptr<juce::Component> aboutContent;   // the prepared content until the window takes it
    std::unique_ptr<juce::DialogWindow> aboutWindow;
    std::function<void(const juce::String&, const juce::String&)> aboutOpenChapter;   // 0.8.212: the kept manual window jumps to a chapter
    std::function<void()> aboutRescroll;   // the chapter at the top again once the window has its final size
    float manualFontScale = 1.0f;          // 0.8.213: the reader's font size in the manual (machine-specific key "manualFontScale")

    // "Set for all perspectives & divisions" in the audio tab: the source
    // route's audio device is copied everywhere; any other device choice cancels it.
    // Two scopes: the ordinary perspectives of all divisions (auxiliary routes
    // excluded) and the auxiliary routes of all divisions.
    std::atomic<bool> applyAudioToAll{ false };        // one state shared by every ordinary audio tab
    std::atomic<bool> applyAudioToAllAux{ false };     // ... and one by every auxiliary tab
    bool applyAllAuxScope = false;                     // which scope the running "set for all" copies to
    // "Set effects for all": IR, dry/wet, IR settings, perspective volume and
    // channel separation stay linked (a change on one tab goes to all) until the
    // box is cleared or the routes stop agreeing. Same two scopes.
    std::atomic<bool> effectsLinked{ false }, effectsLinkedAux{ false };
    bool applyingEffectsToAll = false;   // while "set effects for all" copies the values (they must not untick it)
    static bool isAuxiliaryPerspective(const juce::String& perspective);
    void propagateEffectsIfLinked(int manual, const juce::String& perspective);
    // 0.9.8 (the user: the channels' "set for all" must be a tick box like the other two): the perspectives
    // (lower-case) whose "Set these channels for all divisions" box is ticked; a later change of one
    // route's channels unticks it, like the effects box.
    std::set<juce::String> channelsLinked;
    void propagateChannelsIfLinked(const juce::String& perspective);
    bool allDivisionsShareChannels(const juce::String& perspective);
    struct ApplyAllStep { int manual; juce::String perspective; };
    std::vector<ApplyAllStep> applyAllQueue;           // processed one route per few GUI ticks
    std::unique_ptr<juce::XmlElement> applyAllState;   // device state being copied
    juce::String applyAllType, applyAllDeviceName;
    // Aggregated WASAPI: the source's output channels (endpoints) are copied too -
    // every route of the scope then plays through the same endpoints.
    bool applyAllCopyChannels = false;
    std::vector<int> applyAllChannels;
    int applyAllTotal = 0, applyAllReopenManual = -1, applyAllCheckDivider = 0, applyAllTickDivider = 0;
    bool applyAllRunning = false;
    // 0.9.47: "Set these channels for all divisions" goes through the same queue and progress window when a
    // target route plays through an aggregated device (its reopening takes up to a second per route).
    bool applyAllChannelsMode = false;
    int applyAllChannelsSource = -1;
    juce::String applyAllChannelsPerspective;
    juce::StringArray applyAllChannelsDone, applyAllChannelsRefused;
    juce::Component::SafePointer<juce::DialogWindow> applyAllWindow;
    juce::Component::SafePointer<juce::Label> applyAllLabel;

    // Set by the open Divisions dialog: detach(true) before selectors are
    // recreated, rebind(false) afterwards, so the dialog can stay open.
    std::function<void(bool detach)> keyboardsDialogSelectorHook;
    std::function<void()> audioTabsReorder;   // 0.8.245: the open Divisions dialog puts its audio tabs in the perspectives' order

    // Name of the portable configuration in use: window title and default recording name.
    juce::String currentConfigurationName;
    juce::File currentConfigurationFile;      // portable configuration last saved or loaded
    bool configurationDirty = false;          // settings changed since that configuration was saved/loaded
    // 0.9.160: the order of the perspective lines is the USER's (a column dragged in the Stop List, the lines written
    // in the Perspective Patterns dialog or the Editor) - saved as "perspectiveOrderByUser": true. A file without it
    // (every older one, whose lines stand as they were learned) gets the default order at its load.
    bool perspectiveOrderByUser = false;
    bool configurationUsedThisSession = false; // a configuration was loaded or saved since start-up (else quit never asks)
    double startupCompleteMs = 0.0;           // saves before this moment are start-up bookkeeping, not user changes
    void setCurrentConfigurationName(const juce::String& name);
    void updateWindowTitle();

    // Recording of the stereo mix of all outputs (see SamplerEngine::startRecording).
    RecordButton recordButton;
    std::unique_ptr<juce::FileChooser> recordChooser;
    // Stopping a recording first fades it out for 500 ms; the GUI timer closes
    // the file once the fade has been written (or after a safety timeout).
    double recordingFadeOutStartedMs = -1.0;
    void toggleRecording();

    // Refuses to load sample folders that would not fit into physical RAM.
    bool checkMemoryForFolders(const std::vector<juce::File>& folders);
    juce::AudioDeviceManager* managerForRoute(int manualIndex, const juce::String& perspective);
    // IR reverb per perspective: file dialog, and pushing the stored setting into the engine.
    std::unique_ptr<juce::FileChooser> irChooser;
    void chooseReverbIr(int manualIndex, const juce::String& perspective);
    void applyPerspectiveReverb(int manualIndex, const juce::String& perspective);
    void showReverbToneDialog(int manualIndex, const juce::String& perspective);
    // "Set effects for all": this route's IR, dry/wet, IR settings, volume and
    // channel separation for every route of its scope (ordinary or auxiliary).
    void applyEffectsToAllPerspectives(int sourceManual, const juce::String& sourcePerspective);
    void applyPerspectiveChannelsEverywhere(int sourceManual, const juce::String& perspective);   // 0.8.228
    bool applyChannelsToDivision(int manual, const juce::String& perspective, const std::vector<int>& channels, juce::StringArray& done, juce::StringArray& refused);   // 0.9.47: one division of the above
    void finishChannelsEverywhere(int sourceManual, const juce::String& perspective, const std::vector<int>& channels, const juce::StringArray& done, const juce::StringArray& refused);
    void openApplyAllWindow(const juce::String& title);   // the progress window of the "set for all" queue (applyAllWindow / applyAllLabel)
    bool allRoutesShareEffects(bool auxiliary);
    // asioDeviceName: for ASIO, the driver to join (empty = the first open ASIO
    // host, or the default ASIO device when none is open yet).
    juce::AudioDeviceManager* setRouteAudioType(int manualIndex, const juce::String& perspective,
        const juce::String& typeName, const juce::XmlElement* deviceState = nullptr,
        const juce::String& asioDeviceName = {});
    void applyAudioSetupEverywhere(int sourceManual, const juce::String& sourcePerspective);
    void continueApplyAll();
    bool allRoutesShareAudioDevice(bool auxiliary = false);
    // Windows Audio / WASAPI callbacks render with this many threads (1 = the
    // driver thread alone, which measured best); ASIO uses the full pool.
    std::atomic<int> wasapiRenderLanes{ 1 };
    std::atomic<int> aggregatedRoutesRunning{ 0 };   // routes with an Aggregated WASAPI device started (0.8.148: the lanes cap cores / routes)
    int renderThreadsWasapi = 1;
    bool showUnusableAudioDevices = false;   // Linux: list also the ALSA devices of the cards the sound server holds
    bool showDirectAlsaDevices = false;      // 0.9.114, Linux with PipeWire: the cards' direct ALSA devices listed too (not recommended)
    // Swell shutter curve: fast gain rise near closed, flattening when open.
    static float swellCurve(float position) noexcept;
    float expressionGainFor(const ManualConfig& config) const noexcept;
    // ASIO drivers restart themselves when their control panel changes the
    // latency. Such a restart is detected and the device is reopened cleanly
    // with the driver's new preferred buffer size.
    std::atomic<double> ignoreDeviceRestartsUntil{ 0.0 };
    std::atomic<double> unexpectedDeviceStartMs{ -1.0 };
    std::atomic<double> asioPreferredMismatchMs{ -1.0 };   // device runs with a non-preferred buffer size
    double lastAsioReconcileMs = -1.0;
    void reconcileAsioDevices();
    // Opens the driver's control panel and afterwards reopens a fresh device
    // instance at the driver's preferred buffer size and sample rate.
    void openAsioControlPanel(juce::AudioDeviceManager& manager);
    // 0.9.114: a driver panel that is a modal dialog on our thread (Realtek ASIO) - true while its call lasts.
    static bool driverPanelBlocks();
    static void showBlockingDriverPanel();
    void reopenAudioDeviceFresh(juce::AudioDeviceManager& manager, const juce::String& reason);
    // Linux, JACK through PipeWire: one route's device changed PipeWire's buffer
    // size or rate (shared by every JACK client); the other JACK routes reopen.
    void reopenJackRoutesAfterClockChange(juce::AudioIODevice* changedBy);
    struct AsioPanelWatch
    {
        bool active = false;
        double startedMs = 0.0;
        juce::AudioDeviceManager* manager = nullptr;
        std::vector<void*> before, panelWindows;   // HWNDs
        double closedAtMs = -1.0;                  // when the panel window disappeared
        bool blockedPanelClosed = false;           // 0.9.114: the panel blocked its call and is closed now - reopen at the next poll
        juce::String deviceName;                   // for matching the panel by its title
    };
    // Dialog positions remembered across reopenings (shared by all divisions);
    // Global Reset clears them.
    std::map<juce::String, juce::Rectangle<int>> dialogBounds;
    std::vector<std::pair<juce::String, juce::Component::SafePointer<juce::Component>>> trackedDialogs;
    void placeDialog(juce::Component& window, const juce::String& key, int defaultWidth, int defaultHeight);
    void rememberDialogBounds();
    int dialogBoundsDivider = 0;
    AsioPanelWatch asioPanelWatch;
    void pollAsioPanelWatch();
    // Once a second: log audio callbacks that disagree with their device (rate, block size, gaps).
    void checkAudioCallbackHealth();
    int audioHealthDivider = 0;
    // The RME Fireface USB driver cannot change its hardware period while a
    // Windows Audio (WDM) stream runs on the same interface: ASIO then reports
    // the new buffer size but keeps calling back in the old period ("digitally
    // broken" sound). Around every fresh ASIO reopen the Windows Audio devices
    // of this process are therefore closed and restored afterwards.
    struct SuspendedDevice
    {
        juce::AudioDeviceManager* manager = nullptr;
        juce::AudioDeviceManager::AudioDeviceSetup setup;
    };
    std::vector<juce::AudioDeviceManager*> allAudioManagers();
    std::vector<SuspendedDevice> suspendWindowsAudioDevices();
    void resumeWindowsAudioDevices(const std::vector<SuspendedDevice>& suspended);
    // Windows Audio devices closed around an ASIO reopen are restored from the
    // GUI timer, one per tick, so the audio tab shows the new buffer size at once.
    std::vector<SuspendedDevice> pendingWindowsAudioResume;
    // Recovery when an ASIO device measurably calls back in a period that does
    // not match its buffer size (buffer changed in the driver's own panel).
    int asioRateMismatchSeconds = 0;
    int asioRecoveriesSinceUserAction = 0;
    double audioDeviceSelectionUnmuteAt = -1.0;
    juce::ToneGeneratorAudioSource quietTestTone;
    juce::AudioSourcePlayer quietTestPlayer;
    juce::AudioDeviceManager* quietTestManager = nullptr;
    double quietTestStopAt = -1.0;
    std::unique_ptr<juce::DialogWindow> keyboardsWindow;
    std::unique_ptr<juce::DialogWindow> temperamentsWindow;
    std::unique_ptr<juce::DialogWindow> configurationWindow;
    std::unique_ptr<juce::DialogWindow> patternsWindow;   // 0.8.238: the patterns dialogs are modeless (one at a time)
    std::unique_ptr<juce::DialogWindow> couplersWindow, reverbToneWindow, featureWindow;   // 0.8.239: modeless too (their settings act at once)
    // 0.9.105 (the user: "proc karta, ktera neni pripojena k PC, neni sediva a nepristupna?"): Windows lists an ASIO
    // driver whether its device is plugged in or not - only the driver itself can tell. A card asked in vain is
    // remembered here with the driver's reason: grey in the Audio routing, it takes no cable. It is asked again by
    // itself while the dialog is open (and at once when Windows reports a device coming), so a card connected later
    // becomes active without a click.
    struct UnavailableCard { juce::String reason; double nextCheckMs = 0.0; bool wanted = false; bool faulted = false; };   // wanted: a route is set to it - asked again whether the dialog shows or not; faulted (0.9.108): its driver failed in this session - never asked or opened again
    std::map<juce::String, UnavailableCard> unavailableCards;   // "type|name"
    int unavailableCardsVersion = 0;                            // the Audio routing's signature follows it
    bool probeCard(const juce::String& typeName, const juce::String& deviceName);   // true: it opens now
    void watchUnavailableCards();
    void askUnavailableCardsSoon() { lastGreyCheckMs = 0.0; }
    // 0.9.107 (the user: an ASIO card unplugged while it is not in use did not turn grey; an open one only after a
    // while, with the window frozen meanwhile; "na Linuxu zesedla a ztratily se porty"): the question is asked in a
    // HELPER PROCESS (CardCheck.h) - never on the window thread, a dead driver cannot hang or end the program -,
    // and Windows' own report of a device coming or going (the MIDI list, the audio endpoints) is what starts it.
    CardCheck::Checker cardChecker;
    void cardAnswered(const CardCheck::Result& result);
    void askCards(bool everyAsioCard);               // every ASIO card that is not open, or the grey ones alone
    void systemDevicesChanged();                     // Windows reported a device coming or going
    void cardWentAway(const juce::String& typeName, const juce::String& deviceName, const juce::String& reason);
    std::atomic<double> systemDevicesChangedAtMs{ 0.0 };
    double fastSilenceCheckUntilMs = 0.0, lastGreyCheckMs = 0.0, lastIdleGreyCheckMs = 0.0;
    double lastSystemRoundMs = -1.0e9; int systemRoundsInARow = 0; bool systemRoundsHeldNoted = false;   // 0.9.110
    // 0.9.108: THIS COMPUTER'S DEFAULT SOUND CARD (Windows; the user: "Vždy musí po loading něco někam hrát" and
    // "přednostně na windows bral ASIO. A to přednostně fyzické karty, nikoli ASIO fake software ovladače"). An organ
    // that brings no audio of this computer (a published configuration, a Hauptwerk import, folders on an empty
    // console) and no saved "default for new organs" gets, in this order: the first ASIO card of a real device
    // that answers (software drivers - ReaRoute, ASIO4ALL, FlexASIO ... - are never taken by themselves), Windows'
    // default output, any other Windows Audio output that opens. Every candidate is asked in the helper process
    // (never opened in vain on the window thread); when none opens a box says so and the search runs again when
    // Windows reports a device. The card found is also what defaultSharedTypeName / defaultDeviceNameOfType give.
    struct DefaultCardSearch
    {
        std::vector<std::pair<juce::String, juce::String>> candidates;   // type, name - in the order of preference
        size_t next = 0;
        bool running = false, moveRoutes = false, lookAgainOnChange = false;
        juce::String why, windowsDefault;
        juce::StringArray refusals;
    };
    juce::StringArray defaultCardsRefused;   // "type|name": answered the helper but did not open in the program - not taken again until Windows reports a device
    DefaultCardSearch defaultCardSearch;
    static juce::String preferredDefaultType, preferredDefaultName;
    juce::String rememberedDefaultCard;               // 0.9.134, machine key "defaultCard": "<type>|<name>" of the default card found (Windows)
    bool defaultCardSearchedAtStart = false;
    double defaultCardStartQuietSinceMs = 0.0;
    void startDefaultCardSearchIfDue();
    static bool isSoftwareAsioDriver(const juce::String& name);
    void ensureCardChecker();
    void startDefaultCardSearch(const juce::String& why, bool moveRoutes);
    void askNextDefaultCandidate();
    void defaultCardFound(const juce::String& type, const juce::String& name);
    void moveRoutesToDefaultCard(const juce::String& type, const juce::String& name);
    // 0.9.108: a sound card's driver that fails on a thread of its own (CrashHandler stops the thread): the card is
    // taken out of use for the session - grey, its cables waiting, its host never called or deleted again.
    juce::StringArray asioDriverModules;                 // the DLL file names of the ASIO drivers, in CrashHandler's order
    std::vector<juce::StringArray> asioDriversOfModule;  // the driver names of each DLL
    void registerAsioDriverModules();
    void asioDriverFaulted(int moduleIndex);
    std::map<juce::String, int> asioDriverFaults;        // DLL -> how often it failed in this session (the second time is for good)
    std::set<juce::String> asioCardsFaultedOnce;         // the cards of such drivers: one that does not open again in the program is out of use for good
    std::set<juce::String> asioPeriodRecovered, asioPeriodNoted;   // the ASIO cards reopened once for a callback period that does not match / named as still not matching
    bool cardsAskedOnce = false;
    std::unique_ptr<juce::AudioIODeviceType::Listener> deviceListListener;   // the audio device types' lists
    // Plug-ins that failed inside their own code and were caught (Windows): off until the program starts again.
    std::set<juce::String> faultedPluginSlots;
    std::set<juce::String> pluginEditorsOpening;   // between the two steps of showPluginEditor
    std::shared_ptr<void> pluginEditorTrial;        // the running trial of a plug-in's window (PluginHost::EditorTrialRunner)
    std::unique_ptr<juce::Component> pluginTrialNote;
    void pluginFaulted(const juce::String& perspective, const juce::String& id, const juce::String& where);
    std::unique_ptr<juce::DialogWindow> organCatalogWindow;   // 0.9.145: "Organ catalog" (OrganCatalog.h)
    std::unique_ptr<juce::DialogWindow> audioRoutingWindow;   // 0.9.79 (#236): "Audio routing" - the sound cards as blocks, the routes as chips in their channel cells
    // 0.9.162 TWO-WAY MIDI (MidiPanel.h): the panels of this computer (lamps, names, displays, Hauptwerk's status
    // variables), the monitor of everything that comes and goes, and their two windows.
    std::unique_ptr<MidiPanelHost> midiPanel;
    std::unique_ptr<juce::DialogWindow> midiPanelWindow, midiMonitorWindow, midiListWindow;
    void showMidiPanelDialog();
    void showMidiHardwareList();   // 0.9.192: the older window, the same hardware as lists
    void showMidiMonitor();
    std::array<bool, 64> pistonLit{};   // the combination button that is lit (orange) now, set by updateCombinationLights
    // Set by the open Configuration Editor: rebuilds its rows. Called (deferred)
    // after every action that changes the values it shows.
    std::function<void()> configEditorRefresh;
    void refreshConfigurationEditor()
    {
        juce::Component::SafePointer<MainComponent> safeThis(this);
        juce::MessageManager::callAsync([safeThis] { if (safeThis != nullptr && safeThis->configEditorRefresh) safeThis->configEditorRefresh(); });
    }
    int keyboardsWindowManual = -2;
    juce::String keyboardsWindowAudioTab;

    juce::File topFolder;
    juce::File memoriesJsonFile;
    juce::File voicerStateFile;
    juce::File lastDirFile;
    juce::File settingsFile;
    std::unique_ptr<juce::FileChooser> folderChooser;
    std::unique_ptr<juce::FileChooser> combinationsFileChooser;
    std::unique_ptr<juce::FileChooser> configurationFileChooser;
    std::shared_ptr<HauptwerkOdf> hauptwerkImport;   // the organ definition being imported (until its voicing is applied)
    juce::File hauptwerkImportReport;                // ImportReports/<organ>-<date>.txt in the application data (0.8.192): the plan, then the voicing result
    // The extensions/transmissions of the definition (stops playing another
    // stop's ranks shifted): made as transmissions once the owner stops are loaded.
    struct HauptwerkExtension { int manual = 0, ownerManual = 0; juce::String ownerName; int shift = 0; juce::String alias; int column = -1, row = -1; int lowKey = -1, highKey = -1; };   // column/row: the grid cell from the jamb page (0.8.142), -1 none; lowKey/highKey: the keys of its rows (0.8.159)
    std::vector<HauptwerkExtension> hauptwerkExtensions;
    std::map<std::pair<int, juce::String>, std::pair<int, int>> hauptwerkCompass;   // (division, row key) -> the keys of the stop's own rows in the definition (0.8.159)
    std::map<std::pair<int, juce::String>, float> hauptwerkReleaseCrossfade;      // (division, row key) -> the definition's release crossfade multiplier (0.9.62; only != 1)
    std::unique_ptr<juce::FileChooser> configurationRootChooser;
    juce::File lastSettingsDirectory;
    juce::File lastIrDirectory, lastSampleFolderDirectory;   // 0.9.1: Load IR and Load folder each start where they were last (lastdir.json)
    std::map<juce::String, juce::String> loadedTreeFingerprints;   // 0.9.5: the loaded file's "treeFingerprints" by tree key, kept for a tree that is not here at the save

    double currentSampleRate = 48000.0;
    int savedWindowWidth = 1680;
    int savedWindowHeight = 900;
    int observedWindowWidth = 0;
    int observedWindowHeight = 0;
    double windowResizeSaveAt = -1.0;
    double voicingSaveAt = -1.0;
    int dialogRepaintDivider = 0;
    int combinationLightDivider = 0;
    // After a factory reset, do not immediately put the still-running audio
    // device back into the freshly cleared JSON.  The next deliberate click
    // in an audio selector makes device-state persistence active again.
    bool ignoreCurrentAudioStateUntilUserSelection = false;

    static constexpr int maxPistons = 10;
    static constexpr int maxBank = 999;
    std::unordered_map<int, MemorySlot> combinations;

    // General crescendo: 10..60 taught steps (stops and couplers), driven by a
    // MIDI controller or by the crescendo display on the combination row.
    // Step 0 = off: the registration from before the crescendo engaged returns.
    class CrescendoDisplay;
    static constexpr int minCrescendoSteps = 10, maxCrescendoSteps = 60;
    std::unique_ptr<CrescendoDisplay> crescendoDisplay;
    std::unique_ptr<juce::DialogWindow> crescendoWindow;
    std::unique_ptr<juce::FileChooser> crescendoFileChooser;
    std::function<void()> crescendoDialogRefresh;   // set by the open dialog
    std::function<void()> stopPoolRefresh;          // set by the open Division dialog: "Stops on the grid" lists
    int crescendoStepCount = 40;   // 0.8.228: 40 by default (was 30)
    std::vector<MemorySlot> crescendoSteps;         // [step - 1]; empty stopData = not taught
    float crescendoPosition = 0.0f;                 // 0..1
    int crescendoStep = 0;                          // 0 = everything off (or the hand registration)
    // "Cresc." button: on remembers the hand registration and lets the steps act,
    // off brings that registration back.
    juce::TextButton crescendoButton{ "Cresc." };
    bool crescendoEnabled = false;
    bool crescendoCancelsHandStops = true;          // off: steps only add to the hand registration
    MemorySlot crescendoRestore;                    // hand registration from when Cresc. was switched on
    bool crescendoRestoreValid = false;
    // Non-cancelling mode: the items (stops, transmissions, couplers) the crescendo
    // itself switched on; only these are ever switched off again.
    std::set<std::string> crescendoAdded;
    void setCrescendoEnabled(bool enabled);
    void allStopsAndCouplersOff();
    void applyRegistrationAdditive(const MemorySlot& memory);   // switches on what the slot has on
    std::set<std::string> registrationOnSet(const MemorySlot& memory) const;   // keys of everything the slot has on
    bool isRegistrationItemOn(const std::string& key) const;
    void setRegistrationItem(const std::string& key, bool on);
    void setCrescendoPosition(float normalized);
    void applyCrescendoStep(int step);
    void storeCrescendoStep(int step);
    void setCrescendoStepCount(int count);
    void voidCrescendo();
    bool isCrescendoStepStored(int step) const;
    juce::var crescendoToVar() const;
    void crescendoFromVar(const juce::var& data);
    void showCrescendoDialog();
    void showCrescendoMenu();
    void beginMidiLearn(const juce::String& target, bool toggle, bool continuous);
    void clearMidiBinding(const juce::String& target);
    std::unique_ptr<MemorySlot> pendingConfigurationRegistration;
    int pistonCount = 10;
    int currentBank = 0;
    int activePiston = -1;
    int heldBankDirection = 0;
    double bankHoldStartMs = 0.0;
    double lastBankRepeatMs = 0.0;

    struct MidiButtonBinding
    {
        juce::String deviceIdentifier;
        int channel = 1;
        int messageType = 0; // MIDI status high nibble (note, CC, program change...)
        int number = 0;
        bool toggleBehaviour = false;
        bool continuous = false;
        bool inverse = false;   // 0.9.189: a continuous controller that counts the other way (its highest value = the control's lowest)
        bool lastOn = false;
        // 0.9.212 THE ENDS OF ITS TRAVEL (as a controller of "MIDI hardware" has them): what the pedal sends at its two
        // ends (0-127); while they are learned the least and the most it sent are noted, taken once it rests two seconds.
        int low = 0, high = 127;
        bool learningEnds = false;
        int seenLow = 127, seenHigh = 0;
        double endsMovedMs = 0.0, endsBegunMs = 0.0;
        double movedMs = 0.0;   // 0.9.220: when it was moved last
    };
    // 0.9.220 WHAT OPERATES A THING - one list for everything MIDI can operate (the user: only what was LEARNED is
    // listed; a learn adds a line, a click on a line takes it away). `target`: a MIDI target as a right-click learn
    // names it, "swell:<division>" (a division's swell) or "keyboard:<division>" (the keys of a division).
    // `where`: 0 a binding of the settings, 1 a switch or controller of MIDI hardware (kind / panel / index / sub as
    // MidiPanelHost::Source), 2 a keyboard (identifier + channel), 3 the division's own swell pedal.
    struct MidiSourceLine
    {
        int where = 0, kind = 0, panel = -1, index = -1, sub = -1, channel = 1;
        juce::String text, identifier;
        double movedMs = 0.0;
        bool inverse = false, endsLearning = false;
        int low = 0, high = 127;
    };
    std::vector<MidiSourceLine> midiSourcesOf(const juce::String& target);
    void removeMidiSource(const juce::String& target, const MidiSourceLine& line);
    // the submenu "<caption> (N)" with a ticked line for every source: ids idBase, idBase + 1 ...
    static void addMidiSourcesSubmenu(juce::PopupMenu& menu, int idBase, const juce::String& caption, const std::vector<MidiSourceLine>& lines);
    bool learnKeyboardOfDivision(int division, const juce::String& identifier, int channel);   // adds it
    juce::String keyboardSourceText(const juce::String& identifier, int channel) const;
    juce::String playedByText(int division) const;
    void divisionKeyboardsChanged(int division);
    // 0.9.223 KEYBOARD LAYOUTS (#398: one player, two organs - the Great on the first manual of one and on the second
    // of the other): a layout = which keyboards play which division, stored from what holds now and recalled by its
    // menu line or by a switch learned for it (MIDI target "keyboardLayout:<n>", n from 1; "keyboardLayout:+next").
    // Nothing else of the organ changes. This computer's (machine key "keyboardLayouts"); eight at most.
    struct KeyboardLayout { std::vector<std::vector<ManualConfig::KeyboardSource>> divisions; };
    std::vector<KeyboardLayout> keyboardLayouts;
    static constexpr int maxKeyboardLayouts = 8;
    bool keyboardLayoutHoldsNow(int index) const;
    void storeKeyboardLayout(int index);     // index == the count: a new one
    void recallKeyboardLayout(int index);
    void removeKeyboardLayout(int index);
    void releaseHeldKeyboardKeys();          // every key a MIDI keyboard holds is let go (the keyboards change their divisions)
    void addKeyboardLayoutsMenu(juce::PopupMenu& menu);       // ids 5000..5999
    bool handleKeyboardLayoutsMenu(int result);
    void beginFurtherSwellLearn(int division);
    void beginMidiBindingEnds(const juce::String& target);              // "Learn its ends" of the right-click menu
    void setMidiBindingEnds(const juce::String& target, int low, int high);
    void watchMidiBindingEnds();
    bool midiBindingEndsLearning = false;
    // 0.9.189: "Each press flips" of the right-click learn is REMEMBERED (machine key "midiLearnFlips"): a console has
    // one kind of switch - the user must not choose it again for every button.
    bool midiLearnFlips = false;
    // 0.9.189: a keyboard learned in "MIDI hardware" - the first key gives the device, the channel and the lowest
    // key, the second the highest (the division's compass).
    void keyboardKeyLearned(int division, int stage, const juce::String& identifier, int channel, int note);
    int keyboardLearnLowKey = -1;
    void setMidiBindingInverse(const juce::String& target, bool inverse);
    std::unordered_map<std::string, MidiButtonBinding> midiButtonBindings;
    juce::CriticalSection midiButtonBindingLock;
    juce::String pendingButtonLearnTarget;
    bool pendingButtonLearnToggle = false;
    bool pendingButtonLearnContinuous = false;
    juce::Component::SafePointer<juce::AlertWindow> midiLearnWindow;
    juce::Component::SafePointer<juce::AlertWindow> keyboardLearnWindow;

    struct Temperament
    {
        juce::String name;
        std::array<float, 12> cents{};
        int rotation = 0;
        bool builtIn = true;
        juce::String description;   // last column of temperaments.csv, shown with the details
    };
    std::vector<Temperament> temperaments;
    // Recorded temperament of a stop matched against the tables above.
    // Returns the description for the voicing row; bestName/bestRotation/bestError
    // receive the closest table (empty name when nothing fits).
    juce::String describeRecordedTemperament(const Stop* stop, juce::String* bestName = nullptr,
        int* bestRotation = nullptr, float* bestError = nullptr) const;
    // After loading: when most stops agree on one recorded temperament, it
    // becomes the base ("black") temperament; otherwise nothing changes.
    void autoDetectBaseTemperament();
    float undulationBeatRatio = 12.0f;   // celeste: top-of-compass beats vs bottom (1..20)
    bool equalAt440 = false;            // global: every stop normalised to equal temperament at a1 = 440 Hz
    juce::String baseTemperamentName;
    juce::String selectedTemperamentName;
    bool coincidentTemperamentShowsTarget = true;

    // unisonOff: a per-division switch that silences the division's own pitch
    // (its keys then sound only through couplers, e.g. the 4' coupler alone).
    enum class CouplerType { unison, subOctave, superOctave, melody, bass, unisonOff, kammerton };   // kammerton (0.9.184): a keyboard's own division two semitones lower
    struct Coupler
    {
        juce::String id, label;
        int sourceManual = 0; // keyboard being played (denominator)
        int targetManual = 0; // division being pulled (numerator)
        CouplerType type = CouplerType::unison;
        bool enabled = false;
        bool visible = true;
        std::map<int, int> activeNotes; // target MIDI note -> velocity
    };
    std::vector<Coupler> couplers;
    // 0.9.79 (#233): the size of the coupler buttons (0 small, 1 normal, 2 large; configuration key "couplerButtonSize").
    int couplerButtonSize = 1;
    float couplerButtonScale() const noexcept { return couplerButtonSize == 0 ? 0.8f : couplerButtonSize == 2 ? 1.3f : 1.0f; }
    // Display order of the coupler buttons per source division (arranged by dragging).
    std::map<int, std::vector<juce::String>> couplerOrder;
    // Global sound sliders on the main panel: each may be shown or hidden
    // (Configuration Editor). With none shown the combination row and the stops
    // move up and the polyphony display shrinks into the combination row.
    // Enum values are the storage indices (new sliders are appended so saved
    // flags keep their meaning); the main panel shows them in kGlobalSliderOrder.
    enum GlobalSlider { gsAttackDelay = 0, gsAttackMin, gsReleaseFadeOut, gsReleaseFadeIn, gsReleaseScaling,
        gsPitch, gsMaster, gsReleaseCut, gsReleasePlayedFrom, gsCount };
    static constexpr GlobalSlider kGlobalSliderOrder[gsCount]{ gsAttackDelay, gsAttackMin, gsReleaseFadeOut, gsReleaseFadeIn,
        gsReleaseScaling, gsReleaseCut, gsReleasePlayedFrom, gsPitch, gsMaster };
    std::array<bool, gsCount> globalSliderShown{ true, true, true, true, true, true, true, false, false };
    bool anyGlobalSliderShown() const noexcept
    {
        for (const bool shown : globalSliderShown) if (shown) return true;
        return false;
    }
    // Advanced global audio (Configuration Editor), pushed into the engine.
    // The polyphony measurement's limit for the longest driver callback as a share
    // of its period (0.6..1.0, default 0.85; Configuration Editor, machine-specific).
    float measurementShareLimit = 0.85f;
    float windLevelDbPerCent = 0.2f;
    float windOctaveRatio = 1.3f;   // how much more a pipe an octave higher follows the sag (0.9.67)
    float tremulantLevelDbPerCent = 0.187f;
    float windOneStopShare = 0.2f, windOnePipeShare = 0.5f, windTwoPipesShare = 0.5f;
    float releaseCutPercent = 100.0f;
    float windMaxEffect = 1.0f;      // wind model strength 0..1 (each key stroke uses a random 40..100 % of it)
    float toneStartHz = 1800.0f;     // per-key tone shelf: start of the transition band
    float sincKernelFromHz = SamplerEngine::defaultSincKernelFromHz();   // the sinc playback kernel for pipes sounding from here up (0.8.164; 0 = all, 20000 = none; the default by CPU, 0.8.218); machine-specific
    float retuneLimitCents = 200.0f;   // a pipe further off its key than this is faulty: off, filled from the neighbours (0.8.165); travels with the organ
    float diapasonRangeSemitones = 2.0f;   // 0.9.214: the organ's pitch is looked for this far from 440 Hz (0..12 semitones); travels with the organ
    float mistuneCorrectCents = 50.0f;   // a pipe off its rank by more than this is pulled to its key without the 440 mode (0.9.10; 0 = never); travels with the organ
    int releaseTuneBy = 0;               // 0.9.142: a release whose chunk is off the sound follows 0 its own loudest rank, 1 the attack's, 2 the smpl chunks alone; travels with the organ
    float couplingLeftPercent = 20.0f;   // 0.9.56: the share of a pipe's detune the coupling leaves (a random share 0..this); travels with the organ
    float pipeDetunePercent = 100.0f;    // 0.9.210: the share of every pipe's detune (recorded scatter and random error) that is played; travels with the organ
    float couplingSkipPercent = 10.0f;   // 0.9.59: the share of pipes the coupling leaves untouched (0 = every pipe couples); travels with the organ
    float couplingMaxCents = 14.0f;      // 0.9.60: the farthest pitch offset the coupling pulls together (pipes further apart stay apart); travels with the organ
    float attackCutFadeMs = 20.0f;       // 0.9.80: the fade-in of a cut attack ("Attack per key" < 0); travels with the organ
    bool attackCutKeepsStart = true;     // 0.9.175: the cut beginning still sounds beside the attack; travels with the organ
    float voicingGlideMs = 150.0f;       // 0.9.122: a sounding pipe's glide to a changed stop / key volume; travels with the organ
    // 0.9.150 (all three travel with the organ): the crossfade between a stop and its recording with a tremulant when
    // the tremulant is switched under held keys, the tremulant model's share on the release of such a recording, and
    // the option that starts a release in the phase of its attack.
    float tremulantSwapMs = 180.0f, tremmedReleaseModelPercent = 40.0f;
    int tremulantSwapCurve = 0;          // 0.9.150: the shape of that crossfade - 0 linear, 1 between the two, 2 equal power; travels with the organ
    bool releasePhaseAlign = true;
    bool shortReleaseCrossfade = true;          // 0.9.164: a dry set's short releases are crossfaded no longer than their own decay (travels with the organ)
    // What the published README says about the organ (0.8.179): asked once at the portable
    // save, kept in the configuration ("publication") - no "(fill in: ...)" places any more.
    juce::String publicationOrgan, publicationProducer, publicationProduct, publicationLink, publicationAuthor;
    bool publicationDetailsAsked = false;
    void askPublicationDetails(std::function<void()> then);
    void applyAdvancedAudioSettings();
    // Harmonic filter depth (dB at full attenuation) following swell, wind and tremulant; 0 = off.
    float harmonicSwellDb = 8.0f, harmonicWindDb = 4.0f, harmonicTremulantDb = 4.0f;   // harmonic filter depths (wind 4 dB since 0.9.75)
    float tremulantShelfConstantDb = 0.5f;   // 0.9.150: the steady part of the tremulant's harmonic filter (0..3 dB) - its dip swings on top of it
    float tremulantShelfPhaseDegrees = 90.0f;   // the tremulant's tone oscillation behind its volume oscillation
    float velocityFadeInMs = 100.0f;            // key velocity on stops without velocity layers: fade-in at the lowest velocity (0.8.196: 100 ms, was 40)
    int velocityFullFrom = 80;                  // ... and the velocity from which a stroke is a full one (no fade-in, no treble cut); the ramp runs below it (0.8.196)
    bool measurePipePitch = true;               // 0.9.70: the pitch of every pipe measured from its sound at the load (the smpl chunk checked / supplied)
    bool velocityPlainStrict = false;           // velocity layers: an unticked "_128" never plays (0.8.192; off = the plain files fill the gaps)
    float velocityShelfDb = 9.0f;               // ... and the high-shelf cut on the attack at the lowest velocity (the chiff blunted)
    float velocityShelfMs = 180.0f;             // ... opening to nothing over this time (0.8.196: 180 ms, was 80)
    int fillGroupSize = 12;   // missing pipes: how many adjacent pipes are borrowed as a group (1..12)
    int transposeQuality = 2; // resampling of filled pipes: 0 linear, 1 cubic, 2 cubic + anti-alias copies
    int uiScalePercent = 100; // interface size (UIScale.h); 0 in the settings = not chosen yet, the screen's estimate is used
    int transposeMethod = 2;  // filled pipes: 0 resampling (length changes), 1 pitch shift (resampling + timbre EQ + release reshaped), 2 pitch shift + time stretch (default), 3 phase vocoder
    float transposeAttackTimingPct = 50.0f;     // method 2: share of the attack's length change given back (100 = source duration)
    float transposeReleaseTimingPct = 55.0f;    // methods 2-3: the same for the release (vocoder: upwards only)
    float transposeReleaseTrimMs = 140.0f;      // every pitch-shift method: a release copy is played from here (playback, no rebuild)
    float releasePlayedFromMs = 0.0f;           // 0.8.227: EVERY release sample is played from here (the key "releasePlayedFromMs", travels with the organ)
    bool transposeReleaseLevelMatch = false;    // release copies at the source's level step (playback, no rebuild)
    // The "?" buttons: the About dialog on the manual, at the chapter of the option.
    void showManualSection(const juce::String& section, const juce::String& fallbackSection = {});
    // 0.8.232: F1 over any control opens its chapter of the manual (the component's "manualChapter" property, an
    // ancestor's, a MIDI target's chapter, else the window's title); every right-click menu ends with "Manual: ...".
    void openManualForMouse();
    // The chapter a component (or an ancestor, a MIDI target, the window's title) names; empty when none does.
    static juce::String manualChapterForComponent(juce::Component* under);
    static juce::String manualChapterForTarget(const juce::String& midiTarget);
    static juce::String manualChapterForWindowTitle(const juce::String& title);
    juce::String copyCacheFolder;               // the cache folder chosen by the user (empty = FilledPipesCache in the application data)
    std::unique_ptr<juce::FileChooser> cacheFolderChooser;
    float transposeReleaseLengthPct = 100.0f;   // pitch shift: a release copy's duration as % of its source's (both directions)
    float transposeLoopCrossfadePct = 40.0f;    // filled pipes: loop splice as % of the loop length (0 = the ordinary 50 ms)
    bool transposeKeepLoudness = true;          // pitch shift: copies at the loudness of their source
    bool copyCacheEnabled = true;               // the generated copies kept on disk (FilledPipesCache in the application data); on by default since 0.8.124
    juce::File copyCacheDirectory() const;      // copyCacheFolder when set and usable, else the default
    // The one folder for the organ configurations of this computer (0.8.190; machine-specific):
    // every import writes there, Save and Load start there. Empty = Documents/LibreOrgan/LibreOrgans.
    juce::String configurationsFolder;
    juce::String recordingsFolder;              // 0.8.228: this computer's folder for the Record button; empty = LibreRecordings beside the LibreOrgans folder
    juce::File recordingsDirectory() const;     // created on demand
    std::unique_ptr<juce::FileChooser> recordingsFolderChooser;
    juce::File configurationsDirectory() const;   // created on demand
    std::unique_ptr<juce::FileChooser> configurationsFolderChooser, sampleLocationChooser;
    // Folders under which sample trees and archives live (0.8.190; machine-specific): a
    // tree a configuration names is looked for under each (<location>/<library root
    // name>/<relative path>, <location>/<relative path>) before anybody is asked.
    // Filled by the program: the library root's parent at a portable save, the root
    // found at a load, the folder of a chosen archive; and by hand in the Editor.
    juce::StringArray sampleLocations;
    // 0.8.214: the sample locations and the chosen archives live in ONE readable file, Locations.txt beside the
    // settings (the user: "čitelné jako txt"); settings.json no longer carries them.
    juce::StringArray rememberedArchives;
    juce::String libraryRootName;           // 0.8.216: the configuration's own library root name ("OrganInstallationPackages"), kept at every save
    // 0.8.216: the relative path (below the library root) of every tree the configuration named, keyed by the
    // absolute path it has on this computer (found or the placeholder) - the save derives the root from them and
    // keeps a missing tree relative; "treeRelativePaths" in settings.json (machine-specific), rebuilt at every load.
    std::map<juce::String, juce::String> treeRelativePaths;
    // 0.9.178: for a tree that was not found at the load - the folders of its name the lookup did look at, each
    // with what it lacks (by the tree's key in the file). The notice of a missing tree shows them: where the
    // program looked and why it did not take that folder - never a made-up path.
    std::map<juce::String, juce::StringArray> lookedAtForMissingTree;
    juce::String knownRelativeOf(const juce::String& absolute) const;
    void rememberTreeRelative(const juce::String& absolute, const juce::String& relative);
    // 0.9.125 (the user: "každé varhany mohou mít svou bitrate a všecko"): the folder trees with a sample
    // storage of their OWN (an organ merged into another), keyed by the tree's path on this computer ->
    // "float|half|packed|resample|rate" ("0|0|0|1|32000"). A tree without an entry follows the organ's choices
    // (sampleStorageFloat ...). settings.json "treeStorage" (by path); a configuration file carries
    // "treeStorageByTree" (by the tree's key in sampleTrees). The engine gets them by syncTreeStorageToEngine.
    std::map<juce::String, juce::String> treeStorage;
    bool loadBoxForMerge = false;   // 0.9.134: the next askLoadOptions is the box of a merge (no file choice, no load-or-merge choice)
    juce::var mergeStorageChoice;   // the load box's choices for an organ being merged in; taken (and cleared) by mergeConfiguration
    static juce::String treeStorageText(bool asFloat, bool halfRate, bool packed, bool resample, double rate);
    static bool treeStorageFromText(const juce::String& text, SamplerEngine::TreeStorage& storage);
    juce::String treeStorageOf(const juce::String& path) const;   // the entry of a tree, by its path whatever the letters' case and separators; "" = none
    void syncTreeStorageToEngine();
    void addNestedTreeStorage(juce::DynamicObject& own, const juce::String& poolPath, const juce::String& keptKey) const;   // the entries of folders below a pool tree, keyed "<the tree's key>/<the rest>"
    juce::File locationsFile() const;
    void readLocationsFile(const juce::var& settings);   // the file, else the old settings key / ArchiveFolders.txt once
    void writeLocationsFile(bool forgetProgramFolders = false) const;   // 0.9.137: lines are only added; Forget takes the program's folder lines out
    juce::File chosenConfigurationDir;      // 0.8.214: the folder of the file the user chose - a search place even when its copy is loaded
    bool voicerStateLoaded = false;         // 0.8.214: the voicer has read a state file (reloadDivisions saves only then)
    bool embeddedVoicingPresent = false;    // the configuration parsed last carried voicingSettings
    void noteSampleLocation(const juce::File& folder);   // remembered once, saved with the settings
    bool loadLastConfigurationAtStartup = false;   // re-open the last configuration file when the program starts
    // Remembered UI folding: Configuration Editor sections (title -> collapsed) and
    // the Division dialog's "Tremulant +" / "Wind model +" groups.
    std::map<juce::String, bool> configEditorCollapsed;
    bool divisionTremulantExpanded = false, divisionWindExpanded = false;
    // Folding of the per-key rows ("Volume per key", "Treble per key") in the voicing.
    // Audio devices missing at start-up: collected and reported in one message.
    juce::StringArray missingAudioDevices;
    juce::StringArray reportedMissingAudioDevices;        // reported once per session, then silence
    std::map<juce::String, double> audioAnomalyLastLogMs;  // callback anomalies: logged when they appear, then once a minute
    // 0.9.12: a device that opened but calls back NOTHING (the Fireface after a USB reset, 31 Oct 2026: DSP 0 %,
    // silence, only a log line) - per callback label the consecutive seconds without a callback, the time of
    // the automatic reopen (once per minute at most) and whether the Messages/DSP cell were told.
    struct SilentDeviceState { int seconds = 0; double reopenedMs = -1.0; bool noticed = false; };
    std::map<juce::String, SilentDeviceState> silentDevices;
    // 0.9.212: "something needs a look" - a state for a lamp of the console (MIDI hardware > a Signal's "ON while"):
    // a warning box is up or waits, a sound card that a cable goes to is not there, or a device gives no audio.
    bool errorWaitsNow() const;
    // 0.9.212: the temperaments in a row (the user: a "next / previous temperament" button to cycle through them all
    // by MIDI) - the selected temperament's neighbour in the list of the Temperaments window, around its ends.
    void stepTemperament(int direction);
    std::map<juce::String, std::pair<double, int>> jackRewires;   // 0.9.116: card -> when its ports were last connected anew, how often in a row
public:
    // 0.9.116: a JACK card is reopened with EVERY output it has, never with the channels its setup carries.
    static void jackSetupWithEveryOutput(juce::AudioDeviceManager& manager, juce::AudioDeviceManager::AudioDeviceSetup& setup);
private:
    double audioLevelsLastLogMs = -1.0e9;                  // "Audio levels" at most every 10 s
    std::map<juce::String, double> missingDeviceNextTryMs; // failed reopen attempts: next silent try
    bool missingAudioDevicesReportPending = false;
    double missingDevicesReportAtMs = -1.0;             // the list is shown when the wait below is over
    // Devices register late at start-up (an RME interface switches its sample
    // rate first): a missing device is waited for up to 6 s with a "Waiting for
    // audio devices" box in the window, checked every second, and reported only
    // when it is still absent afterwards.
    static constexpr double kAudioDevicesWaitMs = 6000.0;
    double audioDevicesWaitDeadlineMs = -1.0;
    // A notice over the stop area, drawn like the message boxes (their background,
    // outline and text colours, rounded corners) so the two keep one identity.
    struct NoticeBox final : public juce::Label
    {
        void paint(juce::Graphics& g) override
        {
            auto& lf = getLookAndFeel();
            const auto r = getLocalBounds().toFloat().reduced(1.0f);
            g.setColour(lf.findColour(juce::AlertWindow::backgroundColourId));
            g.fillRoundedRectangle(r, 6.0f);
            g.setColour(lf.findColour(juce::AlertWindow::outlineColourId));
            g.drawRoundedRectangle(r, 6.0f, 2.0f);
            g.setColour(lf.findColour(juce::AlertWindow::textColourId));
            g.setFont(getFont());
            g.drawText(getText(), getLocalBounds().reduced(12, 2), juce::Justification::centred, true);
        }
    };
    NoticeBox waitingForAudioLabel;
    // "Compiling the Stop List ..." box: shown while loaded divisions are committed
    // and the stop list and grid are built (seconds on a big organ).
    NoticeBox generatingLabel;
    void showGeneratingMessage(bool on);
    bool userTouchedAudioSelector = false;               // a substitute device counts as the user's choice only after that
    void updateWaitingForAudioLabel();
    void forgetMissingAudioDevice(const juce::String& deviceName);
    bool isAudioDeviceOpenSomewhere(const juce::String& deviceName);
    bool isAudioDeviceAvailableNow(const juce::String& typeName, const juce::String& deviceName, juce::String* error);
    void showMissingAudioDevicesIfDue();
    // Safe start: a marker file while a device is being opened; if it is still
    // there at the next start, that device is opened with the default buffer and
    // rate once (a buffer the driver crashes on must not lock the program out).
    juce::File deviceOpenMarker() const;
    void beginDeviceOpen(const juce::XmlElement& setup);
    void endDeviceOpen();
    void applySafeStart(juce::XmlElement& setup);
    void showSafeStartNoticeIfDue();
    juce::String crashedWhileOpening;   // "type|device|buffer|rate" of the open that crashed last time (this session only)
    juce::String safeStartNotice;       // the message to show once the loading is over
    void noteIfDeviceMissing(juce::AudioDeviceManager& manager, const juce::XmlElement* wanted);
    // Main window placement: remembered position and maximised state.
    int savedWindowX = INT_MIN, savedWindowY = INT_MIN;
    bool savedWindowMaximised = false;
    bool secondWindowMaximised = false;   // window 2 was maximised when last seen (0.9.115; a machine key)
    // Configuration "changed" detection: the settings without their volatile
    // parts (window geometry, dialog positions) compared with the state at the
    // last configuration load or save.
    juce::String lastSettingsFingerprint, configurationFingerprint;
    void markConfigurationClean() { configurationFingerprint = lastSettingsFingerprint; configurationDirty = false; }
    void noteMissingAudioDevice(const juce::String& description);
    // Routes whose saved device is not open: when the device appears (plugged in,
    // driver started) the route is reopened with its saved state, without the user.
    void watchMissingAudioDevices();
    int missingDeviceWatchDivider = 0;
    bool melodyBassNewKeysOnly = true;
    bool melodyBassGraceTime = true;
    std::array<std::map<int, int>, SamplerEngine::maxManuals> physicallyHeldNotes;
    // 0.9.220: a key of a division that several keyboards hold (or that comes by two ways) sounds once and ends
    // when the LAST of them lets go: who holds each key (the division's routed note -> the holders).
    std::array<std::map<int, std::vector<juce::uint32>>, SamplerEngine::maxManuals> keyHolders;
    juce::CriticalSection keyHoldersLock;
    void clearKeyHolders() { const juce::ScopedLock lock(keyHoldersLock); for (auto& held : keyHolders) held.clear(); }
    std::array<std::map<int, double>, SamplerEngine::maxManuals> physicalNotePressTimes;
    std::array<std::array<int, 128>, SamplerEngine::maxManuals> routedNoteRefCounts{};
    juce::CriticalSection couplerLock;

    void selectTopFolder();
    void applyDefaultWindProfile(int manualIndex);
    void applyDefaultTremulantProfile(int manualIndex);
    void setExpressionTarget(int manualIndex, float position);
    void updateExpressionInertia();
    void selectManualFolder(int manualIndex);
    void unloadManualFolder(int manualIndex);        // menu of the loaded folder trees
    void unloadWholeManualFolder(int manualIndex);   // removes the whole division
    void beginStartupFolderLoading();
    void panic();
    void playQuietTestTone(juce::AudioDeviceManager& manager);
    void showKeyboardsDialog(int onlyManual = -1);
    void loadBuiltInTemperaments();
    void showTemperamentsDialog();
    int findTemperament(const juce::String& name) const;
    void selectTemperament(const juce::String& name);
    void setBaseTemperament(const juce::String& name);
    void applyTemperamentTuning();
    float temperamentCentsAt(const Temperament& temperament, int pitchClass) const noexcept;
    void deleteCustomTemperament(const juce::String& name);
    void beginKeyboardLearn(int manualIndex);
    void showKeyboardLearnMenu(int manualIndex);
    void saveMemories();
    void loadMemories();
    bool saveMemoriesToFile(const juce::File& file);
    bool loadMemoriesFromFile(const juce::File& file);
    // Combination banks as JSON (memories.json, combination files and saved configurations).
    juce::var combinationsToVar() const;
    bool combinationsFromVar(const juce::var& parsed);
    void chooseCombinationsFileToSave();
    void chooseCombinationsFileToLoad();
    void chooseConfigurationToSave(std::function<void(bool saved)> then = nullptr);
    void launchConfigurationLoadChooser();
    void loadConfigurationFile(const juce::File& file);   // the chosen file: parsed, checked, applied
    // Before a configuration's samples load (0.8.146): the sample storage, the
    // packing and the rate on loading, shown with the file's own values (else
    // this computer's last choice) - the user confirms or changes them, they go
    // into the configuration and are saved with it. Cancel abandons the load.
    // 'file' (0.8.191): the configuration's own file - lying outside the configurations
    // folder, the box offers to copy it there (the var gets "copyIntoConfigurationsFolder").
    // 'importing' (0.8.193): the file is the import's target in the folder - exists it, the box asks replace / keep.
    void askLoadOptions(juce::var configuration, const juce::String& what, std::function<void(juce::var)> proceed, const juce::File& file = {}, bool importing = false);
    void adoptCopyInConfigurationsFolder(const juce::File& original, const juce::String& textFromZip = {});   // the copy becomes the open file; the original stays (a zip: its .json text)
    juce::File configurationsCopyOf(const juce::File& file) const;   // the file's place in the LibreOrgans folder, ".portable" dropped (0.8.201)
    static void setPerspectivesUnloadedInVar(const juce::var& configuration, const juce::StringArray& off, const juce::StringArray& on);   // 0.9.134
    static void copyLoadOptions(const juce::var& from, juce::var& to);   // the five storage choices of the load box
    void chooseConfigurationToLoad();
    // portable: for another computer - no MIDI, no audio devices or channels,
    // no machine settings, no unused trees (see the manual, "Portable
    // configuration (to share with others)").
    void savePortableConfiguration(const juce::File& file, bool includeMidi, bool portable = false, bool publishFiles = true);
    // A Hauptwerk organ definition (ODF) chosen in Load Configuration: read for
    // its divisions, stops, sample folders, perspectives and per-pipe levels, a
    // configuration made of them (written beside the samples, in the organ's
    // installation package) and loaded; the voicing is applied once the folders
    // are loaded. See HauptwerkOdf.h.
    void importHauptwerkOdf(const juce::File& odf, bool mergeIntoLoaded = false);
    void applyHauptwerkVoicing(std::shared_ptr<HauptwerkOdf> odf, const juce::File& configurationFile, const juce::String& summary, bool saveIntoPackage = true);
    // Merging another configuration (or a Hauptwerk organ definition) into the
    // loaded organ: right-click Load Configuration. MainComponentMerge.cpp.
    void mergeConfigurationDialog();
    void mergeConfigurationFile(const juce::File& file);
    void mergeConfiguration(juce::var added, const juce::File& addedFile, const juce::String& addedName, std::function<void()> afterLoad);
    friend class PolyphonyDisplay;   // the RAM column reads the two memory figures below
    friend class OrganCatalogContent;   // 0.9.145: OrganCatalog.h hands its downloads to the load paths
    friend class AudioRoutingContent;   // 0.9.79 (#236): AudioRouting.h reads the routes and applies devices/channels
    friend class EffectsContent;        // 0.9.89: EffectsDialog.h - the effects of a route / a perspective (LINKED)
    friend class MidiPanelHost;         // 0.9.162: MidiPanel.h reads the console's state and acts on what a panel sends
    friend class MidiPanelContent;
    friend class ConsoleCanvasContent;
    friend class MidiMonitorContent;
    // Before a configuration loads: the WAV bytes of its trees against the free
    // memory, a warning (log + message) when the samples will not fit - the
    // system then pages them out and every stroke stalls (#16, #17). Counted on
    // a thread of its own; the load goes on meanwhile.
    void warnIfMemoryShortForTrees(std::vector<juce::String> trees, const juce::String& configurationName);
    static juce::int64 availablePhysicalMemoryBytes();   // free physical memory now (the samples must fit)
    static juce::int64 processMemoryBytes();             // the RAM this program holds now (resident), 0 when unknown
    // The CPU clocks for the polyphony measurement: this process's CPU time (ms,
    // all threads) and the system's busy and total times (ms, all CPUs); false
    // where the platform offers none. MainComponentMerge.cpp.
    static bool readCpuClocks(double& processMs, double& systemBusyMs, double& systemTotalMs);
    // The power setting worth a word in the measurement's report: the Linux CPU
    // governor, the Windows power plan; empty when unknown.
    static juce::String powerSettingDescription();
    // The README of a configuration for the LibreOrgans folder on GitHub, in
    // the published form: written beside every portable configuration as
    // "<name>.README.md" (the user fills in the organ, the samples and the author).
    juce::String configurationReadme(const juce::var& configuration, const juce::File& file) const;
    // Development hooks: runs the action once the organ is loaded (polled every
    // 5 s, then 5 s of quiet) - the loading of a large organ takes its time.
    void runWhenLoaded(std::function<void()> action);
    void startRetune(bool write);   // 0.9.168: the sample folders of the loaded organ retuned on the disk ("--retune")
    // A portable configuration was loaded: once the organ is up, a message says
    // what to set on this computer (MIDI, audio tabs, measure, save).
    bool portableNoticePending = false;
    bool suppressPortableNotice = false;   // set by the Hauptwerk import: its configuration is made here, no "from another computer" notice
    // 0.9.150 (the user: "po načtení HW ODF by ladění výchozí se mělo shodovat s laděním zjištěným"): set by the
    // Hauptwerk import - the temperament found in the samples becomes the SELECTED one too at the end of that load
    // (the base alone was set: the organ was retuned to whatever had been selected before).
    bool selectDetectedTemperament = false;
    void showPortableNoticeIfDue();
    // 0.8.217: every plain message box (OK alone) of ours goes through ONE queue and
    // is shown only when no alert box is up - not over the load box, the loading
    // window, a question or another notice (the user: boxes over each other, the
    // one below unreachable). The same arguments as AlertWindow::showMessageBoxAsync.
    struct PendingNotice { juce::MessageBoxIconType icon; juce::String title, text, button; juce::ModalComponentManager::Callback* callback = nullptr; };
    std::deque<PendingNotice> pendingNotices;
    // Every notice of this session (0.8.228): the "Messages" entry of the manual window
    // lists them; an informative notice without a continuation is shown there and on
    // the strip at the bottom-left of the console only, never as a box.
    struct LoggedMessage { juce::Time time; juce::String title, text; };
    std::vector<LoggedMessage> messageLog;
    int unreadMessages = 0;
    class MessageStrip;
    std::unique_ptr<juce::Component> messageStrip;
    std::unique_ptr<juce::Timer> helpKeyWatcher;   // 0.8.232: F1 polled (works in every window, whatever has the focus)
    void noteMessage(const juce::String& title, const juce::String& text);
    void showMessageStrip();
    bool noticeShowing = false, noticeRetryPending = false, noticeWaitLogged = false;
    static MainComponent* noticeOwner;   // the one instance, for the free function queueNotice (usable from any lambda or helper struct)
    friend void queueNotice(juce::MessageBoxIconType, const juce::String&, const juce::String&, const juce::String&, juce::Component*, juce::ModalComponentManager::Callback*);
    friend void memoryStopNotice(const juce::String&);   // 0.9.124: the loaders call it for a load the memory stopped
    friend struct HelpKeyWatcher;   // 0.8.232: F1 -> openManualForMouse
    friend class HelpTooltipWindow;   // 0.8.233: every tooltip ends with "For details press F1."
    void enqueueNotice(juce::MessageBoxIconType icon, const juce::String& title, const juce::String& text, const juce::String& button,
                       juce::ModalComponentManager::Callback* callback);
    bool noticeBlocked() const;    // an alert box (ours, the loader's, a question) is up, or a loader runs
    void showNextNotice();
    void resolveAndApplyPortableConfiguration(juce::var configuration,
        const juce::File& configurationFile, const juce::File& selectedLibraryRoot = {}, std::function<void()> afterwards = {});
    void resolveAndApplyPortableConfigurationNow(juce::var configuration,
        const juce::File& configurationFile, const juce::File& selectedLibraryRoot);
    bool searchingSampleFolders = false;   // 0.9.33: the search window of a load is up (runWhenLoaded waits for it)
    // keepLoadedOrgan (0.9.125, a merge): the loaded stops are NOT unloaded - the divisions are rebuilt by
    // reloadDivisions, whose new stops adopt the samples in the memory; only what is new is read.
    void applyPortableConfiguration(juce::var configuration,
        const juce::File& configurationFile, const juce::File& libraryRoot, bool keepLoadedOrgan = false);
    // 0.9.190 DIVISIONAL COMBINATIONS (the user's design): a division has 0-10 of them (ManualConfig::divisionalPistons,
    // 0 = off - set by a right click on the division's heading, in the Divisions dialog and in the Editor: ONE value).
    // One holds what is ON in its division alone - its stops, the transmissions INTO it, its tremulant and, when
    // the division says so, the couplers of its keyboard; a recall switches the rest of THAT division off and
    // touches nothing else. Stored with the general Set (no Set of their own), kept per bank beside the general
    // ones (the combinations file, "divisional").
    std::map<int, MemorySlot> divisionalCombinations;   // (bank * maxPistons + piston) * 8 + division
    static int divisionalKey(int bank, int piston, int division) { return (bank * maxPistons + piston) * 8 + division; }
    std::array<std::array<bool, 10>, SamplerEngine::maxManuals> divisionalLit{}, divisionalFilled{};   // set by updateCombinationLights
    int divisionalPistonSize = 1;   // 0 small buttons, 1 as large as the coupler buttons (configuration key "divisionalPistonSize")
    void pressDivisionalPiston(int division, int piston);
    void storeDivisional(int division, int piston);
    void recallDivisional(int division, int piston);
    void clearDivisional(int division, int piston);
    void setDivisionalPistons(int division, int count);
    void setDivisionalHoldsCouplers(int division, bool holds);
    void setDivisionalPistonSize(int size);
    // The settings of a division's combinations as menu items (the division's menu and a divisional button's): how
    // many (Off, 1 .. 10 - chosen by a click), the couplers, the buttons' size. Ids 100-122; true = the result was ours.
    void addDivisionalMenuItems(juce::PopupMenu& menu, int division);
    bool handleDivisionalMenuResult(int division, int result);
    // 0.9.190 HR - back to the hand registration: what was on before the first combination (general or divisional)
    // or the crescendo took over. Kept whenever a recall finds the registration changed by hand since the last one.
    MemorySlot handRegistration;
    bool handRegistrationValid = false, lastProgramValid = false, showHrButton = true;
    std::set<std::string> lastProgramOn;      // what was on right after the last recall
    void registrationSetByProgram();
    void recallHandRegistration();
    void pressPiston(int piston);
    void storeCombination(int piston);
    void restoreCombination(int piston);
    void applyRegistrationState(const MemorySlot& memory, bool includeMasterVolume = true, bool onOffOnly = false);
    void stepCombination(int direction);
    void changeBank(int direction, bool persist = true);
    void bankButtonStateChanged(int direction, bool isDown);
    void updateHeldBankNavigation();
    void updateCombinationControls();
    void updateCombinationLights();
    MemorySlot captureCurrentState() const;
    bool memoryMatchesCurrent(const MemorySlot& memory) const;
    static int combinationKey(int bank, int piston) { return bank * maxPistons + piston; }
    // 0.9.153 COMBINATIONS AS SETS OF WHAT IS ON (the user's rules: a combination remembers only what is on; a
    // recall switches everything else off, also a stop loaded later; the lamp = the two sets are equal; a
    // recording with a tremulant is never an item; the blower is left out wholly; only an empty one is "all off
    // or nothing"). Item keys: "stop|<division>|<name>", "noise|<division>|<name>" (a noise's button),
    // "trans|<division>|<name>|id<N>", "coupler|<id>", "trem|<division>".
    enum CombinationGroup { combStops = 1, combNoise = 2, combCouplers = 4, combTremulants = 8, combVoicing = 16,
                            combSliders = 32, combSwell = 64, combTremulantSettings = 128, combTemperament = 256 };
    struct CombinationLive
    {
        struct LiveStop
        {
            Stop* stop = nullptr;
            juce::String name, noiseKey;
            int manual = 0;
            bool noise = false;
            bool folderRow = false;             // 0.9.161: a row of a stop folder - its own switch is no item of a combination
            struct Trans { int id = 0, manual = 0; };
            std::vector<Trans> transmissions;   // in the stop's own order (without those indented under a stop folder)
            std::vector<int> folderTransmissions;   // ids of the ones indented under a stop folder: no items either
        };
        std::vector<LiveStop> stops;            // what a combination may hold (no recording, no blower)
        std::set<juce::String> leftOut;         // "<division>|<name>" of the recordings and the blower: an entry naming one is passed over
        std::map<juce::String, std::pair<int, juce::String>> former;   // "<division>|<name>" a row had before -> where it is now
        std::set<juce::String> couplerIds;
        std::set<std::string> on;               // what is on now
    };
    CombinationLive combinationLive() const;
    int combinationGroupsNow() const;
    static int holdsOf(const MemorySlot& slot);
    static int groupOfCombinationKey(const std::string& key);
    std::set<std::string> combinationOnSet(const MemorySlot& slot, const CombinationLive& live, int groups, juce::StringArray* notHere = nullptr) const;
    MemorySlot captureCombination(int groups, const CombinationLive& live) const;
    // 0.9.190: the divisional combinations' and HR's side of the same machinery
    int divisionOfCombinationKey(const std::string& key, const CombinationLive& live) const;   // the division an item belongs to (-1: none); a coupler: its keyboard
    bool keyOfDivisional(const std::string& key, int division, const CombinationLive& live) const;
    void switchCombinationItem(const std::string& key, bool on, const CombinationLive& live, bool& couplersChanged, bool& tremulantsChanged);
    void noteHandRegistration(const CombinationLive& live);
    void retargetRegistrationMemories(int fromManual, const juce::String& oldName, int toManual, const juce::String& newName);
    void noteCombinationItemsNotHere(const juce::String& why, bool message);
    static juce::String pistonBaseTooltip(int piston)
    {
        return "Piston " + juce::String(piston) + ": a click switches on what it holds and everything else off; "
            "with Set on, a click stores what is on now in it. Right-click: MIDI learn.";
    }
    juce::String combinationsNotHereNoted;
    void timerCallback() override;
    void mouseDown(const juce::MouseEvent& event) override;
    void showMidiLearnMenu(const juce::String& target);
    void showSwellLearnMenu(int manualIndex);
    // Right-click on a division header's background: the division's swell,
    // tremulant and wind settings, the Divisions dialog, the Configuration Editor.
    void showDivisionMenu(int manualIndex);
    // The settings of one feature of a division ("swell", "tremulant", "wind")
    // in a small dialog: the same rows as the Configuration Editor's.
    void showFeatureSettings(int manualIndex, const juce::String& feature);
    // nrpnNumber >= 0 (0.9.162): the message completed an NRPN - it is bound and matched by that number, not as its
    // last control change (a learn used to catch "controller 99" of every NRPN switch alike)
    bool processMidiButtonMessage(const juce::String& sourceIdentifier, const juce::MidiMessage& message, int nrpnNumber = -1, int nrpnValue = 0);
    void activateMidiTarget(const juce::String& target, bool isOn, bool toggleBehaviour,
        bool pulseMessage = false);
    bool applyMidiSliderValue(const juce::String& target, float normalizedValue);
    juce::String targetForComponent(const juce::Component* component) const;
    void rebuildCouplerCatalog();
    void rebuildCouplerRail();
    // Removes one folder tree from a composite division (all stops that came from it).
    void unloadManualTree(int manualIndex, const juce::String& treePath);
    void refreshCouplerRailState();
    std::vector<DivisionCouplerInfo> getDivisionCouplers(int manualIndex);
    void showCouplersDialog();
    // 0.9.79 (#236): the Audio routing dialog (AudioRouting.h) and its "Test" tone on one route.
    void showAudioRoutingDialog();
    // 0.9.145 the Organ catalog: the window; a configuration / an archive with samples it downloaded, into the load
    // paths; how many of an organ's folder trees are on this computer (the search of a load, quiet; any thread).
    void showOrganCatalog();
    void loadFromCatalog(const juce::File& configuration, const juce::String& organ, int pluginsSwitchedOff);
    void loadFromCatalogArchive(const juce::File& archive, const juce::String& organ);
    static int catalogTreesHere(const juce::File& configurationFile, const juce::String& rootName, const juce::String& rootRelative,
        const juce::StringArray& trees, const juce::StringPairArray& fingerprints);
    static juce::StringArray catalogMountDisks(bool again, const std::function<void(const juce::String&)>& status);   // 0.9.155 (Linux): the disks of Locations.txt
    void startRouteTestTone(int manual, const juce::String& perspective);
    void setCouplerEnabled(const juce::String& id, bool enabled);
    void routeKeyboardNote(int manual, int note, int velocity, bool isOn);
    int mapKeyboardNote(int manual, int note) const;
    int newestHeldKey(int manual, int& velocity) const;   // the key pressed last (-1: none) and its MIDI velocity, for the Settings keyboard
    void recomputeCouplersForSource(int sourceManual, int changedNote = -1,
        bool changedNoteWasPressed = false);
    void applyRoutedNoteDelta(int manual, int note, int velocity, int delta);
    Coupler* findCoupler(const juce::String& id);
    void performGlobalReset();
    // 0.9.34: the reset runs in phases posted to the message loop, each announced in
    // its own box ("Global Reset": unloading / controls / audio devices / grid) so the
    // window repaints between them - a reset must never look frozen.
    struct GlobalResetOptions
    {
        bool clearMidiLearn = false, resetAudioOutputs = false, removeTransmissions = false,
             clearFolderPatterns = false, resetCouplers = false, resetStopGrid = false, unloadEverything = false;
        bool resetMidiHardware = false;   // 0.9.224: the whole description of the MIDI hardware goes (it takes the MIDI learns with it)
    };
    void executeGlobalReset(GlobalResetOptions options);
    void resetEffectsForGlobalReset(bool organGoes);   // 0.9.224: the effects of every perspective and route at their defaults (organGoes: forgotten whole)
    void resetNoisesForGlobalReset();                  // ... and the noises: every unit on, every volume at 0 dB
    void globalResetStatus(const juce::String& text);
    void globalResetControls(const GlobalResetOptions& options);
    void globalResetFinish(const GlobalResetOptions& options);
    juce::Component::SafePointer<juce::AlertWindow> globalResetWindow;   // the progress box of the running reset
    double globalResetStartedMs = 0.0, globalResetPhaseMs = 0.0;
    juce::String globalResetTimes;                                       // "unload 120 ms, controls 30 ms ..." for the log
    // Forgets the sample library in memory: the tree pool, every division's table
    // and tree list (nothing is loaded at start-up unless a configuration is).
    void clearSampleLibraryInMemory();
    // "Shut down PC": saves the configuration silently, quits and shuts Windows down.
    void shutdownComputer();
    void resetAudioOutputsToDefault();
    void enableAllStops();
    void disableAllStops();
    // "Measure the maximum polyphony" (Configuration Editor): with the loaded set,
    // every stop engaged and the keys struck repeatedly on every division, the
    // limit is raised step by step until a block exceeds its budget or a callback
    // comes late; the maximum polyphony is then set with headroom. Needs a set.
    struct PolyphonyMeasurement;
    std::shared_ptr<PolyphonyMeasurement> polyphonyMeasurement;
    juce::Component::SafePointer<juce::Button> editorMeasureButton;   // the Configuration Editor's Measure... (0.9.48: enabled from the main timer)
    // No hidden routes, nothing stale: a division's own ("default") route that
    // no stop plays through, and every route of a division beyond the division
    // count, keeps no device (none) and no settings; a route that no longer
    // exists loses its settings; an auxiliary route without a device keeps none
    // (no IR of an old set waiting for a device). The configuration holds only
    // what is in use now - the user's fundamental rule.
    void closeHiddenRoutes();
    bool canMeasurePolyphony() const;
    void startPolyphonyMeasurement();
    void cancelPolyphonyMeasurement();
    void finishPolyphonyMeasurement(bool cancelled);
    int takeLateCallbacksOfAllRoutes();
    void saveStopSettings();
    void loadStopSettings();
    void saveVoicingToFile(const juce::File& file);     // 0.9.119: what Save Voicing writes (the chooser and the test hook)
    void loadVoicingFromFile(const juce::File& file);   // what Load Voicing reads
    void addVoicingToSlot(MemorySlot& slot);            // 0.9.119: the options of Console > Combinations
    void applySlotVoicing(const MemorySlot& slot);
    juce::var globalSlidersNow();
    void applySlotSliders(const MemorySlot& slot);
    std::vector<std::pair<juce::String, juce::Slider*>> globalSliderList();
    void saveLastDirectory();
    void mergeStops();
    void loadSettings();
    // 0.9.90: saveSettings() only marks the settings for writing - the file (hundreds of KB: the voicing,
    // the crescendo) is written by the timer at most once a second and never while a mouse button is held
    // (every slider mouse event wrote it before: "all the sliders react extremely slowly"). saveSettingsNow()
    // writes at once - before anything reads settings.json, before a fingerprint is taken, at the quit.
    void saveSettings();
    void saveSettingsNow();
    bool settingsSavePending = false;
    double settingsLastWrittenMs = 0.0;
    // 0.8.213: the application's own lists of folder-name patterns (Patterns.json beside settings.json).
    juce::File applicationPatternsFile() const;
    void rememberPatterns(bool exact);        // the engine's lists into the file: merged (a load/unload) or as they are (the user's edit)
    void mergeApplicationPatterns();          // the loaded organ's lists joined with the file's
    void handleIncomingMidiMessage(juce::MidiInput* source, const juce::MidiMessage& message) override;
    void reopenMidiInputs();
    juce::AudioDeviceSelectorComponent* getAudioSettingsForManual(int manualIndex);
    juce::AudioDeviceSelectorComponent* getAudioSettingsForPerspective(int manualIndex,
        const juce::String& perspective);
    void rebuildPerspectiveAudioRoutes();
    void syncConfiguredPerspectives();   // 0.9.87 (#238): the Stop List tables' perspectives into the engine (a route per perspective of the organ, loaded or not)
    std::vector<std::pair<int, juce::String>> missingPerspectiveRoutes() const;   // perspectives without a route yet
    // The ASIO driver a route will ask for (empty: none) and its saved state, for opening the driver as its own loading step.
    std::unique_ptr<juce::XmlElement> requestedAsioStateForRoute(int manual, const juce::String& perspective, juce::String& driverName);
    void buildPerspectiveAudioRoute(int manual, const juce::String& perspective);   // one route (its device opened)
    void removePerspectiveAudioRoutesForManual(int manualIndex, const std::set<juce::String>* keepLowerCase = nullptr);   // keep: the routes of these perspectives stay as they are
    void installAudioTypeInterceptor(juce::AudioDeviceSelectorComponent&, int manualIndex,
        const juce::String& perspective);
    void switchRouteAudioType(int manualIndex, const juce::String& perspective,
        const juce::String& typeName);
    static std::string perspectiveRouteKey(int manualIndex, const juce::String& perspective);

    void handleNoteOn(juce::MidiKeyboardState* source, int midiChannel, int midiNoteNumber, float velocity) override;
    void handleNoteOff(juce::MidiKeyboardState* source, int midiChannel, int midiNoteNumber, float velocity) override;

    // ========== PŘIDANÁ METODA ==========
    void editOneShotPatterns();
    // ========== KONEC PŘIDANÉ ČÁSTI ==========

    // ========== PŘIDANÁ METODA PRO IGNORED PATTERNS ==========
    void editFolderPatterns(bool perspectives);
    void ensurePerspectivePatternLine(const juce::String& label);                               // 0.8.228
    void renamePerspectiveSettings(const juce::String& oldName, const juce::String& newName);  // 0.8.228
    // 0.8.231: the Stop List's columns dragged into another order: the perspective patterns' lines take that order
    // (the order of the perspectives everywhere), saved with the configuration and in Patterns.json.
    void reorderPerspectivePatterns(const std::vector<juce::String>& order);
    // The order of the perspectives changed (a column dragged, the Perspective prefixes edited): the voicing rows'
    // boxes and the open Divisions dialog's audio tabs follow at once (0.8.245).
    void perspectiveOrderChanged();
    // ========== KONEC PŘIDANÉ ČÁSTI ==========

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};

// A plain message box of ours (0.8.217): queued in the MainComponent and shown only when no
// alert box is up - the same arguments as juce::AlertWindow::showMessageBoxAsync, callable
// from any lambda or helper struct (a free function, so no 'this' is needed). Without a
// MainComponent it shows the box at once.
void memoryStopNotice(const juce::String& error);
void queueNotice(juce::MessageBoxIconType icon, const juce::String& title, const juce::String& text, const juce::String& button = {},
                 juce::Component* associated = nullptr, juce::ModalComponentManager::Callback* callback = nullptr);
