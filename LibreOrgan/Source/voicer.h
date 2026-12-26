#pragma once

#include <JuceHeader.h>
#include "SamplerEngine.h"
#include "UIControls.h"
#include <atomic>
#include <optional>
#include <set>

struct DivisionCouplerInfo
{
    juce::String id;
    juce::String label;
    bool enabled = false;
};

//==============================================================================
// One stop row: button, global slider, and a row of per-key vertical sliders
class StopRow : public juce::Component, private juce::Timer
{
public:
    // transmissionIndex >= 0: the row is one of the stop's transmissions (its own
    // button, transposition, volume and per-key voicing; the pipes are the stop's).
    StopRow(Stop* stop, SamplerEngine& engine, int noteMin, int noteMax, int sliderWidth,
        std::function<void(const juce::String&)> midiLearnCallback, std::function<void(Stop*)> relayout,
        int activeManualCount, std::function<void()> stateChanged, int transmissionIndex = -1);
    ~StopRow() override;
    bool isTransmission() const noexcept { return transmissionIndex >= 0; }
    int getTransmissionIndex() const noexcept { return transmissionIndex; }
    Stop::Transmission* transmission() const noexcept
    {
        return transmissionIndex >= 0 && transmissionIndex < (int)stop->transmissions.size()
            ? &stop->transmissions[(size_t)transmissionIndex] : nullptr;
    }
    bool isExpanded() const noexcept { auto* t = transmission(); return t != nullptr ? t->voicingExpanded : stop->voicingExpanded; }
    // 0.9.150: a recording with a tremulant (the second level) is "on" while its samples are in the memory.
    bool tremmedRow() const noexcept { return transmissionIndex < 0 && stop->tremmedManual >= 0; }
    // ... and a stop folder's ordinary child with pipes can be made one (its "Tremmed by" box reads "no").
    static bool canBecomeTremmed(const Stop* stop) noexcept { return stop->tremmedManual < 0 && stop->groupMaster.isNotEmpty() && !stop->container && stop->noiseButton == 0; }
    bool tremmedCandidate() const noexcept { return transmissionIndex < 0 && canBecomeTremmed(stop); }
    bool routeEnabled() const noexcept
    {
        if (tremmedRow()) return SamplerEngine::stopHoldsSamples(stop);
        // 0.9.161: a row of a stop folder shows its OWN switch (it sounds while its folder is on too).
        if (auto* t = transmission()) return t->folderChild() ? t->folderRowOn : t->enabled;
        return stop->folderChild() ? stop->folderRowOn : stop->enabled;
    }
    int divisionIndex() const noexcept { auto* t = transmission(); return t != nullptr ? t->manual : stop->primaryManual; }
    int pipeForKey(int note) const noexcept { auto* t = transmission(); return t != nullptr ? note + t->shift : note; }
    juce::String caption() const;   // button text: alias or the automatic name

    void resized() override;
    void paint(juce::Graphics& g) override;   // the field of an expanded row: a slightly darker rounded panel (0.8.179)
    void paintOverChildren(juce::Graphics& g) override;
    // Repaints while the stop's filled-pipe copies are being built (the progress
    // strip on the button) and once more when the build is over.
    void pollBuildProgress();
    int buildingSeen = 0;   // polls still to repaint after the build ended (0.8.206)
    void updateFromStop();           // sync UI with stop's current per-key gains and global db
    void refreshEnabledColour();     // the button's colour from the stop's (or transmission's) on/off state
    void setNoteActive(int note, bool active);   // highlight slider when note is held
    int soundingManual() const;                  // the division this row's pipes sound in (a transmission: its target)
    Stop* getStop() const noexcept { return stop; }

    // "Arrange mode" (Android-like): a 3 s press on a stop button starts it,
    // then stops are dragged to other grid cells of their division.
    // Shared by StopRow and TransmissionRow (both are grid items).
    struct ArrangeHooks
    {
        std::function<bool(const juce::Component*)> active;            // is this row in arrange mode?
        std::function<float()> phase;                                   // marching-border animation phase
        std::function<void(juce::Component*)> begin;                    // long press detected
        // Row dropped: the screen position is the centre of the dragged button (or
        // of its travelling copy); duplicate (right button or Shift) makes a
        // transmission there instead of moving the item.
        std::function<void(juce::Component*, juce::Point<int>, bool duplicate)> drop;
        std::function<void(juce::Component*)> remove;   // the "x" in the button's corner: the item leaves the organ
        std::function<void(juce::Component*, juce::Point<int>, bool duplicate)> hover;   // while dragging: shows where an indent would happen (duplicate: the drag makes a copy)
    };
    void setArrangeHooks(ArrangeHooks hooks) { arrange = std::move(hooks); }
    // The stop's Transposition chosen in the voicing (0.8.158): the owner sets it
    // on the Stop List row and the engine, which loads the stop's samples again.
    std::function<void(Stop*, int)> transpositionRequest;
    // 0.9.129: a perspective box of a noise's button (the perspective's switch of the Noises window).
    std::function<void(Stop*, const juce::String&, bool)> noisePerspectiveRequest;
    // 0.9.150: a recording with a tremulant - its button (load into the memory / give the memory back) and the
    // division whose tremulant plays it (the same value as the Stop List's box).
    std::function<void(Stop*, bool)> tremmedLoadRequest;
    std::function<void(Stop*, int)> tremmedDivisionRequest;
    // The One-shot switch of a stop (0.8.158): on/off, overriding the One-shot Patterns.
    std::function<void(Stop*, bool)> oneShotRequest;
    // The Release crossfade multiplier of a stop (0.9.62): x the global fade-out and fade-in.
    std::function<void(Stop*, float)> releaseCrossfadeRequest;
    juce::Rectangle<int> getStopButtonBounds() const { return stopButton.getBounds(); }
    // 0.8.206 (the guided tour, the video script): the button and the corner "+" as components, the alias set as the box sets it.
    juce::Component& buttonComponent() noexcept { return stopButton; }
    juce::Component& voicingToggleComponent() noexcept { return voicingToggle; }
    void applyAlias(const juce::String& text) { aliasBox.setText(text, juce::dontSendNotification); aliasChanged(); }
    juce::Slider* volumeSliderComponent() noexcept { return &globalSlider; }                    // the stop volume slider (video script)
    juce::Slider* keySliderComponent(int note) noexcept                                          // the volume slider of one key (video script)
    { const int idx = note - noteMin; return idx >= 0 && idx < keySliders.size() ? keySliders[idx] : nullptr; }
    juce::ComboBox& shiftBoxComponent() noexcept { return shiftBox; }                           // the Transposition box (video script)
    juce::ComboBox& aliasBoxComponent() noexcept { return aliasBox; }                           // the Alias box (video script)
    juce::Component& volumeHeaderComponent() noexcept { return volumeHeader; }                  // the "Volume per key" header (video script)
    void openVolumeRow() { if (!volumeRowShown() && toggleSection) toggleSection(0); }          // unfolds the per-key volume sliders (video script)
    juce::Component& toneHeaderComponent() noexcept { return toneHeader; }                      // the "Treble per key" header (video script)
    void openToneRow()                                                                           // unfolds the per-key treble sliders (video script)
    {
        auto* t = transmission();
        if (!(t != nullptr ? t->toneKeysExpanded : stop->toneKeysExpanded) && toggleSection) toggleSection(1);
    }
    juce::Slider* toneSliderComponent(int note) noexcept
    { const int idx = note - noteMin; return idx >= 0 && idx < toneSliders.size() ? toneSliders[idx] : nullptr; }
    // The right-button painting of a key row as the mouse does it (video script): begin, the points swept, end.
    void beginScriptPaint(bool tone) { keySliderPaintActive = true; paintRow = tone ? &toneSliders : &keySliders; lastPaintedKeySlider = -1; }
    void scriptPaintAt(juce::Point<int> screenPosition) { paintKeySlidersAt(screenPosition); }
    void endScriptPaint() { keySliderPaintActive = false; paintRow = nullptr; lastPaintedKeySlider = -1; }
    // Development (ORGAN_DUMP_GRID): where the first line's widgets are and whether they show.
    juce::String describeLineOne() const
    {
        auto one = [](const juce::String& name, const juce::Component& c)
        { return name + (c.isVisible() ? " " : " hidden ") + c.getBounds().toString(); };
        return "row " + getBounds().toString() + " | " + one("transposition", shiftBox) + " | " + one("diapason", diapasonLabel) + " | " + one("alias", aliasBox)
            + " | " + one("oneShot", oneShotToggle) + (oneShotToggle.getToggleState() ? " on" : " off") + " | " + one("releaseCrossfade", releaseFadeBox) + " " + releaseFadeBox.getText()
            + " | " + one("rankCount", rankCountToggle) + " | " + outsideControls();
    }
    // 0.9.149 (tests): every visible control of the open row must lie inside it - the ones that do not are named.
    // (The controls above the per-key rows: a row of keys is as wide as its keys, whatever the row's width.)
    juce::String outsideControls() const
    {
        auto nameOf = [](const juce::Component* child)
        {
            juce::String name;
            if (auto* button = dynamic_cast<const juce::Button*>(child)) name = button->getButtonText();
            if (name.isEmpty()) name = child->getProperties()[juce::Identifier("barLabel")].toString();
            if (name.isEmpty()) if (auto* label = dynamic_cast<const juce::Label*>(child)) name = label->getText().substring(0, 16);
            if (name.isEmpty()) name = child->getProperties()[juce::Identifier("manualChapter")].toString();
            return "\"" + name + "\" " + child->getBounds().toString();
        };
        std::vector<const juce::Component*> controls;
        for (auto* child : getChildren())
            if (child != nullptr && child->isVisible() && !child->getBounds().isEmpty() && child->getY() < lastControlsBottom
                && child != &voicingToggle && child != &removeButton)
                controls.push_back(child);
        juce::StringArray faults;
        for (auto* child : controls)
            if (child->getRight() > getWidth() || child->getBottom() > getHeight() || child->getX() < 0) faults.add("OUTSIDE " + nameOf(child));
        for (size_t a = 0; a < controls.size(); ++a)
            for (size_t b = a + 1; b < controls.size(); ++b)
                if (controls[a]->getBounds().intersects(controls[b]->getBounds())) faults.add("OVER EACH OTHER " + nameOf(controls[a]) + " and " + nameOf(controls[b]));
        return faults.isEmpty() ? juce::String("ALL INSIDE (" + juce::String(getWidth()) + " x " + juce::String(getHeight()) + ", " + juce::String((int)controls.size()) + " controls)")
                                : "FAULTS (" + juce::String(getWidth()) + " x " + juce::String(getHeight()) + "): " + faults.joinIntoString(", ");
    }
    // Tests (ORGAN_TEST_ROW_WIDTHS): the open row laid out in every width from 240 to 1400 px, 20 px apart, at the
    // height its width gives it - the widths at which a control lies outside the row or over another one.
    juce::String sweepWidthsForTest()
    {
        const auto was = getBounds();
        const bool folderRow = !isTransmission() && rankCountToggle.isVisible();
        juce::StringArray bad;
        int widths = 0;
        for (int w = 240; w <= 1400; w += 20, ++widths)
        {
            setBounds(was.getX(), was.getY(), w, expandedHeightFor(stop, transmissionIndex, w, folderRow));
            resized();
            const auto text = outsideControls();
            if (!text.startsWith("ALL INSIDE")) bad.add(juce::String(w) + " px: " + text.fromFirstOccurrenceOf("): ", false, false).substring(0, 160));
        }
        setBounds(was);
        resized();
        return bad.isEmpty() ? juce::String(widths) + " widths from 240 to 1400 px: every control inside the row, none over another"
                             : juce::String(bad.size()) + " of " + juce::String(widths) + " widths with faults - " + bad.joinIntoString(" || ").substring(0, 900);
    }
    int lastControlsBottom = 1 << 20;   // where the controls end and the per-key rows begin (set by resized)
    // 0.9.126: the width the "All" slider takes before the first key of every per-key row (the slider + a gap).
    static int allControlSpace(int keySliderWidth) noexcept { return keySliderWidth + 10; }
    // Tests (ORGAN_TEST_ALL): the "All" slider of a row dragged by `offset` and released; the row unfolded first.
    bool keyRowShown(int row) const { return row == 0 ? volumeRowShown() : row == 1 ? toneRowShown() : attackRowShown(); }
    void openKeyRow(int row) { if (!keyRowShown(row) && toggleSection) toggleSection(row); }
    juce::String scriptMoveAll(int row, double offset);
    // Expanded rows carry two lines of controls above the per-key sliders.
    static constexpr int expandedControlsHeight = 104;
    // Height of the per-key area below them: the "Volume per key" and "Treble per
    // key" headers and, when unfolded, their rows of vertical sliders.
    // Volume row labels: MIDI number, note name and the pipe on/off checkbox.
    static constexpr int keyHeaderHeight = 22, keySliderHeight = 180, keyLabelsHeight = 40, toneLabelsHeight = 24;   // 0.9.134: the tone and attack rows carry the MIDI number above the note name too
    // 0.9.79 (#228): a third row "Attack per key" (the stop's own row only, never a transmission's).
    static int keyAreaHeight(bool volumeExpanded, bool toneExpanded, bool attackRow = false, bool attackExpanded = false) noexcept
    {
        return keyHeaderHeight + (volumeExpanded ? keyLabelsHeight + keySliderHeight : 0)
            + keyHeaderHeight + (toneExpanded ? toneLabelsHeight + keySliderHeight : 0)
            + (attackRow ? keyHeaderHeight + (attackExpanded ? keyLabelsHeight + keySliderHeight : 0) : 0);   // 0.9.214: the chiff boxes under the names, as the volume row
    }
    // Folding of the two per-key rows, per stop (or transmission): the owner
    // relayouts and saves when a header is clicked; section 0 = volume, 1 = tone.
    void setVoicingFolds(std::function<void(int)> toggle) { toggleSection = std::move(toggle); }
    // A stop folder without pipes of its own shows one line of information and
    // the alias only; every other expanded row has the controls and the key rows.
    static constexpr int containerExpandedHeight = 58;
    // The "Velocity layers:" boxes follow the sliders; in a column too narrow for
    // them they wrap onto a third line and the row grows by velocityLineHeight.
    static constexpr int velocityLineHeight = 30;
    static int velocityRowWidth(const Stop* stop) noexcept
    {
        const auto layers = stop->velocityLayerValues();
        return layers.empty() ? 0 : 104 + 66 * ((int)layers.size() + 1);   // label, every layer, "_128"
    }
    static constexpr int slidersRowWidth() noexcept   // margin, the widest inset and the six sliders as resized() places them
    {
        return 5 + 26 + stopVolumeSliderWidth + gainSliderWidth + attackSliderWidth
            + randomPitchSliderWidth + undulationSliderWidth + formantSliderWidth + 6 * voicingSliderGap;   // 0.9.79: no per-stop attack delay slider
    }
    static bool velocityRowWraps(const Stop* stop, int rowWidth) noexcept
    {
        const int needed = velocityRowWidth(stop);
        return needed > 0 && slidersRowWidth() + needed > rowWidth;
    }
    // 0.9.36 COMPACT LAYOUT (the user: "ten voicing by nemusel být tak široký, když jsou per key
    // zavřené ... Může být poloviční ... přeskládat do víc řádků"): an open voicing with BOTH per-key
    // rows folded takes half the width, its controls wrapped onto more lines - the transposition,
    // One-shot, the rank boxes, the alias and the rank count flow right of the button (a new line
    // every 27 px), the pitch text gets a line of its own, the sliders and the velocity layers flow
    // below. ONE walk decides the lines for the owner's height (expandedHeightFor) and for the
    // bounds (resized): put(control, index, x, y, width) is called for every control in turn; the
    // return value is the bottom of the control lines (the key headers follow it).
    enum class Control { transposition, oneShot, releaseFade, source, ranksLabel, rankBox, diapason, alias, rankCount, slider, velocityLabel, velocityBox, info, tremmedBox, footage };
    static constexpr int compactLineStep = 27, compactSliderLineStep = 36, compactVelocityLineHeight = 30, compactPitchLineHeight = 19;
    // 0.9.134 THE WIDTH OF AN OPEN VOICING (the user: "nesmí to být širší než nejširší rozbalená sekce vertikálních
    // sliderů ... když budou všecky per key řádky sbalené, tak to taky musí být ultra úzké"): with a per-key row
    // unfolded the row is as wide as its keys, never less than its widest single control needs (the button and the
    // Transposition box); with every per-key row folded it has the folded width. The controls above WRAP to that.
    static constexpr int minVoicingWidth = 590, foldedVoicingWidth = 760;
    static bool keyRowsFolded(const Stop* stop, int transmissionIndex) noexcept
    {
        if (stop == nullptr) return true;
        if (transmissionIndex >= 0 && transmissionIndex < (int)stop->transmissions.size())
            return !stop->transmissions[(size_t)transmissionIndex].volumeKeysExpanded && !stop->transmissions[(size_t)transmissionIndex].toneKeysExpanded
                && !stop->transmissions[(size_t)transmissionIndex].attackKeysExpanded;
        return !stop->volumeKeysExpanded && !stop->toneKeysExpanded && !stop->attackKeysExpanded;
    }
    template <typename Put>
    static int compactControlsLayout(const Stop* stop, int transmissionIndex, int rowWidth, bool folder, int inset, Put&& put)
    {
        // 0.9.149 (the user, a noise's button on the pedal: the last perspective box cut, the Alias not there at all -
        // "řádky musí správně wrapovat ... musí ukázat vždycky vše potřebné. I u transmisí, i u noisů, prostě všude"):
        // EVERY open voicing goes through this one walk - a stop with pipes, a transmission, a stop folder without
        // pipes and the button of a noise (the last two had a single line of their own that never wrapped) - in ANY
        // width: the lines beside the button are as wide as what the button leaves, the lines under it as wide as
        // the row; a control that fits nowhere whole is made narrower, never cut; the perspective boxes stay one
        // group when a line holds them and wrap box by box when none does.
        const bool trsm = transmissionIndex >= 0;
        const bool container = !trsm && stop->container;
        const bool noise = container && stop->noiseButton != 0;
        const int buttonRight = 5 + 200 + 8, buttonBottom = 50;   // margin + buttonWidth + sliderSpacing; topRowHeight
        const int underButton = buttonBottom + 4;
        const int sx0 = 5 + inset;
        const int right = juce::jmax(sx0 + 150, rowWidth - 5);
        int y = right - buttonRight < 150 ? underButton : 13;   // a row too narrow for anything beside the button
        auto lineLeft = [&] { return y < buttonBottom ? buttonRight : sx0; };
        int x = lineLeft();
        auto newline = [&] { y += compactLineStep; x = lineLeft(); };
        auto item = [&](Control c, int index, int width, int minimum)
        {
            if (x != lineLeft() && x + width > right) newline();
            if (right - x < minimum && y < buttonBottom) { y = underButton; x = sx0; }   // not even narrowed beside the button: a whole line under it
            const int w = juce::jmax(40, juce::jmin(width, right - x));
            put(c, index, x, y, w);
            x += w;
        };
        if (!trsm && stop->tremmedManual >= 0)
        {
            // 0.9.150: a recording with a tremulant (the second level) - what belongs to its OWN samples and nothing
            // else: the division whose tremulant plays it, the release crossfade, its volume (the three per-key rows
            // follow below). No alias, no transposition, no perspective boxes: those are its stop's. One that is not
            // in the memory has the division box and a line of text.
            item(Control::tremmedBox, 0, 262, 200);
            if (!stop->container) item(Control::releaseFade, 0, 150, 150);
            else item(Control::info, 0, 380, 120);
            y += compactLineStep;
            if (stop->container) return juce::jmax(y, underButton);
            const int sy = juce::jmax(y + 2, underButton);
            put(Control::slider, 0, sx0, sy, juce::jmin((int)stopVolumeSliderWidth, right - sx0));
            return sy + compactSliderLineStep;
        }
        // The user's order (4 Nov 2026): Transposition, Alias, One-shot, then the perspective boxes, the rest.
        if (!container) item(Control::transposition, 0, 362, 250);   // label 100 + 4 + box 250 + 8
        item(Control::alias, 0, 244, 150);   // label 46 + 2 + box 190 + 6
        if (!container) item(Control::footage, 0, 92, 92);   // 0.9.153: "Footage" - the button with or without a footage (it belongs to the caption, like the alias); 0.9.185: a transmission has its own
        if (!trsm && (!container || (noise && stop->noiseHeld))) item(Control::oneShot, 0, 96, 96);
        if (!trsm && (!container || (noise && stop->noiseHeld && stop->noiseRelease))) item(Control::releaseFade, 0, 150, 150);   // 0.9.62: the Release crossfade box
        if (trsm)
        {   // "Taken from: ..." is a text: whole on a line under the button rather than cut beside it
            if (x != lineLeft() && x + 528 > right) newline();
            if (x + 528 > right && y < buttonBottom && sx0 + 528 <= right) { y = underButton; x = sx0; }
            item(Control::source, 0, 528, 200);
        }
        else if (!container || noise)
        {
            const int boxes = noise ? (int)stop->noisePerspectives.size() : 1 + (int)stop->ranks.size();
            if (boxes > 0)
            {
                const int group = 92 + 82 * boxes;
                if (x != lineLeft() && x + group > right) newline();
                if (x + group > right && y < buttonBottom && sx0 + group <= right) { y = underButton; x = sx0; }   // whole on a line under the button
                if (right - x < 92 + 82 && y < buttonBottom) { y = underButton; x = sx0; }
                put(Control::ranksLabel, 0, x, y, 92); x += 92;
                for (int i = 0; i < boxes; ++i) item(Control::rankBox, i, 82, 82);
                x += 8;
            }
        }
        if (!trsm && folder) item(Control::rankCount, 0, 146, 146);
        if (!trsm && canBecomeTremmed(stop)) item(Control::tremmedBox, 0, 262, 200);   // 0.9.150: a child with pipes - "Tremmed by: no" (the way to the second level)
        if (noise) item(Control::info, 0, 130, 100);   // "Noise (no pipes)"
        y += compactLineStep;
        if (!trsm && !noise)
        {
            // 0.9.134: the pitch text ("Orig. Pitch: ...") on a line of its own UNDER the button, in the row's whole
            // width and the normal font; a narrow row keeps more lines for it, so nothing of it is cut or squeezed.
            // (A stop folder without pipes: its one sentence, about 660 px of text.)
            const int width = right - sx0;
            const int lines = container ? juce::jlimit(1, 4, (660 + width - 1) / width) : (width < 450 ? 3 : width < 900 ? 2 : 1);
            y = juce::jmax(y, underButton);
            put(Control::diapason, lines, sx0, y, width);
            y += lines * compactPitchLineHeight + 4;
        }
        if (container && !noise) return y;   // a stop folder without pipes has no sliders
        // The sliders: one bar each (its name inside), wrapped when the line is full.
        int sy = juce::jmax(y + 2, underButton);
        x = sx0;
        // The order: global, [formant], gain, attack, random pitch, undulation, [formant] (0.9.79: the per-stop attack
        // delay slider of 0.9.77 is gone - "Attack per key" is a per-key row, #228). A transmission has two of them
        // (its volume and the formants), a noise's button one (its volume) - the walk kept lines for six.
        const int stopWidths[] = { stopVolumeSliderWidth, gainSliderWidth, attackSliderWidth, randomPitchSliderWidth, undulationSliderWidth, formantSliderWidth };
        const int transmissionWidths[] = { transmissionVolumeSliderWidth, formantSliderWidth };
        const int* widths = trsm ? transmissionWidths : stopWidths;
        const int sliders = trsm ? 2 : noise ? 1 : 6;
        for (int i = 0; i < sliders; ++i)
        {
            const int w = juce::jmin(widths[i], right - sx0);
            if (x != sx0 && x + w > right) { x = sx0; sy += compactSliderLineStep; }
            put(Control::slider, i, x, sy, w);
            x += w + voicingSliderGap;
        }
        int bottom = sy + compactSliderLineStep;
        if (!trsm && !container)
        {
            const int layers = (int)stop->velocityLayerValues().size();
            if (layers > 0)
            {
                const int needed = 104 + 66 * (layers + 1);
                int vy = sy + 3;   // beside the sliders' bars
                if (x + needed > right) { x = sx0; vy = sy + compactSliderLineStep; bottom = vy + compactVelocityLineHeight; }
                put(Control::velocityLabel, 0, x, vy, 100); x += 104;
                for (int i = 0; i <= layers; ++i)
                {
                    if (x + 62 > right && x != sx0) { x = sx0; vy += compactVelocityLineHeight; bottom = vy + compactVelocityLineHeight; }   // more layers than a line holds
                    put(Control::velocityBox, i, x, vy, 62); x += 66;
                }
            }
        }
        return bottom;
    }
    // rowWidth: the width the row will get; a narrow column adds the wrapped velocity line.
    // folder: a stop folder (its Rank count switch takes a place on the compact lines).
    static int expandedHeightFor(const Stop* stop, int transmissionIndex, int rowWidth = 1 << 30, bool folder = false) noexcept
    {
        if (stop == nullptr) return containerExpandedHeight;
        if (transmissionIndex < 0 && stop->container)   // 0.9.149: a stop folder without pipes and a noise's button wrap like every row (no key rows)
            return compactControlsLayout(stop, -1, rowWidth, folder, folder ? 26 : 0, [](Control, int, int, int, int) {}) + 4;
        bool volume = stop->volumeKeysExpanded, tone = stop->toneKeysExpanded;
        const bool attackRow = true;   // 0.9.79: the "Attack per key" header; 0.9.136: a transmission's row has it too
        bool attack = stop->attackKeysExpanded;
        if (transmissionIndex >= 0 && transmissionIndex < (int)stop->transmissions.size())
        {
            volume = stop->transmissions[(size_t)transmissionIndex].volumeKeysExpanded;
            tone = stop->transmissions[(size_t)transmissionIndex].toneKeysExpanded;
            attack = stop->transmissions[(size_t)transmissionIndex].attackKeysExpanded;
        }
        // 0.9.134: ONE layout for every open voicing - the wrapping walk - whether its per-key rows are folded or not
        // (the second, "full" layout put everything on two lines of some 1300 px over a row of keys of 750).
        const int inset = folder || (transmissionIndex < 0 && !stop->tremmedAlternates.empty()) ? 26 : 0;   // 0.9.150: its recordings hang on the tree lines too
        const int bottom = compactControlsLayout(stop, transmissionIndex, rowWidth, folder, inset, [](Control, int, int, int, int) {});
        return bottom + 4 + keyAreaHeight(volume, tone, attackRow, attack) + 4;
    }
    // Appends the recorded temperament to the "Orig.: a1 = ..." caption.
    void setTemperamentText(const juce::String& text)
    {
        if (stop->container) return;   // no pipes, no temperament
        diapasonLabel.setText(origText + "; temperament = " + text.replace("Temperament: ", ""), juce::dontSendNotification);
        resized();   // the label is as wide as its text
    }
    // Called when the transmission count of a division is lowered: (stop, index
    // into stop->transmissions). The owner removes it and its grid/pool entries.
    void setTransmissionRemover(std::function<void(Stop*, int)> remover) { transmissionRemover = std::move(remover); }
    // Stop folders: the children of a master stop (they sound with it, their
    // voicing opens under its own).
    void setChildrenGetter(std::function<std::vector<Stop*>(const Stop*)> getter,
        std::function<std::vector<std::pair<Stop*, int>>(const Stop*)> transmissionGetter = nullptr)
    {
        childrenGetter = std::move(getter);
        childTransmissionsGetter = std::move(transmissionGetter);
        stopButton.setButtonText(caption());   // "[N]" on a stop folder's button
        // The rank-count switch is enabled where the button can carry a count: known
        // only now, the getters come after construction (0.8.153: it stayed greyed).
        const bool folder = (childrenGetter && !childrenGetter(stop).empty())
            || (childTransmissionsGetter && !childTransmissionsGetter(stop).empty());
        rankCountToggle.setEnabled(folder);
        rankCountToggle.setVisible(isExpanded() && !isTransmission() && folder);   // shown on stop folders only (0.8.158)
        if (rankCountToggle.isVisible())
        {
            // The switch names the count the button would show (0.8.183; 0.8.180 computed
            // it in the constructor, where the getters are still null - "[II]" stayed).
            bool sounds = false;
            for (int note = 0; note < 128 && !sounds; ++note) sounds = stop->hasNoteInAnyRank(note);
            const int count = (int)childrenGetter(stop).size() + (childTransmissionsGetter ? (int)childTransmissionsGetter(stop).size() : 0) + (sounds ? 1 : 0);
            rankCountToggle.setButtonText("Rank count [" + romanNumeral(count) + "]");
        }
        resized();
    }

private:
    std::function<std::vector<Stop*>(const Stop*)> childrenGetter;
    std::function<std::vector<std::pair<Stop*, int>>(const Stop*)> childTransmissionsGetter;   // transmissions indented under a master
    ArrangeHooks arrange;
    bool longPressCandidate = false;
    bool arrangeDragging = false;
    bool arrangeDuplicate = false;   // the drag makes a transmission (right button or Shift)
    std::unique_ptr<juce::Label> dragGhost;   // the copy that travels with the mouse while duplicating (the row stays)
    juce::Point<int> pressScreenPosition;
    juce::Point<int> dragStartTopLeft;
    void timerCallback() override;
    Stop* stop;
    SamplerEngine& engine;
    int transmissionIndex = -1;
    int noteMin;
    int noteMax;
    int sliderWidth;

    // Layout constants
    int margin = 5;
    int buttonWidth = 200;
    int globalSliderWidth = stopVolumeSliderWidth;   // a transmission's is wider (its name is longer): set in the constructor
    int topRowHeight = 50;
    int sliderHeight = 180;
    int labelHeight = 32;

    // New constants for the attack‑envelope sliders
    // Voicing sliders: caption above, slider below (value box right of it),
    // slightly shorter than before so that the gaps between them are wider.
    // 0.9.134 BARS: a voicing slider is one bar with its name and its value inside - each as wide as its name, its
    // longest value and the margins need (never cut), the gap between the bars small.
    static constexpr int stopVolumeSliderWidth = 176, transmissionVolumeSliderWidth = 248;
    static constexpr int gainSliderWidth = 162;
    static constexpr int attackSliderWidth = 164;
    static constexpr int attackDelaySliderWidth = 150;   // 0.9.77
    static constexpr int randomPitchSliderWidth = 238;
    static constexpr int undulationSliderWidth = 238;
    static constexpr int formantSliderWidth = 232;
    static constexpr int sliderSpacing = 8;
    static constexpr int voicingSliderGap = 12;

    // UI elements
    LeftOnlyTextButton stopButton;
    juce::TextButton voicingToggle{ "v" };
    LeftOnlyTextButton removeButton{ "x" };   // arrange mode only: removes the stop (or transmission) from the organ
    juce::Label divisionLabel;
    juce::Label transmissionLabel;
    std::array<juce::ToggleButton, SamplerEngine::maxManuals> primaryManualButtons;
    std::array<juce::ComboBox, SamplerEngine::maxManuals> transmissionBoxes;   // how many transmissions (new stop buttons) per division
    std::function<void(Stop*, int)> transmissionRemover;
    void transmissionCountChanged(int manual);
    // Transposition: a transmission's shift, or (0.8.158) the stop's own; the
    // list holds the pure intervals with the footage each gives. Transmission
    // rows show the source stop instead of the pitch information.
    juce::Label transpositionLabel, sourceLabel;
    juce::ComboBox shiftBox;
    std::unique_ptr<juce::LookAndFeel> shiftMenuLookAndFeel;   // bold octave steps in the list
    // Alias: the caption shown instead of the automatic name ("Automatic" = none).
    juce::Label aliasLabel;
    juce::ComboBox aliasBox;
    void aliasChanged();
    juce::ToggleButton rankCountToggle;   // a stop folder's "[II]" on its button (0.8.146; shown on stop folders only)
    juce::ToggleButton footageToggle;     // 0.9.153: the button's caption with a footage (on) or the name alone (stops with pipes)
    juce::ToggleButton oneShotToggle;     // the stop plays each sample once through (0.8.158; overrides the One-shot Patterns)
    juce::ComboBox releaseFadeBox;        // the stop's multiplier of the global sustain-release crossfade (0.9.62; items x0.5 .. x10, id = factor x 10)
    bool tremmedPressed = false;          // 0.9.150: the button of a recording was pressed (its click acts at the release)
    juce::Label tremmedLabel;             // 0.9.150: "Tremulant of" + the division whose tremulant plays this recording
    juce::ComboBox tremmedBox;
    juce::Label ranksLabel;
    juce::OwnedArray<juce::ToggleButton> rankButtons;
    // Velocity layers ("_070" files): one tick box per layer of the stop; unticked,
    // its velocities play the next layer up or the plain samples.
    juce::Label velocityLabel;
    juce::OwnedArray<juce::ToggleButton> velocityButtons;
    LearnableSlider globalSlider;
    juce::Label globalLabel;

    LearnableSlider gainSlider;            // Attack boost gain
    juce::Label gainLabel;
    LearnableSlider attackSlider;          // Attack time: the hold and the fade of the attack gain, half each
    juce::Label attackLabel;
    LearnableSlider attackDelaySlider;     // 0.9.77: the stop's own attack delay (adds to the global Attack min. delay)
    juce::Label attackDelayLabel;
    LearnableSlider randomPitchSlider;
    juce::Label randomPitchLabel;
    juce::Label diapasonLabel;                      // "Orig.: a1 = ...; temperament = ..."
    juce::String origText;                          // the a1 part of that caption
    LearnableSlider undulationSlider;               // celeste: beats per second at a1 (only with 440 Hz)
    juce::Label undulationLabel;
    LearnableSlider formantSlider;                  // pitch shift: formants follow the shift of the filled pipes (per stop / transmission)
    juce::Label formantLabel;
    juce::Label temperamentLabel;                   // estimated recorded temperament (text from the owner)
public:
    void refreshUndulationLabel();                  // cents shown for the current beat ratio
private:

    juce::OwnedArray<LearnableSlider> keySliders;
    juce::OwnedArray<juce::Label> noteNameLabels;
    juce::OwnedArray<juce::Label> midiNumLabels;
    juce::OwnedArray<juce::ToggleButton> pipeBoxes;   // under the note name: the pipe is on (unchecked = silent, samples freed)
    // Second row of per-key sliders: the tone (high shelf, -9..9 dB) per key.
    juce::OwnedArray<LearnableSlider> toneSliders;
    juce::OwnedArray<juce::Label> toneNameLabels;
    juce::OwnedArray<juce::Label> toneNumLabels, attackNumLabels;   // 0.9.134: the MIDI numbers of the tone and attack rows (the volume row's: midiNumLabels)
    // 0.9.214: under the note name of the attack row, as the pipe boxes of the volume row - "chiff": a CUT attack
    // of this key plays its cut beginning beside it (ticked) or not. Enabled only while the key's value cuts.
    juce::OwnedArray<juce::ToggleButton> chiffBoxes;
    void refreshChiffBox(int note);
    SectionHeaderLabel volumeHeader, toneHeader;          // "Volume per key" / "Treble per key"
    juce::TextButton volumeReset{ "Reset to 0 dB" }, toneReset{ "Reset to 0 dB" };
    std::function<void(int)> toggleSection;
    bool volumeRowShown() const { auto* t = transmission(); return t != nullptr ? t->volumeKeysExpanded : stop->volumeKeysExpanded; }
    bool toneRowShown() const { auto* t = transmission(); return t != nullptr ? t->toneKeysExpanded : stop->toneKeysExpanded; }
    void toneSliderChanged(int note, float value);
    void resetKeyRow(bool tone);
    // 0.9.79 (#228): the third per-key row "Attack per key" (-300..300 ms: delay / cut) of the stop's own
    // row, with its "Randomize" box (30-100 % per stroke + the repetition rules; off = exact).
    juce::OwnedArray<LearnableSlider> attackSliders;
    juce::OwnedArray<juce::Label> attackNameLabels;
    SectionHeaderLabel attackHeader;
    juce::TextButton attackReset{ "Reset to 0 ms" };
    juce::ToggleButton attackRandomizeBox{ "Randomize" };
    bool attackRowShown() const   // 0.9.136: a transmission has the row too (its value is added to the parent's)
    {
        if (isTransmission()) return transmissionIndex < (int)stop->transmissions.size() && stop->transmissions[(size_t)transmissionIndex].attackKeysExpanded;
        return stop->attackKeysExpanded;
    }
    void attackSliderChanged(int note, float value);
    void resetAttackRow();
    // 0.9.126 (the user): "All" - one spring slider before each per-key row (0 volume, 1 treble, 2 attack; a
    // transmission's rows too). Dragged, it moves EVERY slider of its row by the same amount on top of what each
    // one has - from the values at the drag's start, each stopping at its own end of the range; released, it
    // springs back to 0 and the keys keep their values. The wheel or a typed value moves the row once.
    // Made with the per-key controls alone (an open voicing - the 0.9.43 rule).
    struct AllControl
    {
        juce::Slider slider{ juce::Slider::LinearVertical, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::vector<double> start;   // the row's values when the move began
        bool dragging = false;
    };
    std::unique_ptr<AllControl> allControls[3];
    juce::OwnedArray<LearnableSlider>& keyRow(int row) noexcept { return row == 0 ? keySliders : row == 1 ? toneSliders : attackSliders; }
    void makeAllControl(int row);
    void takeRowStart(int row);
    void moveRowBy(int row, double offset);
    juce::OwnedArray<LearnableSlider>* paintRow = nullptr;   // the row being painted with the right button

    // For note highlighting
    std::unordered_map<int, int> activeNoteCount;          // note -> active count
    std::unordered_map<juce::Slider*, juce::Colour> originalTrackColours;
    bool keySliderPaintActive = false;
    int lastPaintedKeySlider = -1;
    double lastPaintedValue = 0.0;
    double verticalPaintAnchorValue = 0.0;
    std::array<double, 4> verticalNeighbourAnchors{};
    // 0.9.169 the pipe on/off boxes of the per-key row switched by a DRAG (the user: "také tažením, ne jen každý
    // zvlášť"): a press on a box and a drag over its neighbours gives them all the state the pressed box takes. The
    // boxes only change their ticks while the mouse is down; the pipes are switched - and the row laid out again -
    // once, at the release (switching rebuilds the row: its boxes are other objects afterwards).
    bool pipeBoxPaintArmed = false, pipeBoxPainting = false, pipeBoxPaintState = false;
    int pipeBoxPaintStart = -1, pipeBoxPaintLast = -1;
    std::vector<int> pipeBoxPainted;
    int pipeBoxIndexAt(juce::Point<int> screenPosition) const;
    void paintPipeBoxesTo(int index);
    void finishPipeBoxPaint();
public:
    // tests: a drag over the boxes of the keys first .. last (ORGAN_TEST_PIPE_BOXES)
    void scriptPaintPipeBoxes(int firstNote, int lastNote);
private:

    void globalSliderChanged();
    void keySliderChanged(int note, float value);
    void gainSliderChanged();
    void attackSliderChanged();
    void attackDelaySliderChanged();
    void randomPitchSliderChanged();
    void formantSliderChanged();
    void applyStopState(bool enabled);
    int keySliderIndexForComponent(const juce::Component* component, juce::OwnedArray<LearnableSlider>** row = nullptr) const;
    void paintKeySlidersAt(juce::Point<int> screenPosition);
    std::function<void(const juce::String&)> midiLearnCallback;
    std::function<void(Stop*)> relayout;
    std::function<void()> stateChanged;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    void mouseEnter(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;
    // 0.9.148 (the user: the wheel on a voicing slider that listened changed its value AND scrolled the workspace):
    // the row is a mouse listener of its own sliders and buttons (right-click = MIDI learn), so it heard every
    // notch on them as well - and a Component's own mouseWheelMove hands the notch to its parent, up to the area
    // that scrolls. A notch the row hears as a LISTENER is the slider's own business (it took it, or passed it up
    // itself); only one that comes to the row itself goes on to the parent.
    void mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override
    {
        if (event.eventComponent == this) juce::Component::mouseWheelMove(event, wheel);
    }
};


//==============================================================================
// Main voicer class: manages the UI and state for per-key volume adjustments
class Voicer
{
public:
    Voicer(SamplerEngine& engine, std::function<void(const juce::String&)> midiLearnCallback = {},
        std::function<void(int)> folderCallback = {}, std::function<void(int)> unloadCallback = {},
        std::function<void(int)> settingsCallback = {}, std::function<void(int)> keyboardLearn = {},
        std::function<float(int)> swellGetter = {},
        std::function<void(int, float)> swellSetter = {}, std::function<void(int)> swellLearn = {},
        std::function<bool(int)> swellLearning = {}, std::function<void()> stateChanged = {},
        std::function<std::vector<DivisionCouplerInfo>(int)> couplerGetter = {},
        std::function<void(const juce::String&, bool)> couplerSetter = {},
        std::function<bool(int)> tremulantGetter = {},
        std::function<void(int, bool)> tremulantSetter = {},
        std::function<float(int)> columnWeightGetter = {},
        std::function<void(int, float, int, float)> columnWeightSetter = {},
        std::function<void(int)> stopBuildCallback = {});
    ~Voicer();

    void rebuildUI(juce::Component& container, juce::Viewport& viewport);
    void saveState(const juce::File& file);
    juce::var createState() const;
    void loadState(const juce::File& file);
    // Stops of the loaded state the engine does not hold (their voicing is kept, see retainedStopStates).
    int retainedStopCount() const noexcept { return (int)retainedStopStates.size(); }
    // The Stop List as a Markdown table for a configuration's README: one column
    // per division, the rows in the order of the grid (row by row, left to
    // right) with the captions of the buttons; the rows nested in a stop folder
    // are not listed (the folder's caption carries their number).
    juce::String stopListMarkdown() const;
    // Every button of the grid, in grid order (row by row, left to right): the
    // stops, the transmissions and extensions, and the stop folders that have
    // at least one sound (their own or a child's). Rows nested in a stop folder
    // are not items (the folder is). THIS is what "a stop" means wherever stops
    // are counted or switched: never only the stops with samples of their own.
    struct GridItem { int manual = 0; Stop* stop = nullptr; int transmission = -1; bool folder = false; bool enabled = false; juce::String caption; };
    std::vector<GridItem> gridItems() const;
    // 0.8.206: the stop grid area of every division of the last layout (container
    // coordinates) - under the header with its coupler rows, down to the bottom; the
    // frozen picture of a load is composed from these per division.
    std::vector<std::pair<int, juce::Rectangle<int>>> divisionGridAreas() const;
    // 0.8.206 (the guided tour, the video script): the first row that satisfies the test, a division header's button by its text.
    StopRow* findRow(const std::function<bool(const StopRow&)>& test) const;
    juce::Component* headerButton(int manual, const juce::String& text) const;
    juce::Component* headerSwell(int manual) const;    // the swell bar of a division header (the video script drives it)
    // The video script (0.8.206): the arrange mode entered/left, an item dropped on a
    // cell of a division as the mouse would drop it (column < 0: the first free cell).
    void scriptArrange(int manual, bool on) { if (on) enterArrangeMode(manual); else exitArrangeMode(); }
    void scriptCouplerArrange(int manual);   // tests: the couplers' arrange mode of that division's header (for a picture)
    int testCouplerArrangeManual = -1;
    bool scriptDrop(int manual, const juce::String& name, int targetManual, int column, int row, bool duplicate);
    bool scriptCellCentre(int targetManual, int column, int row, juce::Point<int>& screen) const;       // the centre of a cell (column -1: the first free cell)
    bool scriptIndentPoint(int masterManual, const juce::String& masterName, juce::Point<int>& screen) const;   // a point on the open voicing of a stop folder (a drop there indents)
    bool scriptDropAt(int manual, const juce::String& name, juce::Point<int> screen, bool duplicate);  // the drop at a screen point as the mouse would make it
    void resetAll(bool resetGrid = true);   // reset voicing; optionally also stop grids and the stop pool
    // Forgets the grid cells of a division's own stops (transmissions keep theirs):
    // the next layout places them in load order (the Stop building table's order).
    void forgetGridCells(int manual);
    // 0.9.27 (the user: "grid upside down"): the division's rows reversed - the items of the last row come
    // first, the columns stay; the state is saved through stateChanged.
    void flipDivisionUpsideDown(int manual);
    // 0.9.205 "Stop order" (the user: the grid laid out by the usual standards): the division's buttons sorted by
    // what they are (StopKinds.h) and by their footage - the flues from the lowest to the highest, then the mixtures
    // and the cornet, then the reeds; from the bottom row upwards (fluesAtBottom) or from the top row downwards.
    // With two or more columns the principal chorus, its mixtures and the chorus reeds stand in the left part, the
    // rest in the right one. The cells before it are kept (one step back: restoreGridBeforeOrdering).
    void arrangeDivisionByKind(int manual, bool fluesAtBottom);
    bool hasGridBeforeOrdering(int manual) const { return gridBeforeOrdering.count(manual) != 0; }
    void restoreGridBeforeOrdering(int manual);
    std::map<int, std::map<juce::String, std::pair<int, int>>> gridBeforeOrdering;
    // Stop folders (Stop List): the stops indented under this master (same division).
    std::vector<Stop*> groupChildren(const Stop* master) const;
    struct NestedRow { Stop* stop; int level; int parent; };   // 0.9.150: level 1 a child, 2 a recording with a tremulant (parent: its child's place, -1 = the button's own)
    std::vector<NestedRow> nestedRows(const Stop* master) const;
    // ... and the transmissions indented under it (received in the master's division).
    std::vector<std::pair<Stop*, int>> groupChildTransmissions(const Stop* master) const;
    // The grid cell (column, row) an item of a division was placed in, if any.
    bool gridCellOf(int manual, const juce::String& key, int& column, int& row) const;
    // The Stop List applied a new order for a division: every item (stops and
    // transmissions, by grid key) is laid out afresh in this order, row by row.
    void setArrangeOrder(int manual, std::vector<juce::String> keys);
    // The grid cells of every transmission of a stop are forgotten (their keys
    // changed with the receiving division); the next layout places them again.
    void forgetTransmissionCells(const Stop* stop);
    // 0.9.7: a transmission that changed division (its 'manual' is the new one already) takes its grid
    // cell and pool entry along from 'oldManual'. The keys are permanent ids, nothing else is touched -
    // the wholesale forget above (kept for a stop that is removed) wiped every transmission of the stop.
    void moveTransmissionCell(const Stop* stop, int index, int oldManual);
    // Before a stop is removed from the engine: nothing of the voicer may still
    // point at it (transmission cells, the scroll target, the drag state).
    void forgetStop(Stop* stop);
    void refreshUndulationLabels();         // after the global celeste beat ratio changed
    void updateStopStates(); // sync UI after external changes (e.g., memory recall)
    void setNoteActive(int note, bool active);   // forward to all rows (every division: the panic's clearing)
    void setNoteActive(int manual, int note, bool active);   // the rows sounding in that division only (the routed note after the couplers, 0.9.53)
    void pulseManualActivity(int manual);        // thread-safe (called from the MIDI thread)
    void setActiveManualCount(int count) { activeManualCount = juce::jlimit(2, SamplerEngine::maxManuals, count); }
    double getManualActivityUntil(int manual) const noexcept
    {
        return manual >= 0 && manual < SamplerEngine::maxManuals ? manualActivityUntil[(size_t)manual].load(std::memory_order_relaxed) : 0.0;
    }
    // Coupler order changed by dragging in a division header (manual, coupler ids in new order).
    void setCouplerOrderSetter(std::function<void(int, const std::vector<juce::String>&)> setter)
    {
        couplerOrderSetter = std::move(setter);
    }
    bool isArrangeModeActive() const noexcept { return arrangeMode; }
    void exitArrangeMode();
    // Before the engine retires stops (a division reload): nothing here may point
    // at them afterwards (the drag and dwell state, the scroll target); the rows
    // are rebuilt by the caller right after.
    void dropStopReferences();
    // Arrange mode: a click on a free grid cell may also place a ready-made stop
    // that the loaded folder trees hold but the division does not: the owner
    // lists their names and adds the chosen one (its folders of every perspective).
    std::function<std::vector<juce::String>(int manual)> readyStopNames;
    std::function<void(int manual, int column, int row, const juce::String& name)> newStopRequest;
    // Arrange mode: a stop dropped into another division's grid. The owner moves
    // its table row (children included) and reloads both divisions; the grid cell
    // and the voicing state are already retargeted here.
    std::function<void(Stop*, int targetManual)> moveStopRequest;
    // The manual at a chapter (0.8.236: "Manual: ..." of the workspace's right-click menu).
    std::function<void(const juce::String&)> manualRequest;
    // Arrange mode: the "x" of a stop. The owner removes its Stop List row (after a
    // warning when it has transmissions) and reloads the division.
    std::function<void(Stop*)> removeStopRequest;
    // Arrange mode: a stop dropped on the open voicing of a stop folder is indented
    // under it. The owner moves its Stop List row there and reloads.
    std::function<void(Stop*, Stop* master)> indentStopRequest;
    // Arrange mode: a stop folder's child dropped on a grid cell leaves the folder
    // (the owner un-indents its Stop List row and reloads); its cell is set already.
    std::function<void(Stop*)> outdentStopRequest;
    // Arrange mode: a click on a free grid cell asked for a new empty stop (a stop
    // folder) there. The owner adds its Stop List row and reloads; the cell is set.
    std::function<void(int manual, int column, int row)> newStopFolderRequest;
    std::function<void(Stop*, int)> transpositionRequest;   // a stop's Transposition chosen in its voicing (0.8.158)
    std::function<void(Stop*, const juce::String&, bool)> noisePerspectiveRequest;   // 0.9.129: a noise button's perspective box (the Noises window's switch)
    std::function<void(Stop*, bool)> tremmedLoadRequest;       // 0.9.150: a recording with a tremulant into the memory / out of it
    std::function<void(Stop*, int)> tremmedDivisionRequest;    // ... and the division whose tremulant plays it
    std::function<void(Stop*, bool)> oneShotRequest;        // a stop's One-shot switch (0.8.158)
    std::function<void(Stop*, float)> releaseCrossfadeRequest;   // a stop's Release crossfade multiplier (0.9.62)
    // Arrange mode: a stop folder dropped under a stop (after the question was
    // answered "Merge"): the owner moves its children under that stop, the folder
    // itself too when it has pipes, otherwise the empty folder row is removed.
    std::function<void(Stop* folder, Stop* target)> mergeStopFolderRequest;
    // The question asked before a stop folder dissolves into another stop (grid and Stop List alike).
    static juce::String mergeFolderText(const juce::String& folderName, const juce::String& folderAlias, bool folderHasPipes,
        const juce::StringArray& children, const juce::String& targetName);
    // Arrange mode: the grid cell an item of a division will take at the next layout.
    void setGridCell(int manual, const juce::String& key, int column, int row) { stopCells[manual][key] = { column, row }; }
    // 0.9.128 (the user: the buttons of the noises "nikdy se nesmí integrovat mezi existující ... vždy pod existující
    // rejstříky, aby byly jasně oddělené"): the keys get cells UNDER the last row of the division's items as they
    // stand on the screen, a free row between - never a free cell among the stops. The visible layout is stored
    // first (as a drop does), so nothing else moves. False: no layout yet (nothing placed).
    bool placeUnderDivision(int manual, const juce::StringArray& keys);
    // The next loadState reads the saved state of (name, from) as belonging to
    // division 'to' (a stop moved between divisions keeps its voicing).
    void retargetSavedStop(const juce::String& name, int from, int to) { stateRetargets.push_back({ name, from, to, {} }); }
    // A stop that changed division under a new name (0.8.230: "Principal8" -> "Principal8 (2)" where the name was
    // taken): the cell it was dropped on goes under the new name, the cells and pool entries of its transmissions
    // ("tr:<from>:<old>[#n]") follow in every division, and the saved state is read as (newName, to).
    void stopMovedToDivision(int from, const juce::String& oldName, int to, const juce::String& newName, bool takesDroppedCell);
    // Is the screen position over a division column with an open voicing? (The
    // mouse wheel then belongs to the sliders, elsewhere it scrolls the workspace.)
    bool wheelBlockedAt(juce::Point<int> screenPosition) const;
    // Forgets the grid cells and pool of a division that no longer exists.
    void forgetDivision(int manual) { stopCells.erase(manual); hiddenStops.erase(manual); }
    // The stops of two divisions were exchanged (SamplerEngine::swapDivisions):
    // grid cells and pools follow, transmission keys carry the new home division.
    void swapDivisions(int a, int b);
    // Two program windows: divisions are laid out on the window ("screen") the
    // owner assigns them; without a second screen everything is on the first.
    void setSecondScreen(juce::Component* container, juce::Viewport* viewport)
    {
        screenContainers[1] = container;
        screenViewports[1] = viewport;
    }
    std::function<int(int)> screenGetter;   // manual -> 0 or 1
    // 0.9.80: the division's alias beside its numeral in the header (set by MainComponent; the owner rebuilds on a change).
    // 0.9.190: the divisional combination buttons of a division's heading - how many (0 = none), their size, a press,
    // their state (0 empty, 1 holds something, 2 its registration is on now) and their right-click menu.
    std::function<int(int)> divisionalCountGetter;
    std::function<bool()> divisionalSmallGetter;
    std::function<void(int, int)> divisionalPress;
    std::function<int(int, int)> divisionalStateGetter;
    std::function<void(int, int)> divisionalMenu;
    std::function<juce::String(int)> divisionAliasGetter;
    std::function<void(int, const juce::String&)> divisionAliasSetter;
    std::function<void()> couplersDialogRequest;   // 0.9.81: the coupler grid's menu opens the Couplers dialog
    // Compass (lowest, highest MIDI key) of a division: the per-key voicing
    // sliders of its stops cover exactly this range.
    void setCompassGetter(std::function<std::pair<int, int>(int)> getter) { compassGetter = std::move(getter); }
    std::pair<int, int> compassOf(int manual) const
    {
        if (compassGetter)
        {
            auto range = compassGetter(manual);
            range.first = juce::jlimit(0, 127, range.first);
            range.second = juce::jlimit(range.first, 127, range.second);
            return range;
        }
        return { noteMin, noteMax };
    }
    // Text describing the recorded temperament of a stop (matched by the owner
    // against its temperament tables); shown in the expanded voicing row.
    void setTemperamentDescriber(std::function<juce::String(const Stop*)> describer)
    {
        temperamentDescriber = std::move(describer);
    }
    // "Stop pool": stops taken off the grid of their division (their
    // transmissions in other divisions stay visible).
    bool isStopHidden(int manual, const juce::String& name) const;
    void setStopHidden(int manual, const juce::String& name, bool hidden);
    // Deletes transmission 'index' of 'stop' (same as lowering the count in the
    // stop's voicing); the pool of the target division offers this too. The UI
    // is rebuilt asynchronously (callers may sit inside a control of that UI).
    void removeTransmission(Stop* stop, int index);
    // Caption of a transmission button: its alias, or the stop name with the
    // footage of the transposition and the mark: "Principal 16' (Ext.)" for an 8' stop shifted
    // by -12 in its own division, "Principal 16' (Trsm.)" in another division; an alias gets the same mark.
    static juce::String transmissionLabel(const Stop* stop, int index);
    // JSON of a stop's transmissions ([{manual, shift, enabled}, ...]) and back;
    // older states with transmissionMask / transmissionEnabledMask are converted.
    static juce::var transmissionsToVar(const Stop* stop);
    static std::vector<Stop::Transmission> transmissionsFromVar(const juce::var& stopObj, int primaryManual);

private:
    std::map<int, std::set<juce::String>> hiddenStops;
    std::optional<std::pair<int, int>> pendingMoveCell;   // the cell a stop was dropped on in another division, written once the owner has named it (0.8.230)
    // Stop arrangement: per division a grid cell (column, row) for every stop the
    // user has placed. Unplaced stops fill the free cells column by column.
    std::map<int, std::map<juce::String, std::pair<int, int>>> stopCells;
    // 0.9.4: the one-column relayout rule is judged ONCE per loaded file (never after the user's own drops),
    // and only for cells made with a single column: the columns the layout had are saved as "stopGridColumns".
    int placementColumnsSeen[SamplerEngine::maxManuals]{};   // per division: the columns the last layout placed its items over
    std::map<int, int> savedGridColumns;                       // per division: the columns the loaded file's cells were made with (absent = unknown)
    std::set<int> firstColumnCheckPending;                     // divisions whose cells came from a file and were not judged yet
    bool arrangeMode = false;
    int arrangeManual = -1;
    int couplerArrangeManual = -1;   // division whose coupler buttons are being arranged (survives rebuilds)
    // 0.9.79 (#233): the couplers' cells per division (coupler id -> col, row; the voicing state's "couplerGrid")
    // and the size of the coupler buttons (the Couplers dialog's "Button size": 0.8 / 1 / 1.3).
    std::map<int, std::map<juce::String, std::pair<int, int>>> couplerCells;
    float couplerButtonScale = 1.0f;
public:
    void setCouplerButtonScale(float scale) { couplerButtonScale = scale; }
private:
    float arrangeDashPhase = 0.0f;
    struct CompactCell
    {
        juce::String key;                // grid item key (stop name or transmission key); empty = free cell
        int manual = 0, column = 0, row = 0;
        juce::Rectangle<int> bounds;     // container coordinates
    };
    std::vector<CompactCell> compactCells;           // every grid cell of the last layout
    struct GridGeometry { int x = 0, drawWidth = 1, cellHeight = 1, columns = 1, top = 0, bottom = 0, rows = 0; bool valid = false; };
    std::array<GridGeometry, SamplerEngine::maxManuals> gridGeometry{};   // per division, container coordinates
    juce::OwnedArray<juce::Component> arrangeOverlays;   // faint cell outlines while arranging
    juce::Component::SafePointer<juce::Component> uiContainer;
    juce::Viewport* uiViewport = nullptr;
    std::unique_ptr<juce::Timer> arrangeAnimator;
    std::unique_ptr<juce::Timer> progressAnimator;   // 5 Hz: the copy-build strips on the stop buttons
    std::unique_ptr<juce::MouseListener> arrangeExitListener;
    std::function<void(int, const std::vector<juce::String>&)> couplerOrderSetter;
    std::function<juce::String(const Stop*)> temperamentDescriber;
    std::function<std::pair<int, int>(int)> compassGetter;
    std::array<juce::Rectangle<int>, SamplerEngine::maxManuals> columnBounds{};   // division columns of the last layout (container coordinates)
    std::array<bool, SamplerEngine::maxManuals> columnHasVoicing{};                 // ... and whether a voicing is open in them
    std::array<int, SamplerEngine::maxManuals> columnScreen{};                       // ... and the screen (container) they are on
    std::array<juce::Component*, 2> screenContainers{ nullptr, nullptr };
    std::array<juce::Viewport*, 2> screenViewports{ nullptr, nullptr };
    int screenOf(int manual) const
    {
        return screenContainers[1] != nullptr && screenGetter && screenGetter(manual) == 1 ? 1 : 0;
    }
    juce::Component* containerOf(int manual) const { return screenContainers[(size_t)screenOf(manual)]; }
    // Lays one screen out; returns true when the content is taller than the viewport (a vertical
    // scrollbar will show - the layout is then done again with the bar's width reserved, 0.9.15).
    bool layoutScreen(int screen, juce::Component& container, juce::Viewport& viewport, bool reserveVerticalBar);
    std::vector<Stop*> orderedDivisionStops(int manual) const;
    void enterArrangeMode(int manual);
    void dropItem(int manual, const juce::String& key, juce::Component* row, juce::Point<int> screenPosition, bool duplicate);
    void removeItem(int manual, const juce::String& key);
    // The open stop folder under a screen point that could take the dragged item as
    // a child (nullptr when there is none); the indicator follows the mouse.
    StopRow* indentTargetAt(int manual, const juce::String& key, juce::Point<int> screenPosition) const;
    void updateIndentIndicator(int manual, const juce::String& key, juce::Point<int> screenPosition);
    std::unique_ptr<juce::Component> indentMarker;   // the orange bar under a stop folder's button while a drop would indent
    // Indenting under any stop (it becomes a stop folder): the dragged item rests
    // over the stop's button for a moment - a dim bar appears under the button -
    // then is pulled a little down onto the bar, which lights up: the drop indents.
    // Pulled back up, the bar dims again and the drop is an ordinary move/swap.
    struct Dwell
    {
        juce::Component::SafePointer<StopRow> row;   // the stop rested over
        double since = 0.0;                          // when the rest began
        juce::Point<int> anchor;                     // where the item was when the bar appeared
        bool shown = false, armed = false;
    } dwell;
    struct Hover { bool active = false; int manual = 0; juce::String key; juce::Point<int> position; } lastHover;   // re-evaluated by the animator while the mouse rests
    bool hoverCopy = false;   // the current drag makes a copy: a folder's own child may be copied into the folder again
    StopRow* dwellCandidateAt(int manual, const juce::String& key, juce::Point<int> screenPosition) const;
    void resetDwell();
    // Arrange mode: a click on a free cell - a menu offers a new stop folder there and the division's pooled items.
    void freeCellClicked(int manual, int column, int row, juce::Point<int> screenPosition);
    // The stop (and transmission index, -1 for the stop itself) a grid key of a division stands for.
    bool resolveItem(int manual, const juce::String& key, Stop*& stop, int& transmissionIndex) const;
    struct StateRetarget { juce::String name; int from, to; juce::String newName; };   // newName empty: the same name
    std::vector<StateRetarget> stateRetargets;
    // The voicing of stops the state names but the engine does not hold right
    // now (folders not found on this machine, a tree not loaded yet): kept
    // verbatim and written back by createState, so that a load that could not
    // build every stop never loses what the user voiced - including the
    // transmissions grouped under a stop folder, which live in these entries.
    std::vector<juce::var> retainedStopStates;
    std::map<int, std::vector<juce::String>> arrangeOrders;   // per division: the order the next layout places every item in

public:
    // Grid key of a transmission of 'stop' in its receiving division: the first
    // one into a division keeps the old key, further ones carry "#ordinal".
    static juce::String transmissionKey(const Stop* stop, int index);
    SamplerEngine& engine;
    juce::OwnedArray<StopRow> stopRows;   // stops and transmissions alike
    juce::OwnedArray<juce::Component> sectionDividers;
    int noteMin = 128, noteMax = 0;
    int sliderWidth = 22;               // 0.9.134 (the user: 21 px, the numbers 8 px - the voicing as narrow as it goes; 30 before)
    // Folding of the per-key rows in every expanded voicing (remembered by the owner).
    int stopRowTopHeight = 50;
    int stopRowBottomHeight = 180;      // sliders only (labels are on top of them)
    int margin = 12;
    std::function<void(const juce::String&)> midiLearnCallback;
    std::function<void(int)> folderCallback;
    std::function<void(int)> unloadCallback;
    std::function<void(int)> settingsCallback;
    std::function<void(int)> keyboardLearn;
    std::function<float(int)> swellGetter;
    std::function<void(int, float)> swellSetter;
    std::function<void(int)> swellLearn;
    std::function<bool(int)> swellLearning;
    std::function<void()> stateChanged;
    std::function<std::vector<DivisionCouplerInfo>(int)> couplerGetter;
    std::function<void(const juce::String&, bool)> couplerSetter;
    std::function<bool(int)> tremulantGetter;
    std::function<void(int, bool)> tremulantSetter;
    std::function<float(int)> columnWeightGetter;
    std::function<void(int, float, int, float)> columnWeightSetter;
    std::function<void(int)> stopBuildCallback;   // "Stops..." in the division header: the Stop building table
public:
    // The division header's notice of sample folder trees that are not on this
    // computer ("" = none): read when the columns are built, so the main
    // component rebuilds the columns when the set of missing trees changes.
    std::function<juce::String(int)> missingTreesGetter;
    std::function<juce::String(int)> missingTreesDetail;   // the tooltip: the paths and what to do
    std::function<void(int)> missingTreesAction;           // a click on the notice: replace a tree / open the Stop List
    std::function<void(int)> divisionMenu;                 // right-click on a division header's background: its feature settings
private:
    Stop* scrollTarget = nullptr;
    int activeManualCount = 2;
    juce::OwnedArray<juce::Component> sectionHeaders;
    std::array<std::atomic<double>, SamplerEngine::maxManuals> manualActivityUntil{};

    void computeNoteRange();
    void updateUI();        // rebuild all rows
};
