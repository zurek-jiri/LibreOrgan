#pragma once

#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <bitset>
#include <functional>
#include <memory>
#include <mutex>
#include <vector>

//==============================================================================
// Massive-polyphony organ sample engine.
//
// Threading model (the reason this engine scales to the whole machine):
//
//  * The GUI/MIDI threads only ever push small commands (note on/off) into a
//    lock-free ring, or write atomics (gains, tuning, routing masks).
//  * Every audio device callback belongs to exactly one "route"
//    (division + perspective).  It renders only that route's voices.
//  * The first callback of a period also runs the "control tick" (MIDI, pending
//    attacks/releases, wind model) under a lock taken with tryEnter(), so no
//    audio thread ever blocks on another one or on the GUI.
//  * Rendering is spread over a persistent, real-time-priority worker pool that
//    all device callbacks share.  Each lane renders into its private scratch;
//    the callback sums the scratches.
//  * Voices live in one preallocated pool.  Control and render threads talk
//    through atomics and per-route single-producer/single-consumer rings, so
//    the real-time path never allocates and never touches a std::map.
//  * All modulators (wind, tremulant, swell, stop volume) are evaluated once
//    per route per block and linearly interpolated inside the block.  Nothing
//    is stepped per sample, so no zipper noise, and the LFO phase advances in
//    sample time (no wall-clock jitter "humps").
//==============================================================================

#include <limits>
#include <map>
#include <mutex>
#include <set>

struct LoopPoints {
    int64_t start = 0;
    int64_t end = 0;
};

// Contents of a WAV "smpl" chunk that matter here.
struct SmplInfo
{
    std::vector<LoopPoints> loops;
    float pitchSemitones = std::numeric_limits<float>::quiet_NaN();   // unity note + fraction, NaN if absent
};

struct Sample
{
    static constexpr int maxLoops = 64;

    double sampleRate = 44100.0;         // the rate the frames are stored at (the base rate after resampling)
    double sourceSampleRate = 0.0;       // the rate of the file (differs when the sample was resampled on loading)
    int numChannels = 0;
    int64_t numFrames = 0;
    int64_t stride = 0;                  // frames per channel, includes guard frames
    bool storesFloat = false;
    juce::HeapBlock<int16_t, true> pcm16;   // planar, used when !storesFloat (throws std::bad_alloc)
    juce::HeapBlock<float, true> pcm32;     // planar, used when storesFloat

    std::vector<LoopPoints> loops;       // clamped so that frame end+1 is always readable
    std::vector<int> loopOrderByEnd;     // indices into loops sorted by end
    std::vector<int64_t> crossfadeFrames; // per loop: length of the splice before loop.end
    // Per loop: the splice runs AFTER the jump (from loop.start, blending the
    // continuation past loop.end into the loop) instead of before the end. Used
    // for long splices: the head before the start would reach into the attack.
    std::vector<uint8_t> crossfadeAfterJump;
    int64_t maxLoopEnd = 0;
    // Recorded pitch from the WAV "smpl" chunk (MIDI unity note + fraction) in
    // MIDI semitones on the equal-tempered a1 = 440 Hz scale; NaN when absent.
    float smplPitch = std::numeric_limits<float>::quiet_NaN();
    // 0.9.70: the pitch measured from the sound (MIDI semitones; NaN when not measured or nothing agreed), the
    // smpl chunk's own value as read from the file, and where smplPitch comes from: 0 the smpl chunk, 1 the sound
    // (the smpl differed from it by more than the limit), 2 the sound (no smpl chunk), 3 nothing (no smpl chunk,
    // not measured or not measurable: the file number stands). 1..3 paint the key's note name red in the voicing.
    float measuredPitch = std::numeric_limits<float>::quiet_NaN();
    float smplPitchInFile = std::numeric_limits<float>::quiet_NaN();
    uint8_t pitchSource = 0;
    // 0.9.134: a velocity layer or a release whose smpl chunk names another pitch than the pipe's reference file
    // (the plain attack): the cents that bring THIS sample to the reference's pitch, added to the voice's tuning
    // (Hauptwerk tunes every sample by its own smpl; one correction per pipe left Schorndorf's Siebenquart with
    // releases up to 66 cents above their fine-tuned attacks). 0 for the reference itself and where the smpl agree.
    float layerCents = 0.0f;
    // A pitch-shifted copy: the "formants follow" share it was built with, in
    // per cent (-1 = not a pitch-shifted copy). Lets a build and the cache tell
    // a copy made for another setting of its stop.
    int formantPct = -1;
    // A release copy: the gain that puts its start at the level relation the
    // source's release has to the source's sustain (measured when built; applied
    // at playback when "release level matched" is on).
    float releaseLevelGain = 1.0f;
    // A sample stored at half the route's rate whose first second carries
    // treble above a quarter of its own rate (0.8.149): played through the sinc
    // kernel for its first 1.3 s; a dull one (nothing above 6 kHz at -40 dB)
    // has nothing to mirror and keeps the cheap linear kernel.
    bool sincHead = false;
    // 0.9.164: an attack sample WITHOUT loops that holds its level (a pipe's tone that simply ends, not a
    // struck sound that decays) - measured when the file is decoded. The copy of a filled pipe made from it
    // is laid out like a looped sample's (the timing of the attack alone), never stretched as a whole.
    bool heldTone = false;
    // 0.9.164: a release whose sound is gone within a fraction of a second (a dry set): the milliseconds in
    // which it falls 20 dB from its start (0 = longer than 160 ms or not measured). The sustain-release
    // crossfade of such a release is no longer than half of that ("Short releases: crossfade ...").
    float releaseDecayMs = 0.0f;
    int64_t noiseReleaseStart = 0;      // 0.9.146: a noise's release that is the tail of a looped file starts here (frames of this sample)
    juce::String fileName;               // the file the sample was read from (its name only; copies carry their source's)

    Sample(int channels, int64_t frames, double sr, bool asFloat);
    ~Sample();
    void finaliseLoops(std::vector<LoopPoints> lp);
    // 0.9.161 (the user: "samply musí být jen v RAM"): the frames as they stand now (raw or packed) are locked in
    // the RAM - Windows can no longer take them out of the program's working set (MemoryInfo::lockInRam). Called
    // when a sample is finished (loaded, packed, packed anew); a second call for the same frames does nothing.
    void holdInRam() noexcept;
    size_t heldInRamBytes = 0;
    bool heldPacked = false;

    const int16_t* channel16(int c) const noexcept { return pcm16.get() + (size_t)c * (size_t)stride; }
    const float* channel32(int c) const noexcept { return pcm32.get() + (size_t)c * (size_t)stride; }
    int16_t* writable16(int c) noexcept { return pcm16.get() + (size_t)c * (size_t)stride; }
    float* writable32(int c) noexcept { return pcm32.get() + (size_t)c * (size_t)stride; }

    // Lossless packing of 16-bit samples in RAM (0.8.145, optional, off by
    // default): FLAC-like fixed predictors (order 0, 1 or 2) per block of
    // kPackBlock frames, the residuals stored with the bit width the block
    // needs. Loops, pitch and everything else stay as they are; the player
    // unpacks the window it reads before every span (SamplerEngine.cpp,
    // renderVoiceSpans) - several times the per-voice cost, hence the option.
    static constexpr int kPackBlock = 256;
    struct PackedChannel
    {
        std::vector<uint8_t> data;
        std::vector<uint32_t> blockOffsets;   // byte offset of every block in data (+ one past the end)
    };
    std::vector<PackedChannel> packed;
    bool compressed = false;                  // pcm16 freed, the frames live in packed[]
    // Packs pcm16 and frees it; returns the packed bytes of all channels. Checks
    // every frame against the original first - a mismatch keeps the raw data
    // (returns 0). Float samples and tiny ones are left alone (returns 0).
    size_t compress16();
    // Frames [from, to) of a channel as plain 16-bit; zeros outside 0..numFrames
    // (the guard frames the kernels may read past the end). Works on packed and
    // raw samples alike. Real-time safe: no allocation.
    void decode16(int c, int64_t from, int64_t to, int16_t* out) const noexcept;
    // A whole channel as plain 16-bit (stride frames, the guard zeroed): the pcm16
    // pointer of a raw sample, else decoded into the scratch given. For the readers
    // outside the render path (copy builds, cache files, analyses, the self-test).
    const int16_t* read16(int c, std::vector<int16_t>& scratch) const;
    // Float samples (0.8.183): packed as the integers the file held - the 24-bit
    // (or 16-bit) values a float holds exactly, found by trying the two scales and
    // checked frame by frame. Real floats (a 32-bit float WAV, a resampled sample,
    // a filled pipe's copy) are rounded to 24 bits first (packRounded); only a
    // sample beyond +-2 full scale stays raw (returns 0). packScale turns the
    // stored integers back into the floats: f = int x packScale.
    float packScale = 0.0f;
    bool packRounded = false;
    size_t compress32();
    void decode32(int c, int64_t from, int64_t to, float* out) const noexcept;
    const float* read32(int c, std::vector<float>& scratch) const;
    // Bytes the frames take in RAM now (packed or raw, every channel).
    size_t frameBytes() const noexcept;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Sample)
};

// A stop name for display: a bare footage number at the end of the folder name
// gets its foot mark ("Fletna 8" -> "Fletna 8'"); names with the mark are unchanged.
juce::String footageDisplayName(const juce::String& name);
// "I", "II", "III", "IV" ... (the number of ranks in a stop folder's caption).
juce::String romanNumeral(int n);

struct Stop
{
    juce::String name;      // from the folder: the stop's identity in every saved state
    juce::String alias;     // shown instead of the name when set (voicing "Alias")
    bool showRankCount = true;   // a stop folder's button shows its rank count "[II]" (voicing, 0.8.146)
    bool showFootage = true;     // 0.9.153: the button shows a footage (voicing row "Footage"); off = the name alone, on its transmissions too
    // The stop's TRANSPOSITION (0.8.158; "Files vs keys" in 0.8.155-0.8.157): the
    // sample files' numbers minus the keys they land on, semitones. The files
    // placed by their numbers are "the original" - they sound at the footage the
    // smpl pitches say; -12 puts the file 024 on key 36, an octave down (a 16' of
    // files that sound 8' on their own numbers - Doesburg), +12 an octave up.
    // From a Hauptwerk definition (its pipe notes against the file names), else
    // found by the loader from the smpl pitches against the footage in the
    // folder's name, else the voicing's Transposition box / the Stop List column
    // "Transp.". Transmissions and extensions add their own shift on top.
    int sampleOffset = 0;
    bool sampleOffsetDetected = false;   // set by the loader when it found the offset itself (the Stop List row takes it)
    bool sampleOffsetSet = false;        // the offset is known (a definition, the user, or found already): the loader leaves it
    int keyShift() const { return sampleOffset; }   // file number - the key the file lands on
    // The alias, else the name with its foot mark; when neither carries a
    // footage, the footage measured from the smpl pitch of the lowest pipe is appended.
    juce::String displayName() const;
    // Stop folders (Stop List): a stop indented under another one sounds with
    // it - the master's button switches its children too; the children have no
    // grid cell of their own and appear under the master's opened voicing.
    juce::String groupMaster;   // name of the master stop of the same division (empty = none)
    // The master as a pointer (set under the control lock): a child also sounds
    // through every transmission of its master, so a stop folder is transmitted
    // as a whole. A master may be an empty "container" stop without samples.
    Stop* groupMasterPtr = nullptr;
    int groupChildOrdinal = 0;  // a stop folder's child: its number among the children (1, 2 ...), for the tremulant phase drift; 0 otherwise
    // 0.9.161 (the user: "zapínání/vypínání subfolderů bylo na uživateli, a stop folder by tím nehýbal"): a row
    // of a stop folder has a switch of its OWN - it sounds while the folder's button is on AND this is on. The
    // folder never touches it; registrations, combinations (unless they hold the voicing), Tutti, the general
    // cancel and the crescendo switch the folder alone. It lives with the voicing ("folderRowOff" when off).
    // 'enabled' of such a row means nothing any more. Not a recording with a tremulant (it goes with its stop),
    // not a noise's button indented under a stop (its button starts its noise).
    bool folderRowOn = true;
    bool folderChild() const noexcept { return groupMasterPtr != nullptr && tremmedManual < 0 && noiseButton == 0; }
    // 0.9.177 PIPE DISTRIBUTION (a route with several places to play from: a speaker for a mono sample, a pair for
    // a stereo one). distOffset = the stop's order in its division's grid ("By key and stop": the speaker offset
    // of the stop; set by the Voicer at every layout). distPlace1 / distPlaceMs = the place "By speaker load" gave
    // a pipe last (place + 1, 0 = none) and when a voice of the pipe last started - the pipe keeps it while it
    // sounds, for its release and a few seconds after (control thread).
    int distOffset = 0;
    uint8_t distPlace1[128]{};
    double distPlaceMs[128]{};
    bool container = false;     // a stop folder's master without samples of its own (only its children sound)
    // 0.9.150 RECORDED TREMULANTS: a row of the SECOND level of the Stop List - the same pipes recorded with a
    // tremulant running. It sounds INSTEAD of the stop it stands under (tremmedOfPtr, the nearest row above that is
    // no such recording) while the tremulant of division 'tremmedManual' shakes the division where the key is played
    // and that tremulant plays its recording (SamplerEngine::setManualTremulantRecorded); the tremulant model is
    // silent for its sustain. It has no button, no routes and no transmissions of its own: it sounds through its
    // parent's (the engine's route helpers answer with the parent's), key by key - a key it has no sample for plays
    // the parent's pipe with the model (a recording is never filled from a neighbour: that would change its speed).
    // Set by the owner under the control lock (MainComponent::applyStopGroups).
    Stop* tremmedOfPtr = nullptr;
    int tremmedManual = -1;                  // -1 = an ordinary stop
    float tremmedHz = 0.0f;                  // the speed of the tremulant it was recorded with (0 = not known); SamplerEngine::setRecordingSpeed
    std::vector<Stop*> tremmedAlternates;    // the parent's side: its recordings
    // 0.9.127: the button of a NOISE of its own on the grid (blower, zimbelstern, rossignol, calcant ...): a stop
    // without pipes whose switch starts and ends that noise (set by MainComponent::syncNoiseButtonStops after every
    // load). 1 = an effect; 2 = one that runs from the load on (the blower): the general cancel leaves it alone.
    // 0.9.129: what its voicing row shows (set by the owner from the noises' model): its perspectives with their
    // switches (the same values as in the Noises window), whether it loops while on and has a release file.
    std::vector<std::pair<juce::String, bool>> noisePerspectives;
    bool noiseHeld = false, noiseRelease = false;
    juce::String noiseKey;   // 0.9.132: the key of the noise this stop is the button of (from its table row's flag); the noise is found by it, never by the stop's name
    int noiseButton = 0;
    juce::File folder;
    juce::File tree;   // the folder tree this stop was loaded from
    // The storage the samples were decoded with (SamplerEngine::storageSignature
    // at the time: float/16-bit, rate, halved releases, packing; 0.8.149). A reload
    // adopts loaded samples only with the same signature - a reload with other
    // choices in the Load box kept the packed, halved samples of the load before
    // (#62: "16-bit, 32 kHz" runs measured the packed organ).
    juce::String storageSignature;

    // Attack/sustain samples per MIDI note (round robin between variants).
    std::array<std::vector<std::unique_ptr<Sample>>, 128> samplesByNote;
    std::array<uint8_t, 128> nextSampleIndex{};

    bool hasNote(int note) const noexcept
    {
        return note >= 0 && note < 128 && !samplesByNote[(size_t)note].empty();
    }
    // Includes the notes of all perspective ranks belonging to this stop.
    bool hasNoteInAnyRank(int note) const noexcept
    {
        if (hasNote(note)) return true;
        for (const auto& rank : ranks) if (rank->hasNote(note)) return true;
        return false;
    }
    std::vector<int> notesWithSamples() const
    {
        std::vector<int> result;
        for (int note = 0; note < 128; ++note) if (hasNote(note)) result.push_back(note);
        return result;
    }
    const Sample* getNextSample(int note) noexcept
    {
        return pickRoundRobin(samplesByNote, nextSampleIndex, note);
    }

    // Velocity layers: a file named "060_070.wav" (or "060-C4_070.wav") plays for
    // key velocities up to 70; above that the plain "060.wav" plays (or the next
    // layer up). Several layers may exist (_025, _070, _100 ...). A key that has
    // layers but no plain file plays its highest layer above it. The voicing can
    // switch a layer off (velocityLayerDisabled, kept on the logical stop): its
    // velocities then use the next layer up - or the plain samples.
    struct VelocityLayer
    {
        VelocityLayer() = default;
        VelocityLayer(const VelocityLayer&) = delete;
        VelocityLayer& operator=(const VelocityLayer&) = delete;
        VelocityLayer(VelocityLayer&&) noexcept = default;
        VelocityLayer& operator=(VelocityLayer&&) noexcept = default;

        int maxVelocity = 127;
        std::array<float, 128> layerCents{};   // 0.9.134: per note, what brings this layer's sample to the pitch of the pipe's plain attack (Sample::layerCents)
        std::array<std::vector<std::unique_ptr<Sample>>, 128> samplesByNote;
        std::array<uint8_t, 128> nextSampleIndex{};
        // Anti-alias copies of this layer's samples for filled pipes (like the
        // plain samples' aliasFree below): every layer gets its own, so a filled
        // pipe plays the right layer at every velocity.
        std::map<int, std::vector<std::unique_ptr<Sample>>> aliasFree;
        std::map<int, int> aliasFreeOffset;
        const Sample* nextAliasFree(int pipe) noexcept
        {
            const auto it = aliasFree.find(pipe);
            if (it == aliasFree.end() || it->second.empty()) return nullptr;
            int next = nextSampleIndex[(size_t)juce::jlimit(0, 127, pipe)];
            if (next < 0 || next >= (int)it->second.size()) next = 0;
            nextSampleIndex[(size_t)juce::jlimit(0, 127, pipe)] = (uint8_t)((next + 1) % (int)it->second.size());
            return it->second[(size_t)next].get();
        }
    };
    std::vector<VelocityLayer> velocityLayers;   // ascending by maxVelocity
    // Layers switched off in the voicing, by maxVelocity (logical stop; ranks
    // follow it). Bit 'plainLayerBit' (0, no file layer can have it) stands for the
    // plain samples, the top layer "_128": switched off, the velocities above the
    // highest file layer play the highest enabled layer instead.
    static constexpr size_t plainLayerBit = 0;
    std::bitset<128> velocityLayerDisabled;
    bool plainLayerDisabled() const noexcept { return velocityLayerDisabled.test(plainLayerBit); }
    // The layer that plays 'note' at 'velocity': the lowest enabled layer covering
    // the velocity; above every layer the plain samples (nullptr) - unless they are
    // switched off, then the highest enabled layer that has the note. Nothing
    // enabled at all: the plain samples, so a key never falls silent (0.8.192: the
    // 0.8.187 rule "unticked _128 never plays" left gaps - the user's own words -
    // and is gone again; this is the rule of the first commit).
    VelocityLayer* velocityLayerFor(int note, int velocity, const std::bitset<128>& disabled) noexcept
    {
        if (note < 0 || note >= 128) return nullptr;
        for (auto& layer : velocityLayers)
        {
            if (velocity > layer.maxVelocity || disabled.test((size_t)juce::jlimit(0, 127, layer.maxVelocity))) continue;
            if (!layer.samplesByNote[(size_t)note].empty()) return &layer;
        }
        if (!disabled.test(plainLayerBit)) return nullptr;   // the plain samples
        for (auto it = velocityLayers.rbegin(); it != velocityLayers.rend(); ++it)
            if (!disabled.test((size_t)juce::jlimit(0, 127, it->maxVelocity)) && !it->samplesByNote[(size_t)note].empty()) return &*it;
        return nullptr;
    }
    VelocityLayer& getOrCreateVelocityLayer(int maxVelocity)
    {
        for (auto& layer : velocityLayers)
            if (layer.maxVelocity == maxVelocity) return layer;
        velocityLayers.push_back(VelocityLayer{});
        velocityLayers.back().maxVelocity = maxVelocity;
        return velocityLayers.back();
    }
    void sortVelocityLayers()
    {
        std::sort(velocityLayers.begin(), velocityLayers.end(),
            [](const VelocityLayer& a, const VelocityLayer& b) { return a.maxVelocity < b.maxVelocity; });
    }
    // The maxVelocity of every layer this stop and its ranks have, ascending.
    std::vector<int> velocityLayerValues() const
    {
        std::vector<int> values;
        auto collect = [&values](const Stop* rank)
        {
            for (const auto& layer : rank->velocityLayers)
                if (std::find(values.begin(), values.end(), layer.maxVelocity) == values.end()) values.push_back(layer.maxVelocity);
        };
        collect(this);
        for (const auto& rank : ranks) collect(rank.get());
        std::sort(values.begin(), values.end());
        return values;
    }

    // Release layers: folder relNNNNN holds releases for keys held up to NNNNN ms.
    // Release files carry velocity layers like the attacks ("060_070.wav" in the
    // rel folder: the release of the _070 attack); maxVelocity -1 = the plain release.
    struct ReleaseLayer
    {
        ReleaseLayer() = default;
        ReleaseLayer(const ReleaseLayer&) = delete;
        ReleaseLayer& operator=(const ReleaseLayer&) = delete;
        ReleaseLayer(ReleaseLayer&&) noexcept = default;
        ReleaseLayer& operator=(ReleaseLayer&&) noexcept = default;

        int maxHoldMs = 99999;
        int maxVelocity = -1;
        std::array<float, 128> layerCents{};   // 0.9.134: per note, what brings this release to the pitch of the pipe's plain attack
        // 0.9.142: the release against each ATTACK of the pipe, measured from the sound (computeTuning440) - the
        // cents that lay the release's partials over the attack's. Row 0 = the plain attack, row 1 + i = velocity
        // layer i. Two readings: by the rank that is loudest in the release, and by the rank loudest in the attack
        // (a compound stop whose ranks differ has no single right shift). NaN = the smpl chunks stand (they agree
        // with the sound, the two samples carry the same chunk, or nothing could be measured).
        std::vector<std::array<float, 128>> soundCentsByRelease, soundCentsByAttack;
        bool soundMeasured = false;            // measured once per layer (the samples do not change)
        std::array<std::vector<std::unique_ptr<Sample>>, 128> samplesByNote;
        std::array<uint8_t, 128> nextSampleIndex{};
        // Pitch-shifted copies for filled pipes (transposition method "pitch shift,
        // length kept"), keyed by the filled pipe like the attacks' aliasFree.
        std::map<int, std::vector<std::unique_ptr<Sample>>> aliasFree;
        std::map<int, int> aliasFreeOffset;
        const Sample* nextAliasFree(int pipe) noexcept
        {
            const auto it = aliasFree.find(pipe);
            if (it == aliasFree.end() || it->second.empty()) return nullptr;
            int next = nextSampleIndex[(size_t)juce::jlimit(0, 127, pipe)];
            if (next < 0 || next >= (int)it->second.size()) next = 0;
            nextSampleIndex[(size_t)juce::jlimit(0, 127, pipe)] = (uint8_t)((next + 1) % (int)it->second.size());
            return it->second[(size_t)next].get();
        }
    };
    std::vector<ReleaseLayer> releaseLayers;   // ascending by maxHoldMs, then maxVelocity (plain last)

    ReleaseLayer& getOrCreateReleaseLayer(int maxHoldMs, int maxVelocity = -1)
    {
        for (auto& layer : releaseLayers)
            if (layer.maxHoldMs == maxHoldMs && layer.maxVelocity == maxVelocity) return layer;
        releaseLayers.push_back(ReleaseLayer{});
        releaseLayers.back().maxHoldMs = maxHoldMs;
        releaseLayers.back().maxVelocity = maxVelocity;
        return releaseLayers.back();
    }
    void sortReleaseLayers()
    {
        // The plain release (-1) sorts after every velocity layer of the same hold time.
        auto velocityRank = [](const ReleaseLayer& l) { return l.maxVelocity < 0 ? 128 : l.maxVelocity; };
        std::sort(releaseLayers.begin(), releaseLayers.end(),
            [&](const ReleaseLayer& a, const ReleaseLayer& b)
            { return a.maxHoldMs != b.maxHoldMs ? a.maxHoldMs < b.maxHoldMs : velocityRank(a) < velocityRank(b); });
    }
    bool hasReleaseSamples() const noexcept { return !releaseLayers.empty(); }
    // The release for a pipe held 'holdMs' and struck with 'velocity': the first
    // hold time that covers holdMs (else the longest), and within it the release of
    // the attack's own velocity layer - the lowest enabled layer covering the
    // velocity, else the plain release; when that velocity has no release of its
    // own, the nearest one that exists (the one just above, else the one below).
    // copyPipe >= 0: the pitch-shifted release copy of that filled pipe is preferred
    // (usedCopy tells whether one was found) - the transposition method "pitch shift".
    const Sample* getNextReleaseSample(int note, double holdMs, int velocity = 127,
        const std::bitset<128>* disabledVelocityLayers = nullptr, int copyPipe = -1, bool* usedCopy = nullptr, float* layerCentsOut = nullptr,
        const ReleaseLayer** layerOut = nullptr) noexcept
    {
        if (usedCopy != nullptr) *usedCopy = false;
        if (layerOut != nullptr) *layerOut = nullptr;
        if (releaseLayers.empty() || note < 0 || note >= 128) return nullptr;
        auto velocityRank = [](const ReleaseLayer& l) { return l.maxVelocity < 0 ? 128 : l.maxVelocity; };
        auto layerEnabled = [&](const ReleaseLayer& l)
        {
            if (disabledVelocityLayers == nullptr) return true;
            if (l.maxVelocity < 0) return !disabledVelocityLayers->test(plainLayerBit);   // the plain release follows the plain layer's switch
            return !disabledVelocityLayers->test((size_t)juce::jlimit(0, 127, l.maxVelocity));
        };
        auto pickWithin = [&](int holdMsOfGroup) -> const Sample*
        {
            ReleaseLayer* above = nullptr; ReleaseLayer* below = nullptr;   // nearest layers with this note
            for (auto& layer : releaseLayers)
            {
                if (layer.maxHoldMs != holdMsOfGroup || layer.samplesByNote[(size_t)note].empty() || !layerEnabled(layer)) continue;
                if (velocityRank(layer) >= velocity) { if (above == nullptr || velocityRank(layer) < velocityRank(*above)) above = &layer; }
                else if (below == nullptr || velocityRank(layer) > velocityRank(*below)) below = &layer;
            }
            ReleaseLayer* chosen = above != nullptr ? above : below;
            if (chosen == nullptr)   // everything switched off: the plain release rather than silence
                for (auto& layer : releaseLayers)
                    if (layer.maxHoldMs == holdMsOfGroup && layer.maxVelocity < 0 && !layer.samplesByNote[(size_t)note].empty()) chosen = &layer;
            if (chosen == nullptr) return nullptr;
            if (layerCentsOut != nullptr) *layerCentsOut = chosen->layerCents[(size_t)note];
            if (layerOut != nullptr) *layerOut = chosen;
            if (copyPipe >= 0)
                if (const Sample* copy = chosen->nextAliasFree(copyPipe))
                {
                    if (usedCopy != nullptr) *usedCopy = true;
                    return copy;
                }
            return pickRoundRobin(chosen->samplesByNote, chosen->nextSampleIndex, note);
        };
        for (auto& layer : releaseLayers)
            if (holdMs <= (double)layer.maxHoldMs)
                if (const Sample* s = pickWithin(layer.maxHoldMs)) return s;
        return pickWithin(releaseLayers.back().maxHoldMs);
    }

    // --- Voicing (GUI writes, audio reads atomics) ---
    float db = 0.0f;
    std::atomic<float> linearGain{ 1.0f };
    bool enabled = true;
    float gainDb = 0.0f;          // attack boost, -6..6 dB
    float attackMs = 75.0f;       // the attack gain holds this long (the voicing's "Attack Time" = this + attackFadeoutMs, half each; 0..500 ms, default 150)
    float attackFadeoutMs = 75.0f; // ... and then fades back to the normal level over this long
    float attackDelayMs = 0.0f;    // 0.9.77: the stop's own delay before its pipes speak (voicing "Attack delay", 0..500 ms), added to the global "Attack min. delay"
    float randomPitchErrorCents = 4.0f;
    // Pitch shift of this stop's filled pipes: how far the spectral envelope
    // follows the shift (0..1) for shifts downwards; upwards 0.3 more. Per stop
    // (every stop wants its own); a transmission has its own for the pipes
    // only it asks for.
    float formantFollow = 0.3f;
    std::array<float, 128> randomPitchByNote{};
    std::array<float, 128> perNoteDb{};
    std::array<std::atomic<float>, 128> perNoteGain;
    // Per-key tone ("Treble per key"): a high shelf of this many dB (-9..9) above
    // the tone start frequency (SamplerEngine::setToneStartHz, or the pipe's own
    // fundamental when that is higher). Indexed by the pipe like perNoteDb.
    std::array<float, 128> perNoteToneDb{};
    std::array<std::atomic<float>, 128> perNoteTone;

    bool isOneShot = false;                // plays each sample once through, whenever the key is released (chimes, harp)
    std::atomic<bool> reloading{ false };  // its samples are being decoded anew (a transposition change): no voice starts on it meanwhile (0.8.160)
    int oneShotManual = -1;                // the voicing's own One-shot switch: -1 = by the One-shot Patterns, 0 off, 1 on (saved)
    float releaseCrossfade = 1.0f;         // the voicing's multiplier of the global sustain-release crossfade, fade-out and fade-in alike (0.9.62; saved when != 1)
    int primaryManual = 0;                 // home division: P., I., II., III., IV., V.
    // Transmissions: additional stop buttons (in any division, the home division
    // included) that play this stop's pipes, optionally transposed. A shift of
    // -12 turns an 8' stop into a 16' extension: the key sounds the pipe an
    // octave below. Shifts follow the harmonic series (pure intervals), so a
    // quint shifted by +5 gives an exact 2'. Keys whose pipe lies beyond the
    // rank's compass use its outermost pipe, resampled.
    struct Transmission
    {
        static constexpr int maxShift = 24;
        int manual = 0;                    // receiving division
        int shift = 0;                     // semitones the pipes are shifted (-24..24)
        float db = 0.0f;                   // volume relative to the parent stop (-10..10 dB)
        bool enabled = false;              // the borrowed stop button is on
        std::array<float, 128> keyDb{};    // per-key voicing of this transmission (dB, indexed by the key played)
        std::array<float, 128> keyTone{};  // per-key tone (high shelf dB, -9..9) of this transmission, by key played
        // 0.9.136: "Attack per key" of this transmission (ms, -300..300, by key played) - ADDED to the parent
        // stop's value of the PIPE the key sounds (key + shift), as its volume is relative to the parent's.
        std::array<float, 128> attackKeyMs{};
        bool attackKeysExpanded = false;   // the row unfolded in its voicing (not saved)
        juce::String alias;                // shown instead of the automatic caption when set
        bool showFootage = true;           // 0.9.185: its button shows a footage (its voicing's "Footage"); off = the name alone
        bool voicingExpanded = false;      // its voicing row is open (not saved)
        bool volumeKeysExpanded = false, toneKeysExpanded = false;   // its per-key rows unfolded
        std::bitset<128> keyDisabled;      // keys switched off in this transmission's voicing (by key played; independent of the stop's pipes)
        std::bitset<128> attackChiffOff;   // 0.9.214: keys whose CUT attack plays without its cut beginning (the box above "Attack per key" unticked)
        juce::String groupMaster;          // a stop folder of the receiving division this transmission is indented under
        // 0.9.161: indented under a stop folder it has a switch of its own, like the folder's stops - it sounds
        // while the folder is on AND this is on; 'enabled' is then what the engine works out of the two
        // (SamplerEngine::syncFolderTransmissions), nobody else sets it.
        bool folderRowOn = true;
        bool folderChild() const noexcept { return groupMaster.isNotEmpty(); }
        float formantFollow = 0.3f;        // formants follow the pitch shift (0..1, downwards; upwards 0.3 more) of the pipes only this transmission asks for
        // 0.9.7: the transmission's permanent identity - a number from the source stop's counter, never
        // reused, unchanged by moves between divisions, removals of other transmissions or reordering.
        // Grid cells, the stop pool, combinations, crescendo steps, registrations and MIDI bindings name
        // a transmission by it (before: by its ordinal among the stop's transmissions into one division,
        // which shifted with every such change and lost the user's layout). 0 = not assigned yet.
        int id = 0;
    };
    std::vector<Transmission> transmissions;
    int nextTransmissionId = 0;   // the last id given out (saved with the voicing entry)
    int transmissionIndexOfId(int id) const noexcept
    {
        if (id <= 0) return -1;
        for (int i = 0; i < (int)transmissions.size(); ++i)
            if (transmissions[(size_t)i].id == id) return i;
        return -1;
    }
    // Every transmission without an id gets the next one (the counter never goes below any id present).
    void assignTransmissionIds() noexcept
    {
        for (const auto& t : transmissions) nextTransmissionId = std::max(nextTransmissionId, t.id);
        for (auto& t : transmissions) if (t.id <= 0) t.id = ++nextTransmissionId;
    }
    int transmissionCount(int manual) const noexcept
    {
        int count = 0;
        for (const auto& t : transmissions) if (t.manual == manual) ++count;
        return count;
    }
    // Index in 'transmissions' of the ordinal-th transmission into 'manual' (-1 if none).
    int transmissionIndex(int manual, int ordinal) const noexcept
    {
        for (int i = 0; i < (int)transmissions.size(); ++i)
            if (transmissions[(size_t)i].manual == manual && ordinal-- == 0) return i;
        return -1;
    }
    // Position of transmission 'index' among those into the same division.
    int transmissionOrdinal(int index) const noexcept
    {
        if (index < 0 || index >= (int)transmissions.size()) return -1;
        int ordinal = 0;
        for (int i = 0; i < index; ++i)
            if (transmissions[(size_t)i].manual == transmissions[(size_t)index].manual) ++ordinal;
        return ordinal;
    }
    bool hasTransmissionInto(int manual) const noexcept { return transmissionCount(manual) > 0; }
    bool anyTransmissionEnabled() const noexcept
    {
        for (const auto& t : transmissions) if (t.enabled) return true;
        return false;
    }
    // Pipes the rank does not have (beyond its compass, gaps inside it) are
    // filled from neighbouring pipes, transposed: pipe n plays the sample of
    // n + fillOffset[n]. See SamplerEngine::computeFilledPipes.
    std::bitset<128> filled;
    std::array<int8_t, 128> fillOffset{};
    // Pipes whose recorded pitch lies beyond the retune limit (0.8.165): a faulty
    // sample (Adlington's 035 and 037 of UW_Flute4 are a third low) - never
    // played, filled from the neighbours like a missing pipe. rawTuningCents keeps
    // the unclamped deviation of every measured note, so a new limit can be
    // applied without the analysis.
    std::bitset<128> faultyPipes;
    std::array<float, 128> rawTuningCents{};
    // 0.9.214: the part of rawTuningCents that is the ORGAN's own distance from 440 Hz, for an organ that stands
    // further off than the analysis used to allow (see "Diapason of the organ: searched within" - Palma at 403 Hz).
    // The retune limit then judges a pipe by its distance from the organ's pitch, not from 440 Hz. 0 for every
    // organ the older analysis handled: nothing changes there.
    float diapasonBaseCents = 0.0f;
    // 0.9.216: KEYS THE ORGAN DOES NOT HAVE. A short octave has no C#, D#, F#, G# in the bass; a sample set
    // gives those keys the file of a neighbouring key (the same recording, the same pitch). repeatsKey[key] is
    // the key whose pipe it is (-1: a pipe of its own). Such a key takes no part in the organ's or the rank's
    // pitch. 0.9.218 (the user: no exceptions): it is retuned like any pipe off its key - by the two "pipes off
    // by more than" settings -, and the program raises "Replace pipes off by more than" itself to what the
    // farthest such key needs, so that none of them is replaced.
    std::array<int8_t, 128> repeatsKey = [] { std::array<int8_t, 128> a; a.fill(-1); return a; }();
    // 0.9.218: how far the middle of this rank's own pipes stands from the pitch of the organ (cents). A pipe
    // off its rank is pulled to its key at the ORGAN's pitch: mistuneCents = -(rankDeviationCents + this).
    float diapasonOffsetCents = 0.0f;
    // 0.9.10: how far every measured pipe lies from its OWN rank's tuning (the rank's diapason and
    // temperament, a celeste's trend removed), cents; and the correction played without "Equal at
    // 440 Hz" for a pipe off its rank by more than the threshold (St. Carlo's bass C#/D#/F#/G# are
    // the neighbouring naturals' files, a whole semitone off: pulled to their keys, the rest of the
    // rank stays as recorded). Within the threshold 0 - the temperament modes handle the rest.
    std::array<float, 128> rankDeviationCents{};
    std::array<float, 128> mistuneCents{};
    // 0.9.210 "Pipe detune": the pipe's own scatter - its deviation less the mean of its pitch class in the rank
    // (that mean is the rank's temperament and stays) -, and what the setting adds for it without the 440 mode:
    // (share - 1) x the scatter of the pipe's reference perspective (every perspective of a pipe moves alike;
    // nothing for a pipe that is pulled to its key or replaced).
    std::array<float, 128> scatterCents{};
    std::array<float, 128> detunePullCents{};
    // Pipes switched off in the voicing (checkbox under the key): never played,
    // never filled, an extension's anti-alias copies freed (a cornet must not
    // grow an extension). Kept on the logical stop; ranks follow it.
    std::bitset<128> pipeDisabled;
    bool isPipeDisabled(int pipe) const noexcept { return pipe >= 0 && pipe < 128 && pipeDisabled.test((size_t)pipe); }
    bool isFilled(int note) const noexcept { return note >= 0 && note < 128 && filled.test((size_t)note); }
    bool isFilledInAnyRank(int note) const noexcept
    {
        if (isFilled(note)) return true;
        for (const auto& rank : ranks) if (rank->isFilled(note)) return true;
        return false;
    }
    // The pipe whose samples play for 'note': the note itself, its fill source, or -1.
    int sourceNoteFor(int note) const noexcept
    {
        // A faulty pipe (0.8.166) has a sample of its own but plays its neighbour's.
        if (hasNote(note) && !(note >= 0 && note < 128 && faultyPipes.test((size_t)note))) return note;
        if (isFilled(note)) return note + fillOffset[(size_t)note];
        return -1;
    }
    // Does any attack sample of this note carry a loop (smpl chunk)?
    bool noteHasLoop(int note) const noexcept
    {
        if (note < 0 || note >= 128) return false;
        for (const auto& sample : samplesByNote[(size_t)note])
            if (sample != nullptr && !sample->loops.empty()) return true;
        return false;
    }
    bool noteHasLoopInAnyRank(int note) const noexcept
    {
        if (noteHasLoop(note)) return true;
        for (const auto& rank : ranks) if (rank->noteHasLoop(note)) return true;
        return false;
    }
    // 0.9.70: a sample of the note whose pitch does not come from an agreeing smpl chunk (Sample::pitchSource != 0).
    const Sample* noteWithUncertainPitch(int note) const noexcept
    {
        if (note < 0 || note >= 128) return nullptr;
        for (const auto& sample : samplesByNote[(size_t)note])
            if (sample != nullptr && sample->pitchSource != 0) return sample.get();
        return nullptr;
    }
    const Sample* noteWithUncertainPitchInAnyRank(int note) const noexcept
    {
        if (const Sample* s = noteWithUncertainPitch(note)) return s;
        for (const auto& rank : ranks) if (const Sample* s = rank->noteWithUncertainPitch(note)) return s;
        return nullptr;
    }
    // 0.9.142: a release of the note is tuned to its plain attack by the SOUND, because its smpl chunk is off it:
    // what the chunks say and the two measured readings (NaN = that reading agrees with the chunks).
    bool releaseTunedBySound(int note, float& smplCents, float& byRelease, float& byAttack) const noexcept
    {
        if (note < 0 || note >= 128) return false;
        for (const auto& layer : releaseLayers)
        {
            if (layer.soundCentsByRelease.empty() || layer.soundCentsByAttack.empty()) continue;
            const float a = layer.soundCentsByRelease[0][(size_t)note], b = layer.soundCentsByAttack[0][(size_t)note];
            if (!std::isfinite(a) && !std::isfinite(b)) continue;
            smplCents = layer.layerCents[(size_t)note]; byRelease = a; byAttack = b;
            return true;
        }
        return false;
    }
    bool releaseTunedBySoundInAnyRank(int note, float& smplCents, float& byRelease, float& byAttack) const noexcept
    {
        if (releaseTunedBySound(note, smplCents, byRelease, byAttack)) return true;
        for (const auto& rank : ranks) if (rank->releaseTunedBySound(note, smplCents, byRelease, byAttack)) return true;
        return false;
    }
    // Anti-alias copies for filled pipes that play a neighbour's sample faster
    // (transposed up): the source sample low-passed so that nothing above the
    // new Nyquist limit folds back. Built on demand (SamplerEngine::
    // buildAntiAliasCopies), keyed by the filled pipe; obsolete copies are
    // retired (kept until the stop unloads, voices may still read them).
    std::map<int, std::vector<std::unique_ptr<Sample>>> aliasFree;
    std::map<int, int> aliasFreeOffset;   // pipe -> fillOffset the copies were built for
    int copiesMethod = 0;                 // the transposition method the copies were built for (0 resampling, 1 pitch shift)
    // Progress of the copies being built for this (logical) stop: the UI shows a
    // strip on the stop button while copiesBuilding (done of planned pipes).
    std::atomic<bool> copiesQueued{ false };    // a background build is launched (waiting for its turn or running)
    std::atomic<bool> copiesBuilding{ false };  // ... and running now
    std::atomic<int> copiesPlanned{ 0 }, copiesDone{ 0 };
    // The last build did not run to its end (interrupted by a message-thread
    // operation, or it gave up its turn): resumeIncompleteCopyBuilds launches it again.
    std::atomic<bool> copiesIncomplete{ false };
    std::vector<std::unique_ptr<Sample>> retiredSamples;
    const Sample* getNextAliasFreeSample(int note) noexcept
    {
        if (note < 0 || note >= 128) return nullptr;
        const auto it = aliasFree.find(note);
        if (it == aliasFree.end() || it->second.empty()) return nullptr;
        auto& variants = it->second;
        int next = nextSampleIndex[(size_t)note];   // the slot of a filled pipe is otherwise unused
        if (next < 0 || next >= (int)variants.size()) next = 0;
        nextSampleIndex[(size_t)note] = (uint8_t)((next + 1) % (int)variants.size());
        return variants[(size_t)next].get();
    }
    // Notes that can be voiced: real pipes and filled ones (any rank).
    std::vector<int> voicedNotes() const
    {
        std::vector<int> result;
        for (int note = 0; note < 128; ++note)
            if (hasNoteInAnyRank(note) || isFilledInAnyRank(note)) result.push_back(note);
        return result;
    }
    bool voicingExpanded = false;
    // The per-key rows of this stop's voicing ("Volume per key", "Treble per
    // key"): folded by default, remembered per stop in the voicing state.
    bool volumeKeysExpanded = false, toneKeysExpanded = false;
    juce::String perspective{ "default" };
    bool rankEnabled = true;
    float windContribution = 1.0f;         // precomputed from the footage in the name
    // --- Tuning to a1 = 440 Hz equal temperament (per rank, from the smpl pitches) ---
    bool tuneTo440 = false;                        // logical stop: apply the corrections below
    bool tuningInfoAvailable = false;              // this rank had usable smpl pitch data
    // 0.9.30: the celeste test's figures, for the tuning log (the user: "aby se příště nemuselo hádat"):
    // the mean offset from the organ's diapason (cents), the share of pipes with the majority sign, the
    // correlation of |offset| with the key (negative = shrinking towards the treble), and why it was refused.
    float celesteMeanAbsCents = 0.0f, celesteSameSign = 0.0f, celesteCorrelation = 0.0f;
    juce::String celesteNote;
    float measuredDiapasonHz = 0.0f;               // a1 of this rank as recorded (0 = unknown)
    std::array<float, 128> tuning440Cents{};       // per note: cents that bring it to 440 Hz ET
    // Recorded temperament of the rank: mean deviation per pitch class (C..B) from
    // equal temperament in cents, mean removed; valid with >= 8 pitch classes.
    std::array<float, 12> measuredTemperamentCents{};
    bool measuredTemperamentValid = false;
    // Undulating (celeste) rank detected from the smpl pitches: its recorded
    // detune at the a1 key expressed as beats per second (0 = not a celeste).
    float detectedCelesteBeats = 0.0f;
    // Footage of the rank from the smpl pitches: semitones the pipes sound above
    // their FILE NUMBERS - the real footage of the samples on their own numbers
    // (0 = 8', 12 = 4', 19 = 2 2/3' fifth, 28 = 1 3/5' third, ...); what sounds on
    // the keys is this plus sampleOffset (0.8.158).
    bool footageKnown = false;
    int footageSemitones = 0;
    // The footage the lowest pipes really sound at: the smpl pitch of a mixture
    // names the key's fundamental, which its ranks (2 2/3', 2', ...) do not
    // produce, so the sustain is measured for the lowest harmonic that sounds.
    int lowestFootageSemitones = 0;   // offset of that harmonic above the key (the name shows it)
    int soundingHarmonic = 1;         // harmonic number in the lowest segment (1 = the fundamental sounds)
    bool soundingMeasured = false;    // measured once per rank (the samples do not change)
    uint32_t soundingOffsetsKey = 0;  // 0.9.218: ... for the footages it was measured with (others: measured again)
    juce::String footageSounding;     // "8' (2 2/3')", with breaks "C 2' (1 1/3') | c1 4'" (empty without pitch data)
    std::array<float, 16> lowestNoteHarmonicDb{};   // harmonics 1..16 of the lowest pipe, dB below the strongest (self-test)
    float lowestNoteResidualDb = 0.0f;              // spectrum between the harmonics vs. the harmonics, dB (noise, aliasing)
    juce::String footageBreaks;   // ranks with breaks: "C 2' | c1 4' | c3 8'" (empty without breaks)
    // --- Undulation (celeste), only together with the 440 Hz tuning ---
    float undulationBeats = 0.0f;                   // beats per second at the a1 key (sign = direction)
    bool undulationManual = false;                  // set by the user (saved); otherwise the detected value rules
    std::array<float, 128> undulationCents{};       // per note, derived from undulationBeats
    // --- Stop pool: samples released from RAM while the stop is off the grid ---
    bool samplesUnloaded = false;
    // Set by the loader when the division already holds this folder with its
    // samples: nothing is decoded, the commit moves the samples, layers, copies
    // and analysis of the old rank over (a reload keeps everything expensive).
    bool adoptSamples = false;
    float tuningCentsFor(int note, bool tuned) const noexcept
    {
        if (note < 0 || note >= 128) return 0.0f;
        if (!tuned) return mistuneCents[(size_t)note] + detunePullCents[(size_t)note];   // 0.9.10: as recorded, but a pipe far off its rank is pulled to its key; 0.9.210: its scatter by "Pipe detune"
        return tuning440Cents[(size_t)note] + undulationCents[(size_t)note];
    }
    // 0.9.134 / 0.9.137: the tuning of ONE SAMPLE of the pipe. layerCents = what would bring this sample's own
    // recorded pitch (its smpl chunk) to the pipe's plain attack; attackLayerCents = the same figure of the ATTACK
    // THAT SOUNDS (for an attack voice: its own). The user's rule (26 Nov 2026, after two wrong tries of mine): an
    // ATTACK - the plain one or a velocity layer - plays as it is recorded, nothing is done to it on account of
    // another sample; a RELEASE is tuned, silently and always, to the attack that was sounding when the key went
    // up (the difference of their two recorded pitches), and takes whatever that attack got from the pipe's own
    // rule. No threshold and no setting between an attack and its release. With "Equal at 440 Hz" every sample is
    // tuned by its own chunk (that mode's meaning). An offset beyond "Replace pipes off by more than" is no tuning
    // but a chunk nobody filled: not believed (counted as none).
    float tuningCentsForSample(int note, bool tuned, float layerCents, float attackLayerCents, float replaceAbove) const noexcept
    {
        if (note < 0 || note >= 128) return 0.0f;
        const float own = std::abs(layerCents) > replaceAbove ? 0.0f : layerCents;
        if (tuned) return tuningCentsFor(note, true) + own;
        const float attack = std::abs(attackLayerCents) > replaceAbove ? 0.0f : attackLayerCents;
        return tuningCentsFor(note, false) + (own - attack);
    }
    // Additional perspective ranks belonging to this logical stop. The Stop
    // itself is the first rank.
    std::vector<std::unique_ptr<Stop>> ranks;

    // --- Control-thread bookkeeping (engine internal) ---
    std::array<double, 128> pipeStartMs;   // per logical stop: when the pipe started speaking
    std::bitset<128> speaking;             // per rank: attack/sustain currently sounding
    std::bitset<128> releasing;            // scratch of one key-off: pipes being released now
    uint64_t shiftHistory = 1ull << Transmission::maxShift;   // bit (shift + maxShift) of every shift a voice of this stop ever started with
    int tremulantOrdinal = 0;              // position of this stop within its division
    uint32_t folderHash = 0;               // stable per-pipe wind variation seed
    std::array<int16_t, 8> routeByManual{ -1, -1, -1, -1, -1, -1, -1, -1 }; // render route per division (SamplerEngine::maxManuals)

    float getGain() const noexcept { return linearGain.load(std::memory_order_relaxed); }
    void setDb(float value) noexcept
    {
        db = value;
        linearGain.store(juce::Decibels::decibelsToGain(value), std::memory_order_relaxed);
    }
    void setNoteDb(int note, float value) noexcept
    {
        if (note < 0 || note >= 128) return;
        perNoteDb[(size_t)note] = value;
        perNoteGain[(size_t)note].store(juce::Decibels::decibelsToGain(value), std::memory_order_relaxed);
    }
    float getNoteDb(int note) const noexcept
    {
        return note >= 0 && note < 128 ? perNoteDb[(size_t)note] : 0.0f;
    }
    float getNoteGain(int note) const noexcept
    {
        return note >= 0 && note < 128 ? perNoteGain[(size_t)note].load(std::memory_order_relaxed) : 1.0f;
    }
    void resetNoteDb() noexcept
    {
        for (int note = 0; note < 128; ++note) setNoteDb(note, 0.0f);
    }
    void setNoteToneDb(int note, float value) noexcept
    {
        if (note < 0 || note >= 128) return;
        value = juce::jlimit(-9.0f, 9.0f, value);
        perNoteToneDb[(size_t)note] = value;
        perNoteTone[(size_t)note].store(value, std::memory_order_relaxed);
    }
    float getNoteToneDb(int note) const noexcept
    {
        return note >= 0 && note < 128 ? perNoteToneDb[(size_t)note] : 0.0f;
    }
    void resetNoteTone() noexcept
    {
        for (int note = 0; note < 128; ++note) setNoteToneDb(note, 0.0f);
    }
    // 0.9.79 (#228): "Attack per key" - by the key played: > 0 the pipe speaks this much later than the key
    // (on top of the global Attack min. delay, with the repetition rules), < 0 the attack is CUT: the sample
    // starts that far in with a short fade-in (a lazy pipe made prompt). attackRandomize: 30-100 % of the
    // value at random per stroke (and the repetition rules for delays); off = the value exactly.
    std::array<float, 128> attackKeyMs{};
    // 0.9.214 (the user: a box above every "Attack per key" slider, "chiff"): a key whose attack is CUT plays its
    // cut beginning beside the attack (0.9.175) unless its bit is set here - then the attack simply starts that far
    // in. Means nothing for a key that is not cut.
    std::bitset<128> attackChiffOff;
    // As it is saved (the key "attackChiffOff" of a stop, a transmission, a recording): the list of those keys.
    static juce::var keyListOf(const std::bitset<128>& keys)
    {
        juce::Array<juce::var> list;
        for (int key = 0; key < 128; ++key) if (keys.test((size_t)key)) list.add(key);
        return juce::var(list);
    }
    static std::bitset<128> keysOfList(const juce::var& list)
    {
        std::bitset<128> keys;
        if (const auto* array = list.getArray())
            for (const auto& key : *array)
                if ((int)key >= 0 && (int)key < 128) keys.set((size_t)(int)key);
        return keys;
    }
    bool attackRandomize = true;
    bool attackKeysExpanded = false;   // the row unfolded in the voicing
    void setNoteAttackMs(int note, float ms) noexcept
    {
        if (note < 0 || note >= 128) return;
        attackKeyMs[(size_t)note] = juce::jlimit(-300.0f, 300.0f, ms);
    }
    float getNoteAttackMs(int note) const noexcept { return note >= 0 && note < 128 ? attackKeyMs[(size_t)note] : 0.0f; }
    bool anyNoteAttack() const noexcept { for (const float v : attackKeyMs) if (v != 0.0f) return true; return false; }

    // 0.9.150: every Stop object ever made has a number of its own - a job that works on a stop from another thread
    // recognises it for certain afterwards (a pointer alone may be a NEW stop at the address of one freed meanwhile).
    const juce::uint64 serial = nextSerial();
    static juce::uint64 nextSerial() noexcept { static std::atomic<juce::uint64> counter{ 1 }; return counter.fetch_add(1, std::memory_order_relaxed); }

    Stop(const juce::String& n, const juce::File& f) : name(n), folder(f)
    {
        for (auto& g : perNoteGain) g.store(1.0f, std::memory_order_relaxed);
        for (auto& t : perNoteTone) t.store(0.0f, std::memory_order_relaxed);
        pipeStartMs.fill(-1.0);
    }

    static const Sample* pickRoundRobin(std::array<std::vector<std::unique_ptr<Sample>>, 128>& map,
        std::array<uint8_t, 128>& indices, int note) noexcept
    {
        if (note < 0 || note >= 128) return nullptr;
        auto& variants = map[(size_t)note];
        if (variants.empty()) return nullptr;
        const int numVariants = (int)variants.size();
        int next = indices[(size_t)note];
        if (next < 0 || next >= numVariants) next = 0;
        const Sample* chosen = variants[(size_t)next].get();
        indices[(size_t)note] = (uint8_t)((next + 1) % numVariants);
        return chosen;
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Stop)
};

//==============================================================================
class SamplerEngine
{
public:
    SamplerEngine();
    ~SamplerEngine();

    // The hard polyphony ceiling (the slider's top, the measurement's headroom).
    // It sizes the voice pool (maxVoices + 8192 Voice records) and every route's
    // rings at start-up, so it costs RAM whether it is used or not: about 1.4 KB
    // per voice over the pool and the routes (420 MB at 300 000). Nothing else
    // depends on it - no per-block work grows with the pool, only with the
    // voices actually sounding - so a faster computer may use all of it.
    static constexpr int maxVoices = 500000;   // 0.8.146: 300 000 before; the pool is built at start (about 160 MB)
    static constexpr int maxManuals = 8;   // pedal + up to seven manuals

    void setSampleRate(double sr);
    double getSampleRate() const noexcept { return defaultSampleRate.load(std::memory_order_relaxed); }

    // Samples are kept as 32-bit float by default (full fidelity of 24-bit
    // sets and their release tails). 16-bit halves memory bandwidth but adds
    // quantisation noise. Call before loading; affects subsequently loaded divisions.
    void setSampleStorageFloat(bool useFloat) noexcept { storeSamplesAsFloat = useFloat; }
    bool getSampleStorageFloat() const noexcept { return storeSamplesAsFloat; }
    // Lossless packing of the 16-bit samples in RAM (0.8.145, Sample::compress16):
    // every sample decoded or copied from now on is packed. Off by default - the
    // player unpacks every span it plays, several times the per-voice cost.
    void setCompressSamples(bool on) noexcept { compressSamples = on; }
    // Dev (ORGAN_UNPACK_OLD=1 in the self-test): the packed samples unpacked as before 0.9.117 - the scalar
    // decoder, every block to its end - to measure the new way against the old one in one binary.
    static void setUnpackOldWay(bool old) noexcept;
    bool getCompressSamples() const noexcept { return compressSamples; }
    // The storage choices in force, as one string ("16-bit, 32 kHz, releases at half the rate, packed").
    juce::String storageSignature() const;
    // 0.9.125 (the user: "každé varhany mohou mít svou bitrate a všecko"): a folder tree may carry its OWN
    // storage - an organ merged into a loaded one is decoded as chosen for it while the loaded one stays as
    // it is. A folder under such a tree is decoded, adopted and signed with the tree's storage; every other
    // folder with the engine's choices above. Set before the load (the message thread), read by the loaders.
    struct TreeStorage { bool asFloat = true; bool resample = true; double rate = 48000.0; bool halfRate = false; bool packed = false; };
    void setTreeStorage(const juce::String& treePath, const TreeStorage& storage);
    void clearTreeStorage();
    TreeStorage storageFor(const juce::File& folder) const;
    juce::String storageSignatureFor(const juce::File& folder) const;
    static juce::String signatureOf(const TreeStorage& storage);
    // 0.8.151: the RAM the samples would take with every saving option of the load
    // box - 16-bit, 32 kHz on loading, releases at half the rate (where the treble
    // rule of the loader keeps them so), packed - estimated from the samples loaded
    // now: every k-th sample (about 160 of them, the first 3 s of each) is brought
    // into that form and the ratio of its bytes to what it takes now is applied to
    // all the sample bytes. The fixed part of the process (the program, the voice
    // pool, the UI) is the caller's: the measured RAM minus bytesNow.
    struct MinimumRamEstimate { int64_t bytesNow = 0, bytesMinimum = 0; double ratio = 1.0; int samplesTotal = 0, samplesTested = 0, releasesHalved = 0, releasesKeptFull = 0, releasesAlreadyHalved = 0; };
    static constexpr const char* minimumRamStorageText = "16-bit, 32 kHz on loading, releases at half the rate, packed";
    MinimumRamEstimate estimateMinimumRam() const;
    // Packing statistics since the last call: raw bytes in, packed bytes out,
    // samples packed, samples left raw because the check failed.
    struct PackStats { int64_t rawBytes = 0, packedBytes = 0; int samples = 0, failed = 0, floatsLeftRaw = 0, floatsRounded = 0; int64_t nanoseconds = 0; };
    PackStats takePackStats() noexcept;
    // Logs the statistics taken ("Packed samples: <what>: N samples, X -> Y (Z % saved)"), nothing when none.
    void notePackStats(const juce::String& what);
    // Packs a sample when the option is on (and counts it); the loaders, the copy
    // builds and the cache import call it on every finished sample.
    void packIfEnabled(Sample& sample, bool whateverTheOption = false) noexcept;
    // 0.9.124 PACKING "AUTOMATIC" (the user's design, 22 Nov 2026): only what does not fit the memory is packed,
    // the least played first - the pedal (order 0), then the keys of the manuals from both ends of 36..96
    // inwards (order 1 = the outermost, 31 = the middle). A sample is packed when its order is <= the level in
    // force; the level starts at -1 (nothing) with an empty engine and is raised one step at a time when the
    // memory runs short - by the loader before a stop (the samples loaded so far are packed IN THE RAM, nothing
    // is read from the disk again) and by a copy build that finds no room. The option "On" packs everything as
    // ever and knows no levels.
    // 0.9.160: the recordings with a tremulant go FIRST (order 0: they sound only while their tremulant runs), then
    // the pedal (1), then the manuals from their outer keys inwards (2..32).
    static constexpr int kMaxPackLevel = 32;
    static int packOrderOf(int manual, int key, bool recording) noexcept
    {
        return recording ? 0 : manual <= 0 ? 1 : 2 + juce::jlimit(0, 30, juce::jmin(key - 36, 96 - key));
    }
    void setPackAutomatic(bool on) noexcept { packAutomatic = on; }
    bool getPackAutomatic() const noexcept { return packAutomatic; }
    int getAutoPackLevel() const noexcept { return autoPackLevel.load(std::memory_order_relaxed); }
    // Packs the sample of that division and key when the options say so (the loaders and the copy builds).
    void packForLoad(Sample& sample, int manual, int key, bool recording, bool packedTree = false) noexcept;   // packedTree: the folder's own tree is packed (0.9.125)
    // One level up: every loaded sample of the new level is packed in place ('loading' = the stops of the tree
    // being decoded now, beside the pending divisions and the engine's own stops). Samples the engine plays are
    // packed with every voice killed and the render suspended (as a reload of a stop does); 'insideBuild' = called
    // by a copy build, which holds the build lock already. False when the level was at its top.
    bool repackOneLevel(const std::vector<Stop*>& loading, bool insideBuild);
    // The share of the loaded samples' frames that are packed (0..1), and what the level means in words.
    double packedShare();
    static juce::String packLevelText(int level);
    bool packingFitsNow(const Stop& rank) const;   // may a reload adopt this rank's samples as they are packed?
    // Samples recorded at another rate are resampled to the 48 kHz base rate
    // while they load (windowed sinc); off = they keep their rate and the
    // player reads them at the right speed (linear interpolation). Affects
    // subsequently loaded divisions.
    void setResampleOnLoad(bool on) noexcept { resampleOnLoad = on; }
    // The rate the samples are stored at when resampled on loading (0.8.143): 48 kHz
    // as ever, or 36 / 32 kHz for a quarter / a third less RAM (the content above
    // 17 / 15 kHz goes - organ pipes carry next to nothing there); the kernel
    // interpolates from the coarser grid at the same cost.
    void setStorageSampleRate(double rate) noexcept { storageSampleRate = juce::jlimit(22050.0, 96000.0, rate); }
    double getStorageSampleRate() const noexcept { return storageSampleRate; }
    // Release samples at half the storage rate (0.8.143): the releases are a large
    // part of a set and a decaying tail - stored at half the rate they take a
    // quarter of the RAM they would (the room noise of the tail stays as it is,
    // nothing is requantised).
    void setReleaseHalfRate(bool on) noexcept { releaseHalfRate = on; }
    bool getReleaseHalfRate() const noexcept { return releaseHalfRate; }
    bool getResampleOnLoad() const noexcept { return resampleOnLoad; }
    // Text for the loading window about the phases after the samples are decoded
    // (tuning and footage analysis, pipe fills): called on the loading thread.
    void setLoadStatusCallback(std::function<void(const juce::String&)> callback) { loadStatusCallback = std::move(callback); }
    // The bytes of sample files read so far by every load of this run (0.8.205): the
    // loading window shows the reading speed from the differences.
    juce::int64 bytesReadByLoads() const noexcept { return loadBytesRead.load(std::memory_order_relaxed); }

    // Loading runs on any (background) thread and prepares a division without
    // touching the live engine.  commitPendingDivisions() must then be called
    // on the message thread; it swaps the prepared stops in.
    void loadTopFolder(const juce::File& topFolder, double targetSR = 48000.0);
    // append = true keeps the division's existing stops and adds this folder
    // tree to them (composite divisions from several folder trees).
    // Stop building: which sample folder becomes which perspective of which
    // stop. Without a map the folder names decide (perspective prefixes,
    // sub-folders). A map - the table of the Stop building dialog - replaces that
    // decision: the folders it names are loaded as it says (folders of one stop
    // name form one stop, also across folder trees), folders it does not name
    // are left out.
    struct FolderAssignment
    {
        juce::File folder;
        juce::String stopName;
        juce::String perspective;   // "default" or a perspective name
        bool grouped = true;        // same-named folders form one stop (its perspectives)
        bool container = false;     // an empty stop without samples (a stop folder's master); folder = the tree it is created with
        int manual = -1;            // the division this stop belongs to (-1 = the manual given to loadManualFolder)
        // The sample files' numbers minus the keys they play on (0.8.155): Doesburg
        // names the file of key 36 "024" - the offset is -12, the key = number - offset.
        int sampleOffset = 0;
        bool sampleOffsetSet = false;   // the row carries the offset (a definition or the user); unset: the loader finds it from the smpl pitches (0.8.158)
        juce::String component;         // "L" / "R": one half of a stereo stop ("quintaton16L" beside "quintaton16R"), both ranks of one stop (0.8.160)
        int tremmedManual = -1;         // 0.9.150: a recording with a tremulant (the Stop List's second level): the division whose tremulant plays it; -1 = an ordinary stop
        // 0.9.150: a recording switched off at its button - the stop is built whole (its ranks, folders, routes) but its
        // samples stay on the disk, so the button puts them into the memory later without building anything anew.
        bool samplesNotWanted = false;
        // 0.9.150, the scan only: this folder is the tremmed recording of the stop folder 'tremmedOf' (a sibling named
        // like it with "tr", "trem", "_tr" + a tag appended, or the same folder in a sibling tree "OWTR" beside "OW");
        // 'tremmedTag' is what follows the mark ("", "2", "rp" ...).
        juce::File tremmedOf;
        juce::String tremmedTag;
    };
    // 'replacing': divisions whose stops the commit replaces with the loaded
    // ones (their old stops stay until then and lend their samples and copies
    // to new stops of the same folders); without it, 'append' decides.
    void loadManualFolder(const juce::File& folder, int manualIndex, double targetSR = 48000.0,
        std::function<void(double)> progress = {}, bool append = false,
        const std::vector<FolderAssignment>* map = nullptr, const std::set<int>* replacing = nullptr);
    // Every folder of the tree that holds numbered samples (release and ignored folders aside).
    std::vector<juce::File> listSampleFolders(const juce::File& tree) const;
    // 0.9.150: the folders of a tree that are a stop's pipes recorded with a tremulant running, told by their names
    // ('of' = the stop folder they belong to, 'tag' = what follows the tremulant mark, 'suffix' = what the name adds
    // to the stop folder's), and the tremulant's speed measured in a loaded stop's samples (0 = none found).
    struct TremmedFolder { juce::File folder, of; juce::String tag, suffix; };
    std::vector<TremmedFolder> tremmedFoldersOf(const juce::File& tree) const;
    float recordedTremulantHz(const Stop* stop) const;
    // What the automatic rules make of a tree: one assignment per sample folder,
    // in the order the folders are loaded. learnPerspectives stores perspective
    // prefixes the tree reveals (as loading does); false only looks.
    std::vector<FolderAssignment> scanTreeAssignments(const juce::File& tree, bool learnPerspectives);
    static bool folderHasNumberedSamples(const juce::File& folder);
    // 0.9.21: "L" when the folder's stereo files have a silent RIGHT channel (the left half of a stop), "R"
    // when the left is silent, "" otherwise - the first 0.5 s of up to three files, silent = under -70 dBFS,
    // the files must agree; cached per folder.
    static juce::String silentChannelComponent(const juce::File& folder);
    void commitPendingDivisions();
    bool hasPendingDivisions() const;
    void unloadManual(int manualIndex, bool freeLater = true);   // freeLater: the stops freed on a thread of their own; false: the caller frees them (freeRemovedStopsNow)
    // Removes only the stops that came from one folder tree of the division.
    void unloadManualTree(int manualIndex, const juce::File& tree);
    // Removes one stop (its ranks, transmissions and samples) and nothing else:
    // no other stop is touched, refilled or rebuilt. The pointer is invalid afterwards.
    void removeStop(Stop* stop);
    // Moves one stop (with its samples and copies) to another division: its
    // routes and fills follow the new compass; missing copies only are built.
    void moveStopToDivision(Stop* stop, int manual);
    // An empty stop (a stop folder's master) added to a division in place.
    Stop* addContainerStop(int manual, const juce::String& name);
    // The fill map of one stop again (its transmissions or its folder changed)
    // and the copies it still misses; everything built before stays.
    void refillStop(Stop* stop);
    // Non-empty after a load ran out of memory (the division is then incomplete).
    juce::String takeLastLoadError();
    bool lastLoadWasMemoryLimited() const noexcept { return lastLoadMemoryLimited.load(std::memory_order_relaxed); }
    bool lastLoadWasCancelled() const noexcept { return loadCancelled.load(std::memory_order_relaxed); }   // the user's Cancel in the loader (until the next load starts)

    // Records the stereo mix of every route's output (even output channels to
    // the left, odd to the right) into a 24-bit WAV. Message thread only.
    bool startRecording(const juce::File& file);
    // The file starts with a 500 ms fade-in. To end it with a 500 ms fade-out,
    // call beginRecordingFadeOut() and stopRecording() once
    // isRecordingFadeOutComplete() reports true (stopRecording() alone ends at once).
    void beginRecordingFadeOut();
    bool isRecordingFadeOutComplete() const noexcept;
    void stopRecording();
    bool isRecording() const noexcept { return recordingActive.load(std::memory_order_relaxed); }
    double getRecordedSeconds() const noexcept;

    void noteOn(int midiNote, int velocity, int manualIndex = -1);
    void noteOff(int midiNote, int manualIndex = -1);
    void noteOffAll();

    void renderBlock(juce::AudioBuffer<float>& buffer, float masterGain);
    void renderBlockForManual(juce::AudioBuffer<float>& buffer, float masterGain, int manualIndex);
    // laneLimit: maximum render threads for this call including the calling
    // thread (0 = use the whole pool, 1 = render inline on the caller only).
    // Windows Audio (WASAPI) callbacks work best with 1, ASIO with the pool.
    void renderBlockForPerspective(juce::AudioBuffer<float>& buffer, float masterGain,
        int manualIndex, const juce::String& perspective, int laneLimit = 0);

    void setManualExpressionGain(int manualIndex, float gain);
    // Compass of a division (lowest and highest MIDI key): keys outside it are
    // silent on every stop and route of that division (an extension ends with
    // the compass). Keys without a division (-1) are not limited.
    void setManualCompass(int manualIndex, int lowestKey, int highestKey);
    // Deepest attenuation the swell of this division can apply (for the tone shelf).
    void setManualExpressionMaxAttenuationDb(int manualIndex, float db);
    // Harmonic filter: every level reduction by wind, tremulant or swell also
    // applies a high shelf that follows the level with a 15 degree phase lag.
    // 'db' is the shelf depth (above ~3 kHz) at full attenuation; 0 = off, which
    // also costs no render time. Costs render time per modulated voice otherwise.
    // Separate depths for the three modulators (dB of high-frequency loss at full
    // attenuation by that modulator); their shares add up, capped at -12 dB.
    void setHarmonicFilterDb(float swellDb, float windDb, float tremulantDb) noexcept;
    // Per-key tone (voicing "Treble per key"): a second-order high shelf per
    // voice. The transition band starts at this frequency (default 1800 Hz) and
    // ends about an octave above it; a pipe whose recorded fundamental (smpl
    // chunk) lies above the start frequency uses its fundamental instead. A pipe
    // held through several routes takes the highest tone setting.
    void setToneStartHz(float hz) noexcept { toneStartHz.store(juce::jlimit(120.0f, 5000.0f, hz), std::memory_order_relaxed); }
    float getToneStartHz() const noexcept { return toneStartHz.load(std::memory_order_relaxed); }
    // The full (8-tap windowed sinc) playback kernel for every voice whose
    // sounding fundamental is at or above this (0.8.164): the linear kernel
    // leaves an image of a retuned high tone below its fundamental (a foreign
    // tone, 48000 x (ratio - 1) Hz under it, -26 dB); the sinc puts it 50 dB
    // down. 0 = every voice, 20000 or more = never (the linear kernel as before).
    // The default of "Full kernel from" (0.8.218, the user's rule): 3000 Hz with AVX2 (the sinc costs 1.1 ns a frame
    // there), 20000 = off on a CPU without it (Core 2 Duo and such: the sinc on SSE2 doubles the cost of a voice -
    // 3900 -> 779 voices on the P8600 Mac when the default replaced his 20000). Only the default: a setting stays.
    static float defaultSincKernelFromHz() noexcept { return juce::SystemStats::hasAVX2() ? 3000.0f : 20000.0f; }
    void setSincKernelFromHz(float hz) noexcept { sincKernelFromHz.store(juce::jlimit(0.0f, 20000.0f, hz), std::memory_order_relaxed); }
    float getSincKernelFromHz() const noexcept { return sincKernelFromHz.load(std::memory_order_relaxed); }
    // The retune limit per pipe (0.8.165): a pipe whose recorded pitch lies further
    // than this from its key (cents) is a faulty sample - switched off and filled
    // from its neighbours; within it the pipe is retuned (a1 = 440 Hz, temperament).
    void setRetuneLimitCents(float cents);
    float getRetuneLimitCents() const noexcept { return retuneLimitCents.load(std::memory_order_relaxed); }
    // 0.9.218: the limit the program raised by itself for the loaded organ (keys that borrow a neighbouring
    // key's pipe lie further from their keys than the limit allowed) - 0 when nothing was raised since the last
    // call; `why` names the stop and key that needed the most.
    float takeRaisedRetuneLimit(juce::String& why);
    // 0.9.214 (the user: "Varhany mohou mít mnohem větší rozptyl diapasonu od 440 Hz ... +-12 pt, default +-2"):
    // how far from 440 Hz (semitones, 0..12) the analysis looks for the pitch the organ stands at. The loaded
    // organ is analysed again, division by division.
    void setDiapasonRange(float semitones);
    float getDiapasonRange() const noexcept { return diapasonRangeSemitones.load(std::memory_order_relaxed); }
    // 0.9.10: a pipe off its own rank's tuning by more than this (cents) is pulled to its key even
    // without "Equal at 440 Hz" (0 = never); up to the retune limit, beyond which the pipe is replaced.
    void setMistuneCorrectCents(float cents);
    // 0.9.210 "Pipe detune" (0-400 %, 100 = as recorded and as set): the share of every pipe's detune - the scatter
    // recorded in its sample around its rank's tuning AND the stop's random tuning error. New notes take it.
    void setPipeDetunePercent(float percent);
    void setCouplingLeftPercent(float percent) { couplingLeftPercent.store(juce::jlimit(0.0f, 100.0f, percent), std::memory_order_relaxed); }   // 0.9.56
    void setCouplingSkipPercent(float percent) { couplingSkipPercent.store(juce::jlimit(0.0f, 100.0f, percent), std::memory_order_relaxed); }   // 0.9.59
    void setCouplingMaxCents(float cents) { couplingMaxCents.store(juce::jlimit(0.0f, 50.0f, cents), std::memory_order_relaxed); }   // 0.9.60
    void setAttackCutFadeMs(float ms) { attackCutFadeMs.store(juce::jlimit(6.0f, 150.0f, ms), std::memory_order_relaxed); }   // 0.9.80
    void setAttackCutKeepsStart(bool on) { attackCutKeepsStart.store(on, std::memory_order_relaxed); }   // 0.9.175
    void setVoicingGlideMs(float ms) { voicingGlideMs.store(juce::jlimit(0.0f, 2000.0f, ms), std::memory_order_relaxed); }   // 0.9.122
    // 0.9.150 recorded tremulants: the crossfade between a stop and its recording when the tremulant is switched
    // under held keys (0-1000 ms), the share of the tremulant MODEL on the release of a recording (per cent of the
    // model's full depth; an ordinary release gets 60), and the option that starts a release sample in the phase of
    // the attack it follows.
    void setTremulantSwapMs(float ms) { tremulantSwapMs.store(juce::jlimit(0.0f, 1000.0f, ms), std::memory_order_relaxed); }
    // The shape of that crossfade: 0 linear (gain = progress: the two gains add up to 1 - constant level for what is
    // in phase), 1 between the two (progress ^ 0.75), 2 equal power (progress ^ 0.5: their squares add up to 1 -
    // constant level for what is not in phase). The next tremulant switch takes it.
    void setTremulantSwapCurve(int choice) { tremulantSwapCurve.store(choice == 2 ? 0.5f : choice == 1 ? 0.75f : 1.0f, std::memory_order_relaxed); }
    void setTremmedReleaseModelPercent(float percent) { tremmedReleaseModelPercent.store(juce::jlimit(0.0f, 100.0f, percent), std::memory_order_relaxed); }
    void setReleasePhaseAlign(bool on) { releasePhaseAlign.store(on, std::memory_order_relaxed); }
    // 0.9.164: a release that dies away within a fraction of a second (a dry set) is crossfaded with its
    // sustain no longer than half of its own decay - the global fades (110 ms) are made for wet sets and
    // would play such a release only once it is nearly silent. Only for stops whose "Release xfade" is x1.
    void setShortReleaseCrossfade(bool on) { shortReleaseCrossfade.store(on, std::memory_order_relaxed); }
    float getMistuneCorrectCents() const noexcept { return mistuneCorrectCents.load(std::memory_order_relaxed); }
    // 0.9.142: what a release is tuned to its attack by, where the two smpl chunks are off the sound -
    // 0 the rank loudest in the release, 1 the rank loudest in the attack, 2 the smpl chunks alone. New releases take it.
    void setReleaseTuneMode(int mode) { releaseTuneMode.store(juce::jlimit(0, 2, mode), std::memory_order_relaxed); }
    int getReleaseTuneMode() const noexcept { return releaseTuneMode.load(std::memory_order_relaxed); }
    void setStopNoteTone(Stop* stop, int note, float db);
    void setTransmissionKeyTone(Stop* stop, int index, int key, float db);
    // Start frequency of the tone shelf for a pipe's sample: the global start, or
    // the sample's own fundamental (smpl chunk) when that is higher.
    static float toneStartHzFor(const Stop* rank, int note, float globalStartHz) noexcept;
    // Coefficients (b0 b1 b2 a1 a2, normalised) of the tone shelf and an offline
    // application of it (Stop-Merging renders the voicing into the files).
    static void toneShelfCoefficients(double sampleRate, float db, float startHz, float coefficients[5]) noexcept;
    static void applyToneShelf(juce::AudioBuffer<float>& buffer, double sampleRate, float db, float startHz);
    // Wind model strength 0..1 (Configuration Editor, default 1): the steady sag
    // scales with it and every key stroke shakes the wind with a random 40..100 %
    // of it. 0 switches the wind model off.
    void setWindMaxEffect(float amount) noexcept { windMaxEffect.store(juce::jlimit(0.0f, 1.0f, amount), std::memory_order_relaxed); }
    float getWindMaxEffect() const noexcept { return windMaxEffect.load(std::memory_order_relaxed); }
    float getHarmonicFilterSwellDb() const noexcept { return harmonicSwellDb.load(std::memory_order_relaxed); }
    float getHarmonicFilterWindDb() const noexcept { return harmonicWindDb.load(std::memory_order_relaxed); }
    float getHarmonicFilterTremulantDb() const noexcept { return harmonicTremulantDb.load(std::memory_order_relaxed); }
    void setTemperamentOffsets(const std::array<float, 12>& centsByPitchClass);
    void setManualOutputChannels(int manualIndex, std::vector<int> channels);
    void setManualDivisionGain(int manualIndex, float gain);
    void setManualSampleRate(int manualIndex, double sampleRate);
    void setPerspectiveOutputChannels(int manualIndex, const juce::String& perspective,
        std::vector<int> channels);
    // The output channels of a route as a bit mask (0.8.228; lock-free, for the device callbacks).
    juce::uint64 perspectiveChannelMask(int manualIndex, const juce::String& perspective) const noexcept;
    void setPerspectiveSampleRate(int manualIndex, const juce::String& perspective, double sampleRate);
    void setPerspectiveVolumeDb(int manualIndex, const juce::String& perspective, float db);
    // Channel separation of a route, 0..1 (1 = default): below 1 every channel of
    // the route also carries (1 - separation) of the other channels; 0 = all
    // channels carry the same sum (mono pipes spread over channels leak into each other).
    void setPerspectiveChannelSeparation(int manualIndex, const juce::String& perspective, float separation);
    // Every division has an always-present "auxiliary" route: the downmix of all
    // its perspectives (each pipe is rendered once more into it), with its own
    // device, channels, volume and IR (rear channels with another IR, for example).
    static const char* auxiliaryPerspectiveName() noexcept { return "auxiliary"; }
    // 0.9.134: the route of the noises of an organ whose noises carry no perspective (the old sets: one recording
    // for all) - a perspective of every division like any other (Audio routing: its own cable, volume, effects).
    static const char* noisesPerspectiveName() noexcept { return "Noises"; }
    // IR reverb of one route (the audio stream sent to this perspective's device):
    // a WAV impulse response (mono, stereo or true stereo = 4 channels LL LR RL RR)
    // convolved with each output pair of the route, mixed dry/wet (0..1). An empty
    // file removes the reverb. Costs the device callback thread a fixed amount per
    // route regardless of polyphony. Message thread only.
    void setPerspectiveReverb(int manualIndex, const juce::String& perspective,
        const juce::File& impulseResponse, float wet);
    void setPerspectiveReverbWet(int manualIndex, const juce::String& perspective, float wet);
    // The device buffer size of a route: the reverb's convolution is partitioned by it.
    void setPerspectiveBlockSize(int manualIndex, const juce::String& perspective, int blockSize);
    // The device (type|name) whose callback renders the route, empty when none:
    // routes of one device with the same output channels and IR settings share
    // one convolution (shared IR). Message thread.
    void setPerspectiveDeviceKey(int manualIndex, const juce::String& perspective, const juce::String& key);
    struct ReverbInfo
    {
        int channels = 0; double seconds = 0.0; double sampleRate = 0.0; juce::String error;
        // As built: Light processing, its rate divider (1 = full rate), the
        // seconds of the IR really convolved (trimmed in Light), and the cost
        // measured at the build - ms of one thread per second of audio.
        bool light = false; int rateDivider = 1; double usedSeconds = 0.0; double costMsPerSecond = 0.0;
        juce::String sharedWith;   // shared IR: the route ("manual N perspective P") whose convolution this route rides on; empty when its own
    };
    ReverbInfo getPerspectiveReverbInfo(int manualIndex, const juce::String& perspective) const;
    // IR processing for weak computers: Light runs every route's convolution at a
    // quarter of the sample rate (half when the high cut lies above 2.5 kHz),
    // trims the IR where its energy has fallen 60 dB and reduces a true stereo
    // IR to its LL/RR channels - a fraction of the memory traffic and work of
    // the full convolution, inaudible under the organ with the wet path's 2 kHz
    // high cut. Rebuilds every route's reverb; message thread.
    void setReverbProcessingLight(bool light);
    bool isReverbProcessingLight() const noexcept;
    // All routes' reverbs as built: their number, the summed and the worst cost
    // (ms of one thread per second of audio, measured at the build), what the
    // same reverbs would cost at full quality, the mode, and the mono-channel
    // IR seconds convolved per second of audio (the size of the task).
    struct ReverbSummary
    {
        int routes = 0; bool light = false;
        int sharedRoutes = 0;   // routes whose IR is convolved by another route of the same device, channels and IR settings (shared IR)
        double totalCostMsPerSecond = 0.0, worstCostMsPerSecond = 0.0, estimatedFullMsPerSecond = 0.0, irSecondsPerSecond = 0.0;
    };
    ReverbSummary getReverbSummary() const;
    // The runtime guard: some route's convolution took more than 60 % of its
    // period twelve times in a row (cleared when read).
    bool takeReverbOverloadFlag() noexcept;
    // Shaping of the wet (reverberated) signal: distance loses highs (high cut),
    // rumble is removed (low cut), pre-delay separates direct sound from the
    // room, wet level trims the reverb, decay shortens the IR (fade at its end).
    // The cuts grow with the dry/wet ratio: at 0 % wet nothing is cut, at 100 %
    // the set frequencies apply. Decay shortens the IR to a share of its length;
    // fade-out (0 = none, the IR is used untouched) lets the shortened IR die away
    // over this share of its end so that a cut never ends abruptly.
    struct ReverbTone
    {
        float highCutHz = 2000.0f, lowCutHz = 195.0f, preDelayMs = 0.0f, wetDb = -4.0f, decayPercent = 100.0f,
            fadePercent = 0.0f;
    };
    void setPerspectiveReverbTone(int manualIndex, const juce::String& perspective, const ReverbTone& tone);
    // 0.9.89: the parametric equalizer of a route - five bands in a fixed order: a low shelf, three peaks, a high
    // shelf (RBJ biquads, Q = the shelf's slope / the peak's width), applied after the channel separation and before
    // the IR reverb. A band off, or at 0 dB, costs nothing; a flat EQ is skipped as a whole. Message thread.
    struct EqBand { bool on = true; float hz = 1000.0f, gainDb = 0.0f, q = 1.0f; };
    struct EqSettings
    {
        EqBand bands[5];
        EqSettings() noexcept
        {
            static const float hz[5]{ 80.0f, 250.0f, 1000.0f, 4000.0f, 10000.0f };
            for (int i = 0; i < 5; ++i) { bands[i].hz = hz[i]; bands[i].q = (i == 0 || i == 4) ? 0.7f : 1.0f; }
        }
        bool flat() const noexcept
        {
            for (const auto& b : bands) if (b.on && std::abs(b.gainDb) >= 0.01f) return false;
            return true;
        }
        bool operator== (const EqSettings& o) const noexcept
        {
            for (int i = 0; i < 5; ++i)
                if (bands[i].on != o.bands[i].on || std::abs(bands[i].hz - o.bands[i].hz) > 0.01f
                    || std::abs(bands[i].gainDb - o.bands[i].gainDb) > 0.001f || std::abs(bands[i].q - o.bands[i].q) > 0.0001f) return false;
            return true;
        }
        bool operator!= (const EqSettings& o) const noexcept { return !(*this == o); }
    };
    void setPerspectiveEq(int manualIndex, const juce::String& perspective, const EqSettings& eq);
    // The magnitude response of an EQ in dB at a frequency (for the dialog's graph; the rate as the route's).
    static float eqResponseDb(const EqSettings& eq, float hz, double sampleRate) noexcept;
    // 0.9.89: the audio meter of one route - the highest sample of its output (before the safety clip) since the
    // last call; 0 for a route that does not exist or rendered nothing. Lock-free.
    float takeRoutePeak(int manualIndex, const juce::String& perspective) noexcept;

    // Advanced global audio (Configuration Editor).
    // Level change per cent of wind sag (default 0.2 dB) and per cent of tremulant pitch (default 0.187 dB).
    void setWindLevelDbPerCent(float db) noexcept { windLevelDbPerCentValue.store(juce::jlimit(0.0f, 1.0f, db), std::memory_order_relaxed); }
    // How much more a pipe an octave higher follows the sag (pitch, level, filter): 1 = every pipe alike (0.9.67).
    void setWindOctaveRatio(float ratio) noexcept { windOctaveRatioValue.store(juce::jlimit(1.0f, 2.0f, ratio), std::memory_order_relaxed); }
    void setTremulantLevelDbPerCent(float db) noexcept { tremulantLevelDbPerCentValue.store(juce::jlimit(0.0f, 1.0f, db), std::memory_order_relaxed); }
    // Phase of the tremulant's harmonic-filter oscillation relative to its volume
    // oscillation, 0..360 degrees (default 90: the tone dips a quarter cycle after the level).
    void setTremulantShelfPhaseDegrees(float degrees) noexcept
    {
        tremulantShelfPhaseTurns.store(juce::jlimit(0.0f, 360.0f, degrees) / 360.0f, std::memory_order_relaxed);
    }
    float getTremulantShelfPhaseDegrees() const noexcept { return tremulantShelfPhaseTurns.load(std::memory_order_relaxed) * 360.0f; }
    float getWindLevelDbPerCent() const noexcept { return windLevelDbPerCentValue.load(std::memory_order_relaxed); }
    float getTremulantLevelDbPerCent() const noexcept { return tremulantLevelDbPerCentValue.load(std::memory_order_relaxed); }
    // Shares of the full wind sag: one 8' stop alone, one sounding pipe, two pipes
    // (more stops / pipes approach the full sag). Defaults 0.2, 0.5, 0.5.
    void setWindShares(float oneStop, float onePipe, float twoPipes) noexcept;
    // Release samples are cut to this percentage of their length and faded out
    // over the whole shortened length, so they leave the polyphony exactly there
    // (100 = untouched). Applies to releases started afterwards.
    void setReleaseCutPercent(float percent) noexcept { releaseCutPercent.store(juce::jlimit(5.0f, 100.0f, percent), std::memory_order_relaxed); }
    float getReleaseCutPercent() const noexcept { return releaseCutPercent.load(std::memory_order_relaxed); }
    // Every release sample is played from this many milliseconds into its file
    // (0.8.227, default 0): an aggressive release start is skipped; the fade-in
    // runs from there. Applies to releases started afterwards, nothing is rebuilt.
    void setReleasePlayedFromMs(float ms) noexcept { releasePlayedFromMs.store(juce::jlimit(0.0f, 300.0f, ms), std::memory_order_relaxed); }
    // The output discontinuity detector of 0.8.226 on or off (0.8.227; the device
    // callbacks have their own copy of the switch in MainComponent).
    void setOutputDiscontinuityDetector(bool enabled) noexcept { outputDiscontinuityDetector.store(enabled, std::memory_order_relaxed); }
    void prepareRenderWorkers(int numChannels, int blockSize);
    // The control thread: the note bookkeeping (MIDI commands, attacks and
    // releases, reclaiming finished voices) runs on a thread of its own instead
    // of inside the audio callback, where it took up to a third of the period.
    // Started by the application once; the self-test never starts it (its
    // renders expect the bookkeeping done synchronously on the audio thread).
    void startControlThread();
    void stopControlThread();
    bool isControlThreadRunning() const noexcept;

    int getCurrentPolyphony() const noexcept { return currentPolyphony.load(std::memory_order_relaxed); }
    juce::String debugState() const;   // tests (0.8.185): suspended / control thread / MIDI queue / voices / routes in one line
    // The most voices sounding at once since the last take - kept by the control
    // thread at every change, so no peak between two readings is missed (a key
    // struck while the releases of the last stroke still sound is the peak, and
    // it lasts a few blocks). One counter for the display, one for the polyphony
    // measurement; a take restarts the counter at the current value.
    int takeDisplayPeakPolyphony() noexcept { return peakPolyphonyDisplay.exchange(currentPolyphony.load(std::memory_order_relaxed), std::memory_order_relaxed); }
    int takeMeasuredPeakPolyphony() noexcept { return peakPolyphonyMeasured.exchange(currentPolyphony.load(std::memory_order_relaxed), std::memory_order_relaxed); }
    // 0.9.79 (#229): the audio meter - the highest sample (absolute, before the safety clip) over every route
    // and device since the last call, and whether the clip worked meanwhile; both reset by the call.
    // 0.9.102: plug-ins in a route's chain. A stage is one plug-in of the chain: an instance per stereo pair of the
    // route (owned by the caller, alive as long as a chain names them), its switch, and what the engine measures.
    struct RoutePluginStage
    {
        juce::AudioProcessor* processors[8]{};        // stereo plug-in: one per stereo pair of the route; mono plug-in: one per channel
        int count = 0;
        bool mono = false;                            // a mono plug-in works on each channel with an instance of its own
        std::atomic<bool> off{ false };               // the plug-in's ON / OFF (off: the sound passes untouched)
        std::atomic<bool> tripped{ false };           // switched off by the engine: it took too long, block after block
        std::atomic<int64_t> nsSum{ 0 }, blocks{ 0 }, nsMax{ 0 };   // its time per block, for the display
        int slowRun = 0;                              // audio thread: blocks in a row beyond 80 % of the period
        std::atomic<int> lastBlockFrames{ 0 };        // the length of the block it last worked on (the display's "share of the buffer")
        std::atomic<bool> faulted{ false };           // 0.9.107: it failed inside its own code (caught): never called again
        float wet = 0.0f;                             // audio thread: 0 = the dry sound, 1 = the plug-in's - glides over 60 ms when it is switched (no click)
        int warmSamples = 0;                          // audio thread: a plug-in switched on works unheard for 100 ms first (its own start is a transient)
    };
    // The whole chain of a route in its order: 0 = Volume, 1 = Channel separation, 2 = Equalizer, 3 = a plug-in.
    // With a chain the route's voices are rendered at unity, the Volume stands where the chain puts it and the
    // master volume comes after the last stage (a compressor must not move with the master). delaySamples makes
    // the route as late as the latest route (plug-ins with latency), so the perspectives stay together.
    struct RouteChain
    {
        struct Stage { int kind = 0; std::shared_ptr<RoutePluginStage> plugin; };
        std::vector<Stage> stages;
        int delaySamples = 0;
        std::vector<std::vector<float>> delayLines;   // audio thread
        int delayPosition = 0;
    };
    // nullptr = no plug-in: the built-in modules in the engine's own (fastest) way.
    void setPerspectiveChain(int manualIndex, const juce::String& perspective, std::shared_ptr<RouteChain> chain);
    // 0.9.101: the ON / OFF switches of a route's Volume, Channel separation and Equalizer - off, the module lets
    // the sound through untouched and keeps its values (the IR reverb is switched by its file, in MainComponent).
    void setPerspectiveEffectsOff(int manualIndex, const juce::String& perspective, bool volumeOff, bool separationOff, bool eqOff);
    // 0.9.177 PIPE DISTRIBUTION of a route over its places (a speaker for a mono sample, a pair for a stereo one):
    // mode 0 by key (each key its place in turn - as ever), 1 by key and stop (a speaker offset per stop), 2 by
    // speaker load (where the fewest similar pipes sound); everySpeakerPlaysAll = the module switched OFF: every
    // speaker plays every pipe. New voices take a mode; the OFF sum glides.
    void setPerspectiveDistribution(int manualIndex, const juce::String& perspective, int mode, bool everySpeakerPlaysAll);
    // Which kinds of samples the loaded ranks of a route hold: bit 1 = mono, bit 2 = stereo (0 = nothing loaded).
    int perspectiveSampleKinds(int manualIndex, const juce::String& perspective) const;
    float takeOutputPeak(bool& clipped) noexcept;
    // 0.9.99: the SUM of the routes playing into the same outputs of a card (measured by the device callbacks,
    // before the sum's limiter) joins the meter: the routes alone may each stay far below the clip while their sum is over it.
    void reportOutputPeak(float peak, bool clipped) noexcept;
    void setMaxPolyphony(int voices) noexcept { maxPolyphony.store(juce::jlimit(64, maxVoices, voices)); }
    int getMaxPolyphony() const noexcept { return maxPolyphony.load(); }
    // Fraction of the audio period spent rendering (0..1+), smoothed peak.
    float getRenderLoad() const noexcept { return renderLoad.load(std::memory_order_relaxed); }
    // The load the DSP field shows: the whole driver callback of the busiest device
    // (render, note bookkeeping, copies - what really decides about dropouts) when
    // the application reports it, never less than the render alone.
    float getDisplayLoad() const noexcept { return juce::jmax(getRenderLoad(), deviceCallbackLoad.load(std::memory_order_relaxed)); }
    void reportDeviceCallbackShare(float share) noexcept
    {
        float known = deviceCallbackLoad.load(std::memory_order_relaxed);
        const float next = juce::jmax(share, known * 0.98f);   // peak hold with a slow decay (per driver callback)
        deviceCallbackLoad.store(next, std::memory_order_relaxed);
    }
    // The load of every device thread that rendered recently (the busiest first is
    // not guaranteed; getRenderLoad() is their maximum). Returns the count filled.
    int getRenderLoads(float* loads, int* firstRouteIndices, int maxCount) const noexcept
    {
        const int n = juce::jlimit(0, juce::jmin(maxCount, 8), renderThreadLoadCount.load(std::memory_order_relaxed));
        for (int i = 0; i < n; ++i)
        {
            loads[i] = renderThreadLoads[(size_t)i].load(std::memory_order_relaxed);
            firstRouteIndices[i] = renderThreadRoutes[(size_t)i].load(std::memory_order_relaxed);
        }
        return n;
    }
    // "manual N perspective X" of a route index (as in getRenderLoads), for logs.
    juce::String routeLabel(int routeIndex) const;
    // Every route with voices right now, "label: count", for the measurement log.
    juce::String routeVoiceSummary() const;
    int getRenderWorkerCount() const noexcept;
    int getRenderReserveWorkerCount() const noexcept;   // workers that sleep between jobs and join the large ones only (0.9.115; 0 with hyper-threading)
    int takeRenderTailSleeps() noexcept;                // idle workers sent to sleep because a job hung in its tail, since the last call (0.9.115)
    // Number of render worker threads in addition to the audio callback thread.
    // 0 = the callback thread renders alone; negative = automatic (one lane per
    // physical core). Message thread only; briefly suspends rendering.
    void setRenderThreadCount(int workers, bool force = false);   // force: rebuild the pool even at the same count (a new affinity, 0.8.140)
    void setRenderWorkerAffinityMask(juce::uint64 mask);         // Windows: the logical processors the render workers run on (0 = any; the performance cores of a hybrid CPU)
    // Longest control tick (MIDI/attack/release bookkeeping) since the last call, in ms.
    float takeMaxControlTickMs() noexcept { return maxControlTickMs.exchange(0.0f); }
    // Control work since the last call: ticks run, their total time in ms, voices started.
    void takeControlStats(int& ticks, double& totalMs, int& voicesStarted, float* phaseMaxMs = nullptr) noexcept
    {
        ticks = controlTickCount.exchange(0);
        totalMs = 1000.0 * (double)controlTickTicksTotal.exchange(0) / (double)juce::Time::getHighResolutionTicksPerSecond();
        voicesStarted = controlVoicesStarted.exchange(0);
        for (size_t i = 0; i < controlPhaseMs.size(); ++i)
        {
            const float ms = controlPhaseMs[i].exchange(0.0f);
            if (phaseMaxMs != nullptr) phaseMaxMs[i] = ms;
        }
    }
    // The worst render of one device block since the last call, as a share of
    // that block's duration (1.0 = the whole budget): what decides about dropouts.
    float takeMaxBlockLoad(int* routeIndex = nullptr) noexcept
    {
        if (routeIndex != nullptr) *routeIndex = maxBlockRoute.load(std::memory_order_relaxed);
        return maxBlockMs.exchange(0.0f);
    }
    double getLastBlockMs() const noexcept;   // the duration of the device block rendered last (the budget)
    // Diagnostics: force the scalar interpolation kernel even on SIMD CPUs.
    void setSimdDisabled(bool disabled) noexcept { simdDisabled.store(disabled); }
    bool isUsingSimd() const noexcept;
    static const char* simdKernelName() noexcept;     // the kernel this CPU gets: "AVX2", "SSE2", "NEON" or "scalar"
    const char* currentKernelName() const noexcept;   // ... or "scalar" while SIMD is switched off
    // The kernel switch of the Configuration Editor (0.8.124): the kernels this
    // build and CPU can run, by their setting names ("scalar", "sse2", "avx2",
    // "neon"; "auto" = what the CPU gets by default), and the override applied
    // to every block rendered from now on (-1 = automatic). kernelKindForName
    // gives -1 for "auto" and -2 for a name this computer cannot run.
    static juce::StringArray availableKernelNames();
    static int kernelKindForName(const juce::String& name) noexcept;
    static const char* kernelDisplayName(int kind) noexcept;   // "AVX2", "SSE2", "NEON", "scalar"
    static const char* automaticKernelName() noexcept;         // what "auto" renders with (ORGAN_KERNEL counted)
    static void setKernelOverride(int kind) noexcept;          // -1 (or any unavailable kind) = automatic
    static int getKernelOverride() noexcept;
    //==============================================================================
    // 0.9.168: the sample folders of the loaded organ retuned ON THE DISK ("--retune", EngineRetune.h). Every file
    // is resampled to the pitch "Equal at 440 Hz" plays it at with the selected temperament (mutations pure above
    // their key, a celeste with its undulation), plus a tenth of a cent; its loops go along with whole lengths; a
    // release takes its attack's ratio; the pipes the organ fills from their neighbours are written as files.
    // makeRetunePlan reads the loaded organ (what the program believes of every file), runRetune reads and writes
    // the files themselves - never the samples held in the memory (they may be stored at another rate or width).
    struct RetunePlan
    {
        struct Sound
        {
            juce::String file;             // the file's name in the rank's folder
            int note = -1;                 // the pipe (key) it is loaded on
            double pitch = std::numeric_limits<double>::quiet_NaN();         // MIDI semitones the program takes it for
            double pitchInFile = std::numeric_limits<double>::quiet_NaN();   // what its smpl chunk says
            int pitchSource = 0;           // Sample::pitchSource
            int layer = 0;                 // velocity layer (0 = the plain files)
        };
        struct Fill { int pipe = -1, source = -1, formantPct = 30; };
        struct Rank
        {
            juce::String stop, perspective;
            juce::File folder;
            int manual = 0, sampleOffset = 0;
            bool skip = false;
            juce::String skipWhy;
            double a1Hz = 0.0;
            float celesteBeats = 0.0f;
            float celesteLeftOut = 0.0f;        // the beats the program found and RetuneOptions::plainStops left out
            // 0.9.172 the voicing a written file can carry (RetuneOptions::bake), per pipe (key): the stop's volume +
            // its volume per key; its treble per key with the frequency that shelf starts at; and the stop's attack
            // gain with its two times (held, then faded back)
            juce::String ownerStop;             // the name of the stop the rank belongs to (the voicing is the stop's)
            std::array<float, 128> voicingDb{}, toneDb{}, toneStartHz{};
            float attackGainDb = 0.0f, attackHoldMs = 0.0f, attackFadeMs = 0.0f;
            std::array<float, 128> attackKeyMs{};   // 0.9.173 "Attack per key": < 0 the attack cut, > 0 the pipe speaks later
            std::bitset<128> attackChiffOff;        // 0.9.214: keys whose cut attack is written without its cut beginning
            float attackCutFadeMs = 20.0f;
            bool attackCutKeepsStart = true;        // 0.9.175: the cut beginning laid over the attack (a third in full, two thirds fading)
            std::array<double, 128> target{};   // per pipe: the pitch its files are brought to (MIDI semitones; NaN = none)
            std::array<float, 128> extra{};     // per pipe: undulation + temperament in cents (a filled pipe against its source)
            std::array<float, 128> undulation{};   // per pipe: the undulation's part of extra (cents)
            std::bitset<128> faulty;            // beyond "Replace pipes off by more than": left as they are
            std::vector<Sound> sounds;
            std::vector<Fill> fills;
        };
        std::vector<Rank> ranks;
        int method = 2;
        double releaseLength = 1.0, attackTiming = 0.5, releaseTiming = 0.55;
        bool keepLoudness = true, releaseLevelMatch = false;
        juce::String organ, temperament;        // for the report (set by the caller)
    };
    struct RetuneOptions
    {
        bool write = false;                     // false: everything is computed and reported, no file is touched
        bool bake = false;                      // 0.9.172 the voicing goes INTO the files: stop volume, volume and treble per key,
                                                // attack gain and time (a filled pipe: its own key's). The caller saves the organ under
                                                // another name with those values at zero - the configuration it loaded is never touched.
        juce::File reportFolder;
        juce::File onlyUnder;                   // when set: a folder outside it is refused (tests)
        double plusCents = 0.1;                 // a smpl fraction of exactly 0 is garbled by some programs
        double loopCents = 0.5;                 // the most a loop may ask of the pitch inside it for a whole length (measured on
                                                // 15 000 loops: 0.36 c at the most; at 0.05 c 75 loops were rounded, seams up to 16 dB worse)
        juce::StringArray plainStops;           // parts of stop or folder names: a celeste the program found there is NOT kept (a reed
                                                // that merely stood sharp of the flues on the day is no celeste)
        juce::StringArray leaveStops;           // parts of stop or folder names: these folders are left wholly as they are
                                                // (the user works on them himself) - not retuned, not filled
        // 0.9.197 "--retune-perspectives": nothing is brought to 440 Hz and nothing is filled or baked. The files of
        // one pipe in the perspectives of its stop (the same file name in each perspective's folder) are measured
        // against each other; a file that stands off the others by perspectiveCents or more is resampled to them
        // (its releases by the same ratio) and takes their smpl chunk. EVERY OTHER FILE STAYS AS IT IS (the user).
        bool perspectives = false;
        double perspectiveCents = 0.25;
        // 0.9.199: the smpl chunk is set by the SOUND when it stands chunkCents or more off it (in the chunk's own
        // terms: a chunk that names the lowest sounding harmonic of a mixture goes on naming that), the same chunk
        // in every perspective of the pipe. alignLayers ("--retune-perspectives-layers"): the velocity layers of a
        // key and the releases are brought to its plain file - the resynthesised one of a fine-tuned mixture - by
        // the lowest harmonic that sounds; without it every layer keeps its own tuning.
        // 0.9.201 (the user: a dry run of Leens would have written 2450 files for the chunk alone, three quarters
        // of them for 0.10-0.25 c): one limit for everything a perspective is touched for - the chunk is set from
        // a quarter of a cent on, as a file is moved; a velocity layer, detuned by nature, is brought to its plain
        // file only from layerCents (half a cent) on.
        double chunkCents = 0.25;
        bool alignLayers = false;
        double layerCents = 0.5;
    };
    struct RetuneResult
    {
        int folders = 0, attacks = 0, releases = 0, fills = 0, fillReleases = 0, unchanged = 0;
        int loops = 0, loopsRounded = 0, loopsLost = 0, loopsWorse = 0, withoutLoop = 0;
        int repaired = 0, skipped = 0, failed = 0;
        int baked = 0;                          // files (attacks, releases, filled pipes) that took the voicing in (0.9.172)
        // 0.9.197 the perspectives' run: pipes compared (a file name in the perspectives of one stop), files measured,
        // files whose smpl chunk alone was set, pipes left because the measures did not agree
        int pipesCompared = 0, filesMeasured = 0, chunksOnly = 0, uncertain = 0;
        int chunksBySound = 0, layersAligned = 0, releasesAligned = 0;     // 0.9.199
        bool cancelled = false;
        juce::String text;                      // the summary (also retune.txt of the report folder)
    };
    RetunePlan makeRetunePlan();
    RetuneResult runRetune(const RetunePlan& plan, const RetuneOptions& options, const std::function<bool(double, const juce::String&)>& progress);
    RetuneResult runPerspectiveRetune(const RetunePlan& plan, const RetuneOptions& options, const std::function<bool(double, const juce::String&)>& progress);   // 0.9.197, called by runRetune
    // Renders a synthetic signal through the scalar and every SIMD kernel of
    // this CPU, reports the largest difference, and benchmarks the kernel;
    // used by --selftest and --kerneltest.
    static juce::String runKernelSelfCheck();
    // What one thread renders: ns per voice and frame of the kernel alone, with
    // the sample in the cache and streaming from RAM (a buffer of ramBytes).
    struct KernelBenchmark
    {
        juce::String kernel;                          // the SIMD kernel measured (empty: scalar only)
        int blockFrames = 0;
        double nsCacheScalar = 0.0, nsCacheSimd = 0.0;
        double nsRamScalar = 0.0, nsRamSimd = 0.0;
        juce::int64 ramBytes = 0;                     // the buffer the RAM figures were taken on (0: not measured)
        double nsBest() const noexcept { return kernel.isEmpty() ? nsRamScalar : nsRamSimd; }
        juce::String describe() const;
    };
    static KernelBenchmark benchmarkKernel(int blockFrames, juce::int64 ramBytes);
    // The render pool since the last query: the route jobs, the lanes' busy time
    // against lanes x job wall time (utilisation), the device thread's own share.
    struct RenderPoolStats
    {
        int jobs = 0, lanes = 1; double laneUtilisation = 0.0, posterShare = 0.0, jobSeconds = 0.0;
        // The voice profile (while setVoiceProfiling is on): ns per voice and block
        // in the voice header (bookkeeping), the span logic, the kernels, the tone post-processing.
        juce::int64 profiledVoices = 0; double voiceHeaderNs = 0.0, voiceSpansNs = 0.0, voiceKernelNs = 0.0, voicePostNs = 0.0;
        double voiceUnpackNs = 0.0;   // unpacking the windows of packed samples (0.8.145; 0 without the option)
        // The device thread's profile (0.8.137, while setVoiceProfiling is on): ns per
        // route callback in its phases - the voices taken in, the pool (this thread's own
        // rendering, the wait for the other lanes with the hand-over), the mixing
        // around the pool (block context, shelf low-pass), the finished voices handed
        // back, the channel separation, the IR hand-over (of it: waiting for the
        // convolution task), the safety clip, the recording, the load statistics.
        juce::int64 routeCallbacks = 0;
        double routeTakeNs = 0.0, routePoolOwnNs = 0.0, routePoolWaitNs = 0.0, routeMixNs = 0.0, routeCompactNs = 0.0, routeSeparationNs = 0.0,
               routeReverbNs = 0.0, routeReverbWaitNs = 0.0, routeClipNs = 0.0, routeRecordNs = 0.0, routeStatsNs = 0.0;
        double routeTotalNs() const noexcept { return routeTakeNs + routePoolOwnNs + routePoolWaitNs + routeMixNs + routeCompactNs + routeSeparationNs + routeReverbNs + routeClipNs + routeRecordNs + routeStatsNs; }
        // The longest route callback since the last query and its parts (0.8.138): the
        // sound breaks on such a peak, never on the average - the averages of the
        // two-core laptops sat at a third of the period while the longest driver
        // callback took 87 % of it.
        double routeMaxTotalNs = 0.0, routeMaxOwnNs = 0.0, routeMaxWaitNs = 0.0;
        // The latest a worker joined a job after it opened (0.8.143): the wake-up
        // of a sleeping worker, which the poster renders alone meanwhile.
        double laneJoinDelayMaxNs = 0.0;
    };
    RenderPoolStats takeRenderPoolStats() noexcept;
    // Times the parts of every voice render (a few clock reads per voice): the
    // polyphony measurement switches it on for its run, off afterwards.
    void setVoiceProfiling(bool enabled) noexcept;
    // Output discontinuity detector (0.8.226): true when the first sample of this
    // block jumps from the last sample of the previous one by more than twelve times
    // the mean step of either block, above -74 dBFS, while the previous block was
    // sounding (its peak above -60 dBFS: a start out of silence is a start, not a
    // click - 22 voices beginning together on a silent route summed to 0.00026).
    // The state carries over between the blocks of one channel. Used after the pool
    // render and at the end of every route render, and by the device callbacks on
    // what goes to the driver.
    struct EdgeState { float last = 0.0f, inner = 0.0f, peak = 0.0f; bool valid = false; };
    static bool outputEdgeJump(const float* block, int n, EdgeState& state) noexcept;
    // The jumps counted since the last call, summed over the routes (the larger of
    // the two stages per route); detail names every route with its counts per
    // stage; noScratchLanes = render lanes that found no scratch buffer (they took
    // no voices - the others rendered them).
    int takeOutputDiscontinuities(juce::String& detail, int& noScratchLanes);

    void setWindModel(int sourceManual, float depthCents, float frequencyHz,
        float oscillations, float oscillationStrength, float baseSmoothingMs,
        uint8_t targetMask);
    void setManualTremulant(int manualIndex, bool enabled, float rateHz, float depthCents,
        float rankDriftDegrees);
    // 0.9.88: the other divisions this division's tremulant shakes as well (bit = division index; its own is implied).
    void setManualTremulantTargets(int manualIndex, int targetMask);
    // 0.9.150: the whole pitch of the pipes this tremulant shakes while it runs (-20..0 cents, default -1): a
    // running tremulant takes wind. Comes and goes with the tremulant's own fade.
    void setManualTremulantPitchDrop(int manualIndex, float cents);
    // 0.9.150: the steady part of the tremulant's harmonic filter (0..3 dB, default 0.5; every division): the
    // tone is that much darker all the time it runs, the dip ("harmonic filter") swings on top of it.
    void setTremulantShelfConstantDb(float db) noexcept;
    // 0.9.150: this division's tremulant plays the RECORDED samples of the stops that have them (their rows of the
    // second level) instead of the model; false = the model on the plain pipes for every stop. Switching it (or the
    // tremulant itself) under held keys crossfades the sounding pipes over.
    void setManualTremulantRecorded(int manualIndex, bool recorded);
    // WHICH tremulant plays a recording: the one that shakes the HOME division of its stop - whichever keyboard
    // plays the pipes (a transmission sounds through the home division: its swell, wind and tremulant). The
    // tremulant the recording names ("Tremmed by") first; another tremulant shaking that division plays it when it
    // runs at the recording's speed and no other recording of the stop names it (a stop moved to another division).
    // 0.9.159: a tremulant "runs at a recording's speed" within half a step of the rate sliders (0.1 Hz) - a measured
    // speed such as 6.25 Hz stands in a slider as 6.2 or 6.3, and +-0.011 Hz silenced the recording at the next touch.
    static constexpr float recordedSpeedTolerance = 0.051f;
    void setRecordingSpeed(Stop* recording, float hz);          // the speed of the tremulant it was recorded with
    bool recordingPlaysNow(const Stop* recording) const;        // 0.9.156: a key struck now sounds this recording
    bool recordingHasTremulant(const Stop* recording) const;    // false: no tremulant shaking its home division can play it as things stand
    // The rows of the second level changed (MainComponent::applyStopGroups): held keys are looked at again.
    void tremmedStopsChanged();
    // A stop that holds samples of its own or in a perspective rank (a recording that is not loaded holds none).
    static bool stopHoldsSamples(const Stop* stop) noexcept;
    // 0.9.150: one stop's samples out of / into the memory IN PLACE (a recorded tremulant's button) - see the .cpp.
    struct StopSampleLoad
    {
        Stop* stop = nullptr;
        juce::uint64 stopSerial = 0;                                  // Stop::serial of 'stop' when the job was made
        std::vector<std::pair<Stop*, std::unique_ptr<Stop>>> ranks;   // the live rank and its detached stand-in
        std::vector<juce::uint64> rankSerials;                        // Stop::serial of every live rank, in the order of 'ranks'
        juce::int64 frames = 0;                                       // what came into the memory
        double decodeMs = 0.0, lockMs = 0.0;                          // reading the files; the swap under the control lock (note starts wait that long)
        bool memoryShort = false;                                     // stopped: the memory reserve was reached
    };
    bool stopSamplesInMemory(const Stop* stop) const;                 // any rank of it holds samples (wanted or not)
    void setStopSamplesWanted(Stop* stop, bool wanted);               // "unloaded" marks; true only where the samples are still there
    bool freeStopSamplesIfSilent(Stop* stop, bool endItsVoices);      // true = freed (or nothing to free); false = a voice still reads them
    std::shared_ptr<StopSampleLoad> prepareStopSampleLoad(Stop* stop);        // message thread; nullptr = nothing to load
    bool runStopSampleLoad(const std::shared_ptr<StopSampleLoad>& job);       // any other thread: decode, then swap in
    std::vector<juce::String> getPerspectivesForManual(int manualIndex) const;
    // 0.9.87 (#238): the perspectives the division's Stop List table names (folders under a label), set by
    // MainComponent at every route rebuild - a perspective whose ranks a cancelled or memory-limited load left out
    // keeps its route (and its audio settings) like a loaded one; an empty division with a table shows the table's
    // perspectives, not "default".
    void setConfiguredPerspectives(int manualIndex, std::vector<juce::String> names);
    std::array<std::vector<juce::String>, maxManuals> configuredPerspectives;
    void setStopEnabled(Stop* stop, bool enabled);
    void setRankEnabled(Stop* logicalStop, Stop* rank, bool enabled);
    // Transmissions (see Stop::Transmission). 'index' addresses stop->transmissions.
    // All message thread only; pipes that no key holds any more get their normal
    // release, pipes still held through another route keep sounding.
    void setTransmissionEnabled(Stop* stop, int index, bool enabled);
    // Transposition of a transmission in semitones (-24..24). Applied at once:
    // its sounding pipes are released and the held keys restart with the new shift.
    void setTransmissionShift(Stop* stop, int index, int semitones);
    // 0.9.161: the own switch of a row of a stop folder - a stop indented under the folder, or a transmission
    // indented under it (Stop::folderRowOn, Transmission::folderRowOn). Held keys start or end its pipes.
    void setFolderRowOn(Stop* stop, bool on);
    void setTransmissionFolderRowOn(Stop* stop, int index, bool on);
    // Every transmission indented under a stop folder takes "its folder is on AND its own switch is on" as its
    // 'enabled' (a folder that is not here: its own switch alone). After a folder's button, a list replaced, a load.
    void syncFolderTransmissions();
    // Volume of a transmission relative to the parent stop (-10..10 dB). A pipe
    // held through several routes sounds at the loudest one; when that route
    // lets go, the volume glides to the next loudest over the division's wind
    // sag lag without interrupting the sound.
    void setTransmissionDb(Stop* stop, int index, float db);
    // Per-key voicing of a transmission (dB for the key played), on top of its dB.
    void setTransmissionKeyDb(Stop* stop, int index, int key, float db);
    // Missing pipes (beyond a rank's compass, gaps inside it) are filled from
    // neighbouring pipes taken as a group of this many adjacent pipes (1..12),
    // transposed by the group's width; the group repeats for further pipes.
    // 12 keeps every pitch class on its own pipe an octave away.
    void setFillGroupSize(int pipes);
    int getFillGroupSize() const noexcept { return fillGroupSize.load(std::memory_order_relaxed); }
    // Fill map of one rank for the pipes [needLow, needHigh] (beyond the compass
    // in groups of groupSize; a last, smaller group takes the outermost pipes with
    // the smallest possible transposition; gaps inside from both sides).
    static void computeFilledPipes(Stop* rank, int groupSize, int needLow = 0, int needHigh = 127,
        const std::bitset<128>* disabledPipes = nullptr, bool keepExisting = true);   // keepExisting: pipes filled before keep their source
    // Switches a pipe of a stop off or on (voicing checkbox). Off: the pipe is
    // never played or filled again; the anti-alias copies of an extension are
    // freed, a real pipe keeps its samples in RAM. On: it plays again at once
    // (fill map recomputed). Message thread only.
    void setPipeEnabled(Stop* stop, int pipe, bool enabled);
    // Velocity layer "_NNN" (files for key velocities up to NNN) on or off in the
    // stop's voicing: off, those velocities play the next layer up or the plain
    // samples. maxVelocity 128 = the plain samples themselves ("_128"): off, the
    // velocities above the highest file layer play the highest enabled layer.
    void setVelocityLayerEnabled(Stop* stop, int maxVelocity, bool enabled);
    // A key of one transmission on or off (its own voicing row): the stop's own
    // pipes and its other transmissions are not affected. Message thread only.
    void setTransmissionKeyEnabled(Stop* stop, int index, int key, bool enabled);
    // Resampling of filled pipes (a neighbour's sample played at another pitch):
    // 0 = linear interpolation (as every other voice), 1 = cubic (Hermite)
    // interpolation for these voices, 2 = cubic plus an anti-alias low-pass copy
    // of the source for pipes transposed upwards (built per filled pipe only,
    // when needed). Real pipes are never touched. Message thread only.
    void setTransposeQuality(int quality);
    int getTransposeQuality() const noexcept { return transposeQuality.load(std::memory_order_relaxed); }
    // How a filled pipe gets its pitch: 0 = resampling (pitch and length change
    // together, the anti-alias copies above), 1 = pitch shift with the length kept
    // (Signalsmith Stretch, copies of every filled pipe's attacks and releases built
    // in the background, played at unity). Changing it rebuilds the copies.
    void setTransposeMethod(int method);
    int getTransposeMethod() const noexcept { return transposeMethod.load(std::memory_order_relaxed); }
    // Pitch shift method: a release copy's duration as a share of its source's
    // (0.25..2, default 1). The resampling alone would make a release shifted
    // down two octaves four times as long and one shifted up a quarter; the
    // room decay is laid out again to this length instead (the pipe's own stop
    // transient at the start stays as resampled). Changing it rebuilds the release copies.
    void setTransposeReleaseLength(float share);
    // Method 2 ("timing kept"): how much of the length change the resampling made
    // is given back to the attack (before the first loop) and to the release,
    // 0..1: 0 = as resampled (two octaves down: four times as long), 1 = the
    // source's duration, 0.5 = half way on a logarithmic scale (twice as long).
    // Done by correlated overlap-add (WSOLA with windows of three periods of the
    // copy's pitch); the loops are never touched. Changing them rebuilds the copies.
    void setTransposeAttackTiming(float share);
    float getTransposeAttackTiming() const noexcept { return transposeAttackTiming.load(std::memory_order_relaxed); }
    void setTransposeReleaseTiming(float share);
    float getTransposeReleaseTiming() const noexcept { return transposeReleaseTiming.load(std::memory_order_relaxed); }
    // Every pitch-shift method: a release copy is played from this many milliseconds
    // in (0..300, default 50) - the resampling and the vocoders leave their worst at
    // a release's start. Applied at playback: nothing is rebuilt.
    void setTransposeReleaseTrim(float milliseconds);
    float getTransposeReleaseTrim() const noexcept { return transposeReleaseTrimMs.load(std::memory_order_relaxed); }
    // Optional: a release copy played at the level relation the source's release has
    // to the source's sustain (Sample::releaseLevelGain, measured when the copy was
    // built). Applied at playback: nothing is rebuilt.
    void setTransposeReleaseLevelMatch(bool enabled);
    bool getTransposeReleaseLevelMatch() const noexcept { return transposeReleaseLevelMatch.load(std::memory_order_relaxed); }
    float getTransposeReleaseLength() const noexcept { return transposeReleaseLength.load(std::memory_order_relaxed); }
    // Pitch shift method: how far the spectral envelope (the formants) follows the
    // pitch, 0..1, per stop (Stop::formantFollow) and per transmission for the
    // pipes only it asks for. The harmonics of a shifted copy move to the new
    // pitch; the envelope is kept in place (0) or moved along by this share of
    // the shift downwards (0.5: a pipe shifted -24 gets its envelope 12
    // semitones lower; 1: plain transposition); upwards the share is 0.3 more.
    // A pipe is one copy: when the stop's own compass holds it, the stop's value;
    // otherwise the first transmission (in the stop's list) whose shifted
    // compass holds it - two transmissions asking for the same pipe share that copy.
    // A change retires the copies of the pipes concerned and builds them again.
    static constexpr float defaultFormantFollow = 0.3f;
    void setStopFormantFollow(Stop* stop, float share);
    void setTransmissionFormantFollow(Stop* stop, int index, float share);
    float formantFollowForPipe(const Stop* stop, int pipe) const;   // whose setting a pipe of the stop (or its ranks) is built with
    // Pitch shift method: a copy is brought to the loudness (RMS) of its source.
    void setTransposeKeepLoudness(bool keep);
    bool getTransposeKeepLoudness() const noexcept { return transposeKeepLoudness.load(std::memory_order_relaxed); }
    // Loop splice of the filled pipes' copies: 0 = the ordinary 50 ms, otherwise
    // this share of each loop's length. Applied to the existing copies at once.
    void setCopyLoopCrossfade(float fraction);
    float getCopyLoopCrossfade() const noexcept { return copyLoopCrossfade.load(std::memory_order_relaxed); }
    static void applyCopyLoopCrossfade(Sample& sample, double fraction);
    // How many copies (over the stop's ranks and folder trees) are missing for the current method.
    int countMissingCopies(Stop* stop, juce::String* detail = nullptr);   // detail: per-set counts (diagnostics)
    // Cache of the generated copies on disk (a Configuration Editor option): one
    // file per rank and folder tree in 'directory'. A copy whose build parameters
    // and source sample match is read from the file instead of being computed;
    // every build writes its set. The build parameters are part of the file name
    // (sets built with other settings stay beside it) and a copy's "formants
    // follow" value is in its record: nothing is ever emptied by a change of a
    // setting, only "Empty the cache" (clearCopyCache) deletes the files.
    void setCopyCache(bool enabled, const juce::File& directory);
    bool isCopyCacheEnabled() const noexcept { return copyCacheEnabled.load(std::memory_order_relaxed); }
    juce::File getCopyCacheDirectory() const { return copyCacheDir; }
    void clearCopyCache();            // deletes the cache files (the builds are paused meanwhile)
    int removeCopyCacheFilesOfUnloadedRanks();   // deletes the files of ranks not loaded now (other configurations, gone folders); how many
    void exportCopiesToCache();       // writes the copies already built (a worker); done by setCopyCache when switched on
    int pendingBackgroundWorkers() const noexcept { return backgroundBuilds.load(std::memory_order_acquire); }   // builds and exports launched and not finished
    // After loading: every stop that misses copies and has no build queued gets a
    // background build (the loader does not build; the stops exist only after the commit).
    void launchCopyBuilds();
    // While "Compiling the Stop List" runs, no copy build is launched: the voicing
    // state alone would launch dozens, and every later step that needs the build
    // lock (a pipe switched off, a transmission ...) would wait for the running
    // pipe. The stops just remember that their copies are missing;
    // launchCopyBuilds (the last step) lifts the hold and launches them all.
    void holdCopyBuilds();
    // The stops an unload removes are freed on a thread of their own (0.8.184): 23 GB
    // in 150 000 packed vectors held the message thread 11 s per organ, the window
    // dead - "the load waits for the filled pipes". A load waits for that free
    // before it counts memory (the loader thread, with a status line).
    void waitForRemovedStopsFreed();
    bool removedStopsBeingFreed() const noexcept { return removedStopsFreeing.load(std::memory_order_acquire) > 0; }
    void freeRemovedStopsNow();        // frees them on the calling thread (the loader, its window up), one at a time (0.8.185)
    bool hasRemovedStops() const;
    // Load Configuration unloads every division in turn: between the unloads no build
    // of the old organ is launched again by a BuildPause's end - the next unload
    // would interrupt it (and a partial cache file be written for a stop about to go).
    void setRelaunchHeld(bool held) noexcept { relaunchHeld.store(held, std::memory_order_release); }
    // The loading dialog's Cancel (0.8.139): the loading stops at the next stop (or
    // 32 files), the instrument is built from the stops loaded so far, the rest
    // is named in the message like a memory stop.
    void cancelLoading() noexcept { loadCancelRequested.store(true, std::memory_order_relaxed); }
    bool copyBuildsHeld() const noexcept { return buildsHeld.load(std::memory_order_acquire); }
    // A safety net for the UI's timer: builds that ended before their last pipe and
    // were not launched again (whatever the reason) are launched now. Returns how many.
    int resumeIncompleteCopyBuilds();
    void rememberCopyRoom();   // 0.9.123: what the built copies of every loaded rank hold, for the memory room of the next load
    juce::StringArray takeCopyBuildsStoppedForMemory();   // 0.9.123: the stops whose copies of filled pipes the memory stopped (for the Messages)
    // Takes the build lock without stalling the caller for a whole stop's build:
    // the running build stops at its next pipe (a second at most), the operation
    // runs, then the pending builds are launched again. For the message thread
    // (and the self-test: nothing touches a stop's copies without it).
    struct BuildPause
    {
        explicit BuildPause(SamplerEngine& e);
        ~BuildPause();
        SamplerEngine& engine;
    };
    int64_t copyCacheBytes() const;   // the size of the cache files on disk
    std::atomic<int> copyCacheHits{ 0 }, copyCacheWrites{ 0 };   // pipes read from the cache, set files written (statistics)
    // Builds (or refreshes) the anti-alias copies of a stop's filled pipes; no-op
    // below quality 2. Filtering runs without the control lock; voices play the
    // plain source until a copy exists. 'background' runs it on a worker thread
    // (message-thread callers), the loader thread calls it directly.
    void buildAntiAliasCopies(Stop* stop, bool background = false);
    // Adds a switched-off transmission into 'manual'; returns its index.
    int addTransmission(Stop* stop, int manual, int shift = 0);
    // Removes a transmission (switching it off first). Later indices move down by one.
    void removeTransmission(Stop* stop, int index);
    // Replaces the whole list (loading a state): everything is switched off
    // first, then the entries flagged enabled are switched on.
    void replaceTransmissions(Stop* stop, std::vector<Stop::Transmission> list);
    // Footage of a stop in semitones above its keys (0 = 8'): from the smpl
    // analysis when available, else from the footage written in its name.
    static int stopFootageSemitones(const Stop* stop);
    // The footage the files sound at on their own numbers - before the stop's
    // transposition (the base the Transposition box counts from: "0 -> 8' (as
    // the original)"; the measured footage holds the transposition already).
    static int untransposedFootageSemitones(const Stop* stop);
    // The name without its footage ("Prestant 8" -> "Prestant"): the Hauptwerk
    // import's aliases, so the footage shown follows the transposition (0.8.158).
    static juce::String nameWithoutFootage(const juce::String& name);
    // A footage glued to the word ("Quinta3", "Quint113", "Flauta8" - folder names) spelt out as
    // "Quinta 2 2/3'" for the captions (0.9.63); mixture words ("Cornetbas3" = ranks) and anything
    // else stay as they are. Never used for the tuning or the automatic transposition.
    static juce::String ungluedFootageName(const juce::String& name);
    // The name with its footage token replaced by the label of 'semitones'
    // (appended when the name has none); a division prefix is skipped.
    static juce::String nameWithFootage(const juce::String& name, int semitones);
    // The pure (just) ratio of a semitone class 0..11 (0.8.159): the footage name
    // and the pure retune of a transposition outside the harmonic footages.
    static int justIntervalNumerator(int semitoneClass);
    static int justIntervalDenominator(int semitoneClass);
    // The voicing's One-shot switch: -1 = by the patterns, 0 off, 1 on.
    void setStopOneShot(Stop* stop, int manual);
    // The voicing's release crossfade multiplier (0.9.62): new releases take it.
    void setStopReleaseCrossfade(Stop* stop, float factor);

    // 0.9.127 THE NOISES (key action, drawknobs, couplers, tremulant, blower, calcant, rossignol, zimbelstern ...).
    // A noise is one or more files (the variants) started by an event and played as they are - no tuning, wind,
    // tremulant or swell - through the route of its division and perspective. kind / edge / ref:
    //   "keys"          on | off     manual + note: the key's press / release (keyNoise)
    //   "stop"          on | off     ref "<division>|<stop name>"; an empty ref = a FREE drawknob noise, given
    //                                (always the same one) to a button that has none - a transmission, an extension
    //   "coupler"       on | off     ref = the coupler's id (empty = free, as above)
    //   "tremulant"     on | off     ref = the division: its drawknob;  "tremulantRun" held: while it runs
    //   "button"        on | off | held   ref = its name: a button of its own (blower, calcant, rossignol ...)
    // "held" loops while its trigger is on and ends with its release file; "on" / "off" are whole one-shots.
    // group: what ties the perspectives of ONE free drawknob noise together (its file name). For "tremulantRun" the
    // MACHINE (0.9.202): the sounds of one group on several divisions' tremulants are one machine - it sounds once,
    // begun by the first of those tremulants that runs and ended when the last of them stops.
    // The stops', transmissions' and tremulants' switches make their noises by themselves (setStopEnabled ...);
    // the keys, the couplers and the buttons are told by the caller. Nothing sounds until setNoisesArmed(true)
    // (a load, a registration applied at a load: no clicks).
    struct NoiseSpec
    {
        juce::String kind, edge, ref, perspective, group;
        juce::String unit;                                          // the caller's own note (its unit of noise); the engine does not read it
        int manual = -1, note = 60;
        float gainDb = 0.0f;
        juce::StringArray files, releaseFiles;
    };
    juce::String loadNoises(const std::vector<NoiseSpec>& specs);   // decodes the files (call it from a background thread), replaces the set; returns a summary
    void clearNoises();
    static bool fileHasLoop(const juce::File& file);                // a loop in the file's smpl chunk (the folder reading: a held noise or a click)
    // 0.9.146: where the release begins inside a file that holds its own loop (a noise whose release is the tail of
    // the same file - Altenbruch's Cimbelstern and blower): the LAST cue marker in time when it lies after the last
    // loop's end, else the frame after that loop's end; -1 for a file without a loop. In the FILE's frames.
    static int64_t releaseStartInFile(const juce::File& file, std::shared_ptr<juce::MemoryBlock> data = nullptr, int64_t* framesInFile = nullptr);
    void noiseHousekeeping();                                       // once a second: frees replaced sets, restarts a held noise a panic ended
    int noiseSoundCount() const;
    bool hasNoiseFor(const juce::String& kind, const juce::String& ref) const;
    void keyNoise(int manualIndex, int midiNote, bool down) noexcept;   // any thread
    void noiseEvent(const juce::String& kind, const juce::String& ref, bool on, int contextManual = -1);
    void setNoisesEnabled(bool enabled);
    bool getNoisesEnabled() const noexcept { return noisesEnabled.load(std::memory_order_relaxed); }
    void setNoiseVolumeDb(float db) noexcept;
    // The level of every sound on top of its own (the unit's volume x its perspective's; 0 = the unit is off), in the
    // order of the specs given to loadNoises; a sounding held noise follows at once.
    void setNoiseGains(const std::vector<float>& gains);
    void silenceNoises();                                           // PANIC: every noise ends and none starts again by itself
    void setNoiseVoicing(const std::vector<std::pair<bool, float>>& voicing);   // per sound: played once instead of looping; the release crossfade factor
    void setNoiseAssignments(const std::map<juce::String, juce::String>& assigned);   // "<kind>|<ref>" -> the free drawknob noise that button has
    bool takeNoiseAssignments(std::map<juce::String, juce::String>& assigned);        // true: a new one was dealt since the last call
    juce::StringArray freeNoiseGroups() const;                      // the free drawknob / coupler noises, by their group (file) names
    std::atomic<bool> noiseFreeRandom{ false };                     // a button without a noise of its own takes a RANDOM free one at every press
    void setNoisesArmed(bool armed) noexcept { noisesArmed.store(armed, std::memory_order_relaxed); }
    // The footage the stop's caption shows (written in its name or alias, else the
    // measured one that displayName() appends, else the smpl footage): the base
    // for the footage of its transmissions, so both agree.
    static int displayedFootageSemitones(const Stop* stop);
    // Footage written in a stop name ("Quinte 2 2/3'" -> 19); false if none.
    static bool footageFromName(const juce::String& name, int& semitones);
    // Short footage caption ("2 2/3'") without the interval in brackets.
    static juce::String footageLabel(int semitones);
    // Name of a stop's transmission shifted by 'shift' semitones: the footage in
    // the name is replaced ("Principal 8'" -> "Principal 16'" for -12).
    static juce::String transposedStopName(const Stop* stop, int shift);
    // The mark a transmission's caption ends with: " (Ext.)" when it plays in the
    // stop's own division (an extension, usually at another footage), " (Trsm.)"
    // when it plays in another division (at any footage).
    static juce::String transmissionSuffix(const Stop* stop, const Stop::Transmission& t);
    // The automatic caption of a transmission: the transposed stop name plus the mark.
    static juce::String transmissionCaption(const Stop* stop, const Stop::Transmission& t);
    // Deviation (cents) of the pure harmonic at this footage offset from equal
    // temperament: +1.955 for fifths (2 2/3'), -13.686 for thirds (1 3/5'), 0 for octaves.
    static double pureDeviationCents(int semitones);
    void setGlobalPitchCents(float cents);
    void setManualRandomTuningAllowed(int manualIndex, bool allowed);
    void setManualPipeCouplingAllowed(int manualIndex, bool allowed);
    void setStopRandomPitchError(Stop* stop, float cents, bool regenerate = true);
    // Tuning to a1 = 440 Hz equal temperament from the recorded smpl pitches
    // (footages, fifths, thirds and breaks are kept; only diapason and the
    // recorded temperament are removed). Message thread only.
    void setStopTuneTo440(Stop* stop, bool enabled);
    // Global "equal temperament at a1 = 440 Hz": every stop (also stops loaded
    // later) is normalised from its smpl pitches. Message thread only.
    void setAllStopsTuneTo440(bool enabled);
    bool getTuneAllTo440() const noexcept { return tuneAllTo440; }
    // Temperaments as absolute cents per pitch class (C..B): the selected target
    // and the samples' base table. A rank whose recorded temperament was measured
    // retunes from that measurement; a rank normalised to 440 Hz retunes from
    // equal temperament; every other rank retunes from the base table.
    void setTemperaments(const std::array<float, 12>& selectedCents, const std::array<float, 12>& baseCents);
    // Celeste: beats per second against an in-tune rank at the a1 key (sign =
    // sharp/flat). Beats grow with pitch so that the top of the compass beats
    // twice as fast as the bottom; the detune in cents is clamped to +-30.
    // Only effective together with the 440 Hz tuning. Message thread only.
    void setStopUndulation(Stop* stop, float beatsAtA1);
    // How much faster the top of a celeste's compass beats than its bottom
    // (default 4). Recomputes every undulating stop. Message thread only.
    void setUndulationBeatRatio(float ratio);
    float getUndulationBeatRatio() const noexcept { return undulationBeatRatio.load(std::memory_order_relaxed); }
    // Exchanges the stops of two divisions (every stop with its ranks, voicing
    // and transmissions; transmissions into either division move with it), as
    // if their folders had been swapped. The divisions keep their own settings
    // (tremulant, swell, wind, couplers, MIDI, audio). Message thread only.
    void swapDivisions(int a, int b);
    // Stop pool: release / reload the samples of a stop (and its perspective
    // ranks). Message thread only; reloading decodes synchronously.
    void unloadStopSamples(Stop* stop);
    void reloadStopSamples(Stop* stop, bool evenIfLoaded = false);
    // "Files vs keys" of a loaded stop (0.8.155): the offset set on the stop and
    // its ranks, their samples decoded again on their keys, the fills rebuilt.
    void setStopSampleOffset(Stop* stop, int offset);
    // Stops (per division, by name) whose samples are not loaded at all while
    // they sit in the stop pool. Consulted by the loaders.
    void setPooledStopNames(std::map<int, std::set<juce::String>> names);

    // Only call from the message thread. Division loads are committed on the
    // message thread, so the list is stable for GUI code.
    juce::OwnedArray<Stop>& getStops() { return stops; }
    const juce::OwnedArray<Stop>& getStops() const { return stops; }

    void setReleaseFadeOutMs(float ms) { releaseFadeOutMs.store(juce::jlimit(1.0f, 2000.0f, ms)); }
    void setReleaseFadeInMs(float ms) { releaseFadeInMs.store(juce::jlimit(0.0f, 2000.0f, ms)); }
    // Key velocity on a rank without velocity layers: the start fade-in at the
    // lowest velocity (default 100 ms), linearly down to none at the full-strike
    // velocity (velocityFullFrom, default 80 - 0.8.196; 127 before): from there up
    // every stroke is a full one.
    void setVelocityFadeInMs(float ms) { velocityFadeInMs.store(juce::jlimit(0.0f, 500.0f, ms)); }
    float getVelocityFadeInMs() const noexcept { return velocityFadeInMs.load(std::memory_order_relaxed); }
    void setVelocityFullFrom(int velocity) { velocityFullFrom.store(juce::jlimit(2, 127, velocity)); }
    int getVelocityFullFrom() const noexcept { return velocityFullFrom.load(std::memory_order_relaxed); }
    // Velocity layers (0.8.192, the user's option): an unticked "_128" (the plain files)
    // never plays - a key with no ticked layer stays silent. Off by default: the plain
    // files play when no ticked layer has the note (no gaps).
    void setVelocityPlainStrict(bool strict) { velocityPlainStrict.store(strict); }
    // 0.9.70: the pitch of every pipe measured from its sound at the load (the smpl chunk checked, a missing one
    // replaced); off = the smpl chunk alone, as before.
    void setMeasurePipePitch(bool on);
    bool getVelocityPlainStrict() const noexcept { return velocityPlainStrict.load(std::memory_order_relaxed); }
    // ... and the chiff blunted by an extra high-shelf cut at the start: this many dB
    // at the lowest velocity (default 9), opening to nothing over velocityShelfMs (default 180).
    void setVelocityShelfDb(float db) { velocityShelfDb.store(juce::jlimit(0.0f, 24.0f, db)); }
    float getVelocityShelfDb() const noexcept { return velocityShelfDb.load(std::memory_order_relaxed); }
    void setVelocityShelfMs(float ms) { velocityShelfMs.store(juce::jlimit(5.0f, 1000.0f, ms)); }
    float getVelocityShelfMs() const noexcept { return velocityShelfMs.load(std::memory_order_relaxed); }
    void setReleaseScalingDb(float db);
    void setAttackMinimumMs(float ms) { attackMinimumMs.store(juce::jlimit(0.0f, 500.0f, ms)); }
    void setAttackMinimumDelayMs(float ms) { attackMinimumDelayMs.store(juce::jlimit(0.0f, 500.0f, ms)); }

    // Compatibility for GUI code that used to guard stop edits.  The audio
    // thread only tries this lock, so holding it from the GUI never blocks audio.
    juce::CriticalSection& getLock() const { return controlLock; }

    static int extractMidiFromFilename(const juce::String& filename);
    // The velocity layer of a sample file: "_NNN" (two or three digits, 1..127) at
    // the end of the name, after the key and an optional note name ("060-C4_070.wav"
    // -> 70). -1 when the name has none (the plain sample, for every velocity above).
    static int extractVelocityLayerFromFilename(const juce::String& filename);
    // "8'", "2 2/3' (fifth)", "1 3/5' (third)" ... for a footage in semitones above the key.
    static juce::String footageName(int semitones);
    static int extractReleaseHoldMs(const juce::String& folderName);

    // Default folder-name pattern lists: used when the program starts without
    // saved lists, when a saved list is empty and after a Global Reset.
    // One-shot stops: percussion and bells play once, however long the key is held ("Celesta" is the keyboard instrument, "Celeste" a rank of strings - not matched).
    static std::vector<juce::String> defaultOneShotPatterns() { return { "Chiff", "Chimes", "Tubular", "Celesta", "Harp", "Glockenspiel" }; }
    // Folders a tree scan never loads: "trem" anywhere, names ending in "_tr", and "output" (the summed/harmonic renderings some sets keep under a rank, "outputsum"/"outputharm").
    // 0.9.35 (the user): "Traktur" (the action-noise folders "Traktura - manual HW - on") and "mustr" (a producer's sample folders) too.
    static std::vector<juce::String> defaultIgnoredPatterns() { return { "output", "Traktur", "mustr" }; }   // 0.9.150: no "trem", "*_tr" (see isTremulantPattern)
    // Folder-name patterns: no star = anywhere in the name, "*x" = the name ends
    // in x, "x*" = it starts with x; case-insensitive, underscores count.
    static bool folderNameMatchesPattern(const juce::String& folderName, const juce::String& pattern);
    static std::vector<juce::String> defaultPerspectivePatterns() { return { "Direct", "Diffuse", "Rear" }; }

    void setOneShotPatterns(const std::vector<juce::String>& patterns);
    void updateOneShotFlags();
    const std::vector<juce::String>& getOneShotPatterns() const { return oneShotPatterns; }
    void setIgnoredPatterns(const std::vector<juce::String>& patterns);
    static bool isTremulantPattern(const juce::String& pattern);   // 0.9.150: "trem", "*_tr", "*trrp" ... - never kept in the list
    const std::vector<juce::String>& getIgnoredPatterns() const { return ignoredPatterns; }
    bool isIgnoredFolderName(const juce::String& folderName) const;
    void setPerspectivePatterns(const std::vector<juce::String>& patterns);
    // The user's rule (11 Dec 2026): a prefix without a single letter ("02-", "3_") is a number, never a
    // perspective - it takes every folder that begins with it. Whatever brings one loses it here.
    static bool barePerspectivePrefix(const juce::String& prefix);
    static std::vector<juce::String> perspectiveLinesWithoutBarePrefixes(const std::vector<juce::String>& lines, juce::StringArray* dropped = nullptr);
    // An alias for a stop from the bare name of its sample folder (no parent
    // folders, no perspective prefix, the footage with its foot mark): what the
    // Stop List's "Aliases from folders" fills in where no alias is set.
    juce::String folderStopAlias(const juce::File& folder) const;
    const std::vector<juce::String>& getPerspectivePatterns() const { return perspectivePatterns; }
    // The order of the perspectives everywhere (0.8.231): "default" first, then the lines of
    // the perspective patterns in their order, then names no line knows (natural order). The
    // Stop List columns, the voicing row's boxes and the audio tabs of the Divisions dialog follow it.
    int perspectiveOrderIndex(const juce::String& name) const;
    static std::vector<juce::String> perspectiveLinesInDefaultOrder(std::vector<juce::String> lines);   // 0.9.147: "Label;prefix" lines sorted by their label's default place
    static int defaultPerspectiveRank(const juce::String& name);    // 0.9.147: Dry 0, Semi-Dry 1, Front 2, default 3, Direct 4, Diffuse 5, Distant 6, others 7, Rear 8, auxiliary 9
    void sortPerspectives(std::vector<juce::String>& names) const;

    struct Impl;

private:
    std::unique_ptr<Impl> impl;
    mutable juce::CriticalSection controlLock;
    juce::OwnedArray<Stop> stops;
    juce::OwnedArray<Stop> removedStops;          // unloaded stops awaiting their free on a thread (0.8.184)
    mutable juce::CriticalSection removedStopsLock;
    std::atomic<int> removedStopsFreeing{ 0 };   // free threads running
    std::atomic<bool> relaunchHeld{ false };     // setRelaunchHeld: no relaunch of pending builds between the unloads of a load
    void freeRemovedStopsLater();

    std::atomic<int> currentPolyphony{ 0 };
    std::atomic<int> peakPolyphonyDisplay{ 0 }, peakPolyphonyMeasured{ 0 };
    void storePolyphony(int voices) noexcept
    {
        currentPolyphony.store(voices, std::memory_order_relaxed);
        for (auto* peak : { &peakPolyphonyDisplay, &peakPolyphonyMeasured })
        {
            int known = peak->load(std::memory_order_relaxed);
            while (voices > known && !peak->compare_exchange_weak(known, voices, std::memory_order_relaxed)) {}
        }
    }
    std::atomic<int> maxPolyphony{ 30000 };
    std::atomic<float> renderLoad{ 0.0f };
    std::atomic<float> deviceCallbackLoad{ 0.0f };
    std::array<std::atomic<float>, 8> renderThreadLoads{};
    std::array<std::atomic<int>, 8> renderThreadRoutes{};
    std::atomic<int> renderThreadLoadCount{ 0 };
    std::atomic<float> maxControlTickMs{ 0.0f };
    std::array<std::atomic<float>, 4> controlPhaseMs{};   // longest reclaim / MIDI / pending / stale-route phase
    std::atomic<int> controlTickCount{ 0 }, controlVoicesStarted{ 0 };
    std::atomic<int64_t> controlTickTicksTotal{ 0 };
    std::atomic<float> maxBlockMs{ 0.0f };
    std::atomic<int> maxBlockRoute{ -1 };
    std::atomic<bool> simdDisabled{ false };
    std::atomic<float> harmonicSwellDb{ 8.0f }, harmonicWindDb{ 2.0f }, harmonicTremulantDb{ 4.0f };
    // 1 - 10^(-db/20): the shelf's high-frequency loss per modulator
    std::atomic<float> harmonicSwellMix{ 0.60189f }, harmonicWindMix{ 0.20567f }, harmonicTremulantMix{ 0.36904f };
    std::atomic<float> harmonicTremulantConstantMix{ 0.05593f };   // 0.9.150: 0.5 dB (1 - 10^(-0.5/20)), the steady part of the tremulant's filter
    std::atomic<float> windLevelDbPerCentValue{ 0.2f };
    std::atomic<float> windOctaveRatioValue{ 1.3f };
    std::atomic<float> tremulantLevelDbPerCentValue{ 0.187f };
    std::atomic<float> tremulantShelfPhaseTurns{ 0.25f };
    std::atomic<float> windOneStopShare{ 0.2f }, windOnePipeShare{ 0.5f }, windTwoPipesShare{ 0.5f };
    std::atomic<float> releaseCutPercent{ 100.0f };
    std::atomic<float> releasePlayedFromMs{ 0.0f };   // 0.8.227: every release starts this far into its file
    std::atomic<bool> outputDiscontinuityDetector{ true };   // 0.8.227: the detector of 0.8.226 switchable
    std::atomic<float> toneStartHz{ 1800.0f };   // per-key tone shelf: start of the transition band
    std::atomic<float> sincKernelFromHz{ defaultSincKernelFromHz() };   // the sinc playback kernel from this sounding fundamental up (0.8.164; the default by CPU, 0.8.218)
    std::atomic<float> retuneLimitCents{ 200.0f };    // a pipe further off its key than this is faulty: off, filled from the neighbours (0.8.165)
    std::atomic<float> retuneLimitRaisedTo{ 0.0f };   // 0.9.218: see takeRaisedRetuneLimit
    juce::String retuneLimitRaisedWhy;                // written with the control lock held, read with it
    std::atomic<float> diapasonRangeSemitones{ 2.0f };   // 0.9.214: the organ's pitch is looked for this far from 440 Hz
    std::atomic<float> mistuneCorrectCents{ 50.0f };  // a pipe off its rank by more than this is pulled to its key without the 440 mode (0.9.10; 0 = never)
    std::atomic<float> couplingLeftPercent{ 20.0f };  // 0.9.56: the share of a pipe's detune the coupling leaves (a random share 0..this)
    std::atomic<float> pipeDetunePercent{ 100.0f };   // 0.9.210: the share of every pipe's recorded scatter and random tuning error
    std::atomic<float> couplingSkipPercent{ 10.0f };  // 0.9.59: the share of pipes the coupling leaves untouched (0 = every pipe couples)
    std::atomic<float> couplingMaxCents{ 14.0f };     // 0.9.60: a partner whose pure interval lies further than this from the pipe's base does not pull (nor is pulled)
    std::atomic<float> attackCutFadeMs{ 20.0f };      // 0.9.80: the fade-in of a cut attack ("Attack per key" < 0), 6-150 ms
    std::atomic<bool> attackCutKeepsStart{ true };    // 0.9.175: the cut beginning still sounds (a voice of its own: a third in full, two thirds fading)
    std::atomic<float> voicingGlideMs{ 150.0f };      // 0.9.122: a sounding pipe's glide to a changed stop / key volume, 0-2000 ms
    std::atomic<float> tremulantSwapMs{ 180.0f };     // 0.9.150
    std::atomic<float> tremulantSwapCurve{ 1.0f };    // the exponent of that crossfade's gains (setTremulantSwapCurve)
    std::atomic<float> tremmedReleaseModelPercent{ 40.0f };
    std::atomic<bool> releasePhaseAlign{ true };   // 0.9.173: on by default
    std::atomic<bool> shortReleaseCrossfade{ true };   // 0.9.164
    std::atomic<float> windMaxEffect{ 1.0f };    // wind model strength 0..1
    std::atomic<int> fillGroupSize{ 12 };
    std::atomic<int> transposeQuality{ 2 };
    std::atomic<int> transposeMethod{ 2 };   // pitch shift + time stretch by default (the GUI sets it from the settings)
    std::atomic<float> transposeReleaseLength{ 1.0f };  // pitch shift: a release copy's duration as a share of its source's (0.25..2)
    std::atomic<float> transposeAttackTiming{ 0.5f };   // timing kept: share of the attack's length change given back (0..1)
    std::atomic<float> transposeReleaseTiming{ 0.55f }; // time stretch / vocoder: the same for the release (vocoder: upwards only)
    std::atomic<float> transposeReleaseTrimMs{ 140.0f }; // every pitch-shift method: a release copy played from here (playback)
    std::atomic<bool> transposeReleaseLevelMatch{ false };   // release copies at the source's level step (playback)
    std::atomic<bool> transposeKeepLoudness{ true };    // pitch shift: copy at the source's RMS
    std::atomic<float> copyLoopCrossfade{ 0.4f };       // filled pipes: loop splice as a share of the loop length (0 = 50 ms)
    std::atomic<int> backgroundBuilds{ 0 };   // copy builds launched on worker threads and not finished yet
    std::atomic<bool> buildsAborted{ false }; // set by the destructor: running copy builds stop at the next pipe
    std::atomic<bool> buildsInterrupted{ false };   // a message-thread operation needs the build lock: builds stop at the next pipe
    std::atomic<bool> buildsHeld{ false };          // holdCopyBuilds: nothing is launched until launchCopyBuilds
    std::atomic<bool> copyCacheEnabled{ false };
    juce::File copyCacheDir;
    juce::String copyParametersKey() const;   // the build parameters a cached copy must have been made with
    void retirePitchShiftCopiesAndRebuild();  // every rank's shifted copies again (a build parameter changed)
    void retireReleaseCopiesAndRebuild();     // every rank's release copies again (a release parameter changed)
    void pruneStaleCopyCacheFiles();          // files of an older cache format and leftover temporaries go
    // Applies a change of a stop's or transmission's "formants follow" and retires
    // the copies of the pipes (of the stop and its stop folder's children) whose
    // setting changed, then launches their builds.
    void changeFormantFollow(Stop* stop, const std::function<void()>& apply);
    // Launches the background build of every stop that still misses copies.
    void relaunchPendingBuilds();
    juce::CriticalSection antiAliasBuildLock;   // one build at a time; unloading waits for it
    std::array<std::atomic<int>, maxManuals> compassLow{}, compassHigh{};   // set in the constructor (0..127)
    std::atomic<bool> recordingActive{ false };
    std::atomic<bool> loadOutOfMemory{ false };
    std::atomic<bool> loadCancelRequested{ false }, loadCancelled{ false };   // cancelLoading(): asked, and acted on in this load
    std::atomic<bool> loadStoppedForMemory{ false };   // the memory reserve was reached (not a failed allocation): the load stopped on purpose
    juce::StringArray loadMemorySkipped;               // the stops left out since the stop, over every tree of one load (cleared by takeLastLoadError)
    std::set<juce::String> loadMemorySkippedKeys;      // group keys (comparable names) of the stops skipped in this tree: a stop with one perspective loaded and another skipped is dropped whole (0.8.136)
    std::atomic<bool> lastLoadMemoryLimited{ false };  // the last load (every tree of it) stopped at the memory limit: the polyphony report says so instead of "the system pages" (#25, #26)
    std::set<Stop*> loadMemoryCutStops;                // stops (or perspective ranks) the memory stop cut in the middle of their files: dropped at the end of the tree, not half a stop on the grid (0.8.135)
    juce::String loadMemoryStopReason;                 // why (free memory, the compressor, the program's footprint): for the message
    std::atomic<float> undulationBeatRatio{ 12.0f };
    juce::String lastLoadError;
    std::atomic<double> defaultSampleRate{ 48000.0 };
    std::atomic<bool> noisesPresent{ false };   // a set with sounds is in force (the keys ask nothing of the queue without one)
    std::atomic<bool> noisesEnabled{ true }, noisesArmed{ false };   // 0.9.127: the noises' master switch; armed = events make sound (never while loading)
    std::atomic<float> noiseVolumeGain{ 1.0f };
    std::atomic<float> releaseFadeOutMs{ 110.0f };   // 0.8.215: the GUI's defaults (110 ms), so the self-test renders the same join
    std::atomic<float> releaseFadeInMs{ 110.0f };
    std::atomic<float> velocityFadeInMs{ 100.0f };
    std::atomic<int> velocityFullFrom{ 80 };
    std::atomic<bool> velocityPlainStrict{ false };
    std::atomic<bool> measurePipePitch{ true };
    std::atomic<int> releaseTuneMode{ 0 };            // 0.9.142: see setReleaseTuneMode
    std::atomic<float> velocityShelfDb{ 9.0f };
    std::atomic<float> velocityShelfMs{ 180.0f };
    std::atomic<float> releaseScalingGain{ 1.0f };
    std::atomic<float> attackMinimumMs{ 80.0f };
    std::atomic<float> attackMinimumDelayMs{ 2.0f };
    bool storeSamplesAsFloat = true;
    bool resampleOnLoad = true;
    double storageSampleRate = 48000.0;
    bool releaseHalfRate = false;
    bool compressSamples = false;   // 0.8.145: pack the 16-bit samples in RAM (Sample::compress16)
    bool packAutomatic = false;     // 0.9.124: pack only what does not fit (compressSamples off)
    mutable std::mutex treeStorageLock;   // 0.9.125: the trees with a storage of their own (lower-case path with '/' and a trailing '/')
    std::vector<std::pair<juce::String, TreeStorage>> treeStorages;
    std::atomic<int> autoPackLevel{ -1 };
    std::atomic<int64_t> packRawBytes{ 0 }, packPackedBytes{ 0 };
    std::atomic<int> packSamples{ 0 }, packFailed{ 0 }, packFloatsLeftRaw{ 0 }, packFloatsRounded{ 0 };   // floats: beyond +-2 full scale (left raw) / rounded to 24 bits (0.8.183)
    std::atomic<int64_t> packNanoseconds{ 0 };   // thread time spent packing since the last takePackStats (0.8.153: what the option costs at the load)
    std::atomic<int> halfRateReleases{ 0 }, halfRateKeptFull{ 0 }, halfRateSincHeads{ 0 };   // 0.8.146: releases stored at half the rate / kept full for their treble
    std::function<void(const juce::String&)> loadStatusCallback;
    std::atomic<juce::int64> loadBytesRead { 0 };
    bool tuneAllTo440 = false;

    std::vector<juce::String> oneShotPatterns = defaultOneShotPatterns();
    std::vector<juce::String> ignoredPatterns = defaultIgnoredPatterns();
    std::vector<juce::String> perspectivePatterns = defaultPerspectivePatterns();

    void loadSamplesIntoStop(Stop* stop, const juce::File& folder, bool isRelease, int releaseMaxHoldMs);
    // Attack samples of rank->folder plus its rel* release folders.
    void loadRankSamples(Stop* rank);
    static SmplInfo parseSmpl(const juce::File& file, std::shared_ptr<juce::MemoryBlock> data = nullptr);   // data: the file's bytes out of an archive (0.8.157)
    // Fills tuning440Cents / measuredDiapasonHz of every rank of one organ
    // (all ranks loaded from the same folder share one diapason).
    // scope: 0 a part of the loaded organ (takes the organ's known pitch), 1 the whole organ, 2 a folder tree while it loads
    static void computeTuning440(const std::vector<Stop*>& ranksOfOrgan, int scope = 0);
    // 0.9.218: every stop of the organ analysed together - ONE pitch for all divisions -, "Replace pipes off by
    // more than" raised when the keys that borrow a neighbour's pipe need more, the fills and celeste tables of
    // the stops whose verdicts changed made anew. Control lock held. Returns the stops whose fills changed.
    std::vector<Stop*> analyseWholeOrgan();
    static void computeUndulationTable(Stop* rank, float beatsAtA1, float ratio);
    // Fill maps of a stop and its ranks for the pipes its routes need (the compass
    // of its division and of every transmission, shifted). Call with controlLock held.
    void refillStopPipes(Stop* stop, bool keepExisting = true);   // keepExisting: see computeFilledPipes (false: the group size changed)
    void refillAllStops();
    std::mutex pooledMutex;
    std::map<int, std::set<juce::String>> pooledStopNames;
    bool isPooledStop(int manual, const juce::String& name);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SamplerEngine)
};
