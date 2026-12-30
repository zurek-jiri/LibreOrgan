#pragma once

#include <JuceHeader.h>
#include "AggregatedWASAPIAudio.h"

// The audio device types every AudioDeviceManager of the program gets beyond
// JUCE's own: the Aggregated WASAPI device on Windows, and on Linux an ALSA
// list without the template PCMs.

#if JUCE_LINUX
#include <unistd.h>
#include <alsa/asoundlib.h>
#include <set>
#include <map>
#include <thread>
#include <chrono>
#include <functional>
#include "CrashHandler.h"

// Linux: whether the ALSA devices that cannot be opened (held by the sound
// server or another program) are listed too. Off by default: chosen on a route
// they give no channels or 'none'. The settings editor switches it.
inline std::atomic<bool>& unusableAudioDevicesShown() { static std::atomic<bool> flag{ false }; return flag; }
// 0.9.114 (the user: "přímé přístupy ke kartám přes ALSA ... ve výjimečných případech by se mohly hodit"): where
// PipeWire carries the cards, their direct ALSA devices are listed all the same when this is set (the tick box in
// the ALSA section of the Audio routing; off by default - then nothing differs from 0.9.96-0.9.113). While it is
// set, a route on a direct device STAYS direct (it is not moved to PipeWire's entry of the card).
inline std::atomic<bool>& directAlsaDevicesShown() { static std::atomic<bool> flag{ false }; return flag; }
// What the last ALSA scan left out, for the activity log.
inline juce::String& hiddenAlsaDevicesNote() { static juce::String note; return note; }

// An audio device that hands everything to the real one. The callback is
// interposed so that the program sees this object (not the inner one) as the
// device that starts and stops.
class ForwardingAudioIODevice : public juce::AudioIODevice, private juce::AudioIODeviceCallback
{
public:
    ForwardingAudioIODevice(std::unique_ptr<juce::AudioIODevice> device, const juce::String& typeName)
        : juce::AudioIODevice(device->getName(), typeName), inner(std::move(device)) {}
    ~ForwardingAudioIODevice() override { if (inner != nullptr) { inner->stop(); inner->close(); } }

    juce::StringArray getOutputChannelNames() override { return inner->getOutputChannelNames(); }
    juce::StringArray getInputChannelNames() override { return inner->getInputChannelNames(); }
    std::optional<juce::BigInteger> getDefaultOutputChannels() const override { return inner->getDefaultOutputChannels(); }
    std::optional<juce::BigInteger> getDefaultInputChannels() const override { return inner->getDefaultInputChannels(); }
    juce::Array<double> getAvailableSampleRates() override { return inner->getAvailableSampleRates(); }
    juce::Array<int> getAvailableBufferSizes() override { return inner->getAvailableBufferSizes(); }
    int getDefaultBufferSize() override { return inner->getDefaultBufferSize(); }
    juce::String open(const juce::BigInteger& inputChannels, const juce::BigInteger& outputChannels, double sampleRate, int bufferSizeSamples) override
    { return inner->open(inputChannels, outputChannels, sampleRate, bufferSizeSamples); }
    void close() override { inner->close(); }
    bool isOpen() override { return inner->isOpen(); }
    void start(juce::AudioIODeviceCallback* callback) override { target.store(callback); inner->start(this); }
    void stop() override { inner->stop(); target.store(nullptr); }
    bool isPlaying() override { return inner->isPlaying(); }
    juce::String getLastError() override { return inner->getLastError(); }
    int getCurrentBufferSizeSamples() override { return inner->getCurrentBufferSizeSamples(); }
    double getCurrentSampleRate() override { return inner->getCurrentSampleRate(); }
    int getCurrentBitDepth() override { return inner->getCurrentBitDepth(); }
    juce::BigInteger getActiveOutputChannels() const override { return inner->getActiveOutputChannels(); }
    juce::BigInteger getActiveInputChannels() const override { return inner->getActiveInputChannels(); }
    int getOutputLatencyInSamples() override { return inner->getOutputLatencyInSamples(); }
    int getInputLatencyInSamples() override { return inner->getInputLatencyInSamples(); }
    juce::AudioWorkgroup getWorkgroup() const override { return inner->getWorkgroup(); }
    bool hasControlPanel() const override { return inner->hasControlPanel(); }
    bool showControlPanel() override { return inner->showControlPanel(); }
    bool setAudioPreprocessingEnabled(bool enabled) override { return inner->setAudioPreprocessingEnabled(enabled); }
    int getXRunCount() const noexcept override { return inner->getXRunCount(); }
protected:
    std::unique_ptr<juce::AudioIODevice> inner;
private:
    void audioDeviceIOCallbackWithContext(const float* const* inputs, int numInputs, float* const* outputs, int numOutputs,
        int numSamples, const juce::AudioIODeviceCallbackContext& context) override
    {
        if (auto* t = target.load()) t->audioDeviceIOCallbackWithContext(inputs, numInputs, outputs, numOutputs, numSamples, context);
        else for (int i = 0; i < numOutputs; ++i) if (outputs[i] != nullptr && numSamples > 0) juce::FloatVectorOperations::clear(outputs[i], numSamples);
    }
    void audioDeviceAboutToStart(juce::AudioIODevice*) override { if (auto* t = target.load()) t->audioDeviceAboutToStart(this); }
    void audioDeviceStopped() override { if (auto* t = target.load()) t->audioDeviceStopped(); }
    void audioDeviceError(const juce::String& message) override { if (auto* t = target.load()) t->audioDeviceError(message); }
    std::atomic<juce::AudioIODeviceCallback*> target{ nullptr };
};

// The ALSA devices this program holds open (their probe says "busy", which
// must not hide them from the list). Message thread only.
inline std::multiset<juce::String>& heldAlsaDeviceNames() { static std::multiset<juce::String> names; return names; }
// The JACK devices this program holds open (PipeWire then holds those cards:
// their ALSA entries probe "busy" because of us, and stay listed).
inline std::multiset<juce::String>& heldJackDeviceNames() { static std::multiset<juce::String> names; return names; }
// ... and the ones closed lately (PipeWire keeps the card for a few seconds after
// the last client left): their ALSA entries stay listed for that long, so that a
// route can move from JACK to ALSA on the same card.
inline std::map<juce::String, double>& recentlyHeldJackNames() { static std::map<juce::String, double> names; return names; }
// The ALSA devices listed although they cannot be opened now ("list unusable devices too"), with the reason - the
// Audio routing dims them and says why (0.9.95). Filled by the scan; message thread only.
inline std::map<juce::String, juce::String>& unusableAlsaDeviceReasons() { static std::map<juce::String, juce::String> reasons; return reasons; }
// 0.9.96 (the user: "na Linuxu chceme jen přes PipeWire"): does PipeWire carry the sound cards of this computer?
// (Its JACK library is loaded, its server answers and offers at least one card to play into.) Then every card is
// played THROUGH PipeWire - one entry per card, never held, never "unusable" - and the direct ALSA devices of the
// cards are not listed at all. A Linux without PipeWire (plain ALSA, PulseAudio, a jackd of its own) keeps the ALSA
// list as it was. Defined below, after the JACK type.
inline bool pipeWireCarriesTheCards();
class TrackedAlsaDevice final : public ForwardingAudioIODevice
{
public:
    explicit TrackedAlsaDevice(std::unique_ptr<juce::AudioIODevice> device) : ForwardingAudioIODevice(std::move(device), "ALSA")
    { heldAlsaDeviceNames().insert(getName()); }
    // ONE attempt, never a wait (0.9.95, #242): the open runs on the window's thread, and the wait of up to seven
    // seconds that stood here (for a card PipeWire still holds) froze the program - four divisions dragged from
    // JACK onto the same card's ALSA device waited 4 x 7 s, and in vain: the card was held for the divisions not
    // moved yet. A card that does not open stays the route's device and the watcher of missing devices opens it
    // as soon as it answers (every 2 s, without holding anything up).
    juce::String open(const juce::BigInteger& inputChannels, const juce::BigInteger& outputChannels, double sampleRate, int bufferSizeSamples) override
    {
        const juce::String error = inner->open(inputChannels, outputChannels, sampleRate, bufferSizeSamples);
        if (error.isNotEmpty())
            CrashHandler::note("ALSA: " + getName() + " could not be opened now (" + error + ") - no waiting; it is tried again when the card answers");
        return error;
    }
    ~TrackedAlsaDevice() override
    {
        auto& names = heldAlsaDeviceNames();
        if (auto it = names.find(getName()); it != names.end()) names.erase(it);
    }
};

// ALSA advertises, for every card, the PCM templates of its configuration
// (surround40 ... surround71, front, rear, center_lfe, side, dmix, dsnoop)
// whether or not the card has those channels; most cannot be opened and the
// list drowns the real devices. This type wraps JUCE's ALSA type and lists
// only the real ones: the card's hardware device, the default and the
// digital/HDMI outputs. The saved device type name stays "ALSA".
class FilteredAlsaDeviceType final : public juce::AudioIODeviceType
{
public:
    FilteredAlsaDeviceType()
        : juce::AudioIODeviceType("ALSA"), inner(juce::AudioIODeviceType::createAudioIODeviceType_ALSA()) {}

    static bool isTemplate(const juce::String& name)
    {
        return name.containsIgnoreCase("Surround output") || name.containsIgnoreCase("Front output")
            || name.containsIgnoreCase("Rear output") || name.containsIgnoreCase("Center and Subwoofer")
            || name.containsIgnoreCase("Side output") || name.containsIgnoreCase("Direct sample mixing")
            || name.containsIgnoreCase("Direct sample snooping");
    }
    // The sound server's own entries: the PipeWire/PulseAudio plugins and the
    // "default" device, which lead to the server. Everything else is a card.
    static bool isSoundServerDevice(const juce::String& name)
    {
        return name.containsIgnoreCase("PipeWire") || name.containsIgnoreCase("Pulseaudio")
            || name.startsWithIgnoreCase("Default ALSA");
    }
    // ALSA's playback PCMs as JUCE names them (the description with "; " for
    // its line break), with the id to open: the same walk JUCE's ALSA type does.
    static std::map<juce::String, juce::String> outputIdsByName()
    {
        std::map<juce::String, juce::String> result;
        void** hints = nullptr;
        if (snd_device_name_hint(-1, "pcm", &hints) != 0) return result;
        juce::StringArray listedNames, listedIds;   // every output in the order of the hints
        for (void** h = hints; *h != nullptr; ++h)
        {
            auto get = [h](const char* key)
            {
                char* value = snd_device_name_get_hint(*h, key);
                const juce::String text = value != nullptr ? juce::String(juce::CharPointer_UTF8(value)) : juce::String();
                if (value != nullptr) free(value);
                return text;
            };
            const auto id = get("NAME"), description = get("DESC"), ioid = get("IOID");
            if (id.isEmpty() || id.startsWith("default:") || id.startsWith("sysdefault:") || id.startsWith("plughw:") || id == "null") continue;
            if (ioid == "Input" || id.startsWith("dsnoop")) continue;
            juce::String name = description.replace("\n", "; ");
            if (name.isEmpty()) name = id;
            result.emplace(name, id);   // the first id of a name wins, as in JUCE's list
            listedNames.add(name);
            listedIds.add(id);
        }
        snd_device_name_free_hint(hints);
        // 0.9.225 (#400, a board without a sound server whose system output is an HDMI socket with nothing on it):
        // outputs of ONE name are numbered in JUCE's list - "Default Audio Device (1)" is ALSA's "default",
        // "... (2)" its "sysdefault" - after "pulse" and then "default" were moved to the front. Those names had no
        // id here, so they were never asked whether they open: listed for good, and taken as the default card.
        // The same order and the same numbers here.
        auto toFront = [&listedNames, &listedIds](const char* id)
        {
            const int at = listedIds.indexOf(juce::String(id));
            if (at > 0) { listedIds.move(at, 0); listedNames.move(at, 0); }
        };
        toFront("pulse");
        toFront("default");
        juce::StringArray numbered(listedNames);
        numbered.appendNumbersToDuplicates(false, true);
        for (int i = 0; i < numbered.size() && i < listedIds.size(); ++i) result.emplace(numbered[i], listedIds[i]);
        return result;
    }
    // Tries to open a playback PCM; empty when it opens, else why not.
    static juce::String probeOutput(const juce::String& id)
    {
        snd_pcm_t* pcm = nullptr;
        const int error = snd_pcm_open(&pcm, id.toRawUTF8(), SND_PCM_STREAM_PLAYBACK, SND_PCM_NONBLOCK);
        if (error < 0) return error == -EBUSY ? juce::String("held by another program") : juce::String(snd_strerror(error));
        snd_pcm_close(pcm);
        return {};
    }
    void scanForDevices() override
    {
        if (inner == nullptr) return;
        inner->scanForDevices();
        outputs.clear(); inputs.clear();
        const auto allOutputs = inner->getDeviceNames(false), allInputs = inner->getDeviceNames(true);
        // Every card device is tried: one that cannot be opened now (the sound
        // server or another program holds it) is left out, unless asked for. A
        // card's second PCM (S/PDIF, HDMI) often opens while its first is held,
        // with every channel of the card - it stays.
        // 0.9.95: every card is tried in both cases - listed all the same when asked for, but known as unusable
        // (unusableAlsaDeviceReasons), so the Audio routing can dim it and say why.
        const bool showAll = unusableAudioDevicesShown().load();
        unusableAlsaDeviceReasons().clear();
        // 0.9.96: PipeWire carries the cards - only its own entries stay here (the default output, the PipeWire
        // device); the cards themselves are listed once, by the JACK type, and played through PipeWire. A card
        // device this program still holds open (an old route) stays listed.
        if (pipeWireCarriesTheCards())
        {
            int direct = 0;
            for (const auto& name : allOutputs)
            {
                if (isTemplate(name)) continue;
                if (isSoundServerDevice(name) || heldAlsaDeviceNames().count(name) > 0 || directAlsaDevicesShown().load()) outputs.add(name); else ++direct;   // 0.9.114: the direct devices too, when asked for
            }
            for (const auto& name : allInputs)
                if (!isTemplate(name) && (isSoundServerDevice(name) || heldAlsaDeviceNames().count(name) > 0)) inputs.add(name);
            hiddenAlsaDevicesNote() = direct == 0 ? juce::String()
                : "ALSA: PipeWire carries the sound cards - " + juce::String(direct) + " direct card device(s) not listed (every card is listed once and played through PipeWire)";
            return;
        }
        const auto ids = outputIdsByName();
        juce::StringArray hidden, hiddenNames;
        for (const auto& name : allOutputs)
        {
            if (isTemplate(name)) continue;
            if (!isSoundServerDevice(name) && heldAlsaDeviceNames().count(name) == 0)
                if (auto it = ids.find(name); it != ids.end())
                    if (const auto why = probeOutput(it->second); why.isNotEmpty())
                    {
                        // Busy because PipeWire runs one of our own JACK routes on the
                        // card ("Komplete Audio 6" in "Komplete Audio 6, USB Audio; ..."):
                        // listed, the user may well want to move that route here.
                        bool ours = false;
                        for (const auto& jackName : heldJackDeviceNames())
                            if (jackName.isNotEmpty() && name.containsIgnoreCase(jackName)) ours = true;
                        for (const auto& [jackName, when] : recentlyHeldJackNames())
                            if (jackName.isNotEmpty() && name.containsIgnoreCase(jackName) && juce::Time::getMillisecondCounterHiRes() - when < 20000.0) ours = true;
                        if (!ours)
                        {
                            hidden.add(name + " (" + why + ")");
                            if (showAll) unusableAlsaDeviceReasons()[name] = why;   // listed, and known as unusable
                            else { hiddenNames.add(name); continue; }
                        }
                    }
            outputs.add(name);
        }
        for (const auto& name : allInputs)
            if (!isTemplate(name) && !hiddenNames.contains(name)) inputs.add(name);
        hiddenAlsaDevicesNote() = hidden.isEmpty() ? juce::String()
            : "ALSA: " + juce::String(hidden.size()) + " device(s) that cannot be opened now, "
              + (showAll ? juce::String("listed all the same (dimmed in the Audio routing): ") : juce::String("not listed (\"List unusable devices too\" in the Audio routing lists them): "))
              + hidden.joinIntoString("; ");
    }
    juce::StringArray getDeviceNames(bool wantInputNames = false) const override { return wantInputNames ? inputs : outputs; }
    int getDefaultDeviceIndex(bool forInput) const override
    {
        if (inner == nullptr) return -1;
        const auto& names = forInput ? inputs : outputs;
        const auto all = inner->getDeviceNames(forInput);
        const int inner_index = inner->getDefaultDeviceIndex(forInput);
        if (inner_index >= 0 && inner_index < all.size())
        {
            const int index = names.indexOf(all[inner_index]);
            if (index >= 0) return index;
        }
        return names.isEmpty() ? -1 : 0;
    }
    int getIndexOfDevice(juce::AudioIODevice* device, bool asInput) const override
    {
        return device == nullptr ? -1 : (asInput ? inputs : outputs).indexOf(device->getName());
    }
    bool hasSeparateInputsAndOutputs() const override { return inner != nullptr && inner->hasSeparateInputsAndOutputs(); }
    juce::AudioIODevice* createDevice(const juce::String& outputDeviceName, const juce::String& inputDeviceName) override
    {
        auto* device = inner != nullptr ? inner->createDevice(outputDeviceName, inputDeviceName) : nullptr;
        return device != nullptr ? new TrackedAlsaDevice(std::unique_ptr<juce::AudioIODevice>(device)) : nullptr;
    }
private:
    std::unique_ptr<juce::AudioIODeviceType> inner;
    juce::StringArray outputs, inputs;
};

// Does this ALSA device open right now? (0.9.95: the watcher of missing devices asks before it moves a route - with
// "list unusable devices too" a busy card is LISTED, and "listed" alone made the watcher try, mute and fail every
// two seconds.) The sound server's own entries and the devices this program holds count as open.
inline bool alsaDeviceOpensNow(const juce::String& name, juce::String* why = nullptr)
{
    if (FilteredAlsaDeviceType::isSoundServerDevice(name) || heldAlsaDeviceNames().count(name) > 0) return true;
    const auto ids = FilteredAlsaDeviceType::outputIdsByName();
    const auto it = ids.find(name);
    if (it == ids.end()) { if (why != nullptr) *why = "not there"; return false; }
    const juce::String reason = FilteredAlsaDeviceType::probeOutput(it->second);
    if (why != nullptr) *why = reason;
    return reason.isEmpty();
}

inline void installFilteredAlsaType(juce::AudioDeviceManager& manager)
{
    // JUCE's own ALSA type goes, the filtered one takes its place (same name,
    // so saved configurations still say "ALSA").
    for (auto* type : manager.getAvailableDeviceTypes())
        if (type != nullptr && type->getTypeName() == "ALSA" && dynamic_cast<FilteredAlsaDeviceType*>(type) == nullptr)
        {
            manager.removeAudioDeviceType(type);
            break;
        }
    auto filtered = std::make_unique<FilteredAlsaDeviceType>();
    filtered->scanForDevices();
    manager.addAudioDeviceType(std::move(filtered));
}
#endif

#if JUCE_LINUX
// JACK through PipeWire: JUCE loads "libjack.so.0" by name, which on most
// distributions is the jackd2 client library - useless unless a jackd runs.
// PipeWire ships its own libjack in a directory of its own (what pw-jack puts
// on the library path). Loading that one first, globally, makes JUCE's later
// dlopen of the same soname find it, so "JACK" in the device list connects to
// PipeWire and shows every channel of every card. Returns what was loaded.
#include <dlfcn.h>
#include <spawn.h>
#include <poll.h>
#include <signal.h>
#include <sys/wait.h>
extern char** environ;
inline void*& jackLibraryHandle() { static void* handle = nullptr; return handle; }
// True when the library loaded is PipeWire's own (not a jackd client library): see pipeWireCarriesTheCards().
inline bool& pipeWireJackLibraryLoaded() { static bool loaded = false; return loaded; }
inline juce::String preloadPipeWireJack()
{
    static const char* const candidates[]{
        "/usr/lib/x86_64-linux-gnu/pipewire-0.3/jack/libjack.so.0",
        "/usr/lib64/pipewire-0.3/jack/libjack.so.0",
        "/usr/lib/pipewire-0.3/jack/libjack.so.0",
        "/usr/lib/aarch64-linux-gnu/pipewire-0.3/jack/libjack.so.0",
        "/usr/local/lib/pipewire-0.3/jack/libjack.so.0" };
    for (const char* path : candidates)
        if (juce::File(path).existsAsFile())
            if (void* handle = dlopen(path, RTLD_NOW | RTLD_GLOBAL)) { jackLibraryHandle() = handle; pipeWireJackLibraryLoaded() = true; return path; }
    jackLibraryHandle() = dlopen("libjack.so.0", RTLD_NOW | RTLD_GLOBAL);
    return {};
}

// A small tool of the system (pw-metadata, wpctl) run to its end, its output read. Started with posix_spawn, NOT with
// fork (juce::ChildProcess): a fork copies the page tables of the whole process - with an organ of many GB loaded
// each start took about a second on the window thread, a buffer change several seconds a card (0.9.113; measured
// in the stall stacks of 0.9.112: always inside fork). posix_spawn shares the memory until the tool starts.
// False when the tool could not be started or did not end with 0; it is killed after the time limit.
inline bool runSystemTool(const juce::StringArray& arguments, juce::String* output = nullptr, int timeoutMs = 3000)
{
    if (arguments.isEmpty()) return false;
    int fds[2];
    if (pipe(fds) != 0) return false;
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, fds[1], 1);
    posix_spawn_file_actions_adddup2(&actions, fds[1], 2);
    posix_spawn_file_actions_addclose(&actions, fds[0]);
    posix_spawn_file_actions_addclose(&actions, fds[1]);
    std::vector<std::string> store;
    for (const auto& argument : arguments) store.push_back(argument.toStdString());
    std::vector<char*> argv;
    for (auto& text : store) argv.push_back(text.data());
    argv.push_back(nullptr);
    pid_t pid = 0;
    const int started = posix_spawnp(&pid, argv[0], &actions, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    ::close(fds[1]);
    if (started != 0) { ::close(fds[0]); return false; }
    std::string text;
    const double endMs = juce::Time::getMillisecondCounterHiRes() + (double)timeoutMs;
    for (;;)
    {
        const int leftMs = (int)(endMs - juce::Time::getMillisecondCounterHiRes());
        pollfd waiting{ fds[0], POLLIN, 0 };
        if (leftMs <= 0 || poll(&waiting, 1, leftMs) <= 0) { ::kill(pid, SIGKILL); break; }
        char buffer[4096];
        const auto count = ::read(fds[0], buffer, sizeof(buffer));
        if (count <= 0) break;
        text.append(buffer, (size_t)count);
    }
    ::close(fds[0]);
    int status = 0;
    waitpid(pid, &status, 0);
    if (output != nullptr) *output = juce::String::fromUTF8(text.data(), (int)text.size());
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

// PipeWire's buffer size (quantum) and sample rate are the server's, shared by
// every JACK client. pw-metadata sets them; 0 = unchanged. Empty = done.
inline juce::String pipeWireSetClock(int quantum, int rate)
{
    auto run = [](const juce::String& key, int value) -> juce::String
    {
        juce::StringArray args;
        args.add("pw-metadata"); args.add("-n"); args.add("settings"); args.add("0"); args.add(key); args.add(juce::String(value));
        juce::String output;
        if (runSystemTool(args, &output, 5000)) return juce::String();
        output = output.trim();
        return output.isNotEmpty() ? output : juce::String("pw-metadata could not be started or failed (package pipewire-bin)");
    };
    juce::String error;
    if (quantum > 0) error = run("clock.force-quantum", quantum);
    if (error.isEmpty() && rate > 0) error = run("clock.force-rate", rate);
    return error;
}

// PipeWire's forced quantum and rate (pw-metadata, settings: clock.force-quantum / clock.force-rate; 0 = not forced).
inline void pipeWireForcedClock(int& quantum, int& rate)
{
    quantum = 0; rate = 0;
    juce::StringArray args;
    args.add("pw-metadata"); args.add("-n"); args.add("settings");
    juce::String output;
    if (!runSystemTool(args, &output, 2000)) return;
    auto valueOf = [&output](const juce::String& key)
    {
        const int at = output.indexOf("key:'" + key + "'");
        if (at < 0) return 0;
        return output.substring(at).fromFirstOccurrenceOf("value:'", false, false).upToFirstOccurrenceOf("'", false, false).getIntValue();
    };
    quantum = valueOf("clock.force-quantum");
    rate = valueOf("clock.force-rate");
}

// Raised while the USER sets a card's buffer or rate (the Audio routing's boxes): only then may a card change the
// clock under other cards that play (0.9.111).
inline int& pipeWireUserSetsClock() { static int held = 0; return held; }

// While the routes are reopened BECAUSE the clock changed, their own opens tell nobody (0.9.110: no chain).
inline int& pipeWireClockHookHeld() { static int held = 0; return held; }

// The buffer size and rate the JACK server reports now, read through a client
// of its own that is never activated (an activated client opened while
// PipeWire changes its quantum got a buffer of 1 frame and a flood of empty
// callbacks that stalled the whole computer). False when no server answers.
inline bool jackServerClock(int& bufferSize, int& sampleRate)
{
    void* lib = jackLibraryHandle();
    if (lib == nullptr) return false;
    using ClientOpen = void* (*)(const char*, int, int*, ...);
    using GetSize = unsigned int (*)(void*);
    using ClientClose = int (*)(void*);
    auto open = (ClientOpen)dlsym(lib, "jack_client_open");
    auto getBuffer = (GetSize)dlsym(lib, "jack_get_buffer_size");
    auto getRate = (GetSize)dlsym(lib, "jack_get_sample_rate");
    auto close = (ClientClose)dlsym(lib, "jack_client_close");
    if (open == nullptr || getBuffer == nullptr || getRate == nullptr || close == nullptr) return false;
    int status = 0;
    void* client = open("LibreOrganClock", 0x01 /* JackNoStartServer */, &status);
    if (client == nullptr) return false;
    bufferSize = (int)getBuffer(client);
    sampleRate = (int)getRate(client);
    close(client);
    // 0.9.110: a client that is not activated reports PipeWire's DEFAULT quantum (clock.quantum, 1024) even while
    // the graph runs at a forced one (clock.force-quantum 256, what pipeWireSetClock sets) - every open with a
    // buffer of its own then looked like a change of the clock, and two cards reopened each other for ever.
    // The forced values are the clock when they are set.
    int forcedBuffer = 0, forcedRate = 0;
    pipeWireForcedClock(forcedBuffer, forcedRate);
    if (forcedBuffer > 0) bufferSize = forcedBuffer;
    if (forcedRate > 0) sampleRate = forcedRate;
    return true;
}

// Told after PipeWire's clock was changed by one route's device (the other
// JACK routes then reopen at the new size). Set by the main component.
inline std::function<void(juce::AudioIODevice*)>& pipeWireClockChangedHook()
{
    static std::function<void(juce::AudioIODevice*)> hook; return hook;
}

// A JACK device whose buffer size and sample rate can be chosen in the usual
// boxes: JUCE's own offers only the current values. A choice sets PipeWire's
// clock (pw-metadata), waits until the server reports it, and opens the
// client then - never during the change.
juce::StringArray jackPlaybackClients();   // (FilteredJackDeviceType::audioClients(true), defined below)

// 0.9.112: PipeWire's buffer is ONE value for this computer - the last one the user chose in a Buffer box, kept in
// PipeWireBuffer.txt beside the settings; 512 until one is chosen. Never the size a route happens to remember
// (PipeWire's default 1024 got into every route that way and came back at every start).
inline juce::File pipeWireBufferFile() { return CrashHandler::detail::logDirectory().getParentDirectory().getChildFile("PipeWireBuffer.txt"); }
inline int pipeWireChosenBuffer()
{
    const int frames = pipeWireBufferFile().loadFileAsString().trim().getIntValue();
    return frames >= 16 && frames <= 8192 ? frames : 512;
}

class PipeWireJackDevice final : public ForwardingAudioIODevice
{
public:
    explicit PipeWireJackDevice(std::unique_ptr<juce::AudioIODevice> device) : ForwardingAudioIODevice(std::move(device), "JACK")
    { heldJackDeviceNames().insert(getName()); }
    ~PipeWireJackDevice() override
    {
        auto& names = heldJackDeviceNames();
        if (auto it = names.find(getName()); it != names.end()) names.erase(it);
        recentlyHeldJackNames()[getName()] = juce::Time::getMillisecondCounterHiRes();
    }

    juce::Array<int> getAvailableBufferSizes() override
    {
        juce::Array<int> sizes{ 64, 128, 256, 512, 1024, 2048 };
        const int current = inner->getCurrentBufferSizeSamples();
        if (current > 0 && !sizes.contains(current)) { sizes.add(current); sizes.sort(); }
        return sizes;
    }
    juce::Array<double> getAvailableSampleRates() override
    {
        juce::Array<double> rates{ 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 };
        const double current = getCurrentSampleRate();
        if (current > 0.0 && !rates.contains(current)) { rates.add(current); rates.sort(); }
        return rates;
    }
    // A client that is not running yet reports no rate and no buffer size
    // (JUCE's device asks its own client); the device manager would then take
    // 44.1 kHz and the smallest size of the list when asked for "the driver's
    // own" values. The server's clock is what a JACK device runs at.
    double getCurrentSampleRate() override
    {
        const double rate = inner->getCurrentSampleRate();
        if (rate > 0.0) return rate;
        int serverBuffer = 0, serverRate = 0;
        return jackServerClock(serverBuffer, serverRate) && serverRate > 0 ? (double)serverRate : 0.0;
    }
    void close() override { clockBuffer = 0; inner->close(); }
    int getCurrentBufferSizeSamples() override
    {
        if (clockBuffer > 0) return clockBuffer;   // 0.9.112: the buffer the program set for PipeWire
        const int size = inner->getCurrentBufferSizeSamples();
        if (size > 0) return size;
        int serverBuffer = 0, serverRate = 0;
        return jackServerClock(serverBuffer, serverRate) && serverBuffer > 0 ? serverBuffer : 0;
    }
    int getDefaultBufferSize() override { return getCurrentBufferSizeSamples(); }
    juce::String open(const juce::BigInteger& inputChannels, const juce::BigInteger& outputChannels, double sampleRate, int bufferSizeSamples) override
    {
        // 0.9.112: a card that is not there (unplugged) "opens" all the same - a client wired to nothing, run at
        // PipeWire's default size beside the graph. Never: the route waits for the card instead.
        if (pipeWireJackLibraryLoaded() && !jackPlaybackClients().contains(getName()))
            return "PipeWire shows no card \"" + getName() + "\" now (unplugged or switched off)";
        int wantBuffer = bufferSizeSamples > 0 ? bufferSizeSamples : 0;
        int wantRate = sampleRate > 0.0 ? juce::roundToInt(sampleRate) : 0;
        int serverBuffer = 0, serverRate = 0;
        const bool known = jackServerClock(serverBuffer, serverRate);
        // 0.9.111: PipeWire has ONE clock for every card. A card opened while other cards of ours play takes the
        // clock in force, whatever buffer its route remembers - only the user's own choice in the Buffer / Sample
        // rate boxes changes it for all. The first card takes its remembered buffer, else 512 frames.
        // 0.9.112 (#250): the buffer is ALWAYS set by the program (clock.force-quantum) and the set value is what
        // the device reports - what a JACK client says is not to be trusted (a client beside the graph: 1024 while
        // 256 runs; an open card on Debian 13: 1024 while its callbacks carry 512, so "nothing could be changed").
        const bool pipeWire = pipeWireJackLibraryLoaded();
        int forcedBuffer = 0, forcedRate = 0;
        if (pipeWire) pipeWireForcedClock(forcedBuffer, forcedRate);
        const int inForce = forcedBuffer > 0 ? forcedBuffer : 0;
        const bool othersPlay = heldJackDeviceNames().size() > 1;
        if (othersPlay && pipeWireUserSetsClock() == 0)
        {
            const int clockNow = inForce > 0 ? inForce : serverBuffer;
            if (known && ((wantBuffer > 0 && wantBuffer != clockNow) || (wantRate > 0 && wantRate != serverRate)))
                CrashHandler::note("JACK: " + getName() + " remembers " + juce::String(wantBuffer) + " frames / " + juce::String(wantRate)
                    + " Hz - opened at the clock in force, " + juce::String(clockNow) + " / " + juce::String(serverRate) + " (other cards play)");
            wantBuffer = clockNow; wantRate = 0;
        }
        else if (known && pipeWire && pipeWireUserSetsClock() == 0)
        {
            // The first card: this computer's buffer (the user's last choice, else 512).
            const int chosen = pipeWireChosenBuffer();
            if (wantBuffer != chosen)
                CrashHandler::note("JACK: " + getName() + " opens at this computer's PipeWire buffer, " + juce::String(chosen) + " frames"
                    + (wantBuffer > 0 ? " (the route remembered " + juce::String(wantBuffer) + ")" : juce::String()));
            wantBuffer = chosen;
        }
        clockBuffer = 0;
        // The set value is compared, never a client's report; a size that only needs pinning (PipeWire runs at it
        // by itself) is set quietly and tells nobody.
        const bool changeBuffer = known && wantBuffer > 0 && (pipeWire ? wantBuffer != inForce && (inForce > 0 || wantBuffer != serverBuffer) : wantBuffer != serverBuffer);
        const bool changeRate = known && wantRate > 0 && wantRate != serverRate;
        if (pipeWire && known && wantBuffer > 0 && inForce == 0 && !changeBuffer)
        {
            const auto pinError = pipeWireSetClock(wantBuffer, 0);
            CrashHandler::note("JACK: PipeWire's buffer pinned at " + juce::String(wantBuffer) + " frames for " + getName()
                + (pinError.isEmpty() ? juce::String() : " - NOT set: " + pinError));
            if (pinError.isNotEmpty()) wantBuffer = 0;
        }
        bool changed = false;
        if (changeBuffer || changeRate)
        {
            const auto error = pipeWireSetClock(changeBuffer ? wantBuffer : 0, changeRate ? wantRate : 0);
            if (error.isNotEmpty())
            {
                CrashHandler::note("JACK: PipeWire's clock could not be changed: " + error);
                return "PipeWire's buffer size / sample rate could not be changed: " + error;
            }
            CrashHandler::note("JACK: PipeWire clock " + juce::String(serverBuffer) + " frames / " + juce::String(serverRate) + " Hz -> "
                + juce::String(changeBuffer ? wantBuffer : serverBuffer) + " / " + juce::String(changeRate ? wantRate : serverRate)
                + " asked for " + getName());
            changed = true;
        }
        // Open, then wait for the client's buffer size: a fresh client learns it a
        // moment after activation (0 until then), later still while the server is
        // changing its quantum. The device is never handed over before the size
        // is sane; a client that got the old size (the change not through yet) is
        // thrown away and opened again. The last attempt takes any sane size.
        const double start = juce::Time::getMillisecondCounterHiRes();
        juce::String error;
        for (int attempt = 0; attempt < 5; ++attempt)
        {
            error = inner->open(inputChannels, outputChannels, sampleRate, bufferSizeSamples);
            if (error.isNotEmpty()) return error;
            int got = 0;
            for (int wait = 0; wait < 40 && (got = inner->getCurrentBufferSizeSamples()) < 16; ++wait)
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            const int gotRate = juce::roundToInt(inner->getCurrentSampleRate());
            const bool sane = got >= 16;
            const bool asked = (!changeBuffer || got == wantBuffer) && (!changeRate || gotRate == wantRate);
            if (sane && (asked || attempt >= 1))   // 0.9.112: one more try at most - the client's own report may stay wrong for good
            {
                if (pipeWire && wantBuffer > 0)
                {
                    clockBuffer = wantBuffer;
                    if (pipeWireUserSetsClock() > 0) pipeWireBufferFile().replaceWithText(juce::String(wantBuffer));   // the user's choice, for the next starts
                    if (got != wantBuffer)
                        CrashHandler::note("JACK: " + getName() + " reports " + juce::String(got) + " frames, PipeWire's buffer is set to "
                            + juce::String(wantBuffer) + " - " + juce::String(wantBuffer) + " is shown and expected");
                }
                if (changed)
                    CrashHandler::note("JACK: " + getName() + " open with " + juce::String(got) + " frames / " + juce::String(gotRate) + " Hz"
                        + (asked ? juce::String() : juce::String(" (not what was asked for)")) + " after "
                        + juce::String(juce::roundToInt(juce::Time::getMillisecondCounterHiRes() - start)) + " ms");
                error.clear();
                break;
            }
            inner->close();
            CrashHandler::note("JACK: " + getName() + " reported " + juce::String(got) + " frames / " + juce::String(gotRate) + " Hz"
                + (changed ? " (asked: " + juce::String(changeBuffer ? wantBuffer : got) + " / " + juce::String(changeRate ? wantRate : gotRate) + ")" : juce::String())
                + ", opened again");
            error = "JACK reported a buffer of " + juce::String(got) + " frames";
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
        }
        if (changed && error.isEmpty() && pipeWireClockHookHeld() == 0 && pipeWireClockChangedHook())
        {
            juce::AudioIODevice* self = this;
            juce::MessageManager::callAsync([self] { if (auto& hook = pipeWireClockChangedHook()) hook(self); });
        }
        return error;
    }
private:
    int clockBuffer = 0;   // the buffer set for PipeWire at the open (0.9.112); 0 = what the client reports
};

// JUCE's JACK type lists every client that owns a port, MIDI bridges and MIDI
// devices included ("Midi-Bridge", "BLE MIDI 1" - routes "opened" on them run
// with a buffer of 1 frame). This wrapper keeps the clients that own AUDIO
// ports in the wanted direction, asked of the JACK server through the library
// loaded above. The type name stays "JACK" for the saved configurations.
class FilteredJackDeviceType final : public juce::AudioIODeviceType
{
public:
    FilteredJackDeviceType() : juce::AudioIODeviceType("JACK"), inner(juce::AudioIODeviceType::createAudioIODeviceType_JACK()) {}

    void scanForDevices() override
    {
        if (inner == nullptr) return;
        inner->scanForDevices();
        const auto audioOutputs = audioClients(true);    // clients with audio INPUT ports: where we can play
        const auto audioInputs = audioClients(false);
        outputs.clear(); inputs.clear();
        // 0.9.95 (#242): ALWAYS the clients with audio ports alone. "List unusable devices too" used to list every
        // client here - the MIDI bridge and the MIDI devices among the sound cards; a MIDI client is no sound card.
        for (const auto& name : inner->getDeviceNames(false)) if (audioOutputs.contains(name)) outputs.add(name);
        for (const auto& name : inner->getDeviceNames(true)) if (audioInputs.contains(name)) inputs.add(name);
    }
    juce::StringArray getDeviceNames(bool wantInputNames = false) const override { return wantInputNames ? inputs : outputs; }
    int getDefaultDeviceIndex(bool forInput) const override { return (forInput ? inputs : outputs).isEmpty() ? -1 : 0; }
    int getIndexOfDevice(juce::AudioIODevice* device, bool asInput) const override
    {
        return device == nullptr ? -1 : (asInput ? inputs : outputs).indexOf(device->getName());
    }
    bool hasSeparateInputsAndOutputs() const override { return true; }
    juce::AudioIODevice* createDevice(const juce::String& outputDeviceName, const juce::String& inputDeviceName) override
    {
        auto* device = inner != nullptr ? inner->createDevice(outputDeviceName, inputDeviceName) : nullptr;
        return device != nullptr ? new PipeWireJackDevice(std::unique_ptr<juce::AudioIODevice>(device)) : nullptr;
    }
    // The clients owning audio ports of one direction, by the JACK API itself
    // (only the handful of functions needed, taken from the loaded library).
    static juce::StringArray audioClients(bool playbackPorts)
    {
        juce::StringArray clients;
        void* lib = jackLibraryHandle();
        if (lib == nullptr) return clients;
        using ClientOpen = void* (*)(const char*, int, int*, ...);
        using GetPorts = const char** (*)(void*, const char*, const char*, unsigned long);
        using Free = void (*)(void*);
        using ClientClose = int (*)(void*);
        auto open = (ClientOpen)dlsym(lib, "jack_client_open");
        auto getPorts = (GetPorts)dlsym(lib, "jack_get_ports");
        auto freePorts = (Free)dlsym(lib, "jack_free");
        auto close = (ClientClose)dlsym(lib, "jack_client_close");
        if (open == nullptr || getPorts == nullptr || freePorts == nullptr || close == nullptr) return clients;
        int status = 0;
        void* client = open("LibreOrganScan", 0x01 /* JackNoStartServer */, &status);
        if (client == nullptr) return clients;
        // Playback ports of the server are INPUT ports (we write into them): JackPortIsInput = 1, JackPortIsOutput = 2.
        if (const char** ports = getPorts(client, nullptr, "32 bit float mono audio", playbackPorts ? 1UL : 2UL))
        {
            for (const char** p = ports; *p != nullptr; ++p)
            {
                const juce::String name = juce::CharPointer_UTF8(*p);
                clients.addIfNotAlreadyThere(name.upToFirstOccurrenceOf(":", false, false));
            }
            freePorts(ports);
        }
        close(client);
        return clients;
    }
private:
    std::unique_ptr<juce::AudioIODeviceType> inner;
    juce::StringArray outputs, inputs;
};

inline juce::StringArray jackPlaybackClients() { return FilteredJackDeviceType::audioClients(true); }

// 0.9.114: a route that names a card's direct ALSA device goes to PipeWire's entry of the card (0.9.96) - unless the
// user asked for the direct devices (directAlsaDevicesShown): then it stays where it was put.
inline bool pipeWireCarriesTheCards();
inline bool pipeWireTakesDirectAlsaRoutes() { return !directAlsaDevicesShown().load() && pipeWireCarriesTheCards(); }

inline bool pipeWireCarriesTheCards()
{
    // Asked at every scan; the answer is kept for three seconds (it opens a JACK client).
    static double checkedAtMs = -1.0e12;
    static bool carries = false;
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (now - checkedAtMs < 3000.0) return carries;
    checkedAtMs = now;
    // PipeWire's own library, and at least one card to play into: a PipeWire that runs beside PulseAudio (for the
    // screen sharing alone) answers too, but owns no card - the ALSA list stays the way to the cards there.
    carries = pipeWireJackLibraryLoaded() && !FilteredJackDeviceType::audioClients(true).isEmpty();
    return carries;
}

// The PipeWire (JACK) card of a direct ALSA card device: "Komplete Audio 6" for "Komplete Audio 6, USB Audio; Direct
// hardware device without any conversions", "ALC1220 Digital" for "HD-Audio Generic, ALC1220 Digital; ...", or - in
// the Pro Audio profile - "Komplete Audio 6 Pro" for the same card (the card's name before the comma is in the
// client's name). Empty when PipeWire shows no such card. A route saved on the direct device moves to it (0.9.96).
inline juce::String pipeWireClientForAlsaCard(const juce::String& alsaName)
{
    const auto clients = FilteredJackDeviceType::audioClients(true);
    juce::String best;
    for (const auto& client : clients)
        if (client.isNotEmpty() && alsaName.containsIgnoreCase(client) && client.length() > best.length()) best = client;
    if (best.isNotEmpty()) return best;
    const auto card = alsaName.upToFirstOccurrenceOf(",", false, false).upToFirstOccurrenceOf(";", false, false).trim();
    if (card.length() >= 4)
        for (const auto& client : clients)
            if (client.containsIgnoreCase(card)) return client;
    return {};
}

// 0.9.97 (#248): the card the SYSTEM plays through (the desktop's chosen output), under the name PipeWire's JACK
// side gives it - where a route without a card of its own plays when PipeWire carries the cards. Asked from
// WirePlumber ("wpctl inspect @DEFAULT_AUDIO_SINK@": node.nick, node.description, node.name - the JACK client is
// one of them); empty when PipeWire does not carry the cards, wpctl is missing or the output is no card of the
// list (a network or Bluetooth sink without JACK ports). Kept for five seconds (it starts a process).
inline juce::String pipeWireDefaultCard()
{
    static double askedAtMs = -1.0e12;
    static juce::String answer;
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (now - askedAtMs < 5000.0) return answer;
    askedAtMs = now;
    answer.clear();
    if (!pipeWireCarriesTheCards()) return answer;
    const auto clients = FilteredJackDeviceType::audioClients(true);
    juce::StringArray args;
    args.add("wpctl"); args.add("inspect"); args.add("@DEFAULT_AUDIO_SINK@");
    juce::String inspected;
    if (!runSystemTool(args, &inspected, 2000)) return answer;
    juce::StringArray names;   // nick, description, name - in the order PipeWire's JACK side prefers them here
    const auto lines = juce::StringArray::fromLines(inspected);
    for (const char* key : { "node.nick", "node.description", "node.name" })
        for (const auto& line : lines)
            if (line.contains(juce::String(key) + " ="))
                names.add(line.fromFirstOccurrenceOf("=", false, false).trim().unquoted());
    for (const auto& name : names)
        for (const auto& client : clients)
            if (client == name) { answer = client; return answer; }
    return answer;
}

inline void installFilteredJackType(juce::AudioDeviceManager& manager)
{
    for (auto* type : manager.getAvailableDeviceTypes())
        if (type != nullptr && type->getTypeName() == "JACK" && dynamic_cast<FilteredJackDeviceType*>(type) == nullptr)
        {
            manager.removeAudioDeviceType(type);
            break;
        }
    auto filtered = std::make_unique<FilteredJackDeviceType>();
    filtered->scanForDevices();
    manager.addAudioDeviceType(std::move(filtered));
}
#endif

inline void installPlatformAudioTypes(juce::AudioDeviceManager& manager)
{
    addAggregatedWASAPIType(manager);
   #if JUCE_LINUX
    installFilteredAlsaType(manager);
    installFilteredJackType(manager);
   #endif
}
