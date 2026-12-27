#include "voicer.h"
#include "StopKinds.h"
#include "CrashHandler.h"
#include "UIScale.h"

static juce::String canonicalPerspectiveName(juce::String name)
{
    return name.equalsIgnoreCase("misc.") ? juce::String("default") : name;
}

juce::var Voicer::transmissionsToVar(const Stop* stop)
{
    juce::Array<juce::var> list;
    for (const auto& t : stop->transmissions)
    {
        juce::DynamicObject::Ptr obj = new juce::DynamicObject();
        if (t.id > 0) obj->setProperty("id", t.id);   // 0.9.7: the permanent identity
        obj->setProperty("manual", t.manual);
        obj->setProperty("shift", t.shift);
        obj->setProperty("db", t.db);
        obj->setProperty("enabled", t.enabled);
        if (t.alias.isNotEmpty()) obj->setProperty("alias", t.alias);
        if (t.groupMaster.isNotEmpty()) obj->setProperty("groupMaster", t.groupMaster);
        if (t.folderChild() && !t.folderRowOn) obj->setProperty("folderRowOff", true);   // 0.9.161: its own switch under a stop folder
        if (!t.showFootage) obj->setProperty("showFootage", false);                       // 0.9.185: its button without a footage
        obj->setProperty("formantFollowPct", juce::roundToInt(t.formantFollow * 100.0f));
        if (t.keyDisabled.any())
        {
            juce::Array<juce::var> off;
            for (int key = 0; key < 128; ++key) if (t.keyDisabled.test((size_t)key)) off.add(key);
            obj->setProperty("disabledKeys", off);
        }
        juce::DynamicObject::Ptr perKey = new juce::DynamicObject();
        bool anyKey = false;
        for (int key = 0; key < 128; ++key)
            if (std::abs(t.keyDb[(size_t)key]) > 1.0e-4f)
            {
                perKey->setProperty(juce::Identifier(juce::String(key)), t.keyDb[(size_t)key]);
                anyKey = true;
            }
        if (anyKey) obj->setProperty("perKeyDb", juce::var(perKey.get()));
        juce::DynamicObject::Ptr perKeyTone = new juce::DynamicObject();
        bool anyTone = false;
        for (int key = 0; key < 128; ++key)
            if (std::abs(t.keyTone[(size_t)key]) > 1.0e-4f)
            {
                perKeyTone->setProperty(juce::Identifier(juce::String(key)), t.keyTone[(size_t)key]);
                anyTone = true;
            }
        if (anyTone) obj->setProperty("perKeyTone", juce::var(perKeyTone.get()));
        juce::DynamicObject::Ptr perKeyAttack = new juce::DynamicObject();   // 0.9.136
        bool anyAttack = false;
        for (int key = 0; key < 128; ++key)
            if (t.attackKeyMs[(size_t)key] != 0.0f)
            {
                perKeyAttack->setProperty(juce::Identifier(juce::String(key)), t.attackKeyMs[(size_t)key]);
                anyAttack = true;
            }
        if (anyAttack) obj->setProperty("perKeyAttackMs", juce::var(perKeyAttack.get()));
        if (t.attackChiffOff.any()) obj->setProperty("attackChiffOff", Stop::keyListOf(t.attackChiffOff));   // 0.9.214
        list.add(juce::var(obj.get()));
    }
    return list;
}

std::vector<Stop::Transmission> Voicer::transmissionsFromVar(const juce::var& stopObj, int primaryManual)
{
    std::vector<Stop::Transmission> list;
    if (const auto* array = stopObj.getProperty("transmissions", juce::var()).getArray())
    {
        for (const auto& item : *array)
        {
            if (!item.isObject()) continue;
            Stop::Transmission t;
            t.id = juce::jmax(0, (int)item.getProperty("id", 0));   // 0.9.7 (0: the engine assigns one)
            t.manual = juce::jlimit(0, SamplerEngine::maxManuals - 1, (int)item.getProperty("manual", 0));
            t.shift = juce::jlimit(-Stop::Transmission::maxShift, Stop::Transmission::maxShift, (int)item.getProperty("shift", 0));
            t.db = juce::jlimit(-10.0f, 10.0f, (float)(double)item.getProperty("db", 0.0));
            t.enabled = (bool)item.getProperty("enabled", false);
            t.alias = item.getProperty("alias", "").toString();
            t.groupMaster = item.getProperty("groupMaster", "").toString();
            t.folderRowOn = !(bool)item.getProperty("folderRowOff", false);   // 0.9.161 (absent = on: an older file's rows all sound with their folder)
            t.showFootage = (bool)item.getProperty("showFootage", true);   // 0.9.185 (absent = shown)
            t.formantFollow = juce::jlimit(0.0f, 1.0f, (float)(double)item.getProperty("formantFollowPct", 100.0 * SamplerEngine::defaultFormantFollow) / 100.0f);
            if (auto* off = item.getProperty("disabledKeys", juce::var()).getArray())
                for (const auto& key : *off)
                    if ((int)key >= 0 && (int)key < 128) t.keyDisabled.set((size_t)(int)key);
            if (auto* perKey = item.getProperty("perKeyDb", juce::var()).getDynamicObject())
                for (const auto& prop : perKey->getProperties())
                {
                    const int key = prop.name.toString().getIntValue();
                    if (key >= 0 && key < 128) t.keyDb[(size_t)key] = juce::jlimit(-24.0f, 24.0f, (float)(double)prop.value);
                }
            if (auto* perKeyTone = item.getProperty("perKeyTone", juce::var()).getDynamicObject())
                for (const auto& prop : perKeyTone->getProperties())
                {
                    const int key = prop.name.toString().getIntValue();
                    if (key >= 0 && key < 128) t.keyTone[(size_t)key] = juce::jlimit(-9.0f, 9.0f, (float)(double)prop.value);
                }
            if (auto* perKeyAttack = item.getProperty("perKeyAttackMs", juce::var()).getDynamicObject())   // 0.9.136
                for (const auto& prop : perKeyAttack->getProperties())
                {
                    const int key = prop.name.toString().getIntValue();
                    if (key >= 0 && key < 128) t.attackKeyMs[(size_t)key] = juce::jlimit(-300.0f, 300.0f, (float)(double)prop.value);
                }
            t.attackChiffOff = Stop::keysOfList(item.getProperty("attackChiffOff", juce::var()));   // 0.9.214 (absent = every cut key with its beginning)
            list.push_back(t);
        }
        return list;
    }
    // Older states: one plain transmission per bit of the masks.
    const int legacyMask = (int)stopObj.getProperty("manualMask", 0);
    const int mask = (int)stopObj.getProperty("transmissionMask", legacyMask & ~(1 << juce::jlimit(0, SamplerEngine::maxManuals - 1, primaryManual)));
    const int enabledMask = (int)stopObj.getProperty("transmissionEnabledMask", 0);
    for (int manual = 0; manual < SamplerEngine::maxManuals; ++manual)
        if ((mask & (1 << manual)) != 0 && manual != primaryManual)
        {
            Stop::Transmission t;
            t.manual = manual;
            t.enabled = (enabledMask & (1 << manual)) != 0;
            list.push_back(t);
        }
    return list;
}

namespace
{
    bool stopSwipeActive = false;
    bool stopSwipeEnable = false;
    std::vector<StopRow*> stopSwipeRows;
}

//==============================================================================
namespace
{
    // Popup menu of the transposition combobox: the octave steps (0, +-12, +-24)
    // are drawn bold so they stand out in the long list.
    struct BoldOctavesLookAndFeel final : public juce::LookAndFeel_V4
    {
        std::set<juce::String> boldTexts;
        void drawPopupMenuItem(juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
            bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
            const juce::String& shortcutKeyText, const juce::Drawable* icon, const juce::Colour* textColour) override
        {
            if (isSeparator || boldTexts.count(text) == 0)
            {
                juce::LookAndFeel_V4::drawPopupMenuItem(g, area, isSeparator, isActive, isHighlighted, isTicked,
                    hasSubMenu, text, shortcutKeyText, icon, textColour);
                return;
            }
            auto r = area.reduced(1);
            if (isHighlighted && isActive)
            {
                g.setColour(findColour(juce::PopupMenu::highlightedBackgroundColourId));
                g.fillRect(r);
                g.setColour(findColour(juce::PopupMenu::highlightedTextColourId));
            }
            else
                g.setColour(textColour != nullptr ? *textColour : findColour(juce::PopupMenu::textColourId));
            if (!isActive) g.setOpacity(0.3f);
            auto font = getPopupMenuFont().boldened();
            g.setFont(font);
            r.reduce(juce::jmin(5, area.getWidth() / 20), 0);
            auto iconArea = r.removeFromLeft(juce::roundToInt(font.getHeight() * 1.2f)).toFloat();
            if (isTicked)
            {
                const auto tick = getTickShape(1.0f);
                g.fillPath(tick, tick.getTransformToScaleToFit(iconArea.reduced(iconArea.getWidth() / 5.0f, 0.0f), true));
            }
            r.removeFromRight(3);
            g.drawFittedText(text, r, juce::Justification::centredLeft, 1);
        }
    };

    std::unique_ptr<BoldOctavesLookAndFeel> makeBoldOctavesLookAndFeel()
    {
        auto lnf = std::make_unique<BoldOctavesLookAndFeel>();
        // The menu look follows the application's look and feel.
        auto& base = juce::LookAndFeel::getDefaultLookAndFeel();
        for (const int colourId : { (int)juce::PopupMenu::backgroundColourId, (int)juce::PopupMenu::textColourId,
            (int)juce::PopupMenu::highlightedBackgroundColourId, (int)juce::PopupMenu::highlightedTextColourId,
            (int)juce::ComboBox::backgroundColourId, (int)juce::ComboBox::textColourId, (int)juce::ComboBox::outlineColourId,
            (int)juce::ComboBox::buttonColourId, (int)juce::ComboBox::arrowColourId, (int)juce::ComboBox::focusedOutlineColourId })
            lnf->setColour(colourId, base.findColour(colourId));
        return lnf;
    }

    const juce::String divisionNames[8]{ "Pedal", "I.", "II.", "III.", "IV.", "V.", "VI.", "VII." };
}

juce::String StopRow::caption() const
{
    if (auto* t = transmission()) return Voicer::transmissionLabel(stop, transmissionIndex);
    // 0.9.150: a recording with a tremulant names the division whose tremulant plays it, and says when it is not in the memory.
    if (tremmedRow())
    {
        const juce::String name = "Tremmed " + divisionNames[juce::jlimit(0, 7, stop->tremmedManual)].replace("Pedal", "P.");
        if (!SamplerEngine::stopHoldsSamples(stop)) return name + (stop->reloading.load(std::memory_order_relaxed) ? "  (loading)" : "  (not loaded)");
        // 0.9.156: no tremulant that shakes its stop's division runs at the speed it was recorded at (the rate was
        // moved, or its stop came from a division with another speed): nothing plays it as things stand - said on
        // the button.
        if (!engine.recordingHasTremulant(stop))
        {
            // The user's wording ("needs trem. at ... Hz"): it tells that the recording comes on by itself once the
            // tremulant of the division is set so.
            return name + "\n" + (stop->tremmedHz > 0.0f ? "needs trem. at " + juce::String(stop->tremmedHz, 1) + " Hz" : juce::String("needs its tremulant"));
        }
        return name;
    }
    // A stop folder shows how many ranks sound with it (a Roman numeral: the
    // children, plus the master itself when it has pipes of its own).
    if (childrenGetter)
    {
        const auto children = childrenGetter(stop);
        const int transmissions = childTransmissionsGetter ? (int)childTransmissionsGetter(stop).size() : 0;
        if ((!children.empty() || transmissions > 0) && stop->showRankCount)
        {
            bool sounds = false;
            for (int note = 0; note < 128 && !sounds; ++note) sounds = stop->hasNoteInAnyRank(note);
            return stop->displayName() + "  [" + romanNumeral((int)children.size() + transmissions + (sounds ? 1 : 0)) + "]";
        }
    }
    return stop->displayName();
}

StopRow::StopRow(Stop* stop, SamplerEngine& engine, int noteMin, int noteMax, int sliderWidth,
    std::function<void(const juce::String&)> midiLearnCallback, std::function<void(Stop*)> relayout,
    int activeManualCount, std::function<void()> stateChanged, int transmissionIndexIn)
    : stop(stop), engine(engine), transmissionIndex(transmissionIndexIn), noteMin(noteMin), noteMax(noteMax),
      sliderWidth(sliderWidth), midiLearnCallback(std::move(midiLearnCallback)), relayout(std::move(relayout)),
      stateChanged(std::move(stateChanged))
{
    stopSwipeRows.push_back(this);
    SwipeSwitch::add(&stopButton, [this](bool enabled) { applyStopState(enabled); });
    // Stop button
    stopButton.setButtonText(caption());
    stopButton.setColour(juce::TextButton::buttonColourId,
        routeEnabled() ? onColour() : juce::Colours::darkgrey);
    stopButton.setTooltip(isTransmission() ? "A transmission: the pipes of another stop played here. Click: on or off. Right-click: MIDI learn. Press for two seconds: arrange mode." : "Click: the stop on or off. Right-click: MIDI learn. Press for two seconds: arrange mode (drag stops between cells and divisions).");
    addAndMakeVisible(stopButton);
    stopButton.addMouseListener(this, false);
    voicingToggle.setTooltip("Show/hide voicing controls");
    voicingToggle.setButtonText(isExpanded() ? "-" : "+");
    // Arrange mode: the "x" in the button's top-left corner removes the item.
    addChildComponent(removeButton);
    removeButton.setColour(juce::TextButton::buttonColourId, juce::Colours::red);   // the red of PANIC and GLOBAL RESET
    removeButton.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    removeButton.setTooltip(transmissionIndexIn >= 0 ? "Remove this transmission"
        : "Remove this stop from the organ (its Stop List row goes; a warning names its transmissions first)");
    removeButton.onClick = [this] { if (arrange.remove) arrange.remove(this); };
    voicingToggle.onClick = [this]
    {
        const bool expand = !isExpanded();
        if (expand)
        {
            // One division's voicing at a time: the other divisions fold up.
            const int division = divisionIndex();
            for (auto* other : this->engine.getStops())
            {
                if (other->primaryManual != division) other->voicingExpanded = false;
                for (auto& t : other->transmissions) if (t.manual != division) t.voicingExpanded = false;
            }
        }
        if (auto* t = transmission()) t->voicingExpanded = expand;
        else
        {
            this->stop->voicingExpanded = expand;
            // A stop folder lists its children under its open voicing (each opens
            // its own voicing when asked). Folding the master up folds them too.
            // 0.9.161: their on / off is their own - folding no longer puts them back to the folder's state.
            if (childrenGetter)
            {
                const auto children = childrenGetter(this->stop);
                if (!expand) for (auto* child : children) child->voicingExpanded = false;
                if (!expand && childTransmissionsGetter)
                    for (const auto& [source, index] : childTransmissionsGetter(this->stop))
                        source->transmissions[(size_t)index].voicingExpanded = false;
            }
        }
        if (this->relayout)
        {
            juce::Component::SafePointer<StopRow> safeThis(this);
            auto callback = this->relayout;
            auto* target = this->stop;
            juce::MessageManager::callAsync([safeThis, callback = std::move(callback), target]() mutable
            {
                if (safeThis != nullptr) callback(target);
            });
        }
    };
    addAndMakeVisible(voicingToggle);
    {
        // F1 over a control opens its chapter of the manual (0.8.232).
        auto chapter = [](juce::Component& c, const char* name) { c.getProperties().set("manualChapter", juce::String(name)); };
        const bool trsm = isTransmission();
        chapter(*this, "The voicing row");
        chapter(stopButton, trsm ? "Transmissions and extensions" : "Stop buttons");
        chapter(voicingToggle, "The voicing row");
        chapter(shiftBox, "Transposition"); chapter(transpositionLabel, "Transposition");
        chapter(aliasBox, "Alias"); chapter(aliasLabel, "Alias");
        chapter(oneShotToggle, "One-shot"); chapter(rankCountToggle, "Rank count"); chapter(releaseFadeBox, "Release crossfade");
        chapter(footageToggle, "Footage");   // 0.9.153
        chapter(globalSlider, trsm ? "Transmissions and extensions" : "Stop volume"); chapter(globalLabel, trsm ? "Transmissions and extensions" : "Stop volume");
        chapter(gainSlider, "Attack Gain and Attack Time"); chapter(gainLabel, "Attack Gain and Attack Time");
        chapter(attackSlider, "Attack Gain and Attack Time"); chapter(attackLabel, "Attack Gain and Attack Time");
        chapter(attackDelaySlider, "Attack Gain and Attack Time"); chapter(attackDelayLabel, "Attack Gain and Attack Time");
        chapter(randomPitchSlider, "Random pitch error"); chapter(randomPitchLabel, "Random pitch error");
        chapter(undulationSlider, "Undulation (beats/s at a1)"); chapter(undulationLabel, "Undulation (beats/s at a1)");
        chapter(formantSlider, "Formants (filled pipes)"); chapter(formantLabel, "Formants (filled pipes)");
        chapter(diapasonLabel, "Orig. Pitch / temperament"); chapter(sourceLabel, "Transmissions and extensions");
        chapter(volumeReset, "Volume per key and Treble per key"); chapter(toneReset, "Volume per key and Treble per key");
    }

    static const juce::String manualNames[8] { "P.", "I.", "II.", "III.", "IV.", "V.", "VI.", "VII." };
    transmissionLabel.setText("Transmissions:", juce::dontSendNotification);
    transmissionLabel.setJustificationType(juce::Justification::centredRight);
    // Transmissions are added and removed in the Stop List; the boxes stay hidden.
    addChildComponent(transmissionLabel);

    ranksLabel.setText("Perspectives:", juce::dontSendNotification);
    ranksLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(ranksLabel);
    std::vector<Stop*> rankSources{ stop };
    for (auto& rank : stop->ranks) rankSources.push_back(rank.get());
    // The boxes in the order of the perspectives (0.8.231: the perspective patterns' order, like the Stop List columns).
    std::stable_sort(rankSources.begin(), rankSources.end(), [this](const Stop* a, const Stop* b)
    {
        const int ia = this->engine.perspectiveOrderIndex(a->perspective), ib = this->engine.perspectiveOrderIndex(b->perspective);
        return ia != ib ? ia < ib : a->perspective.compareNatural(b->perspective) < 0;
    });
    if (this->stop->container && this->stop->noiseButton != 0)
    {   // 0.9.129: a noise's button - the perspectives of the NOISE, their switches the same values as in the Noises window
        rankSources.clear();
        for (const auto& [name, on] : this->stop->noisePerspectives)
        {
            auto* button = rankButtons.add(new juce::ToggleButton(name.isEmpty() ? juce::String("(all)") : name));
            button->getProperties().set("manualChapter", "The Noises window");
            button->setToggleState(on, juce::dontSendNotification);
            button->setTooltip("This perspective of the noise on or off - the same switch as in the Noises window.");
            const juce::String perspective = name;
            button->onClick = [this, perspective, button]
            {
                if (noisePerspectiveRequest) noisePerspectiveRequest(this->stop, perspective, button->getToggleState());
            };
            addAndMakeVisible(button);
        }
    }
    for (auto* rank : rankSources)
    {
        auto* button = rankButtons.add(new juce::ToggleButton(rank->perspective));
        button->getProperties().set("manualChapter", "Perspective boxes");   // F1 (0.8.232)
        button->setToggleState(rank->rankEnabled, juce::dontSendNotification);
        button->setTooltip("This perspective of the stop on or off (its samples stay loaded). A held key keeps what it sounds with; the next key follows the box.");   // 0.9.148: it had none
        button->onClick = [this, rank, button]
        {
            this->engine.setRankEnabled(this->stop, rank, button->getToggleState());
            if (this->stateChanged) this->stateChanged();
        };
        addAndMakeVisible(button);
    }
    // Velocity layers: files "_NNN" after the key play for velocities up to NNN.
    velocityLabel.setText("Velocity layers:", juce::dontSendNotification);
    velocityLabel.setFont(juce::FontOptions(12.5f));
    velocityLabel.setJustificationType(juce::Justification::centredRight);
    addChildComponent(velocityLabel);
    if (!isTransmission())
    {
        const auto layers = stop->velocityLayerValues();
        for (const int maxVelocity : layers)
        {
            const juce::String suffix = "_" + juce::String(maxVelocity).paddedLeft('0', 3);
            auto* button = velocityButtons.add(new juce::ToggleButton(suffix));   // the suffix alone; the tooltip and the manual explain
            button->setToggleState(!stop->velocityLayerDisabled.test((size_t)maxVelocity), juce::dontSendNotification);
            button->setTooltip("Sample files named with \"" + suffix + "\" after the key (e.g. 060-C" + suffix + ".wav) play for key "
                "velocities up to " + juce::String(maxVelocity) + "; above that the plain file plays (or the next layer up). "
                "Unticked, these velocities use the next layer up or the plain samples as well.\n\n"
                "Special use: when a stop has plain samples and most of its keys also carry " + suffix + " files, the "
                + suffix + " files are usually the original recordings and the plain ones the fine-tuned versions (the "
                "harmonics tuned inside the audio - a rare treatment for detuned mixtures). Untick " + suffix
                + " to hear only the fine-tuned samples.");
            button->onClick = [this, maxVelocity, button]
            {
                this->engine.setVelocityLayerEnabled(this->stop, maxVelocity, button->getToggleState());
                if (this->stateChanged) this->stateChanged();
            };
            addChildComponent(button);
        }
        if (!layers.empty())
        {
            // The plain files are the top layer ("_128"): they can be switched off too.
            auto* button = velocityButtons.add(new juce::ToggleButton("_128"));
            button->setToggleState(!stop->plainLayerDisabled(), juce::dontSendNotification);
            button->setTooltip("The sample files without a \"_NNN\" suffix: the top velocity layer, played for key velocities above "
                + juce::String(layers.back()) + ". Unticked, those velocities play the highest layer that is ticked instead (its "
                "release too). When nothing is ticked the plain files play anyway - a key never falls silent.");
            button->onClick = [this, button]
            {
                this->engine.setVelocityLayerEnabled(this->stop, 128, button->getToggleState());
                if (this->stateChanged) this->stateChanged();
            };
            addChildComponent(button);
        }
    }

    // Recorded diapason of the stop (the 440 Hz normalisation is a global switch
    // in the Temperaments dialog).
    {
        if (stop->container && stop->noiseButton != 0)
            origText = "Noise (no pipes)";
        else if (stop->container && stop->tremmedManual >= 0)   // 0.9.150
            origText = "Not in the memory - click its button to load it.";
        else if (stop->container)
            origText = juce::String("Stop folder (no pipes of its own). Each subordinate stop in its branch is voiced separately below ")
                + juce::String(juce::CharPointer_UTF8("\xe2\x86\x93"));
        else if (!stop->tuningInfoAvailable) origText = "Orig. Pitch: no pitch data in the samples";
        else
        {
            origText = "Orig. Pitch: a1 = " + juce::String(stop->measuredDiapasonHz, 1) + " Hz";
            for (const auto& rank : stop->ranks)
                if (rank->tuningInfoAvailable && std::abs(rank->measuredDiapasonHz - stop->measuredDiapasonHz) > 0.3f)
                    origText << " / " << juce::String(rank->measuredDiapasonHz, 1);
            // The smpl footage (per break segment), and in brackets the footage the
            // pipes really sound at when a compound stop's fundamental is missing ("8' (2 2/3')").
            if (stop->footageSounding.isNotEmpty()) origText << "; " << stop->footageSounding;
            else if (stop->footageBreaks.isNotEmpty()) origText << "; " << stop->footageBreaks;   // rank with breaks
            else if (stop->footageKnown) origText << "; " << SamplerEngine::footageName(stop->footageSemitones);
            float celeste = stop->detectedCelesteBeats;
            for (const auto& rank : stop->ranks)
                if (std::abs(celeste) < 1.0e-3f) celeste = rank->detectedCelesteBeats;
            if (std::abs(celeste) >= 1.0e-3f)
                origText << "; celeste " << (celeste > 0.0f ? "+" : "") << juce::String(celeste, 1) << " beats/s at a1";
        }
        diapasonLabel.setText(origText, juce::dontSendNotification);   // same font size as "Perspectives:"
        diapasonLabel.setJustificationType(juce::Justification::centredLeft);
        diapasonLabel.setVisible(stop->voicingExpanded);
        addAndMakeVisible(diapasonLabel);
    }
    // Undulation (celeste): beats per second at a1; only meaningful once the
    // stop is tuned to 440 Hz, so it is greyed out otherwise.
    undulationSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    undulationSlider.setRange(-7.0, 7.0, 0.1);
    undulationSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 56, 18);
    undulationSlider.setValue(stop->undulationBeats, juce::dontSendNotification);
    undulationSlider.setDoubleClickReturnValue(true, 0.0);
    undulationSlider.setScrollWheelEnabled(true);
    undulationSlider.addMouseListener(this, false);   // right-click: MIDI Learn like the other voicing sliders
    undulationSlider.setTooltip("Celeste: beats per second against an in-tune rank at a1 (negative = flat). "
        "Beats grow with pitch; how much faster the top of the compass beats than the bottom is set in "
        "Configuration Editor > Advanced global audio (Celeste beats).");
    undulationSlider.onValueChange = [this]
    {
        this->stop->undulationManual = true;   // from now on the saved value rules, not the detection
        this->engine.setStopUndulation(this->stop, (float)undulationSlider.getValue());
        refreshUndulationLabel();
        if (this->stateChanged) this->stateChanged();
    };
    undulationSlider.setEnabled(engine.getTuneAllTo440());
    undulationSlider.setVisible(stop->voicingExpanded);
    addAndMakeVisible(undulationSlider);
    undulationLabel.setFont(juce::FontOptions(12.5f));
    undulationLabel.setJustificationType(juce::Justification::centredLeft);
    undulationLabel.setVisible(stop->voicingExpanded);
    refreshUndulationLabel();

    // Transposition: a transmission's shift (its pipes borrowed from the source
    // stop), or (0.8.158) the stop's own - the key plays the pipe meant for the key
    // this many semitones away, its transmissions add their shift on top. The list
    // holds the pure intervals of the harmonic series with the footage each gives.
    {
        auto* t = transmission();
        transpositionLabel.setText("Transposition:", juce::dontSendNotification);
        transpositionLabel.setJustificationType(juce::Justification::centredRight);
        transpositionLabel.setTooltip(t != nullptr
            ? "Extension: the key sounds the pipe this many semitones away, as a pure interval of the key (harmonic series). "
              "-12 makes a 16' extension of an 8' stop, +12 a 4' one."
            : "The stop's transposition against its files on their own numbers (0 = the file 036 on key 36, at the footage the samples' pitch says), "
              "as a pure interval: -12 puts the file 024 on key 36 - an octave down (Doesburg: files sounding 8' on their numbers make a 16' this way), "
              "+12 an octave up. Found by the program from the samples' pitch and the footage in the folder's name, or from a Hauptwerk definition; "
              "its transmissions and extensions add their own on top. A change loads the samples again on their keys.");
        addAndMakeVisible(transpositionLabel);
        auto lnf = makeBoldOctavesLookAndFeel();
        const int base = t != nullptr ? SamplerEngine::stopFootageSemitones(stop) : SamplerEngine::untransposedFootageSemitones(stop);
        const int current = t != nullptr ? t->shift : stop->sampleOffset;
        // Every semitone from -24 to +24, each a pure interval with the fraction it
        // gives (octaves printed bold), as the transmission rows had it since 0.8.111.
        std::vector<int> steps;
        for (int shift = -Stop::Transmission::maxShift; shift <= Stop::Transmission::maxShift; ++shift) steps.push_back(shift);
        if (std::find(steps.begin(), steps.end(), current) == steps.end()) { steps.push_back(current); std::sort(steps.begin(), steps.end()); }
        for (const int shift : steps)
        {
            juce::String text = (shift > 0 ? "+" : "") + juce::String(shift) + "  ->  " + SamplerEngine::footageLabel(base + shift);
            if (shift == 0) text = "0  ->  " + SamplerEngine::footageLabel(base) + " (as the original)";
            if (shift % 12 == 0) lnf->boldTexts.insert(text);
            shiftBox.addItem(text, shift + 100);
        }
        shiftMenuLookAndFeel = std::move(lnf);
        shiftBox.setLookAndFeel(shiftMenuLookAndFeel.get());
        shiftBox.setSelectedId(current + 100, juce::dontSendNotification);
        shiftBox.onChange = [this]
        {
            const int shift = shiftBox.getSelectedId() - 100;
            if (!isTransmission())
            {
                if (shift == this->stop->sampleOffset) return;
                if (transpositionRequest) transpositionRequest(this->stop, shift);   // the owner reloads the samples and rebuilds the rows
                return;
            }
            this->engine.setTransmissionShift(this->stop, transmissionIndex, shift);
            stopButton.setButtonText(caption());
            if (this->stateChanged) this->stateChanged();
            // The per-key sliders map to other pipes now: rebuild the row.
            if (this->relayout)
            {
                juce::Component::SafePointer<StopRow> safeThis(this);
                auto callback = this->relayout;
                auto* target = this->stop;
                juce::MessageManager::callAsync([safeThis, callback = std::move(callback), target]() mutable
                {
                    if (safeThis != nullptr) callback(target);
                });
            }
        };
        shiftBox.setTooltip("Transposition against the sample files on their own numbers: -12 an octave down (the file 024 on key 36), +12 up, each step a pure interval with the footage it gives. A change reloads the stop's samples.");
        addAndMakeVisible(shiftBox);
        if (t != nullptr)
        {
            sourceLabel.setText("Taken from: " + stop->displayName() + " (" + divisionNames[juce::jlimit(0, SamplerEngine::maxManuals - 1, stop->primaryManual)]
                + "), " + (stop->footageKnown ? "smpl pitch: " : "name: ") + SamplerEngine::footageLabel(base),
                juce::dontSendNotification);
            sourceLabel.setJustificationType(juce::Justification::centredLeft);
            sourceLabel.setTooltip(sourceLabel.getText());   // 0.9.149: whole, should a very narrow row cut it
            addAndMakeVisible(sourceLabel);
        }
    }
    // Alias: the caption shown on the button instead of the automatic name.
    aliasLabel.setText("Alias:", juce::dontSendNotification);
    aliasLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(aliasLabel);
    aliasBox.setEditableText(true);
    aliasBox.addItem("Automatic", 1);
    {
        const juce::String alias = transmission() != nullptr ? transmission()->alias : stop->alias;
        if (alias.isNotEmpty()) aliasBox.setText(alias, juce::dontSendNotification);
        else aliasBox.setSelectedId(1, juce::dontSendNotification);
    }
    aliasBox.setTooltip("Name shown on the button. Automatic = the folder name (transmissions: with the footage of the "
        "transposition and \"Trsm.\"). Type any text to replace it; the stop keeps its identity for saved states.");
    aliasBox.onChange = [this] { aliasChanged(); };
    addAndMakeVisible(aliasBox);
    // A stop folder: whether its button carries the rank count "[II]" (0.8.146).
    rankCountToggle.setButtonText("Rank count [II]");
    rankCountToggle.setToggleState(this->stop->showRankCount, juce::dontSendNotification);
    rankCountToggle.setTooltip("The button of a stop folder shows how many ranks sound with it, as a Roman numeral. Off: the name alone.");
    rankCountToggle.onClick = [this]
    {
        this->stop->showRankCount = rankCountToggle.getToggleState();
        stopButton.setButtonText(caption());
        if (this->relayout) this->relayout(this->stop);
    };
    addAndMakeVisible(rankCountToggle);
    // 0.9.153 (the user: how to make a stop's label show no footage): on = as ever (the footage typed in the alias,
    // else the measured one); off = the name alone, on the stop's button and on its transmissions.
    footageToggle.setButtonText("Footage");
    // 0.9.185 (the user: an extension's footage could not be switched off - a Kammerton extension, a tone
    // lower, would show "17 7/9'"): a transmission or extension has the switch too, its own.
    footageToggle.setToggleState(transmission() != nullptr ? transmission()->showFootage : this->stop->showFootage, juce::dontSendNotification);
    footageToggle.setTooltip(transmission() != nullptr
        ? "On: the button shows a footage - the one typed in the alias, else the stop's footage moved by the transposition. "
          "Off: the name alone on this button (a Kammerton extension, a transposition that is no organ footage)."
        : "On: the button shows a footage - the one typed in the alias, else the one measured from the pipes. "
          "Off: the name alone, on this stop's button and on its transmissions (bells, a carillon, effects).");
    footageToggle.onClick = [this]
    {
        if (auto* t = transmission()) t->showFootage = footageToggle.getToggleState();
        else this->stop->showFootage = footageToggle.getToggleState();
        stopButton.setButtonText(caption());
        if (this->relayout) this->relayout(this->stop);
    };
    addAndMakeVisible(footageToggle);
    // One-shot (0.8.158): the stop plays each sample once through, whenever the
    // key goes up (chimes, harp). The switch starts as the One-shot Patterns say
    // and overrides them once touched.
    oneShotToggle.setButtonText("One-shot");
    oneShotToggle.setToggleState(this->stop->isOneShot, juce::dontSendNotification);
    oneShotToggle.setTooltip("The stop plays each sample once from start to end, whenever the key is released (chimes, harp, celesta). "
        "Set by the One-shot Patterns from the folder's name; this switch overrides them for this stop.");
    oneShotToggle.onClick = [this] { if (oneShotRequest) oneShotRequest(this->stop, oneShotToggle.getToggleState()); };
    if (this->stop->container && this->stop->noiseButton != 0)
    {   // 0.9.129: a noise that loops while its button is on - One-shot plays it once, whole, instead
        oneShotToggle.setToggleState(this->stop->oneShotManual == 1, juce::dontSendNotification);
        oneShotToggle.setTooltip("Off: the noise sounds as long as its button is on (its loop), and ends with its release. "
            "On: every switching-on plays the file once, whole, and nothing is held.");
    }
    addAndMakeVisible(oneShotToggle);
    // Release crossfade (0.9.62, the user: Hildesheim's Glocken need ~1000 ms): the stop's multiplier of
    // the global sustain-release fade-out and fade-in; item id = factor x 10, the stop's own odd value added.
    {
        static const float factors[] = { 0.5f, 1.0f, 1.5f, 2.0f, 3.0f, 5.0f, 8.0f, 10.0f };
        const int current = juce::roundToInt(this->stop->releaseCrossfade * 10.0f);
        bool listed = false;
        for (const float f : factors) { const int id = juce::roundToInt(f * 10.0f); releaseFadeBox.addItem("Release xfade x" + juce::String(f, f == std::floor(f) ? 0 : 1), id); listed = listed || id == current; }
        if (!listed && current > 0) releaseFadeBox.addItem("Release xfade x" + juce::String(this->stop->releaseCrossfade, 1), current);
        releaseFadeBox.setSelectedId(current, juce::dontSendNotification);
        releaseFadeBox.setTooltip("Sustain-release crossfade of this stop as a multiple of the global release fade-out and fade-in (Configuration Editor, Global sound). "
            "Bells, chimes and other ringing stops want x5 to x10; a Hauptwerk definition's crossfade lengths set it at the import. New releases take the change.");
        releaseFadeBox.onChange = [this]
        {
            const int id = releaseFadeBox.getSelectedId();
            if (id > 0 && releaseCrossfadeRequest) releaseCrossfadeRequest(this->stop, (float)id / 10.0f);
        };
        addAndMakeVisible(releaseFadeBox);
    }
    // 0.9.150: a recording with a tremulant - the division whose tremulant plays it (the Stop List's box, the same value).
    // On a stop folder's ordinary child the same box reads "no": choosing a division there makes the child the
    // recording of the row above it (the grid's way to the second level; the Stop List has the drag).
    if (tremmedRow() || tremmedCandidate())
    {
        tremmedLabel.setText("Tremmed by", juce::dontSendNotification);
        tremmedLabel.setJustificationType(juce::Justification::centredRight);
        addAndMakeVisible(tremmedLabel);
        if (!tremmedRow()) tremmedBox.addItem("no (an ordinary stop)", 100);
        for (int manual = 0; manual <= juce::jmin(activeManualCount, SamplerEngine::maxManuals - 1); ++manual)
            tremmedBox.addItem("tremulant of " + divisionNames[manual], manual + 1);
        if (this->stop->tremmedManual > activeManualCount) tremmedBox.addItem("tremulant of " + divisionNames[juce::jlimit(0, 7, this->stop->tremmedManual)], this->stop->tremmedManual + 1);
        if (tremmedRow()) tremmedBox.addItem("no (an ordinary stop)", 100);
        tremmedBox.setSelectedId(tremmedRow() ? this->stop->tremmedManual + 1 : 100, juce::dontSendNotification);
        const juce::String tip = tremmedRow()
            ? "These are the stop's pipes recorded with a tremulant running. They sound instead of the stop while the tremulant of this division shakes the keys' "
              "division and is set to its recorded samples (the tick \"Recorded tremulant\" beside the tremulant's rate); otherwise the stop plays with the tremulant model."
            : "Are these the pipes of the stop above, recorded with a tremulant running? Choose the division whose tremulant plays them: this row then sounds instead "
              "of that stop while the tremulant runs, and is no stop of the folder any more (no transmissions, no alias). The Stop List shows it on its second level.";
        tremmedBox.setTooltip(tip);
        tremmedLabel.setTooltip(tip);
        tremmedBox.getProperties().set("manualChapter", "Recorded tremulants");
        tremmedBox.onChange = [this]
        {
            const int id = tremmedBox.getSelectedId();
            const int wanted = id == 100 ? -1 : id - 1;
            if (id > 0 && wanted != this->stop->tremmedManual && tremmedDivisionRequest)
            {
                const auto request = tremmedDivisionRequest;   // the request rebuilds the rows
                Stop* const target = this->stop;
                juce::MessageManager::callAsync([request, target, wanted] { request(target, wanted); });
            }
        };
        addAndMakeVisible(tremmedBox);
    }
    if (tremmedRow())
    {
        stopButton.setTooltip("A recording of the stop above with a tremulant running. Click: its samples into the memory, or out of it (the stop then plays with the tremulant model). "
            "\"needs trem. at N Hz\": no tremulant that shakes its stop's division runs at the speed it was recorded at - set the rate of the tremulant "
            "named here to this speed (its tick \"Recorded tremulant\" ticked) and it comes on by itself. "
            "It is not a stop: no place in combinations, crescendo or Tutti.");
        stopButton.getProperties().set("manualChapter", "Recorded tremulants");
    }

    for (int manual = 0; manual < SamplerEngine::maxManuals; ++manual)
    {
        auto& primary = primaryManualButtons[(size_t)manual];
        primary.setButtonText(manualNames[manual]);
        primary.setToggleState(stop->primaryManual == manual, juce::dontSendNotification);
        primary.onClick = [this, manual]
        {
            {
                juce::ScopedLock sl(this->engine.getLock());
                this->stop->primaryManual = manual;
            }
            for (int i = 0; i < SamplerEngine::maxManuals; ++i)
                primaryManualButtons[(size_t)i].setToggleState(i == manual, juce::dontSendNotification);
            if (this->stateChanged) this->stateChanged();
            if (this->relayout)
            {
                juce::Component::SafePointer<StopRow> safeThis(this);
                auto callback = this->relayout;
                auto* target = this->stop;
                juce::MessageManager::callAsync([safeThis, callback = std::move(callback), target]() mutable
                {
                    if (safeThis != nullptr) callback(target);
                });
            }
        };

        // Number of transmissions (extra stop buttons) into this division.
        auto& box = transmissionBoxes[(size_t)manual];
        for (int count = 0; count <= 6; ++count)
            box.addItem(manualNames[manual] + " " + (count == 0 ? juce::String("-") : juce::String(count)), count + 1);
        box.setSelectedId(juce::jlimit(0, 6, stop->transmissionCount(manual)) + 1, juce::dontSendNotification);
        box.onChange = [this, manual] { transmissionCountChanged(manual); };
        addChildComponent(box);   // hidden: the Stop List adds and removes transmissions
        juce::ignoreUnused(activeManualCount);
    }

    // Global volume slider (transmissions: their volume relative to the parent stop)
    globalSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    globalSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 56, 18);
    if (auto* t = transmission())
    {
        globalSlider.setRange(-10.0, 10.0, 0.1);
        globalSlider.setValue(t->db, juce::dontSendNotification);
        globalSlider.setTooltip("Volume of this transmission relative to the parent stop. A pipe held through several "
            "routes sounds at the loudest one; when that route lets go the volume glides to the next loudest.");
    }
    else
    {
        globalSlider.setRange(-24.0, 12.0, 0.1);
        globalSlider.setValue(stop->db, juce::dontSendNotification);
    }
    globalSlider.setTextValueSuffix(" dB");
    globalSlider.setScrollWheelEnabled(true);
    globalSlider.setDoubleClickReturnValue(true, 0.0);
    globalSlider.addMouseListener(this, false);
    globalSlider.onValueChange = [this] { globalSliderChanged(); };
    // 0.9.148: it had no tooltip (found by the audit of every control).
    globalSlider.setTooltip(isTransmission() ? "The volume of this transmission against its parent stop, in dB: added to the parent stop's own volume. Right-click: MIDI learn."
                                             : "The volume of the whole stop, in dB (of a noise's button: of the noise). Right-click: MIDI learn.");
    addAndMakeVisible(globalSlider);
    globalLabel.setText(isTransmission() ? "Volume vs. parent stop" : "Stop volume", juce::dontSendNotification);
    globalLabel.setJustificationType(juce::Justification::centredLeft);

    // Attack gain slider (boost)
    gainSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    gainSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 56, 18);
    gainSlider.setRange(-6.0, 6.0, 0.1);
    gainSlider.setValue(stop->gainDb, juce::dontSendNotification);
    gainSlider.setTextValueSuffix(" dB");
    gainSlider.setScrollWheelEnabled(true);
    gainSlider.setDoubleClickReturnValue(true, 0.0);
    gainSlider.addMouseListener(this, false);
    gainSlider.onValueChange = [this] { gainSliderChanged(); };
    gainSlider.setTooltip("The start of every note raised or lowered by this much (-6 to +6 dB) for the Attack Time: more chiff or a softer speaking, the held tone untouched.");
    addAndMakeVisible(gainSlider);
    gainLabel.setText("Attack Gain", juce::dontSendNotification);
    gainLabel.setJustificationType(juce::Justification::centredLeft);

    // Attack time slider
    attackSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    attackSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 56, 18);
    // One slider for the whole attack envelope: the attack gain holds for the
    // first half of this time and fades back to the normal level over the second.
    attackSlider.setRange(0.0, 500.0, 1.0);
    attackSlider.setValue(stop->attackMs + stop->attackFadeoutMs, juce::dontSendNotification);
    attackSlider.setTextValueSuffix(" ms");
    attackSlider.setScrollWheelEnabled(true);
    attackSlider.setDoubleClickReturnValue(true, 150.0);
    attackSlider.setTooltip("How long the Attack Gain acts at the start of every note: it holds for the first half of this "
        "time and fades back to the normal level over the second half (0-500 ms, default 150).");
    attackSlider.addMouseListener(this, false);
    attackSlider.onValueChange = [this] { attackSliderChanged(); };
    addAndMakeVisible(attackSlider);
    attackLabel.setText("Attack Time", juce::dontSendNotification);
    attackLabel.setJustificationType(juce::Justification::centredLeft);

    // 0.9.77: the stop's own attack delay, added to the global "Attack min. delay".
    attackDelaySlider.setSliderStyle(juce::Slider::LinearHorizontal);
    attackDelaySlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 56, 18);
    attackDelaySlider.setRange(0.0, 500.0, 1.0);
    attackDelaySlider.setValue(stop->attackDelayMs, juce::dontSendNotification);
    attackDelaySlider.setTextValueSuffix(" ms");
    attackDelaySlider.setScrollWheelEnabled(true);
    attackDelaySlider.setDoubleClickReturnValue(true, 0.0);
    attackDelaySlider.setTooltip("This stop's pipes speak this much later than the key (0-500 ms, default 0), on top of the "
        "global \"Attack min. delay\": a slow-speaking stop, a reed that waits behind the flues.");
    attackDelaySlider.addMouseListener(this, false);
    attackDelaySlider.onValueChange = [this] { attackDelaySliderChanged(); };
    addAndMakeVisible(attackDelaySlider);
    attackDelayLabel.setText("Attack delay", juce::dontSendNotification);
    attackDelayLabel.setJustificationType(juce::Justification::centredLeft);

    randomPitchSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    randomPitchSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 56, 18);
    randomPitchSlider.setRange(0.0, 40.0, 0.1);
    randomPitchSlider.setValue(stop->randomPitchErrorCents, juce::dontSendNotification);
    randomPitchSlider.setTextValueSuffix(" cents");
    randomPitchSlider.setScrollWheelEnabled(true);
    randomPitchSlider.setDoubleClickReturnValue(true, 4.0);
    randomPitchSlider.addMouseListener(this, false);
    randomPitchSlider.onValueChange = [this] { randomPitchSliderChanged(); };
    randomPitchSlider.setTooltip("Every pipe gets its own small random detune at every note, as real pipes never speak twice alike (the division's Random tuning error must be on).");
    addAndMakeVisible(randomPitchSlider);
    randomPitchLabel.setText("Random pitch error", juce::dontSendNotification);
    randomPitchLabel.setJustificationType(juce::Justification::centredLeft);

    // Pitch shift of the filled pipes: how far their spectral envelope follows the
    // shift. Per stop; a transmission has its own for the pipes only it asks for.
    formantSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    formantSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 56, 18);
    formantSlider.setRange(0.0, 100.0, 1.0);
    formantSlider.setValue(100.0 * (transmission() != nullptr ? transmission()->formantFollow : stop->formantFollow), juce::dontSendNotification);
    formantSlider.setTextValueSuffix(" %");
    formantSlider.setScrollWheelEnabled(true);
    formantSlider.setDoubleClickReturnValue(true, 100.0 * SamplerEngine::defaultFormantFollow);
    formantSlider.addMouseListener(this, false);
    formantSlider.setTooltip("Filled pipes of this stop (pitch shift method): how far the spectral envelope - the formants, "
        "the body of the sound - follows the pitch shift of a pipe made from a neighbour's sample. 0 % keeps the envelope "
        "where the recording had it (brightest), 100 % moves it fully with the pitch (plain transposition, veiled two "
        "octaves down). The value is for shifts downwards up to an octave; shifts upwards follow 30 points more; beyond an "
        "octave every further octave in either direction adds 15 points (the phase vocoder 25): the farther the shift, the "
        "more the envelope goes with it. A pipe is one copy: "
        "inside the stop's own compass the stop's value applies; a pipe beyond it (asked for by transmissions only) "
        "takes the value of the first transmission in the stop's list whose shifted compass holds it - two "
        "transmissions asking for the same pipe share that copy. Changing it rebuilds this stop's copies of the pipes "
        "concerned in the background; the cache keeps the others.");
    formantSlider.onValueChange = [this] { formantSliderChanged(); };
    addAndMakeVisible(formantSlider);
    formantLabel.setText("Formants (filled pipes)", juce::dontSendNotification);
    formantLabel.setJustificationType(juce::Justification::centredLeft);

    // 0.9.134: every slider of the row is ONE bar with its name and its value inside (UIScale.h); the Label objects
    // above are no longer shown - their texts are the names.
    if (isTransmission()) globalSliderWidth = transmissionVolumeSliderWidth;
    globalSlider.getProperties().set("barLabel", globalLabel.getText());
    gainSlider.getProperties().set("barLabel", gainLabel.getText());
    attackSlider.getProperties().set("barLabel", attackLabel.getText());
    attackDelaySlider.getProperties().set("barLabel", attackDelayLabel.getText());
    randomPitchSlider.getProperties().set("barLabel", randomPitchLabel.getText());
    formantSlider.getProperties().set("barLabel", formantLabel.getText());

    // Headers of the two per-key rows (fold like the Configuration Editor's
    // sections) with a small "Reset to 0 dB" beside each.
    volumeHeader.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    toneHeader.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    volumeHeader.onClick = [this] { if (toggleSection) toggleSection(0); };
    toneHeader.onClick = [this] { if (toggleSection) toggleSection(1); };
    toneHeader.setTooltip("Tone per key: a high shelf of this many dB above the tone start frequency (Configuration "
        "Editor > Advanced global audio, default 1800 Hz, or the pipe's own fundamental when higher; the transition "
        "band is about an octave wide). A pipe held through several routes takes the highest setting. Click to fold.");
    addAndMakeVisible(volumeHeader);
    addAndMakeVisible(toneHeader);
    for (auto* reset : { &volumeReset, &toneReset })
    {
        reset->setTooltip("Sets every slider of this row back to 0 dB");
        reset->setColour(juce::TextButton::buttonColourId, juce::Colours::darkgrey);
        addAndMakeVisible(reset);
    }
    volumeReset.onClick = [this] { resetKeyRow(false); };
    toneReset.onClick = [this] { resetKeyRow(true); };
    // 0.9.79 (#228): the third row "Attack per key"; 0.9.136: a transmission has it too.
    attackHeader.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    attackHeader.onClick = [this] { if (toggleSection) toggleSection(2); };
    attackHeader.setTooltip(isTransmission()
        ? juce::String("Attack per key of this transmission: ADDED to the value the parent stop has for the pipe this key sounds (ms; "
            "positive = later, negative = the attack cut) - a lazy pipe stays corrected here too, this row only trims it for this "
            "transmission. Randomize is the parent stop's. Click to fold.")
        : juce::String("Attack per key: a positive value delays this pipe (ms, on top of the global Attack min. delay); a negative "
            "value CUTS the attack - the sample starts that far in with a short fade-in, a lazy pipe speaks promptly. "
            "Randomize: 30-100 % of the value at random at every stroke, and a repeated tone comes sooner (as the global "
            "delay does); off = the value exactly. Click to fold."));
    attackHeader.getProperties().set("manualChapter", "Attack per key");
    addAndMakeVisible(attackHeader);
    attackReset.setTooltip("Sets every slider of this row back to 0 ms");
    attackReset.setColour(juce::TextButton::buttonColourId, juce::Colours::darkgrey);
    attackReset.onClick = [this] { resetAttackRow(); };
    addAndMakeVisible(attackReset);
    attackRandomizeBox.setToggleState(stop->attackRandomize, juce::dontSendNotification);
    attackRandomizeBox.setTooltip("On: 30-100 % of the key's value at random at every stroke, a repeated tone sooner. Off: the value exactly.");
    attackRandomizeBox.onClick = [this] { this->stop->attackRandomize = attackRandomizeBox.getToggleState(); if (this->stateChanged) this->stateChanged(); };
    addAndMakeVisible(attackRandomizeBox);

    // Per-key sliders and labels - for an OPEN voicing of a stop with pipes only (0.9.43). A compact row
    // shows its button alone, and every opening of a voicing rebuilds the grid (relayout), so nothing is
    // missed; built for every row, the two sliders, three labels and the box per key were some 25 000
    // components and 34 000 queued messages (a Label::setText posts one) per rebuild of a 70-row organ -
    // seconds on a two-core computer, and a message queue that drained for the best part of a minute.
    // Every reader of the arrays takes a missing entry (OwnedArray gives nullptr beyond its size).
    const bool keyControlsWanted = isExpanded() && !stop->container;
    for (int note = keyControlsWanted ? noteMin : noteMax + 1; note <= noteMax; ++note)
    {
        // Vertical slider: the volume of this key (-9..9 dB)
        auto* slider = new LearnableSlider(juce::Slider::LinearVertical, juce::Slider::TextBoxBelow);
        slider->setRange(-9.0, 9.0, 0.1);
        slider->getProperties().set("manualChapter", "Volume per key and Treble per key");   // F1 (0.8.232)
        if (auto* t = transmission()) slider->setValue(t->keyDb[(size_t)note], juce::dontSendNotification);
        else slider->setValue(stop->getNoteDb(note), juce::dontSendNotification);
        slider->setTextValueSuffix("");
        slider->setScrollWheelEnabled(true);
        slider->setDoubleClickReturnValue(true, 0.0);
        slider->addMouseListener(this, false);
        slider->getProperties().set("smallTextBox", true);   // 0.9.134: the columns are 21 px - an 8 px value box (UIScale::LookAndFeel)
        slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, sliderWidth, 18);
        slider->onValueChange = [this, note, slider] {
            keySliderChanged(note, (float)slider->getValue());
            };
        keySliders.add(slider);
        addAndMakeVisible(slider);

        // Second row: the tone of this key (high shelf, -9..9 dB)
        auto* tone = new LearnableSlider(juce::Slider::LinearVertical, juce::Slider::TextBoxBelow);
        tone->setRange(-9.0, 9.0, 0.1);
        if (auto* t = transmission()) tone->setValue(t->keyTone[(size_t)note], juce::dontSendNotification);
        else tone->setValue(stop->getNoteToneDb(note), juce::dontSendNotification);
        tone->setTextValueSuffix("");
        tone->setScrollWheelEnabled(true);
        tone->setDoubleClickReturnValue(true, 0.0);
        tone->addMouseListener(this, false);
        tone->getProperties().set("smallTextBox", true);
        tone->setTextBoxStyle(juce::Slider::TextBoxBelow, false, sliderWidth, 18);
        tone->onValueChange = [this, note, tone] { toneSliderChanged(note, (float)tone->getValue()); };
        toneSliders.add(tone);
        addAndMakeVisible(tone);

        // Third row (0.9.79, #228): the attack delay / cut of this key (-300..300 ms); 0.9.136: a transmission too.
        {
            auto* attack = new LearnableSlider(juce::Slider::LinearVertical, juce::Slider::TextBoxBelow);
            attack->setRange(-300.0, 300.0, 1.0);
            attack->getProperties().set("manualChapter", "Attack per key");
            if (auto* t = transmission()) attack->setValue(t->attackKeyMs[(size_t)note], juce::dontSendNotification);
            else attack->setValue(stop->getNoteAttackMs(note), juce::dontSendNotification);
            attack->setTextValueSuffix("");
            attack->setScrollWheelEnabled(true);
            attack->setDoubleClickReturnValue(true, 0.0);
            attack->addMouseListener(this, false);
            attack->getProperties().set("smallTextBox", true);   // 0.9.81: "-300" must fit the 30 px column (UIScale::LookAndFeel)
            attack->setTextBoxStyle(juce::Slider::TextBoxBelow, false, sliderWidth, 18);
            attack->onValueChange = [this, note, attack] { attackSliderChanged(note, (float)attack->getValue()); };
            attackSliders.add(attack);
            addAndMakeVisible(attack);
            auto* attackNameLabel = new juce::Label();
            attackNameLabel->setText(juce::MidiMessage::getMidiNoteName(note, true, true, 3).upToFirstOccurrenceOf(" ", false, false), juce::dontSendNotification);
            attackNameLabel->setJustificationType(juce::Justification::centred);
            attackNameLabel->setFont(juce::FontOptions(8.0f));
            attackNameLabel->setBorderSize(juce::BorderSize<int>(0)); attackNameLabel->setMinimumHorizontalScale(0.7f);
            attackNameLabels.add(attackNameLabel);
            addAndMakeVisible(attackNameLabel);
            auto* attackNumLabel = new juce::Label();   // 0.9.134: the MIDI number above the note name, as in the volume row
            attackNumLabel->setText(juce::String(note), juce::dontSendNotification);
            attackNumLabel->setJustificationType(juce::Justification::centred);
            attackNumLabel->setFont(juce::FontOptions(8.0f));
            attackNumLabel->setBorderSize(juce::BorderSize<int>(0)); attackNumLabel->setMinimumHorizontalScale(0.7f);
            attackNumLabels.add(attackNumLabel);
            addAndMakeVisible(attackNumLabel);
            // 0.9.214 (the user: "nad každým sliderem Attack per key ... checkbox stejně jako u Volume per key. A bude
            // znamenat chiff ... přístupný pouze když píšťala bude mít zkrácený atak"): the key's cut attack with its
            // cut beginning sounding beside it (ticked - as it was) or without it.
            auto* chiff = new juce::ToggleButton();
            chiff->getProperties().set("manualChapter", "Attack per key");
            chiff->getProperties().set("testName", "chiff " + juce::String(note));
            chiff->onClick = [this, note, chiff]
            {
                const bool off = !chiff->getToggleState();
                {
                    const juce::ScopedLock sl(this->engine.getLock());
                    if (auto* t = this->transmission()) t->attackChiffOff.set((size_t)note, off);
                    else this->stop->attackChiffOff.set((size_t)note, off);
                }
                if (this->stateChanged) this->stateChanged();
            };
            chiffBoxes.add(chiff);
            addAndMakeVisible(chiff);
            refreshChiffBox(note);
        }

        // Note name label (above slider)
        juce::String noteName = juce::MidiMessage::getMidiNoteName(note, true, true, 3);
        noteName = noteName.upToFirstOccurrenceOf(" ", false, false);
        auto* nameLabel = new juce::Label();
        nameLabel->setText(noteName, juce::dontSendNotification);
        nameLabel->setJustificationType(juce::Justification::centred);
        nameLabel->setFont(juce::FontOptions(8.0f));   // 0.9.134: 21 px columns (the user: the voicing as narrow as it goes)
        nameLabel->setBorderSize(juce::BorderSize<int>(0)); nameLabel->setMinimumHorizontalScale(0.7f);
        noteNameLabels.add(nameLabel);
        addAndMakeVisible(nameLabel);
        auto* toneNameLabel = new juce::Label();
        toneNameLabel->setText(noteName, juce::dontSendNotification);
        toneNameLabel->setJustificationType(juce::Justification::centred);
        toneNameLabel->setFont(juce::FontOptions(8.0f));
        toneNameLabel->setBorderSize(juce::BorderSize<int>(0)); toneNameLabel->setMinimumHorizontalScale(0.7f);
        toneNameLabels.add(toneNameLabel);
        addAndMakeVisible(toneNameLabel);
        auto* toneNumLabel = new juce::Label();   // 0.9.134: the MIDI number above the note name, as in the volume row
        toneNumLabel->setText(juce::String(note), juce::dontSendNotification);
        toneNumLabel->setJustificationType(juce::Justification::centred);
        toneNumLabel->setFont(juce::FontOptions(8.0f));
        toneNumLabel->setBorderSize(juce::BorderSize<int>(0)); toneNumLabel->setMinimumHorizontalScale(0.7f);
        toneNumLabels.add(toneNumLabel);
        addAndMakeVisible(toneNumLabel);

        // MIDI number label (above note name)
        auto* numLabel = new juce::Label();
        numLabel->setText(juce::String(note), juce::dontSendNotification);
        numLabel->setJustificationType(juce::Justification::centred);
        numLabel->setFont(juce::FontOptions(8.0f));
        numLabel->setBorderSize(juce::BorderSize<int>(0)); numLabel->setMinimumHorizontalScale(0.7f);
        midiNumLabels.add(numLabel);
        addAndMakeVisible(numLabel);
        // 0.9.134 (the user: the attack row's thumb stayed blue on a replaced pipe, its names never turned orange or
        // red): whatever tells the state of a key is set on EVERY per-key row - the three rows' sliders and labels.
        auto* attackSlider = attackSliders[note - noteMin];
        auto* attackName = attackNameLabels[note - noteMin];
        auto* attackNum = attackNumLabels[note - noteMin];
        const std::vector<juce::Slider*> rowSliders{ slider, tone, attackSlider };
        const std::vector<juce::Label*> rowNames{ nameLabel, toneNameLabel, attackName };
        const std::vector<juce::Label*> rowNumbers{ numLabel, toneNumLabel, attackNum };

        // Disable slider if the stop has no sample for this key's pipe (a
        // transmission's key plays the pipe shifted by its transposition). A pipe
        // filled from a neighbouring pipe gets a green thumb.
        const int pipe = pipeForKey(note);
        // A transmission switches its keys off on its own; the stop's own row its pipes.
        auto* thisTransmission = transmission();
        const bool pipeOff = thisTransmission != nullptr ? thisTransmission->keyDisabled.test((size_t)note)
            : (pipe >= 0 && pipe < 128 && stop->isPipeDisabled(pipe));
        // A faulty pipe (beyond the retune limit, 0.8.165) is switched off and plays
        // its neighbour's sample: shown as a filled key, not as a pipe of its own
        // (0.8.172: the dot stayed blue and the tooltip named the own sample).
        bool faulty = false;
        if (pipe >= 0 && pipe < 128)
            for (const auto* rank : rankSources)
                if (rank != nullptr && rank->faultyPipes.test((size_t)pipe)) { faulty = true; break; }
        const bool hasSample = pipe >= 0 && pipe < 128 && stop->hasNoteInAnyRank(pipe) && !faulty;
        const bool filled = !hasSample && pipe >= 0 && pipe < 128 && stop->isFilledInAnyRank(pipe);
        // A pipe switched off is greyed out like a pipe that does not exist,
        // whether it is a real pipe or an extension.
        const bool usable = (hasSample || filled) && !pipeOff;
        slider->setEnabled(usable);
        tone->setEnabled(usable);
        if (auto* attack = attackSliders[note - noteMin]) attack->setEnabled(usable);   // 0.9.79
        refreshChiffBox(note);   // 0.9.214: once its slider is known to be usable or not

        // Under the note name: the pipe on/off box. Off = the key stays silent
        // (no extension for a cornet); an extension's copies are freed.
        auto* box = new juce::ToggleButton();
        box->setToggleState(!pipeOff, juce::dontSendNotification);
        box->setEnabled(pipe >= 0 && pipe < 128);
        if (thisTransmission != nullptr)
            box->setTooltip(pipeOff ? "Key switched off in this transmission: silent here only. Tick to play it again."
                : "Key on in this transmission. Untick to silence it here only: the stop's own button and its other "
                  "transmissions keep playing it.");
        else
            box->setTooltip(pipeOff ? "Pipe switched off: silent on the stop's own button. Tick to play it again."
                : "Pipe on. Untick to switch this pipe off on the stop's own button: it stays silent and is never filled "
                  "from a neighbour (an extension a stop must not have, a cornet's missing bass). The stop's transmissions "
                  "still play it (they switch their keys off on their own). Without transmissions an extension's copies are "
                  "freed from RAM; a real pipe keeps its samples.");
        box->onClick = [this, pipe, note, box]
        {
            if (this->isTransmission()) this->engine.setTransmissionKeyEnabled(this->stop, this->transmissionIndex, note, box->getToggleState());
            else this->engine.setPipeEnabled(this->stop, pipe, box->getToggleState());
            if (this->stateChanged) this->stateChanged();
            if (this->relayout)   // sliders, colours and fills of the row change
            {
                juce::Component::SafePointer<StopRow> safeThis(this);
                auto callback = this->relayout;
                auto* target = this->stop;
                juce::MessageManager::callAsync([safeThis, callback = std::move(callback), target]() mutable
                {
                    if (safeThis != nullptr) callback(target);
                });
            }
        };
        box->addMouseListener(this, false);   // 0.9.169: a drag over the boxes switches them all (mouseDown / mouseDrag / mouseUp)
        pipeBoxes.add(box);
        addAndMakeVisible(box);

        const juce::Colour green(0xff4cd964);
        if (!usable)
        {
            for (auto* s : rowSliders) if (s != nullptr) s->setColour(juce::Slider::trackColourId, juce::Colours::grey);
            for (auto* l : rowNames) if (l != nullptr) l->setColour(juce::Label::textColourId, juce::Colours::grey);
            for (auto* l : rowNumbers) if (l != nullptr) l->setColour(juce::Label::textColourId, juce::Colours::grey);
        }
        else
        {
            // Store original track colour for later restoration (both rows light up while the key sounds)
            originalTrackColours[slider] = slider->findColour(juce::Slider::trackColourId);
            originalTrackColours[tone] = tone->findColour(juce::Slider::trackColourId);
            if (auto* attack = attackSliders[note - noteMin]) originalTrackColours[attack] = attack->findColour(juce::Slider::trackColourId);   // 0.9.80
            int source = pipe;
            if (filled)
            {
                // Only the thumb is green: this key has no pipe of its own.
                const Stop* filledRank = nullptr;
                for (const auto* rank : rankSources)
                    if (rank->isFilled(pipe)) { source = rank->sourceNoteFor(pipe); filledRank = rank; break; }
                for (auto* s : rowSliders) if (s != nullptr) s->setColour(juce::Slider::thumbColourId, green);
                // What sounds here: the parent stop, the file of the sample used, the
                // shift - and the key of this very row that plays that sample itself,
                // when the row has it: "HW Tromp 16', sample 039-D#.wav, -12 st (from key 51)".
                juce::String file;
                if (filledRank != nullptr && source >= 0 && source < 128)
                    for (const auto& sample : filledRank->samplesByNote[(size_t)source])
                        if (sample != nullptr && sample->fileName.isNotEmpty()) { file = sample->fileName; break; }
                const int shift = pipe - source;
                const int sourceKey = thisTransmission != nullptr ? source - thisTransmission->shift : source;   // the key of this row that plays the source pipe
                juce::String tip = stop->displayName() + ", sample " + (file.isNotEmpty() ? file : "of pipe " + juce::String(source)) + ", "
                    + (shift > 0 ? "+" : "") + juce::String(shift) + " st";
                if (sourceKey >= noteMin && sourceKey <= noteMax) tip << " (from key " << sourceKey << ")";
                // A faulty pipe (0.8.165): its own sample lies beyond the retune limit, so it
                // was switched off and this neighbour's sample plays instead - said here.
                if (filledRank != nullptr && pipe >= 0 && pipe < 128 && filledRank->faultyPipes.test((size_t)pipe))
                {
                    juce::String own;
                    for (const auto& sample : filledRank->samplesByNote[(size_t)pipe])
                        if (sample != nullptr && sample->fileName.isNotEmpty()) { own = sample->fileName; break; }
                    tip << ". Faulty pipe: its own sample " << (own.isNotEmpty() ? own : juce::String("here")) << " sounds "
                        << juce::String(-filledRank->rawTuningCents[(size_t)pipe], 0) << " cents off its key, beyond the retune limit ("
                        << juce::String(engine.getRetuneLimitCents(), 0) << " cents, Configuration Editor) - switched off and taken from the neighbour";
                }
                for (auto* s : rowSliders) if (s != nullptr) s->setTooltip(tip);
                for (auto* l : rowNames) if (l != nullptr) l->setTooltip(tip);
                for (auto* l : rowNumbers) if (l != nullptr) l->setTooltip(tip);
            }
            else
            {
                // A pipe of its own: the file it plays (0.8.156, "Files vs keys" made the
                // number in the name and the key two different things).
                juce::String file;
                for (const auto* rank : rankSources)
                {
                    if (rank == nullptr || pipe < 0 || pipe >= 128) continue;
                    for (const auto& sample : rank->samplesByNote[(size_t)pipe])
                        if (sample != nullptr && sample->fileName.isNotEmpty()) { file = sample->fileName; break; }
                    if (file.isNotEmpty()) break;
                }
                if (file.isNotEmpty())
                {
                    juce::String tip = stop->displayName() + ", sample " + file + " on key " + juce::String(pipe);
                    // 0.9.10: a pipe pulled to its key without the 440 mode (off its rank by more than the setting).
                    for (const auto* rank : rankSources)
                        if (rank != nullptr && pipe >= 0 && pipe < 128 && rank->mistuneCents[(size_t)pipe] != 0.0f)
                        {
                            const float c = rank->mistuneCents[(size_t)pipe];
                            // 0.9.216: a key the organ does not have - its file is the pipe of a neighbouring key.
                            if (const int from = rank->repeatsKey[(size_t)pipe]; from >= 0)
                            {
                                tip << ". The organ has no pipe for this key (a short octave): the file is the recording of key "
                                    << juce::String(from) << ", retuned by " << (c > 0 ? "+" : "") << juce::String(c, 0)
                                    << " cents to this key (\"Retune pipes off by more than\", Configuration Editor)";
                                break;
                            }
                            tip << ". Corrected by " << (c > 0 ? "+" : "") << juce::String(c, 0) << " cents: the file sounds "
                                << juce::String(std::abs(c), 0) << " cents " << (c > 0 ? "below" : "above") << " its key (\"Retune pipes off by more than\", Configuration Editor)";
                            break;
                        }
                    for (auto* s : rowSliders) if (s != nullptr) s->setTooltip(tip);
                    for (auto* l : rowNames) if (l != nullptr) l->setTooltip(tip);
                    for (auto* l : rowNumbers) if (l != nullptr) l->setTooltip(tip);
                }
            }
            // 0.9.70: a RED note name - the pitch of the sample that sounds here does not come from an agreeing
            // smpl chunk (the sound differed from it, or there is none); red wins over the orange "no loop".
            if (const Sample* u = stop->noteWithUncertainPitchInAnyRank(source))
            {
                juce::String why;
                const float nearest = std::round(std::isfinite(u->smplPitchInFile) ? u->smplPitchInFile : u->smplPitch);
                auto cents = [&](float midi) { return juce::String((midi - nearest) * 100.0f, 1) + " c"; };
                if (u->pitchSource == 1) why = "The smpl chunk of this sample says " + cents(u->smplPitchInFile) + ", the sound " + cents(u->measuredPitch) + " - the sound taken";
                else if (u->pitchSource == 2) why = "No smpl chunk in this sample: the pitch measured from the sound, " + cents(u->measuredPitch);
                else why = "No smpl chunk in this sample and no measurement (\"Measure the pitch of every pipe from its sound\" is off, or the sound gave nothing): the file number taken as the pitch";
                if (!stop->noteHasLoopInAnyRank(source)) why << "; no loop in the smpl chunk either";
                for (auto* l : rowNames)
                    if (l != nullptr)
                    {
                        l->setColour(juce::Label::textColourId, juce::Colour(0xffff6464));   // 0.9.77: a lighter red - pure red was unreadable on the grey
                        l->setTooltip(why);
                    }
            }
            // 0.9.142: red as well - the RELEASE of this key is tuned to its attack by the sound, its smpl chunk is off it.
            else if (float bySmpl = 0.0f, byRelease = 0.0f, byAttack = 0.0f; stop->releaseTunedBySoundInAnyRank(source, bySmpl, byRelease, byAttack))
            {
                auto cents = [](float c) { return std::isfinite(c) ? juce::String(c, 1) + " c" : juce::String("as the chunks"); };
                const juce::String why = "The release of this key is tuned to its attack by the sound: the smpl chunks put it " + juce::String(bySmpl, 1)
                    + " c from the plain attack, the sound " + cents(byRelease)
                    + " (the lowest rank that sounds in both) - \"Release tuned to its attack by\", Configuration Editor";
                for (auto* l : rowNames)
                    if (l != nullptr)
                    {
                        l->setColour(juce::Label::textColourId, juce::Colour(0xffff6464));
                        l->setTooltip(why);
                    }
            }
            // An orange note name (the shade of every emphasised text): the sample
            // that sounds here has no loop in its smpl chunk.
            else if (!stop->noteHasLoopInAnyRank(source))
            {
                for (auto* l : rowNames)
                    if (l != nullptr)
                    {
                        l->setColour(juce::Label::textColourId, onColour());
                        l->setTooltip("No loop in the smpl chunk of this sample");
                    }
            }
        }
    }
    // 0.9.126: the "All" slider before each per-key row (a transmission has no attack row).
    if (keyControlsWanted)
        for (int row = 0; row < 3; ++row) makeAllControl(row);

    const bool showVoicing = isExpanded();
    // A stop folder without pipes: information and alias only, no sliders or key rows.
    const bool withPipes = showVoicing && !stop->container;
    const bool showVolumeRow = withPipes && volumeRowShown();
    const bool showToneRow = withPipes && toneRowShown();
    volumeHeader.setVisible(withPipes);
    toneHeader.setVisible(withPipes);
    volumeHeader.setSection("Volume per key", volumeRowShown());
    toneHeader.setSection("Treble per key", toneRowShown());
    volumeReset.setVisible(showVolumeRow);   // the reset belongs to an unfolded row
    toneReset.setVisible(showToneRow);
    for (auto* s : toneSliders) s->setVisible(showToneRow);
    for (auto* label : toneNameLabels) label->setVisible(showToneRow);
    for (auto* label : toneNumLabels) label->setVisible(showToneRow);
    {   // 0.9.79: the "Attack per key" row (the stop's own row only)
        const bool attackRow = withPipes;   // 0.9.136: a transmission too
        const bool showAttackRow = attackRow && attackRowShown();
        attackHeader.setVisible(attackRow);
        attackHeader.setSection("Attack per key", attackRowShown());
        attackReset.setVisible(showAttackRow);
        attackRandomizeBox.setVisible(showAttackRow && !isTransmission());   // (Randomize is the parent stop's)
        for (auto* s : attackSliders) s->setVisible(showAttackRow);
        for (auto* label : attackNameLabels) label->setVisible(showAttackRow);
        for (auto* label : attackNumLabels) label->setVisible(showAttackRow);
        for (auto* box : chiffBoxes) box->setVisible(showAttackRow);   // 0.9.214
    }
    // 0.9.150: a recording with a tremulant has only what belongs to its own samples (its division box, the release
    // crossfade, its volume and the per-key rows) - the pipe properties are its stop's.
    const bool tremmedControls = showVoicing && tremmedRow();
    tremmedLabel.setVisible(tremmedControls || (showVoicing && tremmedCandidate()));
    tremmedBox.setVisible(tremmedControls || (showVoicing && tremmedCandidate()));
    const bool stopControls = withPipes && !isTransmission() && !tremmedRow();     // pipe properties: the stop's own row only
    const bool transmissionControls = showVoicing && isTransmission();
    transmissionLabel.setVisible(stopControls);
    // 0.9.129: the button of a noise has its perspectives' switches (the Noises window's), One-shot when it
    // loops, Release xfade when it loops AND has a release file - nothing where it would do nothing.
    const bool noiseRow = showVoicing && !isTransmission() && stop->container && stop->noiseButton != 0;
    ranksLabel.setVisible(stopControls || (noiseRow && !rankButtons.isEmpty()));
    for (auto* button : rankButtons) button->setVisible(stopControls || noiseRow);
    for (int manual = 0; manual < SamplerEngine::maxManuals; ++manual)
        transmissionBoxes[(size_t)manual].setVisible(stopControls && manual < activeManualCount);
    diapasonLabel.setVisible(showVoicing && !isTransmission() && (!tremmedRow() || stop->container));   // a recording: only the line that says it is not in the memory
    transpositionLabel.setVisible(transmissionControls || stopControls);
    shiftBox.setVisible(transmissionControls || stopControls);
    sourceLabel.setVisible(transmissionControls);
    aliasLabel.setVisible(showVoicing && !tremmedRow());
    aliasBox.setVisible(showVoicing && !tremmedRow());
    footageToggle.setVisible(showVoicing && !stop->container && !tremmedRow());   // 0.9.153: stops with pipes (the walk places it there); 0.9.185: and every transmission / extension, its own
    // The rank-count switch only where the button can show a count (0.8.158): a
    // stop folder, or a stop with items indented under it.
    rankCountToggle.setVisible(showVoicing && !isTransmission() && ((childrenGetter && !childrenGetter(stop).empty())
        || (childTransmissionsGetter && !childTransmissionsGetter(stop).empty())));
    // Its caption "[N]" is set in setChildrenGetter: the getters are null here (0.8.183).
    // 0.9.146 (the user asked for it back): on a noise's button too, when its noise loops - the same value as the
    // box in the Noises window's unfolded row (0.9.130 had taken it off the row).
    oneShotToggle.setVisible(stopControls || (noiseRow && stop->noiseHeld));
    releaseFadeBox.setVisible(stopControls || (noiseRow && stop->noiseHeld && stop->noiseRelease) || (tremmedControls && withPipes));
    // 0.9.127: the button of a noise (blower, zimbelstern ...) has no pipes, but its Stop volume is the noise's
    // volume - the same value the Noises window shows (one value, two ways to it).
    const bool noiseVolume = showVoicing && !isTransmission() && stop->container && stop->noiseButton != 0;
    globalSlider.setVisible(withPipes || noiseVolume); globalLabel.setVisible(withPipes || noiseVolume);
    gainSlider.setVisible(stopControls); gainLabel.setVisible(stopControls);
    attackSlider.setVisible(stopControls); attackLabel.setVisible(stopControls);
    attackDelaySlider.setVisible(false); attackDelayLabel.setVisible(false);   // 0.9.79: replaced by the "Attack per key" row (#228)
    randomPitchSlider.setVisible(stopControls); randomPitchLabel.setVisible(stopControls);
    undulationSlider.setVisible(stopControls); undulationLabel.setVisible(stopControls);
    formantSlider.setVisible(withPipes && !tremmedRow()); formantLabel.setVisible(withPipes && !tremmedRow());   // stops and transmissions alike (a recording is never filled: no formants)
    for (auto* slider : keySliders) slider->setVisible(showVolumeRow);
    for (auto* label : noteNameLabels) label->setVisible(showVolumeRow);
    for (auto* label : midiNumLabels) label->setVisible(showVolumeRow);
    {   // 0.9.126: the "All" slider of each row shows with its row
        const bool allShown[3] = { showVolumeRow, showToneRow, withPipes && attackRowShown() };
        for (int row = 0; row < 3; ++row)
            if (auto* all = allControls[row].get()) { all->slider.setVisible(allShown[row]); all->label.setVisible(allShown[row]); }
    }
}

void StopRow::aliasChanged()
{
    juce::String text = aliasBox.getText().trim();
    if (text.equalsIgnoreCase("Automatic")) text.clear();
    {
        juce::ScopedLock sl(engine.getLock());
        if (auto* t = transmission()) t->alias = text;
        else stop->alias = text;
    }
    if (text.isEmpty()) aliasBox.setSelectedId(1, juce::dontSendNotification);
    stopButton.setButtonText(caption());
    if (stateChanged) stateChanged();
    // The transmissions of an aliased stop carry its name too: relabel the grid.
    if (!isTransmission() && relayout)
    {
        juce::Component::SafePointer<StopRow> safeThis(this);
        auto callback = relayout;
        auto* target = stop;
        juce::MessageManager::callAsync([safeThis, callback = std::move(callback), target]() mutable
        {
            if (safeThis != nullptr) callback(target);
        });
    }
}

StopRow::~StopRow()
{
    stopSwipeRows.erase(std::remove(stopSwipeRows.begin(), stopSwipeRows.end(), this),
        stopSwipeRows.end());
    SwipeSwitch::remove(&stopButton);
    shiftBox.setLookAndFeel(nullptr);
}

void StopRow::transmissionCountChanged(int manual)
{
    const int wanted = juce::jlimit(0, 6, transmissionBoxes[(size_t)manual].getSelectedId() - 1);
    int have = stop->transmissionCount(manual);
    bool reloadSamples = false;
    while (have < wanted)
    {
        engine.addTransmission(stop, manual, 0);
        reloadSamples = reloadSamples || stop->samplesUnloaded;
        ++have;
    }
    // Lowering the count removes the last transmissions into this division
    // (switching them off first); the owner also drops their grid cells.
    while (have > wanted)
    {
        const int index = stop->transmissionIndex(manual, have - 1);
        if (index < 0) break;
        if (transmissionRemover) transmissionRemover(stop, index);
        else engine.removeTransmission(stop, index);
        --have;
    }
    // A transmission must sound even while the stop sits in its division's
    // pool: bring the samples back.
    if (reloadSamples) engine.reloadStopSamples(stop);
    if (stateChanged) stateChanged();
    if (relayout)
    {
        juce::Component::SafePointer<StopRow> safeThis(this);
        auto callback = relayout;
        auto* target = stop;
        juce::MessageManager::callAsync([safeThis, callback = std::move(callback), target]() mutable
        {
            if (safeThis != nullptr) callback(target);
        });
    }
}

void StopRow::mouseDown(const juce::MouseEvent& event)
{
    juce::OwnedArray<LearnableSlider>* row = nullptr;
    const int keySliderIndex = keySliderIndexForComponent(event.eventComponent, &row);
    if (keySliderIndex >= 0 && event.mods.isRightButtonDown())
    {
        keySliderPaintActive = true;
        paintRow = row;   // painting stays within the row (volume or tone) it started in
        lastPaintedKeySlider = -1;
        paintKeySlidersAt(event.getScreenPosition());
        return;
    }
    // 0.9.169: a press on a pipe on/off box may become a drag over its neighbours (mouseDrag).
    if (event.mods.isLeftButtonDown() && !event.mods.isPopupMenu())
        for (int i = 0; i < pipeBoxes.size(); ++i)
            if (event.eventComponent == pipeBoxes[i])
            {
                pipeBoxPaintArmed = pipeBoxes[i]->isEnabled();
                pipeBoxPainting = false;
                pipeBoxPaintStart = pipeBoxPaintLast = i;
                pipeBoxPaintState = !pipeBoxes[i]->getToggleState();   // what the pressed box will take
                pipeBoxPainted.clear();
                return;
            }

    if (event.mods.isPopupMenu() && midiLearnCallback && !isTransmission())
    {
        juce::String parameter;
        int note = -1;
        if (event.eventComponent == &globalSlider) parameter = "volume";
        else if (event.eventComponent == &gainSlider) parameter = "attackGain";
        else if (event.eventComponent == &attackSlider) parameter = "attackTime";
        else if (event.eventComponent == &attackDelaySlider) parameter = "attackDelay";
        else if (event.eventComponent == &randomPitchSlider) parameter = "randomPitch";
        else if (event.eventComponent == &undulationSlider) parameter = "undulation";
        else if (event.eventComponent == &formantSlider) parameter = "formantFollow";
        if (parameter.isNotEmpty())
        {
            midiLearnCallback("slider:voicing:" + juce::String(stop->primaryManual) + ":"
                + parameter + ":" + juce::String(note) + ":" + stop->perspective
                + ":" + stop->name);
            return;
        }
    }
    if (event.eventComponent == &stopButton && arrange.active && arrange.active(this)
        && (event.mods.isLeftButtonDown() || event.mods.isRightButtonDown()))
    {
        // Arrange mode: the button drags the whole row instead of switching. The
        // right button (or Shift) drags a copy: a transmission is made where it lands.
        arrangeDragging = true;
        arrangeDuplicate = event.mods.isRightButtonDown() || event.mods.isShiftDown();
        pressScreenPosition = event.getScreenPosition();
        dragStartTopLeft = getPosition();
        if (arrangeDuplicate)
        {
            // The row stays where it is; a translucent copy of its button travels
            // with the mouse, so the duplication is visible.
            if (auto* parent = getParentComponent())
            {
                dragGhost = std::make_unique<juce::Label>();
                // The copy will be a transmission: say so already while it travels.
                dragGhost->setText(isTransmission() ? caption() : Voicer::transmissionLabel(stop, -1), juce::dontSendNotification);
                dragGhost->setJustificationType(juce::Justification::centred);
                dragGhost->setFont(juce::FontOptions(15.0f));
                dragGhost->setColour(juce::Label::backgroundColourId, onColour().withAlpha(0.75f));
                dragGhost->setColour(juce::Label::textColourId, juce::Colours::black);
                dragGhost->setInterceptsMouseClicks(false, false);
                dragGhost->setBounds(stopButton.getBounds().translated(getX(), getY()));
                parent->addAndMakeVisible(dragGhost.get());
                dragGhost->toFront(false);
                dragStartTopLeft = dragGhost->getPosition();
            }
        }
        else toFront(false);
        return;
    }
    if (tremmedRow() && event.eventComponent == &stopButton)
    {
        // 0.9.150: the button of a recording with a tremulant puts its samples into the memory or gives the memory
        // back - on a plain click (the release over the button), never by a swipe, never by MIDI, no arrange mode.
        if (event.mods.isLeftButtonDown()) tremmedPressed = true;
        return;
    }
    if (event.eventComponent == &stopButton && event.mods.isPopupMenu() && midiLearnCallback)
    {
        if (auto* t = transmission())
            midiLearnCallback("transmission:" + juce::String(t->manual) + ":" + juce::String(stop->primaryManual) + ":"
                + stop->name + ":id" + juce::String(t->id));   // 0.9.7: by the permanent id (older bindings carry the ordinal)
        else
            midiLearnCallback("stop:" + juce::String(stop->primaryManual) + ":" + stop->name);   // 0.8.230: with the division - two divisions may hold a stop of one name
    }
    else if (event.eventComponent == &stopButton && event.mods.isLeftButtonDown())
    {
        stopSwipeActive = true;
        stopSwipeEnable = !routeEnabled();
        SwipeSwitch::begin(stopSwipeEnable);
        applyStopState(stopSwipeEnable);
        // A press held for 3 s without moving starts arrange mode.
        longPressCandidate = true;
        pressScreenPosition = event.getScreenPosition();
        startTimer(2000);   // the long press that opens the arrange mode
    }
}

void StopRow::timerCallback()
{
    stopTimer();
    if (!longPressCandidate) return;
    longPressCandidate = false;
    // The press was meant as "arrange", not as a switch: take the switch back.
    applyStopState(!stopSwipeEnable);
    stopSwipeActive = false;
    SwipeSwitch::end();
    if (arrange.begin) arrange.begin(this);
}

void StopRow::paint(juce::Graphics& g)
{
    // An expanded row: the whole field of this stop's voicing - the button line and
    // the sliders under it - lies on a slightly darker rounded panel, so its extent
    // is plain (0.8.179). Collapsed rows stay on the bare grid.
    if (!isExpanded()) return;
    g.setColour(juce::Colours::black.withAlpha(0.16f));
    g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(1.0f), 6.0f);
}

void StopRow::paintOverChildren(juce::Graphics& g)
{
    // Filled-pipe copies being built for this stop: a thin orange strip along the
    // bottom of the button grows with the pipes done (the Voicer repaints at 5 Hz
    // while any stop builds). Transmissions show their source stop's progress.
    // Queued (waiting for its turn): the dark track alone; building: the orange
    // part grows; done: nothing.
    if (stop != nullptr && (stop->copiesQueued.load(std::memory_order_acquire) || stop->copiesBuilding.load(std::memory_order_acquire)))
    {
        const auto button = stopButton.getBounds().toFloat().reduced(6.0f, 0.0f);
        const float y = button.getBottom() - 5.0f;
        g.setColour(juce::Colours::black.withAlpha(0.5f));
        g.fillRoundedRectangle(button.getX(), y, button.getWidth(), 3.0f, 1.5f);
        if (stop->copiesBuilding.load(std::memory_order_acquire))
        {
            const int planned = stop->copiesPlanned.load(std::memory_order_relaxed);
            const int done = stop->copiesDone.load(std::memory_order_relaxed);
            g.setColour(onColour());
            g.fillRoundedRectangle(button.getX(), y, button.getWidth() * (planned > 0 ? juce::jlimit(0.0f, 1.0f, (float)done / (float)planned) : 0.0f), 3.0f, 1.5f);
        }
    }
    if (arrange.active && arrange.active(this))
    {
        // Inside the button's own edge, so every stop shows its own frame; the
        // per-stop phase offset keeps neighbouring frames from merging visually.
        const float offset = (float)(std::abs((stop->name + juce::String(transmissionIndex)).hashCode()) % 15);
        ArrangeFrame::takeable(g, stopButton.getBounds().toFloat().reduced(2.5f), (arrange.phase ? arrange.phase() : 0.0f) + offset);
    }
}

void StopRow::mouseEnter(const juce::MouseEvent& event)
{
    if (stopSwipeActive && event.eventComponent == &stopButton
        && event.mods.isLeftButtonDown())
        applyStopState(stopSwipeEnable);
}

int StopRow::pipeBoxIndexAt(juce::Point<int> screenPosition) const
{
    // By the COLUMN the mouse is over: the hand need not stay on the small boxes, only near their line.
    int best = -1, bestDistance = 1 << 30;
    for (int i = 0; i < pipeBoxes.size(); ++i)
    {
        const auto* box = pipeBoxes[i];
        if (box == nullptr || !box->isVisible()) continue;
        const auto bounds = box->getScreenBounds();
        if (std::abs(screenPosition.y - bounds.getCentreY()) > 70) return -1;
        const int distance = std::abs(screenPosition.x - bounds.getCentreX());
        if (distance < bestDistance) { bestDistance = distance; best = i; }
    }
    return best >= 0 && bestDistance <= juce::jmax(12, pipeBoxes[best]->getWidth()) ? best : -1;
}

void StopRow::paintPipeBoxesTo(int index)
{
    // every box between the last one reached and this one (a fast drag skips columns)
    const int from = juce::jmin(pipeBoxPaintLast, index), to = juce::jmax(pipeBoxPaintLast, index);
    for (int i = juce::jmax(0, from); i <= to && i < pipeBoxes.size(); ++i)
    {
        auto* box = pipeBoxes[i];
        if (box == nullptr || !box->isEnabled() || box->getToggleState() == pipeBoxPaintState) continue;
        box->setToggleState(pipeBoxPaintState, juce::dontSendNotification);
        pipeBoxPainted.push_back(i);
    }
    pipeBoxPaintLast = index;
}

void StopRow::finishPipeBoxPaint()
{
    if (pipeBoxPainted.empty()) return;
    int low = 128, high = -1;
    for (const int i : pipeBoxPainted)
    {
        const int note = noteMin + i, pipe = pipeForKey(note);
        low = juce::jmin(low, note); high = juce::jmax(high, note);
        if (isTransmission()) engine.setTransmissionKeyEnabled(stop, transmissionIndex, note, pipeBoxPaintState);
        else if (pipe >= 0 && pipe < 128) engine.setPipeEnabled(stop, pipe, pipeBoxPaintState);
    }
    CrashHandler::note("Voicing: " + juce::String((int)pipeBoxPainted.size()) + " key(s) of \"" + (stop != nullptr ? stop->name : juce::String()) + "\""
        + (isTransmission() ? " (a transmission)" : "") + " switched " + (pipeBoxPaintState ? "ON" : "OFF") + " by a drag over their boxes, keys "
        + juce::String(low) + " to " + juce::String(high));
    pipeBoxPainted.clear();
    if (stateChanged) stateChanged();
    if (relayout)   // sliders, colours and fills of the row change: laid out again, once
    {
        juce::Component::SafePointer<StopRow> safeThis(this);
        auto callback = relayout;
        auto* target = stop;
        juce::MessageManager::callAsync([safeThis, callback = std::move(callback), target]() mutable
        {
            if (safeThis != nullptr) callback(target);
        });
    }
}

void StopRow::scriptPaintPipeBoxes(int firstNote, int lastNote)
{
    const int first = firstNote - noteMin, last = lastNote - noteMin;
    if (first < 0 || first >= pipeBoxes.size() || last < 0 || last >= pipeBoxes.size() || pipeBoxes[first] == nullptr) return;
    pipeBoxPaintStart = pipeBoxPaintLast = first;
    pipeBoxPaintState = !pipeBoxes[first]->getToggleState();
    pipeBoxPainted.clear();
    paintPipeBoxesTo(first);
    paintPipeBoxesTo(last);
    finishPipeBoxPaint();
}

void StopRow::mouseDrag(const juce::MouseEvent& event)
{
    if (keySliderPaintActive)
    {
        if (event.mods.isRightButtonDown())
            paintKeySlidersAt(event.getScreenPosition());
        return;
    }
    if (pipeBoxPaintArmed)
    {
        const int index = pipeBoxIndexAt(event.getScreenPosition());
        if (!pipeBoxPainting && index >= 0 && index != pipeBoxPaintStart)
        {
            pipeBoxPainting = true;
            // its own click at the release (when the mouse comes back to it) must not flip it again
            if (auto* first = pipeBoxes[pipeBoxPaintStart]) first->setClickingTogglesState(false);
            paintPipeBoxesTo(pipeBoxPaintStart);
        }
        if (pipeBoxPainting && index >= 0) paintPipeBoxesTo(index);
        return;
    }
    if (arrangeDragging)
    {
        const auto position = dragStartTopLeft + (event.getScreenPosition() - pressScreenPosition);
        if (dragGhost != nullptr) dragGhost->setTopLeftPosition(position);
        else setTopLeftPosition(position);
        if (arrange.hover)
            arrange.hover(this, dragGhost != nullptr ? dragGhost->getScreenBounds().getCentre() : stopButton.getScreenBounds().getCentre(), arrangeDuplicate);
        return;
    }
    if (longPressCandidate && event.getScreenPosition().getDistanceFrom(pressScreenPosition) > 8)
    {
        longPressCandidate = false;   // moved: this is a swipe, not a long press
        stopTimer();
    }
    if (!stopSwipeActive || !event.mods.isLeftButtonDown()) return;
    const auto screenPosition = event.getScreenPosition();
    for (auto* row : stopSwipeRows)
        if (row != nullptr
            && row->stopButton.getScreenBounds().contains(screenPosition))
        {
            row->applyStopState(stopSwipeEnable);
            return;
        }
    // Not over a stop: couplers and tremulants take part in the same swipe.
    SwipeSwitch::applyAt(screenPosition);
}

void StopRow::mouseUp(const juce::MouseEvent& event)
{
    if (keySliderPaintActive)
    {
        keySliderPaintActive = false;
        lastPaintedKeySlider = -1;
        return;
    }
    if (pipeBoxPaintArmed)
    {
        pipeBoxPaintArmed = false;
        const bool painted = pipeBoxPainting;
        pipeBoxPainting = false;
        if (painted) finishPipeBoxPaint();   // a plain click is the box's own
        return;
    }
    if (tremmedPressed)
    {
        tremmedPressed = false;
        if (event.eventComponent == &stopButton && stopButton.getLocalBounds().contains(event.getPosition()) && tremmedLoadRequest)
        {
            const auto request = tremmedLoadRequest;   // the samples go or come in place (a row the engine never built: its division is reloaded - nothing of this row is touched after the call)
            Stop* const target = stop;
            const bool load = !routeEnabled();
            request(target, load);
        }
        return;
    }
    if (arrangeDragging)
    {
        arrangeDragging = false;
        const bool duplicate = arrangeDuplicate;
        arrangeDuplicate = false;
        // The centre of what was dragged (the row's button, or the copy) decides the target cell.
        const auto anchor = dragGhost != nullptr ? dragGhost->getScreenBounds().getCentre() : stopButton.getScreenBounds().getCentre();
        dragGhost.reset();   // removes itself from the parent
        if (arrange.drop) arrange.drop(this, anchor, duplicate);   // may rebuild the UI
        return;
    }
    stopTimer();
    longPressCandidate = false;
    if (event.mods.isLeftButtonDown() || event.eventComponent == &stopButton)
    {
        stopSwipeActive = false;
        SwipeSwitch::end();
    }
}

int StopRow::keySliderIndexForComponent(const juce::Component* component, juce::OwnedArray<LearnableSlider>** row) const
{
    for (int index = 0; index < keySliders.size(); ++index)
        if (component == keySliders[index])
        {
            if (row != nullptr) *row = const_cast<juce::OwnedArray<LearnableSlider>*>(&keySliders);
            return index;
        }
    for (int index = 0; index < toneSliders.size(); ++index)
        if (component == toneSliders[index])
        {
            if (row != nullptr) *row = const_cast<juce::OwnedArray<LearnableSlider>*>(&toneSliders);
            return index;
        }
    for (int index = 0; index < attackSliders.size(); ++index)   // 0.9.79: the attack row paints too
        if (component == attackSliders[index])
        {
            if (row != nullptr) *row = const_cast<juce::OwnedArray<LearnableSlider>*>(&attackSliders);
            return index;
        }
    return -1;
}

void StopRow::toneSliderChanged(int note, float value)
{
    if (isTransmission()) engine.setTransmissionKeyTone(stop, transmissionIndex, note, value);
    else engine.setStopNoteTone(stop, note, value);
    if (stateChanged) stateChanged();
}

// 0.9.79 (#228): the attack delay / cut of one key (the stop's own row; read at the next stroke).
void StopRow::attackSliderChanged(int note, float value)
{
    if (isTransmission())
    {
        // 0.9.136: the transmission's own value (added to the parent's value of the pipe; read at the next stroke).
        if (transmissionIndex < (int)stop->transmissions.size() && note >= 0 && note < 128)
            stop->transmissions[(size_t)transmissionIndex].attackKeyMs[(size_t)note] = juce::jlimit(-300.0f, 300.0f, value);
    }
    else stop->setNoteAttackMs(note, value);
    refreshChiffBox(note);   // 0.9.214: its box is there for a cut attack only
    if (stateChanged) stateChanged();
}

// 0.9.214: the "chiff" box of a key - ticked unless switched off, and to be clicked only while the key's own value
// CUTS the attack (a negative value) and the key's slider itself is usable.
void StopRow::refreshChiffBox(int note)
{
    const int index = note - noteMin;
    if (note < 0 || note >= 128 || index < 0 || index >= chiffBoxes.size()) return;
    auto* box = chiffBoxes[index];
    if (box == nullptr) return;
    const auto* t = transmission();
    const float value = t != nullptr ? t->attackKeyMs[(size_t)note] : stop->getNoteAttackMs(note);
    const bool off = t != nullptr ? t->attackChiffOff.test((size_t)note) : stop->attackChiffOff.test((size_t)note);
    const auto* slider = index < attackSliders.size() ? attackSliders[index] : nullptr;
    const bool cut = value < -0.005f && (slider == nullptr || slider->isEnabled());
    box->setToggleState(!off, juce::dontSendNotification);
    box->setEnabled(cut);
    box->setTooltip(! cut ? "Chiff: for a key whose attack is cut (a negative value below). This key's is not."
        : (off ? "Chiff off: the cut attack starts without its cut beginning. Tick to let the beginning sound beside it."
               : "Chiff on: the cut beginning of this key still sounds beside its attack. Untick for the cut attack alone."));
}

void StopRow::resetAttackRow()
{
    for (auto* slider : attackSliders)
        if (slider != nullptr && slider->isEnabled()) slider->setValue(0.0, juce::sendNotificationSync);
}

void StopRow::resetKeyRow(bool tone)
{
    auto& row = tone ? toneSliders : keySliders;
    for (auto* slider : row)
        if (slider != nullptr && slider->isEnabled()) slider->setValue(0.0, juce::sendNotificationSync);
}

// 0.9.126 (the user: "před každou řadou vertikálních voicing sliderů ... jeden generelní ... jako na pružině ...
// přičítá či odčítá k již nastavené hodnotě"): the "All" slider of a per-key row.
void StopRow::makeAllControl(int row)
{
    auto control = std::make_unique<AllControl>();
    auto* raw = control.get();
    auto& slider = control->slider;
    const bool attack = row == 2;
    slider.setRange(attack ? -300.0 : -9.0, attack ? 300.0 : 9.0, attack ? 1.0 : 0.1);   // the scale of the row's own sliders
    slider.setValue(0.0, juce::dontSendNotification);
    slider.setScrollWheelEnabled(true);
    slider.setDoubleClickReturnValue(false, 0.0);
    slider.getProperties().set("smallTextBox", true);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, sliderWidth, 18);
    slider.setColour(juce::Slider::thumbColourId, juce::Colour(0xff1f5aa6));   // a darker blue than the keys' thumbs
    slider.getProperties().set("manualChapter", attack ? "Attack per key" : "Volume per key and Treble per key");
    slider.setTooltip(juce::String("All: drag to move EVERY slider of this row by the same amount, on top of what each one has (")
        + (attack ? "ms" : "dB") + "). Released, it springs back to 0 and the keys keep their values. A slider that reaches the end of its "
        "range stops there; the others go on.");
    slider.onDragStart = [this, row, raw] { raw->dragging = true; takeRowStart(row); };
    slider.onValueChange = [this, row, raw]
    {
        if (raw->dragging) { moveRowBy(row, raw->slider.getValue()); return; }
        // A typed value (no drag): the row moved once, the slider back at 0.
        const double step = raw->slider.getValue();
        if (step == 0.0) return;
        takeRowStart(row);
        moveRowBy(row, step);
        raw->start.clear();
        raw->slider.setValue(0.0, juce::dontSendNotification);
    };
    slider.onDragEnd = [raw]
    {
        raw->dragging = false;
        raw->start.clear();
        raw->slider.setValue(0.0, juce::dontSendNotification);   // the spring
    };
    control->label.setText("All", juce::dontSendNotification);
    control->label.setJustificationType(juce::Justification::centred);
    control->label.setFont(juce::FontOptions(10.0f, juce::Font::bold));
    control->label.setTooltip(slider.getTooltip());
    addAndMakeVisible(control->slider);
    addAndMakeVisible(control->label);
    allControls[row] = std::move(control);
}

void StopRow::takeRowStart(int row)
{
    if (row < 0 || row > 2 || allControls[row] == nullptr) return;
    auto& sliders = keyRow(row);
    auto& start = allControls[row]->start;
    start.assign((size_t)sliders.size(), 0.0);
    for (int i = 0; i < sliders.size(); ++i)
        if (auto* slider = sliders[i]) start[(size_t)i] = slider->getValue();
}

void StopRow::moveRowBy(int row, double offset)
{
    if (row < 0 || row > 2 || allControls[row] == nullptr) return;
    auto& sliders = keyRow(row);
    const auto& start = allControls[row]->start;
    for (int i = 0; i < sliders.size() && i < (int)start.size(); ++i)
    {
        auto* slider = sliders[i];
        if (slider == nullptr || !slider->isEnabled()) continue;   // a key without a pipe, or switched off: as the row's Reset
        const double target = juce::jlimit(slider->getMinimum(), slider->getMaximum(), start[(size_t)i] + offset);
        if (std::abs(target - slider->getValue()) > 1.0e-6) slider->setValue(target, juce::sendNotificationSync);
    }
}

juce::String StopRow::scriptMoveAll(int row, double offset)
{
    if (row < 0 || row > 2 || allControls[row] == nullptr) return "no All slider (the voicing is closed, or a transmission has no attack row)";
    auto& control = *allControls[row];
    auto& sliders = keyRow(row);
    auto firstKeys = [&sliders]
    {
        juce::StringArray values;
        for (int i = 0; i < juce::jmin(5, sliders.size()); ++i) if (auto* s = sliders[i]) values.add(juce::String(s->getValue(), 1));
        return values.joinIntoString(" ");
    };
    const auto before = firstKeys();
    control.slider.onDragStart();
    control.slider.setValue(offset, juce::sendNotificationSync);
    const auto during = firstKeys() + " (All at " + juce::String(control.slider.getValue(), 1) + ")";
    control.slider.onDragEnd();
    return "the first keys " + before + " -> " + during + " -> released " + firstKeys() + " (All at " + juce::String(control.slider.getValue(), 1)
        + (control.slider.isVisible() ? ", shown " + control.slider.getBounds().toString() : ", hidden") + ")";
}

void StopRow::paintKeySlidersAt(juce::Point<int> screenPosition)
{
    // The row being painted (volume or tone); the sliders of both rows share indices.
    auto& sliders = paintRow != nullptr ? *paintRow : this->keySliders;
    if (sliders.isEmpty()) return;

    int index = -1;
    for (int candidate = 0; candidate < sliders.size(); ++candidate)
    {
        auto* slider = sliders[candidate];
        if (slider != nullptr && slider->isEnabled())
        {
            const auto bounds = slider->getScreenBounds();
            if (screenPosition.x >= bounds.getX() && screenPosition.x < bounds.getRight())
            {
                index = candidate;
                break;
            }
        }
    }
    if (index < 0) return;

    auto* targetSlider = sliders[index];
    const auto targetBounds = targetSlider->getScreenBounds();
    const int trackTop = targetBounds.getY() + 4;
    const int trackBottom = targetBounds.getBottom() - 20;
    const double vertical = juce::jlimit(0.0, 1.0,
        (screenPosition.y - trackTop) / (double)juce::jmax(1, trackBottom - trackTop));
    const double targetValue = targetSlider->proportionOfLengthToValue(1.0 - vertical);

    auto setSliderValue = [&sliders](int sliderIndex, double value)
    {
        if (sliderIndex < 0 || sliderIndex >= sliders.size()) return;
        if (auto* slider = sliders[sliderIndex]; slider != nullptr && slider->isEnabled())
            slider->setValue(value, juce::sendNotificationSync);
    };

    const bool enteredNewSlider = lastPaintedKeySlider != index;

    // Interpolate every skipped slider when the mouse moves quickly, so the
    // painted curve has no holes.
    if (lastPaintedKeySlider >= 0 && lastPaintedKeySlider != index)
    {
        const int distance = std::abs(index - lastPaintedKeySlider);
        const int direction = index > lastPaintedKeySlider ? 1 : -1;
        for (int step = 1; step <= distance; ++step)
        {
            const double amount = step / (double)distance;
            setSliderValue(lastPaintedKeySlider + step * direction,
                lastPaintedValue + (targetValue - lastPaintedValue) * amount);
        }
    }
    else
    {
        setSliderValue(index, targetValue);
    }

    // Apply the very light smoothing brush only once when entering a new
    // slider. Reapplying it during a vertical drag would cumulatively pull the
    // neighbours almost all the way to the directly painted value.
    static constexpr std::array<int, 4> neighbourOffsets{ -2, -1, 1, 2 };
    if (enteredNewSlider)
    {
        for (int offset : neighbourOffsets)
        {
            const int neighbour = index + offset;
            if (neighbour < 0 || neighbour >= sliders.size()) continue;
            if (auto* slider = sliders[neighbour]; slider != nullptr && slider->isEnabled())
            {
                const double weight = std::abs(offset) == 1 ? 0.10 : 0.025;
                setSliderValue(neighbour, slider->getValue()
                    + (targetValue - slider->getValue()) * weight);
            }
        }
        verticalPaintAnchorValue = targetValue;
        for (size_t neighbourIndex = 0; neighbourIndex < neighbourOffsets.size(); ++neighbourIndex)
        {
            const int neighbour = index + neighbourOffsets[neighbourIndex];
            verticalNeighbourAnchors[neighbourIndex] = neighbour >= 0 && neighbour < sliders.size()
                && sliders[neighbour] != nullptr ? sliders[neighbour]->getValue() : 0.0;
        }
    }
    else
    {
        // During a vertical right-drag, neighbours follow only a small fraction
        // of the main movement. Anchoring the calculation prevents repeated
        // mouse events from accumulating until all sliders become equal.
        const double movement = targetValue - verticalPaintAnchorValue;
        for (size_t neighbourIndex = 0; neighbourIndex < neighbourOffsets.size(); ++neighbourIndex)
        {
            const int offset = neighbourOffsets[neighbourIndex];
            const double weight = std::abs(offset) == 1 ? 0.08 : 0.02;
            setSliderValue(index + offset,
                verticalNeighbourAnchors[neighbourIndex] + movement * weight);
        }
    }

    lastPaintedKeySlider = index;
    lastPaintedValue = targetValue;
}

void StopRow::refreshUndulationLabel()
{
    // Greyed out (like the key sliders without a sample) until the 440 Hz diapason is on.
    undulationLabel.setColour(juce::Label::textColourId,
        stop->tuneTo440 ? juce::Colours::lightgrey : juce::Colours::grey);
    undulationSlider.setEnabled(stop->tuneTo440);
    // 0.9.134: the slider is a bar with its name inside (a disabled bar is drawn dimmed); what the label said beside
    // the name - the cents at the bottom and the top of the compass - is the first line of the tooltip now.
    static const juce::String help("Celeste: beats per second against an in-tune rank at a1 (negative = flat). "
        "Beats grow with pitch; how much faster the top of the compass beats than the bottom is set in "
        "Configuration Editor > Advanced global audio (Celeste beats).");
    auto show = [this](const juce::String& name, const juce::String& detail)
    {
        undulationLabel.setText(detail.isEmpty() ? name : name + ": " + detail, juce::dontSendNotification);
        undulationSlider.getProperties().set("barLabel", name);
        undulationSlider.setTooltip(detail.isEmpty() ? help : detail + ".\n" + help);
        undulationSlider.repaint();
    };
    if (!stop->tuneTo440) { show("Undulation - needs 440 Hz", {}); return; }
    if (std::abs(stop->undulationBeats) < 1.0e-3f) { show("Undulation (beats/s at a1)", "off"); return; }
    int lowest = 128, highest = -1;
    for (int note = 0; note < 128; ++note)
        if (stop->hasNote(note)) { lowest = juce::jmin(lowest, note); highest = juce::jmax(highest, note); }
    juce::String detail;
    if (highest >= 0)
        detail << juce::String(stop->undulationCents[(size_t)lowest], 1) << " c bottom, "
               << juce::String(stop->undulationCents[(size_t)highest], 1) << " c top";
    show("Undulation (beats/s at a1)", detail);
}

void StopRow::refreshEnabledColour()
{
    stopButton.setColour(juce::TextButton::buttonColourId,
        routeEnabled() ? onColour() : juce::Colours::darkgrey);
}

void StopRow::applyStopState(bool enabled)
{
    if (tremmedRow()) return;   // 0.9.150: a recording has no on / off of its own - its button is its place in the memory (mouseUp)
    if (routeEnabled() == enabled) return;
    // 0.9.161 (the user: "stop folder by tím nehýbal ... začalo znít jen to, co by bylo on"): a row of a stop
    // folder - a stop or a transmission indented under it - has its own switch; the folder's button switches the
    // folder alone and its rows sound while both are on.
    if (auto* t = transmission())
    {
        if (t->folderChild()) engine.setTransmissionFolderRowOn(stop, transmissionIndex, enabled);
        else engine.setTransmissionEnabled(stop, transmissionIndex, enabled);
    }
    else if (stop->folderChild()) engine.setFolderRowOn(stop, enabled);
    else engine.setStopEnabled(stop, enabled);
    refreshEnabledColour();
    if (stateChanged) stateChanged();
}

void StopRow::resized()
{
    auto area = getLocalBounds();

    // Line 1: stop button, transmissions, ranks, 440 Hz / diapason / temperament,
    // alias. Transmission rows: button, transposition, source stop, alias.
    stopButton.setBounds(margin, 0, buttonWidth, topRowHeight);
    voicingToggle.setBounds(margin + 1, topRowHeight - 19, 18, 18);   // bottom-left corner of every button
    removeButton.setBounds(margin + 1, 1, 18, 18);                     // top-left corner, arrange mode only
    removeButton.setVisible(arrange.active && arrange.active(this));
    // A stop folder with pipes of its own: its voicing steps right of the tree
    // lines that join its children to it.
    const int inset = (!isTransmission() && ((childrenGetter && !childrenGetter(stop).empty())
        || (childTransmissionsGetter && !childTransmissionsGetter(stop).empty())
        || !stop->tremmedAlternates.empty())) ? 26 : 0;   // 0.9.150: its recordings with a tremulant hang on the tree lines too
    int keyAreaTop = 0;
    if (isExpanded())
    {   // 0.9.149: a stop folder without pipes and a noise's button too (they had one line that never wrapped).
        // 0.9.134: ALWAYS the wrapping walk for an open voicing (its per-key rows folded or not): the row is as wide
        // as its keys and the controls wrap to that. (0.9.36 had it for folded rows only.)
        // 0.9.88: the attack row counts as a key row too - the compact controls under an open attack row pushed the
        // sliders below the row's height (expandedHeightFor takes the full layout for it): "spodní okýnka uřízlá"
        // 0.9.36: both per-key rows folded - the compact layout (voicer.h compactControlsLayout:
        // the same walk gave the owner the row's height), the controls wrapped onto more lines.
        const bool folderRow = !isTransmission() && rankCountToggle.isVisible();
        const int textWidth = (int)std::ceil(juce::GlyphArrangement::getStringWidth(diapasonLabel.getFont(), diapasonLabel.getText()));
        const bool showLayers = !velocityButtons.isEmpty();
        velocityLabel.setVisible(showLayers);
        for (auto* button : velocityButtons) button->setVisible(showLayers);
        const int bottom = compactControlsLayout(stop, transmissionIndex, getWidth(), folderRow, inset,
            [this, textWidth](Control c, int i, int x, int y, int w)
            {
                switch (c)
                {
                    case Control::transposition: transpositionLabel.setBounds(x, y, 100, 23); shiftBox.setBounds(x + 104, y, juce::jmax(60, w - 112), 23); break;   // 0.9.149: as wide as the walk gives it
                    case Control::oneShot: oneShotToggle.setBounds(x, y, 92, 23); break;
                    case Control::releaseFade: releaseFadeBox.setBounds(x, y, 142, 23); break;
                    case Control::source: sourceLabel.setBounds(x, y, juce::jmax(60, w - 8), 23); break;
                    case Control::ranksLabel: ranksLabel.setBounds(x, y, 92, 23); break;
                    case Control::rankBox: if (i < rankButtons.size()) rankButtons[i]->setBounds(x, y, 80, 23); break;
                    case Control::diapason:   // i = the lines the walk kept for it (two in a narrow row)
                        diapasonLabel.setMinimumHorizontalScale(1.0f);   // it wraps, never squeezes
                        diapasonLabel.setJustificationType(juce::Justification::topLeft);
                        diapasonLabel.setBounds(x, y, w, juce::jmax(1, i) * compactPitchLineHeight + 2);
                        diapasonLabel.setTooltip(w * juce::jmax(1, i) < textWidth + 12 * juce::jmax(1, i) ? diapasonLabel.getText() : juce::String());   // the whole text when still cut
                        break;
                    case Control::alias: aliasLabel.setBounds(x, y, 46, 23); aliasBox.setBounds(x + 48, y, juce::jmax(60, w - 54), 23); break;
                    case Control::info:   // a noise's button: "Noise (no pipes)" on the controls' line
                        diapasonLabel.setMinimumHorizontalScale(1.0f);
                        diapasonLabel.setJustificationType(juce::Justification::centredLeft);
                        diapasonLabel.setBounds(x, y, w, 23);
                        diapasonLabel.setTooltip({});
                        break;
                    case Control::rankCount: rankCountToggle.setBounds(x, y, 140, 23); break;
                    case Control::footage: footageToggle.setBounds(x, y, 88, 23); break;   // 0.9.153
                    case Control::tremmedBox: tremmedLabel.setBounds(x, y, 96, 23); tremmedBox.setBounds(x + 100, y, juce::jmax(60, w - 108), 23); break;   // 0.9.150
                    case Control::slider:
                    {
                        // The order of the full layout: global, [formant], gain, attack, random pitch, undulation, [formant].
                        // (0.9.79: the per-stop attack delay slider is gone - "Attack per key" is a per-key row, #228.)
                        juce::Slider* sliders[7]; juce::Label* labels[7];
                        int n = 0;
                        auto add = [&](juce::Slider& s, juce::Label& l) { sliders[n] = &s; labels[n] = &l; ++n; };
                        add(globalSlider, globalLabel);
                        if (isTransmission()) add(formantSlider, formantLabel);
                        add(gainSlider, gainLabel); add(attackSlider, attackLabel); add(randomPitchSlider, randomPitchLabel); add(undulationSlider, undulationLabel);
                        if (!isTransmission()) add(formantSlider, formantLabel);
                        if (i < n) sliders[i]->setBounds(x, y + 2, w, 28);   // 0.9.134: one bar, its name inside (labels[] are not shown)
                        // (0.9.149: the walk gives a transmission two sliders and a noise's button one - the others are not shown)
                        break;
                    }
                    case Control::velocityLabel: velocityLabel.setBounds(x, y, 100, 26); break;
                    case Control::velocityBox: if (i < velocityButtons.size()) velocityButtons[i]->setBounds(x, y, 62, 26); break;
                }
            });
        keyAreaTop = bottom + 4;
        lastControlsBottom = keyAreaTop;
    }
    int x = 0;
    if (keyAreaTop == 0)
    {
    x = margin + buttonWidth + sliderSpacing;
    // The Transposition box right after the button (a transmission's shift, or the
    // stop's own - 0.8.158); a transmission row shows its source stop after it.
    if (isTransmission() || !stop->container)
    {
        transpositionLabel.setBounds(x, 13, 100, 23);
        x += 104;
        shiftBox.setBounds(x, 13, 250, 23);
        x += 258;
        // The One-shot switch of a stop with pipes right after its transposition
        // (0.8.179; it stood after the alias): what the stop IS belongs together.
        if (!isTransmission())
        {
            oneShotToggle.setBounds(x, 13, 92, 23);
            x += 96;
            releaseFadeBox.setBounds(x, 13, 142, 23);   // 0.9.62 (line1Width in rebuildUI follows)
            x += 150;
        }
    }
    if (isTransmission())
    {
        sourceLabel.setBounds(x, 13, 520, 23);
        x += 528;
    }
    else
    {
        // 0.9.129: a noise's button - One-shot (when it loops) and Release xfade (when it has a release) first,
        // then its perspectives, as on a stop's row.
        const bool noiseButtonRow = stop->container && stop->noiseButton != 0;
        if (noiseButtonRow && stop->noiseHeld) { oneShotToggle.setBounds(x, 13, 92, 23); x += 96; }
        if (noiseButtonRow && stop->noiseHeld && stop->noiseRelease) { releaseFadeBox.setBounds(x, 13, 142, 23); x += 150; }
        // The line's parts sit close together: the rank boxes only when there are
        // pipes, the pitch information as wide as its text.
        if ((!stop->container || noiseButtonRow) && !rankButtons.isEmpty())
        {
            ranksLabel.setBounds(x, 13, 92, 23);
            x += 92;
            for (auto* button : rankButtons)
            {
                button->setBounds(x, 13, 80, 23);
                x += 82;
            }
            x += sliderSpacing;
        }
        const int textWidth = (int)std::ceil(juce::GlyphArrangement::getStringWidth(diapasonLabel.getFont(), diapasonLabel.getText()));
        // The pitch text takes what is left of the line after the alias and the rank
        // count switch (0.8.201): a narrow division column cut the alias off instead.
        const int afterPitch = 10 + 48 + 196 + (rankCountToggle.isVisible() ? 146 : 0) + margin;
        const int diapasonWidth = juce::jlimit(120, 900, juce::jmin(textWidth + 12, getWidth() - x - afterPitch));
        diapasonLabel.setBounds(x, 13, diapasonWidth, 23);   // "Orig. Pitch: a1 = ...; temperament = ..."
        diapasonLabel.setTooltip(diapasonWidth < textWidth + 12 ? diapasonLabel.getText() : juce::String());   // the whole text when cut
        x += diapasonWidth + 10;
    }
    aliasLabel.setBounds(x, 13, 46, 23);
    x += 48;
    aliasBox.setBounds(x, 13, 190, 23);
    x += 196;
    if (!isTransmission())
    {
        // After the alias: the rank count of a stop folder (shown for stop folders
        // only) - it belongs to the caption, like the alias.
        if (rankCountToggle.isVisible())
        {
            rankCountToggle.setBounds(x, 13, 140, 23);
            x += 146;
        }
    }

    // Line 2 (expanded rows only): the voicing sliders, each with its caption
    // above, the slider below it and the value box right of the slider (the
    // same arrangement as the sliders of the Division settings dialog).
    const int line2 = topRowHeight + 4;
    x = margin + inset;
    auto placeSlider = [&](juce::Slider& slider, juce::Label& label, int width)
    {
        juce::ignoreUnused(label);   // 0.9.134: the name is written in the slider's bar
        slider.setBounds(x, line2 + 8, width, 28);
        x += width + voicingSliderGap;
    };
    placeSlider(globalSlider, globalLabel, globalSliderWidth);
    if (isTransmission()) placeSlider(formantSlider, formantLabel, formantSliderWidth);   // the only other slider of a transmission
    placeSlider(gainSlider, gainLabel, gainSliderWidth);
    placeSlider(attackSlider, attackLabel, attackSliderWidth);   // 0.9.79: the per-stop attack delay slider is gone ("Attack per key" row, #228)
    placeSlider(randomPitchSlider, randomPitchLabel, randomPitchSliderWidth);
    placeSlider(undulationSlider, undulationLabel, undulationSliderWidth);
    if (!isTransmission()) placeSlider(formantSlider, formantLabel, formantSliderWidth);
    // Velocity layers after the sliders (only stops that have "_NNN" files). A
    // column too narrow for them: the boxes wrap onto a third line (the owner
    // sized the row for it, see expandedHeightFor).
    int velocityLine = 0;
    {
        const bool showLayers = isExpanded() && !velocityButtons.isEmpty();
        const int needed = 104 + 66 * velocityButtons.size();
        if (showLayers && x + needed > getWidth()) { x = margin + inset; velocityLine = velocityLineHeight; }
        const int layerY = line2 + 17 + velocityLine;
        velocityLabel.setVisible(showLayers);
        velocityLabel.setBounds(x, layerY, 100, 26);
        x += 104;
        for (auto* button : velocityButtons)
        {
            button->setVisible(showLayers);
            button->setBounds(x, layerY, 62, 26);
            x += 66;
        }
    }
    keyAreaTop = expandedControlsHeight + velocityLine + 4;
    }

    // Bottom area: the two per-key rows, each under its folding header
    // ("Volume per key": MIDI number, note name, slider; "Treble per key": note
    // name, slider). A folded row shows its header only. The folding hooks are
    // set after construction, so the visibility is refreshed here.
    {
        const bool showVoicing = isExpanded() && !stop->container;
        const bool showVolumeRow = showVoicing && volumeRowShown();
        const bool showToneRow = showVoicing && toneRowShown();
        volumeHeader.setSection("Volume per key", volumeRowShown());
        toneHeader.setSection("Treble per key", toneRowShown());
        volumeHeader.setVisible(showVoicing); volumeReset.setVisible(showVolumeRow);
        toneHeader.setVisible(showVoicing); toneReset.setVisible(showToneRow);
        for (auto* slider : keySliders) slider->setVisible(showVolumeRow);
        for (auto* label : noteNameLabels) label->setVisible(showVolumeRow);
        for (auto* label : midiNumLabels) label->setVisible(showVolumeRow);
        for (auto* box : pipeBoxes) box->setVisible(showVolumeRow);
        for (auto* slider : toneSliders) slider->setVisible(showToneRow);
        for (auto* label : toneNameLabels) label->setVisible(showToneRow);
        for (auto* label : toneNumLabels) label->setVisible(showToneRow);
        const bool attackRow = showVoicing;   // 0.9.79; 0.9.136: a transmission too
        const bool showAttackRow = attackRow && attackRowShown();
        attackHeader.setSection("Attack per key", attackRowShown());
        attackHeader.setVisible(attackRow); attackReset.setVisible(showAttackRow); attackRandomizeBox.setVisible(showAttackRow && !isTransmission());
        for (auto* slider : attackSliders) slider->setVisible(showAttackRow);
        for (auto* label : attackNameLabels) label->setVisible(showAttackRow);
        for (auto* label : attackNumLabels) label->setVisible(showAttackRow);
        for (auto* box : chiffBoxes) box->setVisible(showAttackRow);   // 0.9.214
        // 0.9.126: the "All" slider of each row shows with its row.
        const bool allShown[3] = { showVolumeRow, showToneRow, showAttackRow };
        for (int row = 0; row < 3; ++row)
            if (auto* all = allControls[row].get()) { all->slider.setVisible(allShown[row]); all->label.setVisible(allShown[row]); }
    }
    // The "All" slider stands before the first key of its row; the keys begin after it.
    const int keysLeft = margin + inset + allControlSpace(sliderWidth);
    auto placeAll = [this, inset](int row, int labelY, int sliderY)
    {
        if (auto* all = allControls[row].get())
        {
            all->label.setBounds(margin + inset, labelY, sliderWidth, 12);
            all->slider.setBounds(margin + inset, sliderY, sliderWidth, keySliderHeight);
        }
    };
    int y = keyAreaTop;
    volumeHeader.setBounds(margin + inset, y, 170, keyHeaderHeight);
    volumeReset.setBounds(margin + inset + 172, y + 2, 92, keyHeaderHeight - 4);
    y += keyHeaderHeight;
    if (volumeRowShown())
    {
        placeAll(0, y + 12, y + keyLabelsHeight);
        x = keysLeft;
        for (int note = noteMin; note <= noteMax; ++note)
        {
            const int idx = note - noteMin;
            if (auto* slider = keySliders[idx])
            {
                slider->setBounds(x, y + keyLabelsHeight, sliderWidth, keySliderHeight);
                if (auto* numLabel = midiNumLabels[idx]) numLabel->setBounds(x, y, sliderWidth, 12);
                if (auto* nameLabel = noteNameLabels[idx]) nameLabel->setBounds(x, y + 12, sliderWidth, 12);
                // The tick box is drawn 4 px into the button: shift it so the box is centred.
                if (auto* box = pipeBoxes[idx]) box->setBounds(x + sliderWidth / 2 - 10, y + 24, sliderWidth - 4, 16);
            }
            x += sliderWidth;
        }
        y += keyLabelsHeight + keySliderHeight;
    }
    toneHeader.setBounds(margin + inset, y, 170, keyHeaderHeight);
    toneReset.setBounds(margin + inset + 172, y + 2, 92, keyHeaderHeight - 4);
    y += keyHeaderHeight;
    if (toneRowShown())
    {
        placeAll(1, y + 12, y + toneLabelsHeight);
        x = keysLeft;
        for (int note = noteMin; note <= noteMax; ++note)
        {
            const int idx = note - noteMin;
            if (auto* slider = toneSliders[idx])
            {
                slider->setBounds(x, y + toneLabelsHeight, sliderWidth, keySliderHeight);
                if (auto* numLabel = toneNumLabels[idx]) numLabel->setBounds(x, y, sliderWidth, 12);
                if (auto* nameLabel = toneNameLabels[idx]) nameLabel->setBounds(x, y + 12, sliderWidth, 12);
            }
            x += sliderWidth;
        }
        y += toneLabelsHeight + keySliderHeight;
    }
    {   // 0.9.79 (#228): the "Attack per key" row under the tone row (0.9.136: a transmission's too)
        attackHeader.setBounds(margin + inset, y, 170, keyHeaderHeight);
        attackReset.setBounds(margin + inset + 172, y + 2, 92, keyHeaderHeight - 4);
        attackRandomizeBox.setBounds(margin + inset + 272, y + 1, 110, keyHeaderHeight - 2);
        y += keyHeaderHeight;
        if (attackRowShown())
        {
            placeAll(2, y + 12, y + keyLabelsHeight);   // 0.9.214: the row is as high as the volume row (the chiff boxes)
            x = keysLeft;
            for (int note = noteMin; note <= noteMax; ++note)
            {
                const int idx = note - noteMin;
                if (auto* slider = attackSliders[idx])
                {
                    slider->setBounds(x, y + keyLabelsHeight, sliderWidth, keySliderHeight);
                    if (auto* numLabel = attackNumLabels[idx]) numLabel->setBounds(x, y, sliderWidth, 12);
                    if (auto* nameLabel = attackNameLabels[idx]) nameLabel->setBounds(x, y + 12, sliderWidth, 12);
                    // as the pipe boxes: drawn 4 px into the button, shifted so that the box is centred
                    if (auto* box = chiffBoxes[idx]) box->setBounds(x + sliderWidth / 2 - 10, y + 24, sliderWidth - 4, 16);
                }
                x += sliderWidth;
            }
        }
    }
}


void StopRow::updateFromStop()
{
    // 0.9.150: the button of a recording with a tremulant is its place in the memory - its caption and colour follow
    // it here (the samples go and come in place: no row is built anew for it).
    if (tremmedRow())
    {
        const auto text = caption();
        if (stopButton.getButtonText() != text) stopButton.setButtonText(text);
        refreshEnabledColour();
    }
    if (auto* t = transmission())
    {
        globalSlider.setValue(t->db, juce::dontSendNotification);
        for (int note = noteMin; note <= noteMax; ++note)
        {
            if (auto* slider = keySliders[note - noteMin])
                slider->setValue(t->keyDb[(size_t)note], juce::dontSendNotification);
            if (auto* slider = toneSliders[note - noteMin])
                slider->setValue(t->keyTone[(size_t)note], juce::dontSendNotification);
            if (auto* slider = attackSliders[note - noteMin])   // 0.9.136
                slider->setValue(t->attackKeyMs[(size_t)note], juce::dontSendNotification);
            refreshChiffBox(note);   // 0.9.214
        }
        shiftBox.setSelectedId(t->shift + 100, juce::dontSendNotification);   // the ids of the constructor's list (0.8.183; the old maxShift + 1 ids blanked the box after every state update since 0.8.158)
        formantSlider.setValue(100.0 * t->formantFollow, juce::dontSendNotification);
        stopButton.setButtonText(caption());
        stopButton.setColour(juce::TextButton::buttonColourId,
            routeEnabled() ? onColour() : juce::Colours::darkgrey);
        return;
    }
    globalSlider.setValue(stop->db, juce::sendNotification);
    gainSlider.setValue(stop->gainDb, juce::sendNotification);
    attackSlider.setValue(stop->attackMs + stop->attackFadeoutMs, juce::sendNotification);
    attackDelaySlider.setValue(stop->attackDelayMs, juce::sendNotification);
    randomPitchSlider.setValue(stop->randomPitchErrorCents, juce::dontSendNotification);
    formantSlider.setValue(100.0 * stop->formantFollow, juce::dontSendNotification);
    for (int note = noteMin; note <= noteMax; ++note)
    {
        int idx = note - noteMin;
        if (auto* slider = keySliders[idx])
            slider->setValue(stop->getNoteDb(note), juce::sendNotification);
        if (auto* slider = toneSliders[idx])
            slider->setValue(stop->getNoteToneDb(note), juce::dontSendNotification);
        if (auto* slider = attackSliders[idx])   // 0.9.79
            slider->setValue(stop->getNoteAttackMs(note), juce::dontSendNotification);
        refreshChiffBox(note);   // 0.9.214
    }
    attackRandomizeBox.setToggleState(stop->attackRandomize, juce::dontSendNotification);
    stopButton.setButtonText(caption());
    // routeEnabled(): a recording with a tremulant is lit only while its samples are in the memory - "not loaded" is
    // dark, whatever its stop's own on / off says (0.9.150, the user: "při not loaded musí zhasnout").
    stopButton.setColour(juce::TextButton::buttonColourId,
        routeEnabled() ? onColour() : juce::Colours::darkgrey);
    if (stop->container && stop->noiseButton != 0)
    {   // 0.9.129: a noise's button - its perspectives' switches as the model has them
        for (int i = 0; i < rankButtons.size() && i < (int)stop->noisePerspectives.size(); ++i)
            rankButtons[i]->setToggleState(stop->noisePerspectives[(size_t)i].second, juce::dontSendNotification);
        oneShotToggle.setToggleState(stop->oneShotManual == 1, juce::dontSendNotification);
    }
    else
    {
    std::vector<Stop*> rankSources{ stop };
    for (auto& rank : stop->ranks) rankSources.push_back(rank.get());
    for (int i = 0; i < rankButtons.size() && i < (int)rankSources.size(); ++i)
        rankButtons[i]->setToggleState(rankSources[(size_t)i]->rankEnabled,
            juce::dontSendNotification);
    }
    for (int manual = 0; manual < SamplerEngine::maxManuals; ++manual)
    {
        primaryManualButtons[(size_t)manual].setToggleState(
            stop->primaryManual == manual, juce::dontSendNotification);
        transmissionBoxes[(size_t)manual].setSelectedId(
            juce::jlimit(0, 6, stop->transmissionCount(manual)) + 1, juce::dontSendNotification);
    }
}

void StopRow::globalSliderChanged()
{
    if (isTransmission()) engine.setTransmissionDb(stop, transmissionIndex, (float)globalSlider.getValue());
    else stop->setDb((float)globalSlider.getValue());
    if (stateChanged) stateChanged();
}

void StopRow::gainSliderChanged()
{
    juce::ScopedLock sl(engine.getLock());
    stop->gainDb = (float)gainSlider.getValue();
    if (stateChanged) stateChanged();
}

void StopRow::attackSliderChanged()
{
    // Half of the time the attack gain holds, half it fades back.
    juce::ScopedLock sl(engine.getLock());
    stop->attackMs = (float)attackSlider.getValue() * 0.5f;
    stop->attackFadeoutMs = stop->attackMs;
    if (stateChanged) stateChanged();
}

void StopRow::attackDelaySliderChanged()
{
    juce::ScopedLock sl(engine.getLock());
    stop->attackDelayMs = (float)attackDelaySlider.getValue();
    if (stateChanged) stateChanged();
}

void StopRow::formantSliderChanged()
{
    const float share = (float)(formantSlider.getValue() / 100.0);
    if (isTransmission()) engine.setTransmissionFormantFollow(stop, transmissionIndex, share);
    else engine.setStopFormantFollow(stop, share);
    if (stateChanged) stateChanged();
}

void StopRow::randomPitchSliderChanged()
{
    engine.setStopRandomPitchError(stop, (float)randomPitchSlider.getValue(), true);
    if (stateChanged) stateChanged();
}

void StopRow::keySliderChanged(int note, float value)
{
    if (isTransmission()) engine.setTransmissionKeyDb(stop, transmissionIndex, note, value);
    else
    {
        juce::ScopedLock sl(engine.getLock());
        stop->setNoteDb(note, value);
    }
    if (stateChanged) stateChanged();
}

int StopRow::soundingManual() const
{
    if (stop == nullptr) return -1;
    if (transmissionIndex >= 0 && transmissionIndex < (int)stop->transmissions.size())
        return stop->transmissions[(size_t)transmissionIndex].manual;
    return stop->primaryManual;
}

void StopRow::setNoteActive(int note, bool active)
{
    // Only process if this stop actually sounds this key (its own pipe or a filled one)
    const int pipe = pipeForKey(note);
    if (pipe < 0 || pipe >= 128 || (!stop->hasNoteInAnyRank(pipe) && !stop->isFilledInAnyRank(pipe))) return;

    int idx = note - noteMin;
    if (idx < 0 || idx >= keySliders.size()) return;
    auto* slider = keySliders[idx];
    if (!slider) return;
    auto* tone = idx < toneSliders.size() ? toneSliders[idx] : nullptr;   // the treble row lights up as well
    auto* attack = idx < attackSliders.size() ? attackSliders[idx] : nullptr;   // 0.9.80: and the attack row

    if (active)
    {
        int& count = activeNoteCount[note];
        if (count == 0)
        {
            // First activation: highlight (the original colours are in originalTrackColours)
            for (auto* s : { slider, tone, attack })
                if (s != nullptr && originalTrackColours.find(s) != originalTrackColours.end())
                    s->setColour(juce::Slider::trackColourId, onColour());   // 0.9.134: a sounding key is ORANGE (the program's "on"; green is the replaced pipe's line)
        }
        ++count;
    }
    else
    {
        auto it = activeNoteCount.find(note);
        if (it != activeNoteCount.end() && it->second > 0)
        {
            if (--(it->second) == 0)
            {
                // Last release: restore original colours
                for (auto* s : { slider, tone, attack })
                {
                    if (s == nullptr) continue;
                    auto colIt = originalTrackColours.find(s);
                    if (colIt != originalTrackColours.end()) s->setColour(juce::Slider::trackColourId, colIt->second);
                }
                activeNoteCount.erase(it);
            }
        }
    }
}

//==============================================================================
Voicer::Voicer(SamplerEngine& engine, std::function<void(const juce::String&)> midiLearnCallback,
    std::function<void(int)> folderCallback, std::function<void(int)> unloadCallback,
    std::function<void(int)> settingsCallback, std::function<void(int)> keyboardLearn,
    std::function<float(int)> swellGetter, std::function<void(int, float)> swellSetter,
    std::function<void(int)> swellLearn, std::function<bool(int)> swellLearning,
    std::function<void()> stateChanged,
    std::function<std::vector<DivisionCouplerInfo>(int)> couplerGetter,
    std::function<void(const juce::String&, bool)> couplerSetter,
    std::function<bool(int)> tremulantGetter,
    std::function<void(int, bool)> tremulantSetter,
    std::function<float(int)> columnWeightGetter,
    std::function<void(int, float, int, float)> columnWeightSetter,
    std::function<void(int)> stopBuildCallback)
    : engine(engine), midiLearnCallback(std::move(midiLearnCallback)),
      folderCallback(std::move(folderCallback)), unloadCallback(std::move(unloadCallback)),
      settingsCallback(std::move(settingsCallback)), keyboardLearn(std::move(keyboardLearn)),
      swellGetter(std::move(swellGetter)), swellSetter(std::move(swellSetter)),
      swellLearn(std::move(swellLearn)), swellLearning(std::move(swellLearning)),
      stateChanged(std::move(stateChanged)), couplerGetter(std::move(couplerGetter)),
      couplerSetter(std::move(couplerSetter)), tremulantGetter(std::move(tremulantGetter)),
      tremulantSetter(std::move(tremulantSetter)),
      columnWeightGetter(std::move(columnWeightGetter)),
      columnWeightSetter(std::move(columnWeightSetter)),
      stopBuildCallback(std::move(stopBuildCallback))
{
    computeNoteRange();
    // The copy-build strips: every row looks at its stop five times a second.
    struct ProgressAnimator final : public juce::Timer
    {
        explicit ProgressAnimator(Voicer& v) : voicer(v) {}
        void timerCallback() override
        {
            for (auto* row : voicer.stopRows) row->pollBuildProgress();
            // The moment the last background worker ends (0.8.213): every row painted
            // whole once more - the last stop built kept a half-way orange strip until
            // a mouse-over although its copies were long built (the user, 26 Oct).
            const int workers = voicer.engine.pendingBackgroundWorkers();
            if (workersSeen > 0 && workers == 0)
            {
                for (auto* row : voicer.stopRows) row->repaint();
                CrashHandler::note("Copy builds ended: every stop row repainted");
            }
            workersSeen = workers;
            // Every five seconds, when no build runs: a build that ended before its
            // last pipe and was not launched again is resumed, so that no filled
            // pipe stays without its copy.
            if (++tick % 25 == 0 && voicer.engine.pendingBackgroundWorkers() == 0)
            {
                const int resumed = voicer.engine.resumeIncompleteCopyBuilds();
                if (resumed > 0) CrashHandler::note("Copy builds resumed for " + juce::String(resumed) + " stop(s)");
            }
        }
        Voicer& voicer;
        int tick = 0, workersSeen = 0;
    };
    progressAnimator = std::make_unique<ProgressAnimator>(*this);
    progressAnimator->startTimerHz(5);
}

void StopRow::pollBuildProgress()
{
    const bool building = stop != nullptr
        && (stop->copiesBuilding.load(std::memory_order_acquire) || stop->copiesQueued.load(std::memory_order_acquire));
    // A few polls more after the build ended (0.8.206): the one repaint after it
    // could still fall on the flags being cleared, and the last stop built kept a
    // half-way orange strip until a mouse-over repainted it (the user, 26 Oct).
    if (building) buildingSeen = 5;
    else if (buildingSeen > 0) repaint();   // 0.8.213: the whole row once the build ended, not the button's rectangle alone
    if (building) repaint(stopButton.getBounds());
    if (!building && buildingSeen > 0) --buildingSeen;
}

Voicer::~Voicer()
{
}

std::vector<std::pair<int, juce::Rectangle<int>>> Voicer::divisionGridAreas() const
{
    // A header is matched to its division column by the x it was laid out at.
    std::vector<std::pair<int, juce::Rectangle<int>>> areas;
    for (auto* header : sectionHeaders)
    {
        if (header == nullptr || header->getParentComponent() == nullptr) continue;
        for (int manual = 0; manual < SamplerEngine::maxManuals; ++manual)
            if (columnBounds[(size_t)manual].getWidth() > 0 && columnBounds[(size_t)manual].getX() == header->getX()
                && containerOf(manual) == header->getParentComponent())
            {
                const int top = header->getBottom() + 4;
                areas.push_back({ manual, juce::Rectangle<int>(header->getX(), top, header->getWidth(), juce::jmax(0, header->getParentComponent()->getHeight() - top)) });
                break;
            }
    }
    return areas;
}

bool Voicer::scriptCellCentre(int targetManual, int column, int row, juce::Point<int>& screen) const
{
    for (const auto& cell : compactCells)
    {
        if (cell.manual != targetManual) continue;
        if (column >= 0 ? (cell.column != column || cell.row != row) : cell.key.isNotEmpty()) continue;
        auto* c = containerOf(cell.manual);
        if (c == nullptr) c = uiContainer;
        if (c == nullptr) return false;
        screen = c->localAreaToGlobal(cell.bounds).getCentre();
        return true;
    }
    return false;
}

bool Voicer::scriptIndentPoint(int masterManual, const juce::String& masterName, juce::Point<int>& screen) const
{
    // The open voicing of the folder: a point under its button, inside the row's field.
    for (auto* r : stopRows)
        if (r != nullptr && !r->isTransmission() && r->getStop() != nullptr && r->getStop()->primaryManual == masterManual && r->isExpanded()
            && (r->getStop()->name == masterName || r->getStop()->name.startsWith(masterName) || r->caption().contains(masterName)))
        {
            const auto button = r->getStopButtonBounds();
            screen = r->localPointToGlobal(juce::Point<int>(button.getCentreX(), juce::jmin(r->getHeight() - 4, button.getBottom() + 26)));
            return true;
        }
    return false;
}

bool Voicer::scriptDropAt(int manual, const juce::String& name, juce::Point<int> screen, bool duplicate)
{
    StopRow* dragged = nullptr;
    for (auto* r : stopRows)
        if (r != nullptr && !r->isTransmission() && r->getStop() != nullptr && r->getStop()->primaryManual == manual
            && (r->getStop()->name == name || r->getStop()->name.startsWith(name) || r->caption().contains(name))) { dragged = r; break; }
    if (dragged == nullptr) return false;
    enterArrangeMode(manual);
    dropItem(manual, dragged->getStop()->name, dragged, screen, duplicate);
    return true;
}

bool Voicer::scriptDrop(int manual, const juce::String& name, int targetManual, int column, int row, bool duplicate)
{
    juce::Point<int> where;
    return scriptCellCentre(targetManual, column, row, where) && scriptDropAt(manual, name, where, duplicate);
}

StopRow* Voicer::findRow(const std::function<bool(const StopRow&)>& test) const
{
    for (auto* row : stopRows)
        if (row != nullptr && row->getStop() != nullptr && test(*row)) return row;
    return nullptr;
}

void Voicer::scriptCouplerArrange(int manual)
{
    testCouplerArrangeManual = manual;   // taken by that division's header at the next layout
    if (uiContainer != nullptr && uiViewport != nullptr) rebuildUI(*uiContainer, *uiViewport);
}

juce::Component* Voicer::headerButton(int manual, const juce::String& text) const
{
    if (manual < 0 || manual >= SamplerEngine::maxManuals) return nullptr;
    for (auto* header : sectionHeaders)
    {
        if (header == nullptr || header->getParentComponent() == nullptr) continue;
        if (columnBounds[(size_t)manual].getWidth() <= 0 || columnBounds[(size_t)manual].getX() != header->getX() || containerOf(manual) != header->getParentComponent()) continue;
        for (int i = 0; i < header->getNumChildComponents(); ++i)
            if (auto* button = dynamic_cast<juce::Button*>(header->getChildComponent(i)); button != nullptr && button->isVisible()
                && (button->getButtonText() == text || (text.endsWithChar('*') && button->getButtonText().startsWith(text.dropLastCharacters(1)))))
                return button;
    }
    return nullptr;
}

juce::Component* Voicer::headerSwell(int manual) const
{
    if (manual < 0 || manual >= SamplerEngine::maxManuals) return nullptr;
    for (auto* header : sectionHeaders)
    {
        if (header == nullptr || header->getParentComponent() == nullptr) continue;
        if (columnBounds[(size_t)manual].getWidth() <= 0 || columnBounds[(size_t)manual].getX() != header->getX() || containerOf(manual) != header->getParentComponent()) continue;
        for (int i = 0; i < header->getNumChildComponents(); ++i)
            if (auto* c = header->getChildComponent(i); c->getComponentID() == "swell" && c->isVisible()) return c;
    }
    return nullptr;
}

void Voicer::computeNoteRange()
{
    noteMin = 128;
    noteMax = 0;
    for (auto* stop : engine.getStops())
        for (int note = 0; note < 128; ++note)
            if (stop->hasNoteInAnyRank(note))
            {
                noteMin = juce::jmin(noteMin, note);
                noteMax = juce::jmax(noteMax, note);
            }
    if (noteMin > noteMax)
    {
        noteMin = 24;
        noteMax = 96;
    }
}

void Voicer::rebuildUI(juce::Component& container, juce::Viewport& viewport)
{
    // 0.9.161: a transmission just indented under a stop folder (or taken out of one) goes by its folder's button
    // and its own switch from here on - every such change ends in this rebuild.
    engine.syncFolderTransmissions();
    // The first screen is the main window's workspace; a second one (another
    // program window) receives the divisions assigned to it.
    uiContainer = &container;
    uiViewport = &viewport;
    // Two passes when needed (0.9.15): the first lays the columns over the whole viewport width; a
    // screen whose content turns out taller than its viewport gets a vertical scrollbar, so it is laid
    // out again with the bar's width reserved - otherwise the content, exactly as wide as the viewport,
    // got a horizontal bar beside the vertical one.
    const bool secondScreen = screenContainers[1] != nullptr && screenViewports[1] != nullptr;
    bool reserve[2]{ false, false };
    for (int pass = 0; pass < 2; ++pass)
    {
        stopRows.clear();
        sectionHeaders.clear();
        sectionDividers.clear();
        compactCells.clear();
        arrangeOverlays.clear();
        const bool taller0 = layoutScreen(0, container, viewport, reserve[0]);
        const bool taller1 = secondScreen && layoutScreen(1, *screenContainers[1], *screenViewports[1], reserve[1]);
        if ((taller0 == reserve[0] && taller1 == reserve[1]) || pass == 1) break;
        reserve[0] = taller0;
        reserve[1] = taller1;
    }
    {
        // 0.9.177 Pipe distribution "By key and stop": the speaker offset of a stop = its order among the stops of
        // its division's grid (row by row; the rows of a stop folder follow their folder). A transmission plays
        // its stop's pipes and has none of its own.
        int next[SamplerEngine::maxManuals + 1]{};
        for (const auto& item : gridItems())
        {
            if (item.stop == nullptr || item.transmission >= 0) continue;
            int& counter = next[juce::jlimit(0, (int)SamplerEngine::maxManuals, item.manual)];
            item.stop->distOffset = counter++;
            for (auto* child : groupChildren(item.stop)) if (child != nullptr) child->distOffset = counter++;
        }
    }
    {
        static juce::String lastWorkspaceNote;  // one line per change (the tests read it; the console relays out often)
        const juce::String note = "Workspace: content " + juce::String(container.getWidth()) + " x " + juce::String(container.getHeight())
            + " in a viewport of " + juce::String(viewport.getWidth()) + " x " + juce::String(viewport.getHeight())
            + ", scrollbars: " + (viewport.getHorizontalScrollBar().isVisible() ? "horizontal " : "") + (viewport.getVerticalScrollBar().isVisible() ? "vertical" : "")
            + (!viewport.getHorizontalScrollBar().isVisible() && !viewport.getVerticalScrollBar().isVisible() ? "none" : "");
        if (note != lastWorkspaceNote) { lastWorkspaceNote = note; CrashHandler::note(note); }
    }
    // Development (0.8.153): ORGAN_DUMP_GRID=1 logs every grid item's button and
    // every free cell in SCREEN coordinates once the layout has settled - a test
    // script drives the mouse by them (the drag between divisions, #77).
    if (std::getenv("ORGAN_DUMP_GRID") != nullptr)
        juce::Timer::callAfterDelay(1500, [this]
        {
            for (auto* row : stopRows)
            {
                if (row == nullptr || row->getStop() == nullptr) continue;
                const auto b = row->getStopButtonBounds().translated(row->getX(), row->getY());
                auto* parent = row->getParentComponent();
                const auto s = parent != nullptr ? parent->localAreaToGlobal(b) : b;
                int firstNote = -1, lastNote = -1;
                for (int note = 0; note < 128; ++note)
                    if (row->getStop()->hasNoteInAnyRank(note)) { if (firstNote < 0) firstNote = note; lastNote = note; }
                CrashHandler::note("Grid item: manual " + juce::String(row->getStop()->primaryManual) + (row->isTransmission() ? " transmission " : " stop ")
                    + row->getStop()->name + " button " + s.toString() + " notes " + juce::String(firstNote) + ".." + juce::String(lastNote)
                    + (row->getStop()->sampleOffset != 0 ? " transposition " + juce::String(row->getStop()->sampleOffset) : juce::String())
                    + (row->getStop()->footageKnown ? " footage " + juce::String(row->getStop()->footageSemitones) : juce::String(" footage unknown"))
                    + " caption \"" + row->getStop()->displayName() + "\""
                    + (row->getStop()->isOneShot ? " one-shot" : "")
                    + (row->isExpanded() ? " EXPANDED " + row->describeLineOne() : juce::String()));
                if (row->isExpanded() && std::getenv("ORGAN_TEST_ROW_WIDTHS") != nullptr)   // 0.9.149: the row in every width
                    CrashHandler::note("ORGAN_TEST_ROW_WIDTHS: \"" + row->getStop()->displayName() + "\"" + (row->isTransmission() ? " (transmission)" : "") + ": " + row->sweepWidthsForTest());
                if (const char* png = std::getenv("ORGAN_TEST_SNAPSHOT"); png != nullptr && row->isExpanded())
                {
                    const juce::Image snapshot = row->createComponentSnapshot(row->getLocalBounds(), false, 1.0f);
                    juce::Image image(juce::Image::RGB, snapshot.getWidth(), snapshot.getHeight(), true);
                    {
                        juce::Graphics g(image);   // the window's dark background under the white texts
                        g.fillAll(juce::Colour(0xff2b2b2b));
                        g.drawImageAt(snapshot, 0, 0);
                    }
                    const juce::File file = juce::File(juce::String(png) + ".row.png");
                    file.deleteFile();
                    juce::FileOutputStream stream(file);
                    if (stream.openedOk()) juce::PNGImageFormat().writeImageToStream(image, stream);
                }
            }
            for (const auto& cell : compactCells)
            {
                if (cell.key.isNotEmpty()) continue;
                auto* cellContainer = containerOf(cell.manual);
                if (cellContainer == nullptr) cellContainer = uiContainer;
                if (cellContainer == nullptr) continue;
                CrashHandler::note("Grid free cell: manual " + juce::String(cell.manual) + " cell " + juce::String(cell.column) + "," + juce::String(cell.row)
                    + " " + cellContainer->localAreaToGlobal(cell.bounds).toString());
            }
            // ORGAN_TEST_DROP="<manual>|<stop name>|<target manual>|<column>|<row>": the stop
            // is dropped on that cell exactly as the mouse would drop it (once per run);
            // ORGAN_TEST_NEW_FOLDER="<manual>|<column>|<row>": a new stop folder there.
            static bool dropDone = false, folderDone = false;
            auto cellCentre = [this](int target, int column, int row, juce::Point<int>& where)
            {
                for (const auto& cell : compactCells)
                    if (cell.manual == target && cell.column == column && cell.row == row)
                    {
                        auto* c = containerOf(cell.manual);
                        if (c == nullptr) c = uiContainer;
                        if (c == nullptr) return false;
                        where = c->localAreaToGlobal(cell.bounds).getCentre();
                        return true;
                    }
                return false;
            };
            if (const char* drop = std::getenv("ORGAN_TEST_DROP"); drop != nullptr && !dropDone && !compactCells.empty())
            {
                const auto parts = juce::StringArray::fromTokens(juce::String(drop), "|", "");
                if (parts.size() == 5)
                {
                    const int manual = parts[0].getIntValue(), target = parts[2].getIntValue();
                    StopRow* dragged = nullptr;
                    for (auto* r : stopRows)
                        if (r != nullptr && !r->isTransmission() && r->getStop() != nullptr && r->getStop()->primaryManual == manual && r->getStop()->name == parts[1]) dragged = r;
                    juce::Point<int> where;
                    const bool found = cellCentre(target, parts[3].getIntValue(), parts[4].getIntValue(), where);
                    CrashHandler::note("ORGAN_TEST_DROP: " + parts[1] + " (row " + (dragged != nullptr ? "found" : "MISSING") + ") from division " + juce::String(manual)
                        + " to division " + juce::String(target) + " cell " + parts[3] + "," + parts[4] + (found ? " at " + where.toString() : juce::String(" - cell MISSING")));
                    if (dragged != nullptr && found)
                    {
                        dropDone = true;
                        enterArrangeMode(manual);
                        dropItem(manual, parts[1], dragged, where, false);
                    }
                }
            }
            // ORGAN_TEST_EXPAND="<manual>|<stop name>" opens that stop's voicing (once);
            // ORGAN_TEST_SNAPSHOT=<png> writes a picture of the grid after every layout.
            static bool expandDone = false;
            if (const char* expand = std::getenv("ORGAN_TEST_EXPAND"); expand != nullptr && !expandDone && !compactCells.empty())
            {
                const auto parts = juce::StringArray::fromTokens(juce::String(expand), "|", "");
                for (auto* r : stopRows)
                    if (parts.size() >= 2 && r != nullptr && !r->isTransmission() && r->getStop() != nullptr
                        && r->getStop()->primaryManual == parts[0].getIntValue() && r->getStop()->name.startsWith(parts[1]))
                    {
                        expandDone = true;
                        // An optional third field: milliseconds to wait first (0.8.183) - the
                        // expansion lands while ORGAN_TEST_RECORD holds its key.
                        const int delayMs = parts.size() >= 3 ? parts[2].getIntValue() : 0;
                        Stop* target = r->getStop();
                        // A fourth field (0.9.150): a row nested under it (a child, a recorded tremulant) opened too.
                        const juce::String nested = parts.size() >= 4 ? parts[3] : juce::String();
                        juce::Timer::callAfterDelay(juce::jmax(1, delayMs), [this, target, nested, name = parts[1]]
                        {
                            target->voicingExpanded = true;
                            if (nested.isNotEmpty())
                                for (auto* other : engine.getStops())
                                    if (other != target && other->primaryManual == target->primaryManual && other->name.startsWith(nested)) { other->voicingExpanded = true; other->volumeKeysExpanded = true; break; }
                            CrashHandler::note("ORGAN_TEST_EXPAND: " + name);
                            if (uiContainer != nullptr && uiViewport != nullptr) rebuildUI(*uiContainer, *uiViewport);
                        });
                        break;
                    }
            }
            // ORGAN_TEST_ALL="<division>|<stop prefix>|<row 0 volume / 1 treble / 2 attack>|<offset>[|trsm]" (0.9.126): the
            // voicing of that stop (with "trsm": of its first transmission sounding in the division) opened, the
            // row unfolded, its "All" slider dragged by the offset and released; the first keys logged.
            static int allSteps = 0;
            if (const char* all = std::getenv("ORGAN_TEST_ALL"); all != nullptr && allSteps < 6 && !compactCells.empty())
            {
                const auto parts = juce::StringArray::fromTokens(juce::String(all), "|", "");
                const bool trsm = parts.size() >= 5 && parts[4] == "trsm";
                for (auto* r : stopRows)
                {
                    if (parts.size() < 4 || r == nullptr || r->getStop() == nullptr || r->isTransmission() != trsm) continue;
                    if (r->soundingManual() != parts[0].getIntValue() || !r->getStop()->name.startsWith(parts[1])) continue;
                    const int row = parts[2].getIntValue();
                    ++allSteps;
                    if (!r->isExpanded())
                    {
                        if (auto* t = r->transmission()) t->voicingExpanded = true; else r->getStop()->voicingExpanded = true;
                        CrashHandler::note("ORGAN_TEST_ALL: the voicing of " + r->getStop()->name + (trsm ? " (transmission)" : "") + " opened");
                        juce::Timer::callAfterDelay(50, [this] { if (uiContainer != nullptr && uiViewport != nullptr) rebuildUI(*uiContainer, *uiViewport); });
                    }
                    else if (!r->keyRowShown(row))
                    {
                        CrashHandler::note("ORGAN_TEST_ALL: row " + juce::String(row) + " unfolded");
                        r->openKeyRow(row);
                    }
                    else
                    {
                        allSteps = 6;
                        CrashHandler::note("ORGAN_TEST_ALL: " + r->getStop()->name + (trsm ? " (transmission)" : "") + " row " + juce::String(row) + " by "
                            + parts[3] + ": " + r->scriptMoveAll(row, parts[3].getDoubleValue()));
                        juce::Timer::callAfterDelay(400, [this] { if (uiContainer != nullptr && uiViewport != nullptr) rebuildUI(*uiContainer, *uiViewport); });   // the picture with the moved row
                    }
                    break;
                }
            }
            // ORGAN_TEST_PIPE_BOXES="<division>|<stop prefix>|<first key>|<last key>" (0.9.169): the voicing of that stop
            // opened, its volume row unfolded, a drag over the pipe boxes of those keys done as the mouse does it.
            static int boxSteps = 0;
            if (const char* boxes = std::getenv("ORGAN_TEST_PIPE_BOXES"); boxes != nullptr && boxSteps < 6 && !compactCells.empty())
            {
                const auto parts = juce::StringArray::fromTokens(juce::String(boxes), "|", "");
                for (auto* r : stopRows)
                {
                    if (parts.size() < 4 || r == nullptr || r->getStop() == nullptr || r->isTransmission()) continue;
                    if (r->soundingManual() != parts[0].getIntValue() || !r->getStop()->name.startsWith(parts[1])) continue;
                    ++boxSteps;
                    if (!r->isExpanded())
                    {
                        r->getStop()->voicingExpanded = true;
                        juce::Timer::callAfterDelay(50, [this] { if (uiContainer != nullptr && uiViewport != nullptr) rebuildUI(*uiContainer, *uiViewport); });
                    }
                    else if (!r->keyRowShown(0)) r->openKeyRow(0);
                    else
                    {
                        boxSteps = 6;
                        juce::String before, after;
                        auto* s = r->getStop();
                        for (int k = parts[2].getIntValue() - 1; k <= parts[3].getIntValue() + 1; ++k) before << (k >= 0 && k < 128 && s->isPipeDisabled(k) ? "-" : "+");
                        r->scriptPaintPipeBoxes(parts[2].getIntValue(), parts[3].getIntValue());
                        for (int k = parts[2].getIntValue() - 1; k <= parts[3].getIntValue() + 1; ++k) after << (k >= 0 && k < 128 && s->isPipeDisabled(k) ? "-" : "+");
                        CrashHandler::note("ORGAN_TEST_PIPE_BOXES: " + s->name + " keys " + parts[2] + " to " + parts[3] + " (one key before and after shown): " + before + " -> " + after);
                    }
                    break;
                }
            }
            // ORGAN_TEST_OFFSET="<manual>|<stop name>|<offset>": "Files vs keys" as the voicing box would set it (once).
            // ORGAN_TEST_TRANSPOSITION="<manual>|<stop prefix>|<semitones>" (tests): the voicing's Transposition path.
            static bool offsetDone = false;
            if (const char* test = std::getenv("ORGAN_TEST_TRANSPOSITION"); test != nullptr && !offsetDone && !compactCells.empty())
            {
                const auto parts = juce::StringArray::fromTokens(juce::String(test), "|", "");
                for (auto* r : stopRows)
                    if (parts.size() == 3 && r != nullptr && !r->isTransmission() && r->getStop() != nullptr
                        && r->getStop()->primaryManual == parts[0].getIntValue() && r->getStop()->name.startsWith(parts[1]))
                    {
                        offsetDone = true;
                        CrashHandler::note("ORGAN_TEST_TRANSPOSITION: " + r->getStop()->name + " -> " + parts[2]);
                        if (transpositionRequest) transpositionRequest(r->getStop(), parts[2].getIntValue());
                        break;
                    }
            }
            // ORGAN_TEST_RECORD="<manual>|<key>|<velocity>|<seconds>|<out.wav>|<stop prefix>" (dev, 0.8.162):
            // once the copies are built, every stop and transmission is switched off but the
            // stops named like the prefix, the engine records its routes' output to the file
            // while the key is played on that division and released (1.5 s of tail) - what
            // the user hears, through the whole GUI path (device, voicing, settings).
            static bool recordDone = false;
            if (const char* rec = std::getenv("ORGAN_TEST_RECORD"); rec != nullptr && !recordDone && !compactCells.empty())
            {
                recordDone = true;
                const auto parts = juce::StringArray::fromTokens(juce::String(rec), "|", "");
                if (parts.size() >= 6)
                {
                    const int manual = parts[0].getIntValue(), key = parts[1].getIntValue(), velocity = juce::jlimit(1, 127, parts[2].getIntValue());
                    const double seconds = parts[3].getDoubleValue();
                    const juce::File file = juce::File(parts[4]);
                    const juce::String prefix = parts[5];
                    const bool noTune = parts.size() > 6 && parts[6] == "notune";   // |notune: the stop's tune-to-440 off, random detune 0
                    SamplerEngine* eng = &engine;
                    auto step = std::make_shared<std::function<void()>>();
                    *step = [eng, manual, key, velocity, seconds, file, prefix, noTune, step]
                    {
                        // ORGAN_TEST_RECORD_DELAY=<seconds> (0.9.134): the recording waits that long after the load - a portable
                        // organ's routes are moved to this computer's default card right after it, and a key played meanwhile is lost.
                        static const double startAfter = juce::Time::getMillisecondCounterHiRes()
                            + (std::getenv("ORGAN_TEST_RECORD_DELAY") != nullptr ? juce::String(std::getenv("ORGAN_TEST_RECORD_DELAY")).getDoubleValue() * 1000.0 : 0.0);
                        if (eng->pendingBackgroundWorkers() > 0 || juce::Time::getMillisecondCounterHiRes() < startAfter) { juce::Timer::callAfterDelay(500, [step] { if (*step) (*step)(); }); return; }
                        int on = 0;
                        for (auto* stop : eng->getStops())
                        {
                            const bool wanted = stop->name.startsWithIgnoreCase(prefix);
                            eng->setStopEnabled(stop, wanted);
                            if (wanted) ++on;
                            if (wanted && noTune) { stop->tuneTo440 = false; stop->randomPitchErrorCents = 0.0f; }
                            // ORGAN_TEST_RECORD_TRANSMISSIONS=1: the transmissions of the wanted stops stay on (a key of the receiving division plays them)
                            static const bool withTransmissions = std::getenv("ORGAN_TEST_RECORD_TRANSMISSIONS") != nullptr;
                            for (int i = 0; i < (int)stop->transmissions.size(); ++i) eng->setTransmissionEnabled(stop, i, wanted && withTransmissions);
                        }
                        CrashHandler::note("ORGAN_TEST_RECORD: copies built, " + juce::String(on) + " stop(s) \"" + prefix + "\" on, recording " + file.getFullPathName()
                            + ": key " + juce::String(key) + " on division " + juce::String(manual) + " at velocity " + juce::String(velocity) + " for " + juce::String(seconds, 1) + " s");
                        juce::Timer::callAfterDelay(1000, [eng, manual, key, velocity, seconds, file, step]
                        {
                            const bool started = eng->startRecording(file);
                            CrashHandler::note(juce::String("ORGAN_TEST_RECORD: recording ") + (started ? "started" : "FAILED to start"));
                            juce::Timer::callAfterDelay(800, [eng, manual, key, velocity, seconds, file, step]
                            {
                                eng->noteOn(key, velocity, manual);
                                // ORGAN_TEST_RECORD_KEYS="<ms>:<key>,<key>;<ms>:<key>" (0.9.187): further keys of the same division pressed
                                // that many ms after the key and released with it - a held chord, a bass key struck into it.
                                auto alsoHeld = std::make_shared<std::vector<int>>();
                                if (const char* more = std::getenv("ORGAN_TEST_RECORD_KEYS"))
                                    for (const auto& group : juce::StringArray::fromTokens(juce::String(more), ";", ""))
                                    {
                                        const int after = group.upToFirstOccurrenceOf(":", false, false).getIntValue();
                                        for (const auto& text : juce::StringArray::fromTokens(group.fromFirstOccurrenceOf(":", false, false), ",", ""))
                                        {
                                            const int other = juce::jlimit(0, 127, text.getIntValue());
                                            alsoHeld->push_back(other);
                                            juce::Timer::callAfterDelay(juce::jmax(1, after), [eng, manual, other, velocity] { eng->noteOn(other, velocity, manual); });
                                        }
                                    }
                                juce::Timer::callAfterDelay((int)(seconds * 1000.0), [eng, manual, key, file, step, alsoHeld]
                                {
                                    eng->noteOff(key, manual);
                                    for (const int other : *alsoHeld) eng->noteOff(other, manual);
                                    juce::Timer::callAfterDelay(1500, [eng, file, step]
                                    {
                                        eng->stopRecording();
                                        CrashHandler::note("ORGAN_TEST_RECORD: done, " + juce::String(file.getSize()) + " bytes in " + file.getFullPathName());
                                        juce::MessageManager::callAsync([step] { *step = nullptr; });
                                    });
                                });
                            });
                        });
                    };
                    (*step)();
                }
            }
            if (const char* png = std::getenv("ORGAN_TEST_SNAPSHOT"); png != nullptr && uiContainer != nullptr)
            {
                const juce::Image image = uiContainer->createComponentSnapshot(uiContainer->getLocalBounds(), false, 1.0f);
                const juce::File file = juce::File(juce::String(png));   // not File file(String(x)): the vexing parse
                file.deleteFile();
                juce::FileOutputStream stream(file);
                if (stream.openedOk()) juce::PNGImageFormat().writeImageToStream(image, stream);
                CrashHandler::note("ORGAN_TEST_SNAPSHOT: " + file.getFullPathName() + " " + juce::String(image.getWidth()) + "x" + juce::String(image.getHeight()));
            }
            if (const char* folder = std::getenv("ORGAN_TEST_NEW_FOLDER"); folder != nullptr && !folderDone && !compactCells.empty())
            {
                folderDone = true;
                const auto parts = juce::StringArray::fromTokens(juce::String(folder), "|", "");
                if (parts.size() == 3 && newStopFolderRequest)
                {
                    CrashHandler::note("ORGAN_TEST_NEW_FOLDER: division " + parts[0] + " cell " + parts[1] + "," + parts[2]);
                    enterArrangeMode(parts[0].getIntValue());
                    newStopFolderRequest(parts[0].getIntValue(), parts[1].getIntValue(), parts[2].getIntValue());
                }
            }
        });
}

bool Voicer::layoutScreen(int screen, juce::Component& container, juce::Viewport& viewport, bool reserveVerticalBar)
{
    const auto oldViewPosition = viewport.getViewPosition();
    // 0.9.15 (the user: "dementní modré posuvníky" on an empty console): the columns are laid out over
    // the width the content can really use - less the vertical scrollbar when the content is taller
    // than the viewport (the bar takes that width and the content, exactly as wide as the viewport,
    // got a horizontal bar too) - and their widths add up to it EXACTLY (each column rounded on its
    // own exceeded the width by a pixel or two on an odd width: a horizontal bar, then the vertical).
    const int viewWidth = viewport.getWidth() - (reserveVerticalBar ? viewport.getScrollBarThickness() : 0);
    class DivisionDivider final : public juce::Component
    {
    public:
        DivisionDivider(int leftManual, int rightManual, int leftWidth, int rightWidth,
            float leftWeight, float rightWeight,
            std::function<void(int, float, int, float)> setter)
            : leftManual(leftManual), rightManual(rightManual), leftWidth(leftWidth),
              rightWidth(rightWidth), leftWeight(leftWeight), rightWeight(rightWeight),
              setter(std::move(setter))
        {
            setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
        }

        void paint(juce::Graphics& g) override
        {
            g.setColour(isMouseOverOrDragging() ? onColour().withAlpha(0.85f)
                                                : juce::Colours::grey.withAlpha(0.65f));
            g.fillRect(getLocalBounds().withSizeKeepingCentre(2, getHeight()));
        }

        void mouseDown(const juce::MouseEvent&) override
        {
            startX = getX();
            dragDelta = 0;
        }

        void mouseDrag(const juce::MouseEvent& event) override
        {
            dragDelta = juce::jlimit(220 - leftWidth, rightWidth - 220,
                event.getDistanceFromDragStartX());
            setTopLeftPosition(startX + dragDelta, getY());
            repaint();
        }

        void mouseUp(const juce::MouseEvent&) override
        {
            if (!setter || dragDelta == 0) return;
            const float combinedWeight = juce::jmax(0.3f, leftWeight + rightWeight);
            const float fraction = juce::jlimit(0.05f, 0.95f,
                (float)(leftWidth + dragDelta) / (float)juce::jmax(1, leftWidth + rightWidth));
            auto callback = setter;
            const int left = leftManual, right = rightManual;
            const float newLeft = combinedWeight * fraction;
            const float newRight = combinedWeight - newLeft;
            juce::MessageManager::callAsync([callback, left, right, newLeft, newRight]
            {
                callback(left, newLeft, right, newRight);
            });
        }

    private:
        int leftManual, rightManual, leftWidth, rightWidth;
        int startX = 0, dragDelta = 0;
        float leftWeight, rightWeight;
        std::function<void(int, float, int, float)> setter;
    };

    class SectionHeader final : public juce::Component, public juce::TooltipClient, private juce::Timer
    {
    public:
        // 0.9.148: the header is a mouse listener of its name and its Tremulant button - a notch it hears as their
        // listener is theirs (they pass it up themselves); passing it up from here too scrolled twice.
        void mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override
        {
            if (event.eventComponent == this) juce::Component::mouseWheelMove(event, wheel);
        }
        // 0.9.14: the header's own tooltip is the keyboard indicator's (painted, no component of its own);
        // elsewhere on the header background there is none.
        juce::String getTooltip() override
        {
            return juce::Rectangle<int>(5, 7, 34, 24).contains(getMouseXYRelative())
                ? "The division's MIDI keyboard: red while a key is pressed. Right-click: MIDI Learn of the keyboard. "
                  "Right-click the header's background: the swell, tremulant and wind settings of the division."
                : juce::String();
        }
        class SwellBar final : public juce::Component, public juce::SettableTooltipClient
        {
        public:
            SwellBar(int manual, std::function<float(int)> getter,
                std::function<void(int, float)> setter, std::function<void(int)> learn,
                std::function<bool(int)> learning)
                : manual(manual), getter(std::move(getter)), setter(std::move(setter)),
                  learn(std::move(learn)), learning(std::move(learning)) { getProperties().set("wheelGated", true); }
            void paint(juce::Graphics& g) override
            {
                // Console display look: black rounded panel with a dark grey frame, lime content.
                const auto panel = getLocalBounds().toFloat().reduced(1.0f);
                g.setColour(juce::Colours::black);
                g.fillRoundedRectangle(panel, 3.0f);
                const bool wheelListens = getProperties().contains("wheelArmed");   // 0.9.136: the orange frame = the wheel sets this bar now
                g.setColour(wheelListens ? onColour() : juce::Colours::darkgrey);
                g.drawRoundedRectangle(panel, 3.0f, wheelListens ? 1.5f : 1.0f);
                if (learning && learning(manual))
                {
                    g.setColour(juce::Colours::lime);
                    g.setFont(juce::FontOptions(16.0f, juce::Font::bold));
                    g.drawText("LEARN", getLocalBounds(), juce::Justification::centred);
                    return;
                }
                const int segments = 18;
                const int lit = juce::roundToInt(juce::jlimit(0.0f, 1.0f,
                    getter ? getter(manual) : 1.0f) * segments);
                const float gap = 3.0f;
                const float width = juce::jmax(2.0f,
                    (getWidth() - gap * (segments + 1)) / segments);
                for (int i = 0; i < segments; ++i)
                {
                    g.setColour(i < lit ? juce::Colours::lime
                                        : juce::Colours::darkgreen.darker(0.7f));
                    g.fillRect(gap + i * (width + gap), 5.0f, width, getHeight() - 10.0f);
                }
            }
            void mouseDown(const juce::MouseEvent& event) override
            {
                if (event.mods.isRightButtonDown())
                {
                    if (learn) learn(manual);
                    return;
                }
                if (event.mods.isLeftButtonDown()) setFromMouse(event.position.x);
            }
            void mouseDrag(const juce::MouseEvent& event) override
            {
                if (event.mods.isLeftButtonDown()) setFromMouse(event.position.x);
            }
            void mouseWheelMove(const juce::MouseEvent& event,
                const juce::MouseWheelDetails& wheel) override
            {
                // 0.9.136: in the scrolling workspace the wheel scrolls unless this bar is the control that listens.
                if (!UIScale::WheelGate::listens(*this)) { juce::Component::mouseWheelMove(event, wheel); return; }
                const float current = getter ? getter(manual) : 1.0f;
                if (setter) setter(manual, juce::jlimit(0.0f, 1.0f,
                    current + wheel.deltaY * 0.12f));
                repaint();
            }
            void mouseDoubleClick(const juce::MouseEvent& event) override
            {
                if (event.mods.isLeftButtonDown() && setter) setter(manual, 1.0f);
                repaint();
            }
        private:
            void setFromMouse(float x)
            {
                if (setter) setter(manual, juce::jlimit(0.0f, 1.0f, x / juce::jmax(1.0f, (float)getWidth())));
                repaint();
            }
            int manual;
            std::function<float(int)> getter;
            std::function<void(int, float)> setter;
            std::function<void(int)> learn;
            std::function<bool(int)> learning;
        };

        SectionHeader(int index, std::function<void(int)> folder, std::function<void(int)> unloadFolder,
            std::function<void(int)> settings, std::function<void(int)> keyboardLearn,
            std::function<float(int)> swellGetter, std::function<void(int, float)> swellSetter,
            std::function<void(int)> swellLearn, std::function<bool(int)> swellLearning,
            std::function<std::vector<DivisionCouplerInfo>(int)> couplerGetter,
            std::function<void(const juce::String&, bool)> couplerSetter,
            std::function<void(const juce::String&)> midiLearn,
            std::function<bool(int)> tremulantGetter,
            std::function<void(int, bool)> tremulantSetter,
            std::function<double(int)> activityGetter)
            : manual(index), keyboardLearn(std::move(keyboardLearn)),
              couplerGetter(std::move(couplerGetter)), couplerSetter(std::move(couplerSetter)),
              midiLearn(std::move(midiLearn)), tremulantGetter(std::move(tremulantGetter)),
              tremulantSetter(std::move(tremulantSetter)), activityGetter(std::move(activityGetter)),
              swell(index, std::move(swellGetter), std::move(swellSetter),
                std::move(swellLearn), std::move(swellLearning))
        {
            static const juce::String names[8]{ "P.", "I.", "II.", "III.", "IV.", "V.", "VI.", "VII." };
            title.setText(names[index], juce::dontSendNotification);
            title.setFont(juce::FontOptions(24.0f, juce::Font::bold));
            // 0.9.80: a double-click on the name edits the division's ALIAS ("I. Hauptwerk" - the numeral stays);
            // the right button on the name opens the header's menu like the background does.
            title.setEditable(false, true, false);
            title.setTooltip("The division. Double-click: its own name (alias) beside the numeral. Right-click: the division's menu.");
            title.onEditorShow = [this] { if (auto* editor = title.getCurrentTextEditor())
            {
                // 0.9.81: an empty alias gave an invisible editor (dark on dark) - the name seemed to vanish.
                editor->setColour(juce::TextEditor::outlineColourId, onColour());
                editor->setColour(juce::TextEditor::focusedOutlineColourId, onColour());
                editor->setColour(juce::TextEditor::backgroundColourId, juce::Colours::black.withAlpha(0.6f));
                editor->setTextToShowWhenEmpty("alias of " + title.getText(), juce::Colours::grey);
                editor->setText(aliasGetter ? aliasGetter(manual) : juce::String(), false); editor->selectAll();
                CrashHandler::note("Alias editor of division " + juce::String(manual) + " shown at " + editor->getBounds().toString() + (editor->isShowing() ? "" : " (NOT showing)"));
            } };
            title.onEditorHide = [this] { CrashHandler::note("Alias editor of division " + juce::String(manual) + " hidden; alias \"" + (aliasGetter ? aliasGetter(manual) : juce::String()) + "\""); };
            // The Label takes the editor's text (the alias alone) as its own when the editor hides - refreshTitle puts the
            // numeral back at once (the setter rebuilds only when the alias changed: an unchanged "" left the name BLANK).
            title.onTextChange = [this] { const auto text = title.getText().trim(); if (aliasSetter) aliasSetter(manual, text); refreshTitle(); };
            title.addMouseListener(this, false);
            addAndMakeVisible(title);
            // "Load Stops" opens the Stop building table of the division, where the
            // folder trees are loaded and unloaded and the stops are arranged.
            juce::ignoreUnused(folder, unloadFolder);
            // The stops and folders of every division live in the Stop List (top bar).
            addChildComponent(load);
            setup.setButtonText("Settings");
            setup.onClick = [settings, index] { if (settings) settings(index); };
            setup.setTooltip("The Divisions dialog at this division: MIDI keyboard and compass, swell, tremulant, wind, the audio routes.");
            addAndMakeVisible(setup);
            addAndMakeVisible(swell);
            swell.setComponentID("swell");   // found by Voicer::headerSwell (the video script drives it)
            swell.setTooltip("The swell shutters: drag, or the mouse wheel; double-click opens them fully. Right-click: MIDI learn of the swell pedal, Swell settings...");
            title.setTooltip("Division " + names[index] + ". Right-click the header's background: the swell, tremulant and wind settings.");
            tremulant.setTooltip("The division's tremulant on or off (part of combinations and crescendo steps). Right-click: MIDI learn, Tremulant settings...");
            tremulant.setButtonText("Tremulant");
            tremulant.getProperties().set("tremulantManual", index);
            tremulant.setColour(juce::TextButton::buttonOnColourId, onColour());
            // Switched on mouse-down (like the stops) so that one drag can sweep
            // across stops, couplers and tremulants; see SwipeSwitch.
            tremulant.addMouseListener(this, false);
            SwipeSwitch::add(&tremulant, [this](bool enabled) { applyTremulant(enabled); });
            addAndMakeVisible(tremulant);
            missing.setColour(juce::TextButton::buttonColourId, juce::Colours::darkgrey);
            missing.setColour(juce::TextButton::textColourOffId, onColour());
            missing.onClick = [this] { if (missingAction) missingAction(); else if (load.onClick) load.onClick(); };
            addChildComponent(missing);
            {
                // F1 over a part of the header opens its chapter of the manual (0.8.232).
                getProperties().set("manualChapter", "Division headers");
                title.getProperties().set("manualChapter", "Keyboard, MIDI and compass");
                setup.getProperties().set("manualChapter", "Divisions and audio");
                swell.getProperties().set("manualChapter", "The swell");
                tremulant.getProperties().set("manualChapter", "The tremulant");
                missing.getProperties().set("manualChapter", "Sample folders not found");
            }
            rebuildCouplers();
            startTimerHz(25);
        }
        ~SectionHeader() override
        {
            SwipeSwitch::remove(&tremulant);
            for (auto* button : couplerButtons) SwipeSwitch::remove(button);
            removeExitWatch();
        }
        void setStopsAction(std::function<void()> action) { load.onClick = std::move(action); }
        // A sample folder tree of this division is not on this computer: an
        // orange line under the header; a click opens the Stop List, where the
        // folder is loaded again (a tree of the same name takes the missing
        // one's place) or unloaded. The line goes when no tree is missing.
        void setMissingNotice(const juce::String& text, const juce::String& detail)
        {
            missing.setButtonText(text);
            missing.setTooltip(detail);
            missing.setVisible(text.isNotEmpty());
        }
        int getPreferredHeight(int width) const
        {
            return basePreferredHeight(width) + (missing.isVisible() ? 34 : 0);
        }
        // 0.9.79 (#233): the couplers lie in a CELL GRID like the stops - every cell the same size (the widest
        // label x the size setting), a coupler keeps its cell (col, row) across rebuilds, free cells stay free,
        // a new row appears when the last one holds a coupler (one more while arranging). Dragging moves a
        // coupler into a free cell or swaps it with the one there. No flow layout, no "+ gap".
        int couplerCellWidth() const
        {
            int w = 86;
            for (auto* button : couplerButtons) w = juce::jmax(w, juce::jlimit(86, 150, 28 + button->getButtonText().length() * 8));
            return juce::roundToInt((float)w * couplerScale);
        }
        int couplerCellHeight() const { return juce::roundToInt(36.0f * couplerScale); }
        int couplerColumns(int width) const { return juce::jmax(1, (juce::jmax(90, width - 10) + 5) / (couplerCellWidth() + 5)); }
        // The cell of every coupler: the stored one when it fits the columns and is free, else the first free cell.
        std::vector<std::pair<int, int>> couplerCellsFor(int width) const
        {
            const int columns = couplerColumns(width);
            std::vector<std::pair<int, int>> cells((size_t)couplerButtons.size(), { -1, -1 });
            std::set<std::pair<int, int>> taken;
            for (int i = 0; i < couplerButtons.size(); ++i)
            {
                if (!cellGetter) break;
                const auto cell = cellGetter(couplerButtons[i]->getProperties().getWithDefault("couplerId", {}).toString());
                if (cell.first < 0 || cell.second < 0 || cell.first >= columns || taken.count(cell) != 0) continue;
                cells[(size_t)i] = cell;
                taken.insert(cell);
            }
            int next = 0;
            for (int i = 0; i < couplerButtons.size(); ++i)
            {
                if (cells[(size_t)i].first >= 0) continue;
                while (taken.count({ next % columns, next / columns }) != 0) ++next;
                cells[(size_t)i] = { next % columns, next / columns };
                taken.insert(cells[(size_t)i]);
            }
            return cells;
        }
        int couplerRows(int width) const
        {
            int rows = 0;
            for (const auto& cell : couplerCellsFor(width)) rows = juce::jmax(rows, cell.second + 1);
            return rows + (couplerArrange ? 1 : 0);
        }
        // 0.9.190: the divisional combination buttons stand in a row of their own under the couplers.
        int couplerAreaBottom(int width) const
        {
            if (couplerButtons.isEmpty() && !couplerArrange) return 40;
            return 40 + juce::jmax(1, couplerRows(width)) * (couplerCellHeight() + 5);
        }
        int divisionalButtonHeight() const { return divisionalSmall ? 20 : couplerCellHeight(); }
        int divisionalRowHeight() const { return divisionalButtons.isEmpty() ? 0 : divisionalButtonHeight() + 5; }
        int basePreferredHeight(int width) const
        {
            return juce::jmax(42, couplerAreaBottom(width) + divisionalRowHeight());
        }
        void paint(juce::Graphics& g) override
        {
            const double until = activityGetter ? activityGetter(manual) : 0.0;
            const bool active = juce::Time::getMillisecondCounterHiRes() < until;
            // (0.9.81 painted a darker band under the header line for the coupler grid - the user: "to nechceme"; gone.)
            const auto indicator = juce::Rectangle<float>(5.0f, 7.0f, 34.0f, 24.0f);
            g.setColour(juce::Colours::black);
            g.fillRoundedRectangle(indicator, 2.0f);
            const float keyWidth = indicator.getWidth() / 3.0f;
            for (int key = 0; key < 3; ++key)
            {
                g.setColour(active ? juce::Colours::red : juce::Colours::white);
                g.fillRect(indicator.getX() + key * keyWidth + 0.7f,
                    indicator.getY() + 1.5f, keyWidth - 1.4f, indicator.getHeight() - 3.0f);
            }
            // Three white keys with the two intervening semitones.
            g.setColour(juce::Colours::black);
            for (const int gap : { 1, 2 })
                g.fillRect(indicator.getX() + gap * keyWidth - keyWidth * 0.23f,
                    indicator.getY() + 1.5f, keyWidth * 0.46f, indicator.getHeight() * 0.58f);
            g.setColour(juce::Colours::grey);
            g.drawRoundedRectangle(indicator, 2.0f, 1.0f);
        }
        void mouseDown(const juce::MouseEvent& event) override
        {
            // 0.9.81: the keyboard icon ALONE learns the keyboard - event.position is relative to the component
            // clicked, so a click in the corner of the Tremulant button or of the name fell "into" the icon's rectangle
            // and opened the keyboard learn (the user, 16 Nov 2026). Only the header's own background counts.
            if (event.mods.isPopupMenu() && event.eventComponent == this
                && juce::Rectangle<float>(5.0f, 7.0f, 34.0f, 24.0f).contains(event.position)
                && keyboardLearn)
                keyboardLearn(manual);
            else if (event.mods.isPopupMenu() && event.eventComponent == this && event.position.y >= 38.0f && couplerMenu)
                couplerMenu(manual, event.getScreenPosition());   // 0.9.81: the coupler grid below the header line has its own menu
            else if (event.mods.isPopupMenu() && (event.eventComponent == this || event.eventComponent == &title) && headerMenu)
                headerMenu(manual);   // the header's own background or the name (0.9.80, #235): the division's menu
            else if (event.mods.isPopupMenu() && event.eventComponent != this && divisionalIndexOf(event.eventComponent) >= 0)
            {
                if (divisionalMenu) divisionalMenu(manual, divisionalIndexOf(event.eventComponent));   // 0.9.190
            }
            else if (event.mods.isPopupMenu() && midiLearn && event.eventComponent != this)
            {
                if (event.eventComponent == &tremulant)
                {
                    midiLearn("tremulant:" + juce::String(manual));
                    return;
                }
                const auto id = event.eventComponent->getProperties()
                    .getWithDefault("couplerId", {}).toString();
                if (id.isNotEmpty()) midiLearn("coupler:" + id);
            }
            else if (event.mods.isLeftButtonDown() && event.eventComponent == this && couplerArrange)
            {
                endArranging();   // click on the background ends arranging
            }
            else if (event.mods.isLeftButtonDown() && event.eventComponent != this)
            {
                if (event.eventComponent == &tremulant)
                {
                    SwipeSwitch::begin(!tremulant.getToggleState());
                    applyTremulant(SwipeSwitch::enable);
                }
                else if (auto* button = dynamic_cast<LeftOnlyTextButton*>(event.eventComponent))
                {
                    if (couplerButtons.contains(button))
                    {
                        pressScreenPosition = event.getScreenPosition();
                        if (couplerArrange)
                        {
                            draggedCoupler = button;
                            dragStartTopLeft = button->getPosition();
                            button->toFront(false);
                            return;
                        }
                        SwipeSwitch::begin(!button->getToggleState());
                        applyCoupler(button, SwipeSwitch::enable);
                        pressedCoupler = button;   // a 3 s hold starts arranging
                        pressedAtMs = juce::Time::getMillisecondCounterHiRes();
                    }
                }
            }
        }
        void mouseDrag(const juce::MouseEvent& event) override
        {
            if (draggedCoupler != nullptr)
            {
                draggedCoupler->setTopLeftPosition(dragStartTopLeft + (event.getScreenPosition() - pressScreenPosition));
                return;
            }
            if (pressedCoupler != nullptr && event.getScreenPosition().getDistanceFrom(pressScreenPosition) > 8)
                pressedCoupler = nullptr;   // moved: a swipe, not a long press
            if (event.mods.isLeftButtonDown()) SwipeSwitch::applyAt(event.getScreenPosition());
        }
        void mouseUp(const juce::MouseEvent& event) override
        {
            pressedCoupler = nullptr;
            if (draggedCoupler != nullptr)
            {
                auto* dragged = draggedCoupler;
                draggedCoupler = nullptr;
                dropCoupler(dragged, event.getScreenPosition());
                return;
            }
            SwipeSwitch::end();
        }
        void paintOverChildren(juce::Graphics& g) override
        {
            if (!couplerArrange) return;
            for (auto* button : couplerButtons)
                ArrangeFrame::takeable(g, button->getBounds().toFloat().expanded(2.0f), ArrangeFrame::phase());
            // 0.9.79 (#233): every free cell of the grid (one spare row included) dashed, as the stop grid shows them.
            const int cellW = couplerCellWidth(), cellH = couplerCellHeight();
            const int columns = couplerColumns(getWidth()), rows = couplerRows(getWidth());
            const auto cells = couplerCellsFor(getWidth());
            for (int row = 0; row < rows; ++row)
                for (int column = 0; column < columns; ++column)
                {
                    if (std::find(cells.begin(), cells.end(), std::make_pair(column, row)) != cells.end()) continue;
                    const juce::Rectangle<int> cell(5 + column * (cellW + 5), 40 + row * (cellH + 5), cellW, cellH);
                    ArrangeFrame::freeCell(g, cell.toFloat().reduced(3.0f));
                }
        }
        void resized() override
        {
            auto r = getLocalBounds().reduced(5);
            auto top = r.removeFromTop(30);
            top.removeFromLeft(40);
            {   // 0.9.80: the alias beside the numeral takes the room its text needs (up to 220 px)
                int titleWidth = 50;
                if (aliasGetter && aliasGetter(manual).isNotEmpty())
                    titleWidth = juce::jlimit(50, 270, 10 + juce::roundToInt(juce::GlyphArrangement::getStringWidth(title.getFont(), title.getText())));
                title.setBounds(top.removeFromLeft(titleWidth));
            }
            // One line: keyboard indicator, division name, swell display, Tremulant,
            // Settings. A narrow column shrinks the three controls proportionally.
            const int natural = 104 + 94 + 80;
            const float scale = juce::jlimit(0.35f, 1.0f, (float)top.getWidth() / (float)natural);
            swell.setBounds(top.removeFromLeft(juce::roundToInt(104 * scale)).reduced(2, 0));
            tremulant.setBounds(top.removeFromLeft(juce::roundToInt(94 * scale)).reduced(2));
            setup.setBounds(top.removeFromLeft(juce::roundToInt(80 * scale)).reduced(2));
            // 0.9.79 (#233): the cell grid of the couplers.
            const int cellW = couplerCellWidth(), cellH = couplerCellHeight();
            const auto cells = couplerCellsFor(getWidth());
            for (int i = 0; i < couplerButtons.size(); ++i)
                couplerButtons[i]->setBounds(5 + cells[(size_t)i].first * (cellW + 5), 40 + cells[(size_t)i].second * (cellH + 5), cellW, cellH);
            if (!divisionalButtons.isEmpty())   // 0.9.190: one row, the buttons narrowed when the column is narrow
            {
                const int count = divisionalButtons.size(), gap = 4;
                const int wanted = divisionalSmall ? 26 : juce::roundToInt(44.0f * couplerScale);
                const int w = juce::jmax(12, juce::jmin(wanted, (getWidth() - 10 - (count - 1) * gap) / count));
                const int y = couplerAreaBottom(getWidth());
                for (int i = 0; i < count; ++i)
                    divisionalButtons[i]->setBounds(5 + i * (w + gap), y, w, divisionalButtonHeight());
            }
            if (missing.isVisible()) missing.setBounds(5, getHeight() - 34, juce::jmax(60, getWidth() - 10), 30);
        }
    private:
        void applyTremulant(bool enabled)
        {
            if (tremulant.getToggleState() == enabled) return;
            tremulant.setToggleState(enabled, juce::dontSendNotification);
            tremulant.setColour(juce::TextButton::buttonColourId,
                enabled ? onColour() : juce::Colours::darkgrey);
            if (tremulantSetter) tremulantSetter(manual, enabled);
        }
        void applyCoupler(LeftOnlyTextButton* button, bool enabled)
        {
            if (button == nullptr || button->getToggleState() == enabled) return;
            const auto id = button->getProperties().getWithDefault("couplerId", {}).toString();
            button->setToggleState(enabled, juce::dontSendNotification);
            button->setColour(juce::TextButton::buttonColourId,
                enabled ? onColour() : juce::Colours::darkgrey);
            if (couplerSetter && id.isNotEmpty()) couplerSetter(id, enabled);
        }
        void rebuildCouplers()
        {
            for (auto* button : couplerButtons) SwipeSwitch::remove(button);
            couplerButtons.clear();
            if (!couplerGetter) return;
            for (const auto& info : couplerGetter(manual))
            {
                auto* button = couplerButtons.add(new LeftOnlyTextButton(info.label));
                button->setTooltip(info.id.endsWith("-kt")   // 0.9.184
                    ? juce::String("Kammerton: this keyboard also plays its own division two semitones lower (chamber pitch). Switch its Unison Off on as well to play at chamber pitch alone. "
                                   "On or off like a stop (part of combinations and crescendo steps). Right-click: MIDI learn. Hold for three seconds to arrange the couplers.")
                    : "Coupler " + info.label + ": on or off, like a stop (part of combinations and crescendo steps). Right-click: MIDI learn. Hold for three seconds to arrange the couplers.");
                button->getProperties().set("manualChapter", "Couplers");   // F1 (0.8.233): the coupler, not the header
                button->getProperties().set("couplerId", info.id);
                button->setToggleState(info.enabled, juce::dontSendNotification);
                button->setColour(juce::TextButton::buttonColourId,
                    info.enabled ? onColour() : juce::Colours::darkgrey);
                button->setColour(juce::TextButton::buttonOnColourId, onColour());
                // Switched on mouse-down through the swipe registry (see mouseDown).
                button->addMouseListener(this, false);
                SwipeSwitch::add(button, [this, button](bool enabled) { applyCoupler(button, enabled); });
                addAndMakeVisible(button);
            }
        }
        void timerCallback() override
        {
            if (pressedCoupler != nullptr && pressedAtMs > 0.0
                && juce::Time::getMillisecondCounterHiRes() - pressedAtMs >= 3000.0)
            {
                // Long press: the switch was not meant, take it back and arrange.
                auto* button = pressedCoupler;
                pressedCoupler = nullptr;
                applyCoupler(button, !button->getToggleState());
                SwipeSwitch::end();
                couplerArrange = true;
                if (arrangeStateChanged) arrangeStateChanged(manual, true);
                resized();   // makes room for the spare slot
            }
            if (couplerArrange)
            {
                dashPhase += 1.2f;
                if (dashPhase > 1000.0f) dashPhase -= 990.0f;
                repaint();
                // 0.9.61 (the user): a click ANYWHERE else in the window ends the arranging, not only on
                // the header's background - a recursive mouse listener on the top-level window, installed
                // here (at construction the header has no window yet) and removed when the mode ends.
                if (exitWatch == nullptr && isShowing())
                    if (auto* top = getTopLevelComponent())
                        if (top != this)
                        {
                            exitWatch = std::make_unique<ExitWatch>(*this);
                            watchTarget = top;
                            top->addMouseListener(exitWatch.get(), true);
                        }
            }
            else removeExitWatch();
            repaint(0, 5, 40, 28);
            swell.repaint();
            const bool tremEnabled = tremulantGetter && tremulantGetter(manual);
            tremulant.setToggleState(tremEnabled, juce::dontSendNotification);
            tremulant.setColour(juce::TextButton::buttonColourId,
                tremEnabled ? onColour() : juce::Colours::darkgrey);
            if (couplerGetter)
                for (const auto& info : couplerGetter(manual))
                    for (auto* button : couplerButtons)
                        if (button->getProperties().getWithDefault("couplerId", {}).toString() == info.id)
                        {
                            button->setToggleState(info.enabled, juce::dontSendNotification);
                            button->setColour(juce::TextButton::buttonColourId,
                                info.enabled ? onColour() : juce::Colours::darkgrey);
                        }
            refreshDivisionalLamps();
        }
        // 0.9.190: the lamps of the divisional combination buttons - the general pistons' colours (empty plain,
        // holding something darker, its registration on now orange).
        void refreshDivisionalLamps()
        {
            const auto base = getLookAndFeel().findColour(juce::TextButton::buttonColourId);
            for (int i = 0; i < divisionalButtons.size(); ++i)
            {
                const int state = divisionalState ? divisionalState(manual, i) : 0;
                divisionalButtons[i]->setColour(juce::TextButton::buttonColourId, state == 2 ? onColour() : state == 1 ? filledColour(base) : base);
            }
        }
        int divisionalIndexOf(const juce::Component* component) const
        {
            for (int i = 0; i < divisionalButtons.size(); ++i) if (divisionalButtons[i] == component) return i;
            return -1;
        }
        juce::OwnedArray<LeftOnlyTextButton> divisionalButtons;
        bool divisionalSmall = false;
        std::function<void(int, int)> divisionalPress;
        std::function<int(int, int)> divisionalState;
        std::function<void(int, int)> divisionalMenu;
        int manual;
        std::function<void(int)> keyboardLearn;
        std::function<std::vector<DivisionCouplerInfo>(int)> couplerGetter;
        std::function<void(const juce::String&, bool)> couplerSetter;
        std::function<void(const juce::String&)> midiLearn;
        std::function<bool(int)> tremulantGetter;
        std::function<void(int, bool)> tremulantSetter;
        std::function<double(int)> activityGetter;
        juce::Label title;
        juce::TextButton load, setup, missing;
        LeftOnlyTextButton tremulant;
        juce::OwnedArray<LeftOnlyTextButton> couplerButtons;
        SwellBar swell;
        // Coupler arrangement: a 3 s press on a coupler starts it, couplers are
        // then dragged to new places; a click on the header background ends it.
        bool couplerArrange = false;
        LeftOnlyTextButton* pressedCoupler = nullptr;
        double pressedAtMs = -1.0;
        LeftOnlyTextButton* draggedCoupler = nullptr;
        juce::Point<int> pressScreenPosition, dragStartTopLeft;
        float dashPhase = 0.0f;
        juce::Rectangle<int> spareSlot;   // free place after the last coupler while arranging
        // 0.9.61: the watch for a click outside this header while arranging.
        struct ExitWatch final : public juce::MouseListener
        {
            explicit ExitWatch(SectionHeader& h) : header(&h) {}
            void mouseDown(const juce::MouseEvent& event) override
            {
                if (header == nullptr || !header->couplerArrange) return;
                auto* c = event.eventComponent;
                if (c == header.getComponent() || header->isParentOf(c)) return;   // inside the header: the drag itself
                header->endArranging();
            }
            juce::Component::SafePointer<SectionHeader> header;
        };
        std::unique_ptr<ExitWatch> exitWatch;
        juce::Component::SafePointer<juce::Component> watchTarget;
        void removeExitWatch()
        {
            if (exitWatch == nullptr) return;
            if (watchTarget != nullptr) watchTarget->removeMouseListener(exitWatch.get());
            exitWatch.reset();
            watchTarget = nullptr;
        }
        void endArranging()
        {
            if (!couplerArrange) return;
            couplerArrange = false;
            draggedCoupler = nullptr;
            if (arrangeStateChanged) arrangeStateChanged(manual, false);
            resized();
            repaint();
        }

        void dropCoupler(LeftOnlyTextButton* dragged, juce::Point<int> screenPosition)
        {
            // 0.9.79 (#233): the cell under the dragged coupler's centre - free: it moves there; held by another
            // coupler: the two swap; outside the grid: it snaps back. The owner stores the cells and rebuilds.
            const auto centre = getLocalPoint(nullptr, screenPosition)
                + (dragged->getLocalBounds().getCentre() - dragged->getLocalPoint(nullptr, screenPosition));
            const int cellW = couplerCellWidth(), cellH = couplerCellHeight();
            const int columns = couplerColumns(getWidth()), rows = couplerRows(getWidth());
            const int column = (centre.x - 5) / (cellW + 5), row = (centre.y - 40) / (cellH + 5);
            if (centre.x < 5 || centre.y < 40 || column < 0 || column >= columns || row < 0 || row >= rows || !cellSetter) { resized(); return; }
            const auto cells = couplerCellsFor(getWidth());
            const int draggedIndex = couplerButtons.indexOf(dragged);
            if (draggedIndex < 0) { resized(); return; }
            auto idOf = [this](int i) { return couplerButtons[i]->getProperties().getWithDefault("couplerId", {}).toString(); };
            std::vector<std::pair<juce::String, std::pair<int, int>>> moves;
            for (int i = 0; i < couplerButtons.size(); ++i)
                if (i != draggedIndex && cells[(size_t)i] == std::make_pair(column, row)) moves.push_back({ idOf(i), cells[(size_t)draggedIndex] });   // the swap
            moves.push_back({ idOf(draggedIndex), { column, row } });
            auto setter = cellSetter;
            const int m = manual;
            // The owner rebuilds the headers; do it after this mouse event.
            juce::MessageManager::callAsync([setter, m, moves] { for (const auto& move : moves) setter(m, move.first, move.second.first, move.second.second); });
        }
    public:
        std::function<void(int, const std::vector<juce::String>&)> couplerReorder;
        // 0.9.79 (#233): the stored cell of a coupler id ((-1,-1) = none) and the store of a moved one (manual, id, col, row).
        std::function<std::pair<int, int>(const juce::String&)> cellGetter;
        std::function<void(int, const juce::String&, int, int)> cellSetter;
        float couplerScale = 1.0f;   // the "Coupler buttons" size setting (0.8 / 1 / 1.3)
        std::function<void(int, bool)> arrangeStateChanged;
        std::function<void()> missingAction;   // the notice under the header was clicked   // (manual, arranging) - remembered by the owner
        std::function<void(int)> headerMenu;   // right-click on the header's background
        std::function<void(int, juce::Point<int>)> couplerMenu;   // 0.9.81: right-click on the coupler grid (manual, screen position)
        // 0.9.81: the arrange mode of the couplers started from the grid's menu (the 3 s press does the same).
        void beginArranging()
        {
            if (couplerArrange) return;
            couplerArrange = true;
            if (arrangeStateChanged) arrangeStateChanged(manual, true);
            resized();
        }
        bool isArranging() const noexcept { return couplerArrange; }
        void stopArranging() { endArranging(); }
        // 0.9.190: the divisional combination buttons of this division - nothing but the buttons, numbered from 1.
        void setDivisional(int count, bool smallButtons, std::function<void(int, int)> press, std::function<int(int, int)> state, std::function<void(int, int)> menu)
        {
            divisionalButtons.clear();
            divisionalSmall = smallButtons;
            divisionalPress = std::move(press);
            divisionalState = std::move(state);
            divisionalMenu = std::move(menu);
            static const juce::String names[8]{ "P.", "I.", "II.", "III.", "IV.", "V.", "VI.", "VII." };
            for (int i = 0; i < count; ++i)
            {
                auto* button = divisionalButtons.add(new LeftOnlyTextButton(juce::String(i + 1)));
                button->setTooltip("Divisional combination " + juce::String(i + 1) + " of " + names[juce::jlimit(0, 7, manual)]
                    + ": it switches what is on in this division alone and leaves the other divisions as they are. "
                      "With Set lit a press stores this division's registration here. It follows the bank. Right-click: MIDI learn, clear, how many buttons.");
                button->getProperties().set("manualChapter", "Divisional combinations");
                button->getProperties().set("testName", "dpiston " + juce::String(manual) + " " + juce::String(i + 1));
                button->addMouseListener(this, false);   // the right click: see mouseDown
                button->onClick = [this, i] { if (divisionalPress) divisionalPress(manual, i); };
                addAndMakeVisible(button);
            }
            refreshDivisionalLamps();
        }
        // 0.9.80: the division's alias (shown beside the numeral; edited by a double-click on the name).
        std::function<juce::String(int)> aliasGetter;
        std::function<void(int, const juce::String&)> aliasSetter;
        void refreshTitle()
        {
            static const juce::String names[8]{ "P.", "I.", "II.", "III.", "IV.", "V.", "VI.", "VII." };
            const auto alias = aliasGetter ? aliasGetter(manual) : juce::String();
            title.setText(names[juce::jlimit(0, 7, manual)] + (alias.isNotEmpty() ? " " + alias : juce::String()), juce::dontSendNotification);
            resized();
        }
        void setCouplerArranging(bool on) { couplerArrange = on; }
    };

    // The lists are cleared by rebuildUI (both screens share them); this screen's
    // container starts empty.
    container.removeAllChildren();
    screenContainers[(size_t)screen] = &container;
    screenViewports[(size_t)screen] = &viewport;
    if (arrangeExitListener == nullptr)
    {
        // A click on empty workspace ends arrange mode; a right-click offers it (0.8.236,
        // the user: the two-second press is not the only way in).
        struct ExitListener final : public juce::MouseListener
        {
            explicit ExitListener(Voicer& v) : voicer(v) {}
            void mouseDown(const juce::MouseEvent& event) override
            {
                if (event.mods.isPopupMenu())
                {
                    // The division whose grid the click is in (the arrange mode is entered for it), else the first.
                    int manual = 0;
                    if (auto* container = event.eventComponent)
                    {
                        const auto local = container->getLocalPoint(event.eventComponent, event.getPosition());
                        for (const auto& area : voicer.divisionGridAreas())
                            if (area.second.contains(local)) { manual = area.first; break; }
                    }
                    const bool active = voicer.isArrangeModeActive();
                    juce::PopupMenu menu;
                    menu.addItem(1, active ? "Leave arrange mode" : "Enter arrange mode (drag stops between cells and divisions)");
                    // 0.9.205 (the user: one item "Stop order" with its choices, as "Add stop" has its list): the
                    // division's buttons laid out by what they are, or turned upside down (0.9.27).
                    juce::PopupMenu order;
                    order.addItem(4, "Flues at the bottom, reeds on top (AGO)");
                    order.addItem(5, "Flues on top, reeds at the bottom (BDO)");
                    order.addItem(3, "Upside down (the rows reversed)");
                    if (voicer.hasGridBeforeOrdering(manual)) { order.addSeparator(); order.addItem(6, "As it was before the ordering"); }
                    menu.addSubMenu("Stop order", order);
                    menu.addSeparator();
                    menu.addItem(2, "Manual: Arranging the grid");
                    Voicer* v = &voicer;
                    menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(juce::Rectangle<int>(event.getScreenX(), event.getScreenY(), 1, 1)),
                        [v, manual, active](int result)
                        {
                            if (result == 1) { if (active) v->exitArrangeMode(); else v->enterArrangeMode(manual); }
                            else if (result == 2 && v->manualRequest) v->manualRequest("Arranging the grid");
                            else if (result == 3) v->flipDivisionUpsideDown(manual);
                            else if (result == 4) v->arrangeDivisionByKind(manual, true);
                            else if (result == 5) v->arrangeDivisionByKind(manual, false);
                            else if (result == 6) v->restoreGridBeforeOrdering(manual);
                        });
                    return;
                }
                if (voicer.isArrangeModeActive()) voicer.exitArrangeMode();
            }
            Voicer& voicer;
        };
        arrangeExitListener = std::make_unique<ExitListener>(*this);
    }
    container.addMouseListener(arrangeExitListener.get(), false);   // ignored when already added
    // The divisions shown on this screen, in console order.
    std::vector<int> manuals;
    for (int manual = 0; manual < activeManualCount; ++manual)
        if (screenOf(manual) == screen) manuals.push_back(manual);
    const int columnsHere = (int)manuals.size();
    // Arrange hooks for one grid item (a stop or a transmission) of a division.
    auto hooksFor = [this](int manual, juce::String key)
    {
        StopRow::ArrangeHooks hooks;
        hooks.active = [this](const juce::Component*) { return arrangeMode; };   // every division arranges at once
        juce::ignoreUnused(manual);
        hooks.phase = [] { return ArrangeFrame::phase(); };   // one clock for every arrange mode (0.9.103)
        hooks.begin = [this, manual](juce::Component*) { enterArrangeMode(manual); };
        hooks.drop = [this, manual, key](juce::Component* row, juce::Point<int> screenPosition, bool duplicate)
        {
            dropItem(manual, key, row, screenPosition, duplicate);
        };
        hooks.remove = [this, manual, key](juce::Component*) { removeItem(manual, key); };
        hooks.hover = [this, manual, key](juce::Component*, juce::Point<int> screenPosition, bool duplicate)
        { hoverCopy = duplicate; updateIndentIndicator(manual, key, screenPosition); };
        return hooks;
    };

    computeNoteRange();

    // Stop folders: a child's voicing opens and closes on its own, but only
    // while its master's is open (a folded master shows no children).
    for (auto* stop : engine.getStops())
        if (stop->groupMaster.isNotEmpty())
            for (auto* master : engine.getStops())
                if (master->primaryManual == stop->primaryManual && master->name == stop->groupMaster && !master->voicingExpanded)
                    stop->voicingExpanded = false;

    std::array<bool, SamplerEngine::maxManuals> manualHasExpanded{};
    bool anyExpanded = false;
    for (auto* stop : engine.getStops())
    {
        if (stop->voicingExpanded && stop->primaryManual >= 0 && stop->primaryManual < SamplerEngine::maxManuals)
        {
            manualHasExpanded[(size_t)stop->primaryManual] = true;
            anyExpanded = true;
        }
        for (const auto& t : stop->transmissions)   // an open transmission voicing widens its receiving division
            if (t.voicingExpanded && t.manual >= 0 && t.manual < SamplerEngine::maxManuals)
            {
                manualHasExpanded[(size_t)t.manual] = true;
                anyExpanded = true;
            }
    }
    const int narrowWidth = 335;
    // 0.9.134 THE WIDTH OF A COLUMN WITH AN OPEN VOICING (the user: "nesmí to být širší než nejširší rozbalená sekce
    // vertikálních sliderů ... my nechceme voicing roztahovat doprava"): as wide as the widest UNFOLDED per-key row
    // among its open voicings needs (the "All" slider + the keys of that row), never less than the widest single
    // control (StopRow::minVoicingWidth); with every per-key row folded it is narrow (StopRow::foldedVoicingWidth).
    // The controls above the keys wrap to that width (StopRow's one layout). Before, a second "full" layout put them
    // on two lines of some 1300 px and the column took the whole free width of the window on top.
    std::array<int, SamplerEngine::maxManuals> voicingColumnWidth{};
    for (const int manual : manuals)
    {
        if (!manualHasExpanded[(size_t)manual]) continue;
        const auto compass = compassOf(manual);
        int keysWidth = 0;
        for (auto* stop : engine.getStops())
        {
            if (stop == nullptr) continue;
            // A row of a stop folder's own pipes steps right of the tree lines (26 px); a child's row is indented.
            const int extra = 26 + (stop->groupMaster.isNotEmpty() ? 30 : 0) + (stop->tremmedManual >= 0 ? 28 : 0);   // 0.9.150: a recording with a tremulant stands a level deeper
            if (stop->primaryManual == manual && stop->voicingExpanded && !stop->container && !StopRow::keyRowsFolded(stop, -1))
            {
                int first = compass.first, last = compass.second;   // the row's keys: the compass and every key the folder holds
                for (int note = 0; note < 128; ++note)
                    if (stop->hasNoteInAnyRank(note)) { first = juce::jmin(first, note); last = juce::jmax(last, note); }
                keysWidth = juce::jmax(keysWidth, margin * 2 + extra + StopRow::allControlSpace(sliderWidth) + (last - first + 1) * sliderWidth);
            }
            for (int i = 0; i < (int)stop->transmissions.size(); ++i)
                if (stop->transmissions[(size_t)i].manual == manual && stop->transmissions[(size_t)i].voicingExpanded && !StopRow::keyRowsFolded(stop, i))
                    keysWidth = juce::jmax(keysWidth, margin * 2 + extra + StopRow::allControlSpace(sliderWidth) + (compass.second - compass.first + 1) * sliderWidth);
        }
        voicingColumnWidth[(size_t)manual] = keysWidth > 0 ? juce::jmax(StopRow::minVoicingWidth, keysWidth) : StopRow::foldedVoicingWidth;
    }
    const int usableWidth = viewWidth - margin * (columnsHere + 1);   // a margin before every column and after the last
    // The columns without an open voicing share what the open ones leave, never less than the narrow width.
    int voicingColumns = 0, voicingColumnsWidth = 0;
    for (const int manual : manuals)
        if (manualHasExpanded[(size_t)manual]) { ++voicingColumns; voicingColumnsWidth += voicingColumnWidth[(size_t)manual]; }
    const int otherColumnWidth = columnsHere > voicingColumns ? juce::jmax(narrowWidth, (usableWidth - voicingColumnsWidth) / (columnsHere - voicingColumns)) : narrowWidth;
    std::array<int, SamplerEngine::maxManuals> configuredWidths{};
    float totalColumnWeight = 0.0f;
    for (const int manual : manuals)
        totalColumnWeight += columnWeightGetter
            ? juce::jmax(0.15f, columnWeightGetter(manual)) : 1.0f;
    const int availableColumnWidth = juce::jmax(220 * columnsHere,
        viewWidth - margin * (columnsHere + 1));
    {
        // The columns' right edges from the cumulative weights, so the widths add up to the
        // available width exactly (a column at its 220 px minimum may exceed it, as before).
        int accumulated = 0;
        float accumulatedWeight = 0.0f;
        for (const int manual : manuals)
        {
            accumulatedWeight += columnWeightGetter ? juce::jmax(0.15f, columnWeightGetter(manual)) : 1.0f;
            const int rightEdge = juce::roundToInt((float)availableColumnWidth * accumulatedWeight / juce::jmax(0.15f, totalColumnWeight));
            configuredWidths[(size_t)manual] = juce::jmax(220, rightEdge - accumulated);
            accumulated += configuredWidths[(size_t)manual];
        }
    }
    // A voicing open on the other screen does not narrow the columns here.
    bool anyExpandedHere = false;
    for (const int manual : manuals) anyExpandedHere = anyExpandedHere || manualHasExpanded[(size_t)manual];
    anyExpanded = anyExpandedHere;
    int x = margin;
    int totalHeight = 0;
    std::array<int, SamplerEngine::maxManuals> usedWidths{};   // the widths actually laid out (dividers sit between them)
    for (const int manual : manuals)
    {
        const int columnWidth = !anyExpanded ? configuredWidths[(size_t)manual]
            : manualHasExpanded[(size_t)manual] ? voicingColumnWidth[(size_t)manual] : otherColumnWidth;
        usedWidths[(size_t)manual] = columnWidth;
        columnBounds[(size_t)manual] = juce::Rectangle<int>(x, 0, columnWidth, 1 << 20);   // the wheel test only needs the x range
        columnHasVoicing[(size_t)manual] = manualHasExpanded[(size_t)manual];
        columnScreen[(size_t)manual] = screen;
        int y = margin;
        auto header = std::make_unique<SectionHeader>(manual, folderCallback, unloadCallback,
            settingsCallback, keyboardLearn,
            swellGetter, swellSetter, swellLearn, swellLearning,
            couplerGetter, couplerSetter, midiLearnCallback,
            tremulantGetter, tremulantSetter,
            [this](int m) { return getManualActivityUntil(m); });
        header->setStopsAction([this, manual] { if (stopBuildCallback) stopBuildCallback(manual); });
        header->couplerReorder = couplerOrderSetter;
        // 0.9.79 (#233): the couplers' cells (the voicing state's "couplerGrid") and the button size setting.
        header->couplerScale = couplerButtonScale;
        header->cellGetter = [this, manual](const juce::String& id) -> std::pair<int, int>
        {
            const auto division = couplerCells.find(manual);
            if (division == couplerCells.end()) return { -1, -1 };
            const auto cell = division->second.find(id);
            return cell == division->second.end() ? std::make_pair(-1, -1) : cell->second;
        };
        header->cellSetter = [this](int m, const juce::String& id, int column, int row)
        {
            couplerCells[m][id] = { column, row };
            if (stateChanged) stateChanged();
            if (uiContainer != nullptr && uiViewport != nullptr) rebuildUI(*uiContainer, *uiViewport);
        };
        // Arranging couplers survives the rebuild that every reorder triggers.
        header->arrangeStateChanged = [this](int m, bool on)
        {
            couplerArrangeManual = on ? m : -1;
            // 0.9.80: the header's height follows the mode - the spare row appears at once and goes when the
            // arranging ends (an empty row stayed under the couplers until the next rebuild).
            juce::MessageManager::callAsync([this] { if (uiContainer != nullptr && uiViewport != nullptr) rebuildUI(*uiContainer, *uiViewport); });
        };
        header->setCouplerArranging(couplerArrangeManual == manual);
        if (missingTreesGetter)
            header->setMissingNotice(missingTreesGetter(manual), missingTreesDetail ? missingTreesDetail(manual) : juce::String());
        header->missingAction = [this, manual] { if (missingTreesAction) missingTreesAction(manual); };
        header->headerMenu = divisionMenu;
        // 0.9.81: the coupler grid's own menu (right-click below the header line): arrange, the Couplers dialog, the manual.
        header->couplerMenu = [this, safeHeader = juce::Component::SafePointer<SectionHeader>(header.get())](int m, juce::Point<int> at)
        {
            CrashHandler::note("Menu: coupler grid of division " + juce::String(m));
            juce::PopupMenu menu;
            const bool arranging = safeHeader != nullptr && safeHeader->isArranging();
            menu.addItem(1, arranging ? "Leave arrange mode" : "Enter arrange mode (drag the couplers between the cells)");
            menu.addItem(2, "Couplers... (which couplers the division shows, button size)");
            menu.addSeparator();
            menu.addItem(3, "Manual: Couplers");
            menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(juce::Rectangle<int>(at.x, at.y, 1, 1)), [this, safeHeader, m](int result)
            {
                juce::ignoreUnused(m);
                if (result == 1 && safeHeader != nullptr) { if (safeHeader->isArranging()) safeHeader->stopArranging(); else safeHeader->beginArranging(); }
                else if (result == 2 && couplersDialogRequest) couplersDialogRequest();
                else if (result == 3 && manualRequest) manualRequest("Couplers");
            });
        };
        if (testCouplerArrangeManual == manual)
        {
            testCouplerArrangeManual = -1;
            juce::Component::SafePointer<SectionHeader> testHeader(header.get());
            juce::MessageManager::callAsync([testHeader] { if (testHeader != nullptr && !testHeader->isArranging()) testHeader->beginArranging(); });
        }
        header->setDivisional(divisionalCountGetter ? divisionalCountGetter(manual) : 0, divisionalSmallGetter && divisionalSmallGetter(),
            divisionalPress, divisionalStateGetter, divisionalMenu);   // 0.9.190
        header->aliasGetter = divisionAliasGetter;   // 0.9.80: "I. Hauptwerk"
        header->aliasSetter = divisionAliasSetter;
        header->refreshTitle();
        const int headerHeight = header->getPreferredHeight(columnWidth);
        header->setBounds(x, y, columnWidth, headerHeight);
        container.addAndMakeVisible(header.get());
        sectionHeaders.add(std::move(header));
        y += headerHeight + 4;
        const std::vector<Stop*> divisionStops = orderedDivisionStops(manual);
        const int drawWidth = 215;
        const int gridColumns = juce::jmax(1, columnWidth / drawWidth);
        // Grid items of this division: its own compact stops and the transmissions
        // it receives. Both are placed, dragged and pooled the same way.
        struct Item { Stop* stop = nullptr; bool transmission = false; juce::String key; int index = -1; };
        const auto compass = compassOf(manual);
        auto makeStopRow = [&](Stop* stop, const juce::String& key, int transmissionIndex)
        {
            // The per-key rows of a stop cover the division's compass AND every key
            // the folder holds a sample for (0.8.156: a six-octave folder on a
            // five-octave keyboard - the couplers reach those keys, so they are voiced).
            auto range = compass;
            if (transmissionIndex < 0 && stop != nullptr)
                for (int note = 0; note < 128; ++note)
                    if (stop->hasNoteInAnyRank(note)) { range.first = juce::jmin(range.first, note); range.second = juce::jmax(range.second, note); }
            auto row = std::make_unique<StopRow>(stop, engine, range.first, range.second, sliderWidth,
                midiLearnCallback, [this](Stop* target)
                { scrollTarget = target; if (uiContainer != nullptr && uiViewport != nullptr) rebuildUI(*uiContainer, *uiViewport); },
                activeManualCount, stateChanged, transmissionIndex);
            row->setArrangeHooks(hooksFor(manual, key));
            row->transpositionRequest = [this](Stop* target, int semitones) { if (transpositionRequest) transpositionRequest(target, semitones); };
            row->oneShotRequest = [this](Stop* target, bool on) { if (oneShotRequest) oneShotRequest(target, on); };
            row->noisePerspectiveRequest = [this](Stop* target, const juce::String& perspective, bool on) { if (noisePerspectiveRequest) noisePerspectiveRequest(target, perspective, on); };
            row->releaseCrossfadeRequest = [this](Stop* target, float factor) { if (releaseCrossfadeRequest) releaseCrossfadeRequest(target, factor); };
            row->tremmedLoadRequest = [this](Stop* target, bool load) { if (tremmedLoadRequest) tremmedLoadRequest(target, load); };   // 0.9.150
            row->tremmedDivisionRequest = [this](Stop* target, int division) { if (tremmedDivisionRequest) tremmedDivisionRequest(target, division); };
            row->setTransmissionRemover([this](Stop* target, int index) { removeTransmission(target, index); });
            row->setChildrenGetter([this](const Stop* master) { return groupChildren(master); },
                [this](const Stop* master) { return groupChildTransmissions(master); });
            // Folding of the per-key rows: each stop (and transmission) remembers its own.
            row->setVoicingFolds([this, stop, transmissionIndex](int section)
                {
                    bool* flag = section == 0 ? &stop->volumeKeysExpanded : section == 1 ? &stop->toneKeysExpanded : &stop->attackKeysExpanded;   // 2 = "Attack per key" (0.9.79)
                    if (transmissionIndex >= 0 && transmissionIndex < (int)stop->transmissions.size())
                    {
                        auto& t = stop->transmissions[(size_t)transmissionIndex];
                        flag = section == 0 ? &t.volumeKeysExpanded : section == 1 ? &t.toneKeysExpanded : &t.attackKeysExpanded;   // 0.9.136
                    }
                    *flag = !*flag;
                    if (stateChanged) stateChanged();   // the folds are part of the saved voicing state
                    juce::MessageManager::callAsync([this]
                    {
                        if (uiContainer != nullptr && uiViewport != nullptr) rebuildUI(*uiContainer, *uiViewport);
                    });
                });
            if (temperamentDescriber && transmissionIndex < 0) row->setTemperamentText(temperamentDescriber(stop));
            return row;
        };
        auto itemExpanded = [](const Item* item)
        {
            if (item->transmission)
                return item->index >= 0 && item->index < (int)item->stop->transmissions.size()
                    && item->stop->transmissions[(size_t)item->index].voicingExpanded;
            return item->stop->voicingExpanded;
        };
        // Every stop keeps its grid cell; an expanded (voicing) stop opens as a
        // full-width band at its own row, parting the rows below.
        std::vector<Item> items;
        for (auto* stop : divisionStops)
        {
            if (isStopHidden(manual, stop->name)) continue;   // in the stop pool, not on the grid
            if (stop->groupMaster.isNotEmpty()) continue;      // a stop folder's child: under its master's voicing
            // A stop folder with nothing under it because its children were left out
            // of a load stopped for memory (0.8.144): not on the grid - an empty button
            // is a stop that seems loaded. Its row stays in the Stop List. Only after
            // such a load (0.8.153): the rule hid every NEW stop folder created on the
            // grid - empty until the user puts something into it (#77).
            if (stop->container && stop->noiseButton == 0 && groupChildren(stop).empty() && groupChildTransmissions(stop).empty()
                && engine.lastLoadWasMemoryLimited()) continue;
            items.push_back({ stop, false, stop->name });
        }
        for (auto* stop : engine.getStops())
            for (int index = 0; index < (int)stop->transmissions.size(); ++index)
            {
                const auto& t = stop->transmissions[(size_t)index];
                if (t.manual != manual || isStopHidden(manual, transmissionKey(stop, index))) continue;
                // A transmission indented under a stop folder of this division sits
                // under the master's voicing, not on the grid.
                bool underMaster = false;
                if (t.groupMaster.isNotEmpty())
                    for (auto* master : divisionStops)
                        if (master->name == t.groupMaster && master->groupMaster.isEmpty()) underMaster = true;
                if (underMaster) continue;
                items.push_back({ stop, true, transmissionKey(stop, index), index });
            }
        // The Stop List applied a new order: every item is laid out afresh in it
        // (the cells were cleared with the order; unknown keys follow at the end).
        if (const auto order = arrangeOrders.find(manual); order != arrangeOrders.end())
        {
            const auto& keys = order->second;
            auto rank = [&keys](const Item& item)
            {
                const auto found = std::find(keys.begin(), keys.end(), item.key);
                return found == keys.end() ? (int)keys.size() : (int)(found - keys.begin());
            };
            std::stable_sort(items.begin(), items.end(), [&rank](const Item& a, const Item& b) { return rank(a) < rank(b); });
            arrangeOrders.erase(order);
        }
        // A real grid: items the user has placed keep their cell (column, row),
        // empty cells are allowed.
        const int cellHeight = stopRowTopHeight + 4;
        auto& cellsOfManual = stopCells[manual];
        // Items are placed over the division's natural width (its configured
        // column, not the width narrowed while a voicing is open elsewhere), so a
        // placement made beside an open voicing never ends up in a single column.
        const int placementColumns = juce::jmax(1, configuredWidths[(size_t)manual] / drawWidth);
        if (manual >= 0 && manual < SamplerEngine::maxManuals) placementColumnsSeen[manual] = placementColumns;
        // A division whose every item sits in the first column while two or more
        // fit (placed once beside an open voicing, or in a narrow window) is laid
        // out afresh across the columns. 0.9.4 (the user: four stops dragged under
        // each other - the LAST drop re-laid them side by side): judged ONCE per file
        // loaded, never after a drop of this session, and only when the file says
        // its cells were made with ONE column (or says nothing - an old file); and
        // the items keep their order: spread over the columns row by row, nothing
        // thrown away.
        if (placementColumns >= 2 && items.size() >= 2 && firstColumnCheckPending.count(manual) != 0)
        {
            firstColumnCheckPending.erase(manual);
            const auto saved = savedGridColumns.find(manual);
            const bool madeWithOneColumn = saved == savedGridColumns.end() || saved->second < 2;
            bool allFirstColumn = true;
            std::vector<std::pair<int, const Item*>> stored;   // (row, item)
            for (const auto& item : items)
                if (auto it = cellsOfManual.find(item.key); it != cellsOfManual.end())
                {
                    stored.push_back({ it->second.second, &item });
                    if (it->second.first != 0) allFirstColumn = false;
                }
            if (madeWithOneColumn && stored.size() == items.size() && allFirstColumn)
            {
                std::stable_sort(stored.begin(), stored.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
                for (size_t i = 0; i < stored.size(); ++i)
                    cellsOfManual[stored[i].second->key] = { (int)i % placementColumns, (int)i / placementColumns };
                CrashHandler::note("Grid of division " + juce::String(manual) + ": the file's single column (made with one column) spread over "
                    + juce::String(placementColumns) + " columns in its order");
            }
        }
        // 1. Stored cells go into a virtual grid that may be wider than the window.
        int storedColumns = juce::jmax(gridColumns, placementColumns);
        for (const auto& item : items)
            if (auto it = cellsOfManual.find(item.key); it != cellsOfManual.end())
                storedColumns = juce::jmax(storedColumns, it->second.first + 1);
        std::vector<std::vector<const Item*>> columns((size_t)storedColumns);   // [column][row], nullptr = empty
        auto put = [&](int column, int row, const Item* item)
        {
            auto& col = columns[(size_t)column];
            while (row < (int)col.size() && col[(size_t)row] != nullptr) ++row;   // occupied: below it
            if (row >= (int)col.size()) col.resize((size_t)row + 1, nullptr);
            col[(size_t)row] = item;
            return row;
        };
        std::vector<const Item*> unplaced;
        for (const auto& item : items)
        {
            const auto it = cellsOfManual.find(item.key);
            if (it == cellsOfManual.end()) unplaced.push_back(&item);
            else put(juce::jmax(0, it->second.first), juce::jmax(0, it->second.second), &item);
        }
        // 2. Items never placed by the user take the first free cells, row by row
        //    (the first row across all columns, then the second, in load order,
        //    which is the Stop building table's order), and remember them: a cell
        //    freed later stays empty.
        {
            int rowsNeeded = 0;
            for (const auto& col : columns) rowsNeeded = juce::jmax(rowsNeeded, (int)col.size());
            rowsNeeded = juce::jmax(rowsNeeded, ((int)items.size() + placementColumns - 1) / placementColumns);
            size_t next = 0;
            for (int row = 0; row < rowsNeeded && next < unplaced.size(); ++row)
                for (int column = 0; column < placementColumns && next < unplaced.size(); ++column)
                {
                    const auto& col = columns[(size_t)column];
                    if (row < (int)col.size() && col[(size_t)row] != nullptr) continue;
                    put(column, row, unplaced[next]);
                    cellsOfManual[unplaced[next]->key] = { column, row };
                    ++next;
                }
            while (next < unplaced.size())   // grid full: new rows at the bottom
            {
                for (int column = 0; column < placementColumns && next < unplaced.size(); ++column)
                {
                    const int row = put(column, rowsNeeded, unplaced[next]);
                    cellsOfManual[unplaced[next]->key] = { column, row };
                    ++next;
                }
                ++rowsNeeded;
            }
        }
        // 3. A narrower window: the rightmost column merges into its neighbour like
        //    a zipper (left 1, right 1, left 2, right 2, ...). The stored cells stay
        //    untouched, so a wider window restores the layout.
        while ((int)columns.size() > gridColumns && columns.size() > 1)
        {
            // Empty cells take part in the zip like any other entry (left 1, right 1,
            // left 2, right 2, ...) and are only dropped from the merged column.
            const auto& left = columns[columns.size() - 2];
            const auto& right = columns.back();
            std::vector<const Item*> merged;
            for (size_t i = 0; i < juce::jmax(left.size(), right.size()); ++i)
            {
                if (i < left.size() && left[i] != nullptr) merged.push_back(left[i]);
                if (i < right.size() && right[i] != nullptr) merged.push_back(right[i]);
            }
            columns.pop_back();
            columns.back() = merged;
        }
        columns.resize((size_t)gridColumns);
        int gridRows = 0;
        for (const auto& col : columns)
            for (int row = 0; row < (int)col.size(); ++row)
                if (col[(size_t)row] != nullptr) gridRows = juce::jmax(gridRows, row + 1);
        // One spare row in every division while arranging: items can be dropped
        // (moved or copied) into another division's grid too.
        const int visibleRows = gridRows + (arrangeMode ? 1 : 0);
        // Row positions: an expanded stop opens as a full-width voicing band right
        // above its own row (the rows below are parted vertically), its compact
        // cell stays reserved in the grid.
        // Rows are laid out in zipper order (left to right inside a row). An
        // expanded stop opens as a full-width voicing band exactly at its place
        // in that order: the cells left of it stay above the band, the cells
        // right of it continue below it. Its own compact cell stays reserved.
        std::vector<juce::Rectangle<int>> cellRects;   // for the arrange overlay
        int cursor = y;
        for (int row = 0; row < visibleRows; ++row)
        {
            bool lineHasCells = false;   // cells already placed on the current line
            for (int column = 0; column < gridColumns; ++column)
            {
                const auto& col = columns[(size_t)column];
                const Item* item = row < (int)col.size() ? col[(size_t)row] : nullptr;
                if (item != nullptr && itemExpanded(item))
                {
                    // Stops and transmissions alike open as a full-width voicing band.
                    if (lineHasCells) { cursor += cellHeight; lineHasCells = false; }
                    // The band's height follows this row's own folds (a stop folder
                    // without pipes is one line).
                    const bool itemFolder = !item->transmission && (!groupChildren(item->stop).empty() || !groupChildTransmissions(item->stop).empty());
                    const int expandedHeight = StopRow::expandedHeightFor(item->stop, item->transmission ? item->index : -1, columnWidth, itemFolder);
                    const int masterTop = cursor;   // the band's top: the tree lines of a stop folder start under its button
                    auto stopRow = makeStopRow(item->stop, item->key, item->transmission ? item->index : -1);
                    stopRow->setBounds(x, cursor, columnWidth, expandedHeight);
                    container.addAndMakeVisible(stopRow.get());
                    stopRows.add(std::move(stopRow));
                    cursor += expandedHeight + margin;
                    // A stop folder: its children stay stacked under it in this column
                    // while it is open - each as a compact row (button only) or, when
                    // its own voicing is open, as a full band. They return to the grid
                    // only when the master folds up (they have no cell of their own).
                    if (!item->transmission)
                    {
                        // Indented, joined to the master by tree lines (a trunk down the
                        // left, a branch to every child), like a folder tree.
                        const auto children = nestedRows(item->stop);   // 0.9.150: the children and, a level deeper, the recordings with a tremulant
                        const auto childTransmissions = groupChildTransmissions(item->stop);
                        // The trunk starts right under the master's button and runs to the last branch.
                        const int indent = 28, branchTop = masterTop + stopRowTopHeight;
                        std::vector<int> branchTicks;
                        // Per tick: the level (1 = a branch of the trunk; 2 = a longer branch - of the trunk for the
                        // button's own recordings, of a second trunk under the child for a child's) and where that
                        // second trunk starts (the child's tick, -1 = none).
                        std::vector<std::pair<int, int>> branchKinds;
                        std::vector<int> tickOfRow;
                        for (const auto& nested : children)
                        {
                            auto* child = nested.stop;
                            const int rowIndent = indent * nested.level;
                            const int childHeight = child->voicingExpanded ? StopRow::expandedHeightFor(child, -1, juce::jmax(220, columnWidth - rowIndent)) : stopRowTopHeight;
                            auto childRow = makeStopRow(child, child->name, -1);
                            childRow->setBounds(x + rowIndent, cursor, juce::jmax(220, columnWidth - rowIndent), childHeight);
                            container.addAndMakeVisible(childRow.get());
                            stopRows.add(std::move(childRow));
                            branchTicks.push_back(cursor - branchTop + 25);   // the centre of the child's button
                            branchKinds.push_back({ nested.level, nested.parent >= 0 && nested.parent < (int)tickOfRow.size() ? tickOfRow[(size_t)nested.parent] : -1 });
                            tickOfRow.push_back(branchTicks.back());
                            cursor += childHeight + margin;
                        }
                        // Transmissions indented under the master: the same, with their own voicing rows.
                        for (const auto& [source, index] : childTransmissions)
                        {
                            const bool open = source->transmissions[(size_t)index].voicingExpanded;
                            const int childHeight = open ? StopRow::expandedHeightFor(source, index, juce::jmax(220, columnWidth - indent)) : stopRowTopHeight;
                            auto childRow = makeStopRow(source, transmissionKey(source, index), index);
                            childRow->setBounds(x + indent, cursor, juce::jmax(220, columnWidth - indent), childHeight);
                            container.addAndMakeVisible(childRow.get());
                            stopRows.add(std::move(childRow));
                            branchTicks.push_back(cursor - branchTop + 25);
                            branchKinds.push_back({ 1, -1 });
                            cursor += childHeight + margin;
                        }
                        if (!children.empty() || !childTransmissions.empty())
                        {
                            struct BranchLines final : public juce::Component
                            {
                                std::vector<int> ticks;
                                std::vector<std::pair<int, int>> kinds;   // 0.9.150: (level, the tick the second trunk starts at or -1)
                                int trunkX = 12, indent = 28;
                                void paint(juce::Graphics& g) override
                                {
                                    g.setColour(juce::Colours::white.withAlpha(0.5f));
                                    // The trunk runs to the last row that hangs on it (a child's recordings hang on the child's own).
                                    int trunkEnd = 0;
                                    for (size_t i = 0; i < ticks.size(); ++i)
                                        if (i >= kinds.size() || kinds[i].second < 0) trunkEnd = ticks[i];
                                    g.fillRect(trunkX, 0, 2, trunkEnd + 1);
                                    for (size_t i = 0; i < ticks.size(); ++i)
                                    {
                                        const int y = ticks[i];
                                        const int level = i < kinds.size() ? kinds[i].first : 1;
                                        const int from = i < kinds.size() ? kinds[i].second : -1;
                                        // The branch runs up to the button's edge (the row starts at its indent, its button 5 px in).
                                        if (from >= 0)
                                        {
                                            const int subTrunk = trunkX + indent;
                                            g.fillRect(subTrunk, from + 25, 2, juce::jmax(1, y - from - 25 + 1));
                                            g.fillRect(subTrunk, y, indent * level + 4 - subTrunk, 2);
                                        }
                                        else g.fillRect(trunkX, y, indent * level + 4 - trunkX, 2);
                                    }
                                }
                            };
                            auto lines = std::make_unique<BranchLines>();
                            lines->ticks = branchTicks;
                            lines->kinds = branchKinds;
                            lines->indent = indent;
                            lines->setInterceptsMouseClicks(false, false);
                            lines->setBounds(x, branchTop, indent * 2 + 6, juce::jmax(1, branchTicks.back() + 2));
                            container.addAndMakeVisible(lines.get());
                            lines->toBack();   // under the master's band, which is transparent there anyway
                            sectionDividers.add(std::move(lines));
                        }
                    }
                }
                const juce::Rectangle<int> cell(x + column * drawWidth, cursor, drawWidth, stopRowTopHeight);
                cellRects.push_back(cell);
                compactCells.push_back({ item != nullptr ? item->key : juce::String(), manual, column, row, cell });
                lineHasCells = true;
                if (item == nullptr) continue;
                if (!itemExpanded(item))   // expanded ones sit in their band
                {
                    auto stopRow = makeStopRow(item->stop, item->key, item->transmission ? item->index : -1);
                    stopRow->setBounds(cell);
                    container.addAndMakeVisible(stopRow.get());
                    stopRows.add(std::move(stopRow));
                }
            }
            if (lineHasCells) cursor += cellHeight;
        }
        // The grid's geometry: a drop below the last row (or on any free spot of
        // the column) computes its cell from it, so a stop can be put anywhere.
        gridGeometry[(size_t)manual] = { x, drawWidth, cellHeight, gridColumns, y, cursor, visibleRows, true };
        if (arrangeMode)
        {
            // Faint outlines of every cell (behind the rows) show where stops can go - in every division.
            // A click on a free cell offers a new stop folder there (and the division's pooled items).
            struct GridOverlay final : public juce::Component
            {
                std::vector<juce::Rectangle<int>> cells;
                struct FreeCell { juce::Rectangle<int> bounds; int column, row; };
                std::vector<FreeCell> freeCells;
                std::function<void(int column, int row, juce::Point<int> screenPosition)> onFreeCellClick;
                juce::Point<int> pressedAt;
                void paint(juce::Graphics& g) override
                {
                    for (const auto& cell : cells) ArrangeFrame::freeCell(g, cell.toFloat().reduced(6.0f));
                }
                bool hitTest(int px, int py) override
                {
                    for (const auto& cell : freeCells) if (cell.bounds.contains(px, py)) return true;
                    return false;   // occupied cells and the space between belong to the rows / the workspace
                }
                void mouseDown(const juce::MouseEvent& event) override { pressedAt = event.getPosition(); }
                void mouseUp(const juce::MouseEvent& event) override
                {
                    // Left or right button alike: a click (not a drag) on a free cell opens the menu.
                    if (event.getPosition().getDistanceFrom(pressedAt) > 6) return;
                    if (!event.mods.isLeftButtonDown() && !event.mods.isRightButtonDown()) return;
                    for (const auto& cell : freeCells)
                        if (cell.bounds.contains(event.getPosition()) && onFreeCellClick)
                        {
                            onFreeCellClick(cell.column, cell.row, event.getScreenPosition());
                            return;
                        }
                }
            };
            auto overlay = std::make_unique<GridOverlay>();
            overlay->setBounds(x, y, gridColumns * drawWidth, juce::jmax(1, cursor - y));
            for (const auto& cell : cellRects) overlay->cells.push_back(cell.translated(-x, -y));
            for (const auto& cell : compactCells)
                if (cell.manual == manual && cell.key.isEmpty())
                    overlay->freeCells.push_back({ cell.bounds.translated(-x, -y).reduced(6), cell.column, cell.row });
            overlay->onFreeCellClick = [this, manual](int column, int row, juce::Point<int> screenPosition) { freeCellClicked(manual, column, row, screenPosition); };
            container.addAndMakeVisible(overlay.get());
            overlay->toBack();
            arrangeOverlays.add(std::move(overlay));
        }
        y = cursor;
        totalHeight = juce::jmax(totalHeight, y);
        x += columnWidth + margin;
    }

    const int displayHeight = juce::jmax(totalHeight, viewport.getHeight());
    // The dividers between the division columns stay visible while a voicing is
    // expanded too; a drag then adjusts the weights the compact layout uses.
    if (columnWeightSetter)
    {
        int dividerX = margin;
        for (size_t i = 0; i + 1 < manuals.size(); ++i)
        {
            const int manual = manuals[i], right = manuals[i + 1];
            dividerX += usedWidths[(size_t)manual];
            const float leftWeight = columnWeightGetter
                ? columnWeightGetter(manual) : 1.0f;
            const float rightWeight = columnWeightGetter
                ? columnWeightGetter(right) : 1.0f;
            auto divider = std::make_unique<DivisionDivider>(manual, right,
                configuredWidths[(size_t)manual], configuredWidths[(size_t)right],
                leftWeight, rightWeight, columnWeightSetter);
            divider->setBounds(dividerX, 0, margin, juce::jmax(1, displayHeight - 5));
            container.addAndMakeVisible(divider.get());
            divider->toFront(false);
            sectionDividers.add(std::move(divider));
            dividerX += margin;
        }
    }

    const int totalWidth = x;
    container.setSize(totalWidth, displayHeight);
    viewport.setViewedComponent(&container, false);
    viewport.setScrollBarsShown(true, true);
    viewport.setViewPosition(oldViewPosition);
    if (scrollTarget != nullptr && scrollTarget->voicingExpanded)
    {
        for (auto* row : stopRows)
            if (row->getStop() == scrollTarget)
            {
                const auto rowBounds = row->getBounds();
                const auto visible = viewport.getViewArea();
                int wantedY = visible.getY();
                if (rowBounds.getY() < visible.getY() + 8)
                    wantedY = juce::jmax(0, rowBounds.getY() - 8);
                else if (rowBounds.getBottom() > visible.getBottom() - 8)
                    wantedY = juce::jmax(0, rowBounds.getBottom() - visible.getHeight() + 8);
                viewport.setViewPosition(viewport.getViewPositionX(), wantedY);
                break;
            }
    }
    scrollTarget = nullptr;

    container.repaint();
    return totalHeight > viewport.getHeight();
}

std::vector<Stop*> Voicer::orderedDivisionStops(int manual) const
{
    // Load order; the grid cells decide the display positions.
    std::vector<Stop*> result;
    for (auto* stop : engine.getStops())
        if (stop->primaryManual == manual) result.push_back(stop);
    return result;
}

void Voicer::enterArrangeMode(int manual)
{
    arrangeMode = true;
    arrangeManual = manual;
    if (arrangeAnimator == nullptr)
    {
        struct Animator final : public juce::Timer
        {
            explicit Animator(Voicer& v) : voicer(v) {}
            void timerCallback() override
            {
                voicer.arrangeDashPhase += 1.5f;
                if (voicer.arrangeDashPhase > 1000.0f) voicer.arrangeDashPhase -= 990.0f;
                for (auto* row : voicer.stopRows) row->repaint();
                // A dragged item resting still sends no mouse events: the rest is timed here.
                if (voicer.lastHover.active)
                    voicer.updateIndentIndicator(voicer.lastHover.manual, voicer.lastHover.key, voicer.lastHover.position);
            }
            Voicer& voicer;
        };
        arrangeAnimator = std::make_unique<Animator>(*this);
    }
    arrangeAnimator->startTimerHz(30);
    // The free cells (and the spare row) appear at once, not only after the
    // first drop: relayout after the long-press timer has finished.
    juce::MessageManager::callAsync([this]
    {
        if (arrangeMode && uiContainer != nullptr && uiViewport != nullptr) rebuildUI(*uiContainer, *uiViewport);
    });
}

void Voicer::exitArrangeMode()
{
    if (!arrangeMode) return;
    arrangeMode = false;
    arrangeManual = -1;
    resetDwell();
    lastHover.active = false;
    if (indentMarker != nullptr) indentMarker->setVisible(false);
    if (arrangeAnimator != nullptr) arrangeAnimator->stopTimer();
    if (uiContainer != nullptr && uiViewport != nullptr) rebuildUI(*uiContainer, *uiViewport);   // rows snap to the grid
    if (stateChanged) stateChanged();   // the order is part of the saved state
}

bool Voicer::resolveItem(int manual, const juce::String& key, Stop*& stop, int& transmissionIndex) const
{
    // Keys: the stop's name, or "tr:<home division>:<name>[#ordinal]" for a transmission.
    stop = nullptr;
    transmissionIndex = -1;
    if (key.startsWith("tr:"))
    {
        const auto rest = key.fromFirstOccurrenceOf("tr:", false, false);
        const int home = rest.upToFirstOccurrenceOf(":", false, false).getIntValue();
        auto nameAndOrdinal = rest.fromFirstOccurrenceOf(":", false, false);
        const bool hasNumber = nameAndOrdinal.contains("#");
        const int number = hasNumber ? nameAndOrdinal.fromLastOccurrenceOf("#", false, false).getIntValue() : 0;
        const auto name = hasNumber ? nameAndOrdinal.upToLastOccurrenceOf("#", false, false) : nameAndOrdinal;
        for (auto* candidate : engine.getStops())
            if (candidate->primaryManual == home && candidate->name == name) { stop = candidate; break; }
        // 0.9.7: "#<id>"; a key without a number is the legacy first transmission into the division.
        if (stop != nullptr) transmissionIndex = hasNumber ? stop->transmissionIndexOfId(number) : stop->transmissionIndex(manual, 0);
        if (transmissionIndex >= 0 && stop->transmissions[(size_t)transmissionIndex].manual != manual) transmissionIndex = -1;
        if (transmissionIndex < 0) stop = nullptr;
        return stop != nullptr;
    }
    for (auto* candidate : engine.getStops())
        if (candidate->primaryManual == manual && candidate->name == key) { stop = candidate; break; }
    return stop != nullptr;
}

StopRow* Voicer::indentTargetAt(int manual, const juce::String& key, juce::Point<int> screenPosition) const
{
    Stop* dragged = nullptr;
    int draggedIndex = -1;
    if (!resolveItem(manual, key, dragged, draggedIndex)) return nullptr;
    // (A stop folder can be dragged too: it dissolves into the target after a question, see dropItem.)
    for (auto* row : stopRows)
    {
        if (row == nullptr || row->isTransmission() || !row->isExpanded()) continue;
        auto* master = row->getStop();
        if (master == nullptr || master == dragged || master->groupMaster.isNotEmpty()) continue;
        // An open master: it has children already (an existing stop folder).
        if (groupChildren(master).empty() && groupChildTransmissions(master).empty() && !master->container) continue;
        if (!row->getScreenBounds().contains(screenPosition)) continue;
        // Already its child: nothing to do (a copy of a child may still go into the folder).
        if (!hoverCopy)
        {
            if (draggedIndex < 0 && dragged->groupMaster == master->name && dragged->primaryManual == master->primaryManual) return nullptr;
            if (draggedIndex >= 0)
            {
                const auto& t = dragged->transmissions[(size_t)draggedIndex];
                if (t.groupMaster == master->name && t.manual == master->primaryManual) return nullptr;
            }
        }
        return row;
    }
    return nullptr;
}

StopRow* Voicer::dwellCandidateAt(int manual, const juce::String& key, juce::Point<int> screenPosition) const
{
    Stop* dragged = nullptr;
    int draggedIndex = -1;
    if (!resolveItem(manual, key, dragged, draggedIndex)) return nullptr;
    auto acceptable = [&](StopRow* row)
    {
        if (row == nullptr || row->isTransmission()) return false;
        auto* master = row->getStop();
        if (master == nullptr || master == dragged || master->groupMaster.isNotEmpty()) return false;   // one level only
        if (!hoverCopy)   // already its child (a copy of a child may still go into the folder)
        {
            if (draggedIndex < 0 && dragged->groupMaster == master->name && dragged->primaryManual == master->primaryManual) return false;
            if (draggedIndex >= 0)
            {
                const auto& t = dragged->transmissions[(size_t)draggedIndex];
                if (t.groupMaster == master->name && t.manual == master->primaryManual) return false;
            }
        }
        return true;
    };
    // The stop rested over stays the candidate while the item is pulled down onto its bar.
    if (auto* current = dwell.row.getComponent(); current != nullptr && acceptable(current))
    {
        auto zone = current->localAreaToGlobal(current->getStopButtonBounds());
        zone.setHeight(zone.getHeight() + 30);
        if (zone.contains(screenPosition)) return current;
    }
    for (auto* row : stopRows)
        if (acceptable(row) && row->localAreaToGlobal(row->getStopButtonBounds()).contains(screenPosition)) return row;
    return nullptr;
}

void Voicer::resetDwell()
{
    dwell.row = nullptr;
    dwell.shown = dwell.armed = false;
    dwell.since = 0.0;
}

void Voicer::updateIndentIndicator(int manual, const juce::String& key, juce::Point<int> screenPosition)
{
    lastHover = { true, manual, key, screenPosition };
    auto showMarker = [this](StopRow* target, bool bright)
    {
        if (indentMarker == nullptr)
        {
            struct Marker final : public juce::Component
            {
                void paint(juce::Graphics& g) override { g.fillAll(onColour()); }
            };
            indentMarker = std::make_unique<Marker>();
            indentMarker->setInterceptsMouseClicks(false, false);
        }
        // An orange bar right under the master's button: "the item will be indented here".
        auto* parent = target->getParentComponent();
        if (parent == nullptr) return;
        if (indentMarker->getParentComponent() != parent) parent->addAndMakeVisible(indentMarker.get());
        const auto button = target->getStopButtonBounds().translated(target->getX(), target->getY());
        indentMarker->setBounds(button.getX() + 28, button.getBottom() + 2, button.getWidth() + 40, bright ? 5 : 3);
        indentMarker->setAlpha(bright ? 1.0f : 0.4f);
        indentMarker->setVisible(true);
        indentMarker->toFront(false);
    };
    // The open voicing of an existing stop folder takes the item at once.
    if (auto* target = indentTargetAt(manual, key, screenPosition))
    {
        resetDwell();
        showMarker(target, true);
        return;
    }
    // Any other stop's button: resting there for a moment shows a dim bar under it;
    // pulling the item down onto the bar arms the indent (bright), pulling it back up disarms.
    auto* candidate = dwellCandidateAt(manual, key, screenPosition);
    if (candidate == nullptr)
    {
        resetDwell();
        if (indentMarker != nullptr) indentMarker->setVisible(false);
        return;
    }
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (dwell.row.getComponent() != candidate)
    {
        resetDwell();
        dwell.row = candidate;
        dwell.since = now;
        dwell.anchor = screenPosition;
        if (indentMarker != nullptr) indentMarker->setVisible(false);
        return;
    }
    if (!dwell.shown)
    {
        // Still moving across the button: the rest starts again.
        if (screenPosition.getDistanceFrom(dwell.anchor) > 6) { dwell.since = now; dwell.anchor = screenPosition; }
        if (now - dwell.since < 500.0) { if (indentMarker != nullptr) indentMarker->setVisible(false); return; }   // 0.8.210: half a second (was 0.8 s - the user never saw the bar)
        dwell.shown = true;
        dwell.anchor = screenPosition;
    }
    const int pulledDown = screenPosition.y - dwell.anchor.y;
    if (!dwell.armed && pulledDown >= 8) dwell.armed = true;
    else if (dwell.armed && pulledDown <= 4) dwell.armed = false;
    showMarker(candidate, dwell.armed);
}

bool Voicer::placeUnderDivision(int manual, const juce::StringArray& keys)
{
    int lastRow = -1, columns = 1;
    bool any = false;
    for (const auto& cell : compactCells)
    {
        if (cell.manual != manual) continue;
        any = true;
        columns = juce::jmax(columns, cell.column + 1);
        if (cell.key.isEmpty() || keys.contains(cell.key)) continue;
        stopCells[manual][cell.key] = { cell.column, cell.row };   // the layout on the screen, kept as it is
        lastRow = juce::jmax(lastRow, cell.row);
    }
    if (!any || lastRow < 0) return false;
    int index = 0;
    for (const auto& key : keys)
    {
        stopCells[manual][key] = { index % columns, lastRow + 2 + index / columns };
        ++index;
    }
    CrashHandler::note("Grid of division " + juce::String(manual) + ": " + keys.joinIntoString(", ") + " placed under the last row (" + juce::String(lastRow) + "), a free row between");
    return true;
}

void Voicer::flipDivisionUpsideDown(int manual)
{
    // 0.9.27: every item of the division's grid (the stops, the transmissions, the stop folders with a sound)
    // takes the row mirrored at the last row; the columns stay. Cells of items not on the grid are left alone.
    auto& cells = stopCells[manual];
    std::vector<std::pair<juce::String, std::pair<int, int>>> present;
    int maxRow = -1;
    for (const auto& item : gridItems())
    {
        if (item.manual != manual || item.stop == nullptr) continue;
        const juce::String key = item.transmission >= 0 ? transmissionKey(item.stop, item.transmission) : item.stop->name;
        if (const auto found = cells.find(key); found != cells.end()) { present.push_back({ key, found->second }); maxRow = juce::jmax(maxRow, found->second.second); }
    }
    if (present.size() < 2) return;
    for (const auto& [key, cell] : present) cells[key] = { cell.first, maxRow - cell.second };
    CrashHandler::note("Grid of division " + juce::String(manual) + " turned upside down: " + juce::String((int)present.size()) + " item(s) over " + juce::String(maxRow + 1) + " row(s)");
    if (uiContainer != nullptr && uiViewport != nullptr) rebuildUI(*uiContainer, *uiViewport);
    if (stateChanged) stateChanged();
}

void Voicer::arrangeDivisionByKind(int manual, bool fluesAtBottom)
{
    struct Item { juce::String key, caption; StopKinds::Kind kind; int footage; bool strong = false, oboe = false; };   // strong: a Viola, a Gamba (no Salicional)
    std::vector<Item> items;
    struct Other { juce::String key; int column, row; bool placed; };
    std::vector<Other> others;   // the buttons of noises and empty stop folders: under the stops, as they stood
    auto& cells = stopCells[manual];
    auto footageOf = [this](Stop* stop, int transmission)
    {
        int semitones = 0;
        if (transmission >= 0 && transmission < (int)stop->transmissions.size())
        {
            const auto& t = stop->transmissions[(size_t)transmission];
            if (t.alias.isNotEmpty() && SamplerEngine::footageFromName(t.alias, semitones)) return semitones;   // a footage typed in the alias is the button's
            return SamplerEngine::displayedFootageSemitones(stop) + t.shift;
        }
        if (stop->alias.isNotEmpty() && SamplerEngine::footageFromName(stop->alias, semitones)) return semitones;
        if (stop->container)
        {
            bool any = false;
            for (auto* child : groupChildren(stop))
            {
                const int own = SamplerEngine::displayedFootageSemitones(child);
                semitones = any ? juce::jmin(semitones, own) : own;
                any = true;
            }
            if (!any && !SamplerEngine::footageFromName(stop->name, semitones)) semitones = 0;
            return semitones;
        }
        return SamplerEngine::displayedFootageSemitones(stop);
    };
    for (auto* row : stopRows)
    {
        if (row == nullptr || !row->isVisible() || row->divisionIndex() != manual) continue;
        Stop* stop = row->getStop();
        if (stop == nullptr) continue;
        if (auto* t = row->transmission())
        {
            if (t->groupMaster.isNotEmpty()) continue;   // nested in a stop folder
            const int index = row->getTransmissionIndex();
            const int footage = footageOf(stop, index);
            const juce::String names = row->caption() + " " + t->alias + " " + stop->alias + " " + stop->name;
            items.push_back({ transmissionKey(stop, index), row->caption(), StopKinds::kindOf(names, footage, manual == 0), footage,
                StopKinds::strongString(names), StopKinds::oboe(names) });
            continue;
        }
        if (stop->groupMaster.isNotEmpty()) continue;
        if (stop->container && (stop->noiseButton != 0 || (groupChildren(stop).empty() && groupChildTransmissions(stop).empty())))
        {
            const auto cell = cells.find(stop->name);
            others.push_back({ stop->name, cell != cells.end() ? cell->second.first : 0, cell != cells.end() ? cell->second.second : 0, cell != cells.end() });
            continue;
        }
        const int footage = footageOf(stop, -1);
        juce::String names = row->caption() + " " + stop->alias + " " + stop->name + " " + stop->folder.getFileName();
        auto kind = StopKinds::kindOf(names, footage, manual == 0);
        // A stop folder whose own name says nothing is what its first row is ("Stop folder" over the ranks of a Cornet).
        if (stop->container && kind == StopKinds::flute)
            if (const auto children = groupChildren(stop); children.size() >= 2)
                kind = StopKinds::soloCompound;
        items.push_back({ stop->name, row->caption(), kind, footage, StopKinds::strongString(names), StopKinds::oboe(names) });
    }
    if (items.size() < 2) return;
    gridBeforeOrdering[manual] = cells;   // one step back
    int columns = manual >= 0 && manual < SamplerEngine::maxManuals ? placementColumnsSeen[manual] : 0;
    if (columns <= 0) { for (const auto& [key, cell] : cells) columns = juce::jmax(columns, cell.first + 1); }
    columns = juce::jmax(1, columns);
    // Of one footage: the principal, the flute, the strong string (Viola, Gamba), the soft one (Salicional), the celeste.
    auto tie = [](const Item& item)
    {
        return item.kind == StopKinds::flute || item.kind == StopKinds::soloReed ? 1 : item.kind == StopKinds::string ? (item.strong ? 2 : 3) : item.kind == StopKinds::celeste ? 4 : 0;
    };
    auto before = [&tie](const Item& a, const Item& b)
    {
        const int stageA = StopKinds::stage(a.kind), stageB = StopKinds::stage(b.kind);
        if (stageA != stageB) return stageA < stageB;
        if (a.footage != b.footage) return a.footage < b.footage;   // the lowest first
        if (tie(a) != tie(b)) return tie(a) < tie(b);
        return a.caption.compareNatural(b.caption) < 0;
    };
    std::vector<Item> left, right;
    for (const auto& item : items) (columns >= 2 && StopKinds::goesLeft(item.kind) ? left : right).push_back(item);
    std::stable_sort(left.begin(), left.end(), before);
    std::stable_sort(right.begin(), right.end(), before);
    // The pyramid stands in ONE column at the left (the user: "spíš do levého sloupce"; spread over two of three
    // columns it read as rows, not as a chorus), in the left half from four columns on; a part over several
    // columns is filled row by row.
    auto leftColumnsNow = [&] { return left.empty() ? 0 : right.empty() ? columns : columns >= 4 ? columns / 2 : 1; };
    auto rowsOf = [](size_t count, int over) { return over <= 0 ? 0 : ((int)count + over - 1) / over; };
    // THE SIZE COMES FIRST, the principals second (the user on Litomyšl: the Quintbass 10 2/3' stood first at the
    // left while the 16' stops stood at the right; "Subbass 16, nebo i Violon musí být vlevo, pokud nahrazují
    // neexistující Principál 16. Totéž u krytu nebo flétny u 8-stopých"): a footage of 8' and lower that has no
    // principal is taken at the left by a flute of that footage, else by a string.
    juce::StringArray substitutes;
    auto principalAt = [&left](int footage)
    {
        for (const auto& item : left) if (item.kind == StopKinds::principal && item.footage == footage) return true;
        return false;
    };
    auto takeLeft = [&](int footage, bool flutesOnly)
    {
        for (size_t i = 0; i < right.size(); ++i)   // sorted: a flute stands before a string of the same footage
            if (right[i].footage == footage && (right[i].kind == StopKinds::flute || (!flutesOnly && right[i].kind == StopKinds::string)))
            {
                substitutes.add(right[i].caption);
                left.push_back(right[i]);
                right.erase(right.begin() + (long)i);
                return true;
            }
        return false;
    };
    // "Very different": the longer part more than one and a half of the shorter and a row.
    auto veryDifferent = [&](bool& rightLonger)
    {
        const int leftCols = leftColumnsNow();
        const int l = rowsOf(left.size(), leftCols), r = rowsOf(right.size(), columns - leftCols);
        rightLonger = r > l;
        // 0.9.208 (the user: "8 proti 5 je veliký nepoměr"): three rows and about one and a half times (7 against 5 is none).
        return juce::jmax(l, r) - juce::jmin(l, r) >= 3 && 2 * juce::jmax(l, r) >= 3 * juce::jmin(l, r) - 1;
    };
    auto leftShorter = [&]
    {
        const int leftCols = leftColumnsNow();
        return rowsOf(left.size(), leftCols) < rowsOf(right.size(), columns - leftCols);
    };
    juce::String balanced;
    if (columns >= 2)
    {
        for (const int footage : { -36, -24, -12, 0 })
            if (!principalAt(footage)) takeLeft(footage, false);
        // Columns of very different lengths (the user: then the rule of the principals is only a helper): the
        // missing principals of 4', 2' and 1' are stood in for by flutes; a left part still much the longer
        // gives its reeds to the right, above the flues there.
        bool rightLonger = false;
        for (const int footage : { 12, 24, 36 })
            if (veryDifferent(rightLonger) && rightLonger && !principalAt(footage)) takeLeft(footage, true);
        // 0.9.207 (the user): still very different - a Nasard where the chorus has no Quinte 2 2/3' (1 1/3'), and
        // an Oboe where the division has no chorus reed.
        // Both may go when the parts are still very different after the flutes above (the user on Litomyšl's III.,
        // 5 against 8: "tam mohl jít nasard a oboe doleva") - each while the left is the shorter.
        const bool stillVeryDifferent = veryDifferent(rightLonger) && rightLonger;
        for (const int footage : { 19, 31 })
            if (stillVeryDifferent && leftShorter() && !principalAt(footage)) takeLeft(footage, true);
        if (stillVeryDifferent && leftShorter())
        {
            bool chorusReedThere = false;
            for (const auto& item : left) chorusReedThere = chorusReedThere || item.kind == StopKinds::chorusReed;
            if (!chorusReedThere)
                for (size_t i = 0; i < right.size(); ++i)
                    if (right[i].oboe && right[i].kind == StopKinds::soloReed)
                    {
                        substitutes.add(right[i].caption);
                        left.push_back(right[i]);
                        right.erase(right.begin() + (long)i);
                        break;
                    }
        }
        if (veryDifferent(rightLonger) && !rightLonger)
        {
            std::vector<Item> stay, reeds;
            for (const auto& item : left) (item.kind == StopKinds::chorusReed ? reeds : stay).push_back(item);
            if (!reeds.empty() && !stay.empty())
            {
                left = stay;
                right.insert(right.end(), reeds.begin(), reeds.end());
                balanced = "; the left part was much the longer - its " + juce::String((int)reeds.size()) + " reed(s) stand at the right";
            }
        }
        std::stable_sort(left.begin(), left.end(), before);
        std::stable_sort(right.begin(), right.end(), before);
    }
    const int leftColumns = leftColumnsNow();
    const int rightColumns = columns - leftColumns;
    const int height = juce::jmax(rowsOf(left.size(), leftColumns), rowsOf(right.size(), rightColumns));
    auto place = [&](const std::vector<Item>& part, int firstColumn, int over)
    {
        for (size_t i = 0; i < part.size(); ++i)
        {
            const int row = (int)i / over;
            cells[part[i].key] = { firstColumn + (int)i % over, fluesAtBottom ? height - 1 - row : row };
        }
    };
    if (leftColumns > 0) place(left, 0, leftColumns);
    if (rightColumns > 0) place(right, leftColumns, rightColumns);
    // What is no stop keeps its place among its like, under the stops with a free row between.
    if (!others.empty())
    {
        int firstRow = std::numeric_limits<int>::max(), next = 0;
        for (const auto& other : others) if (other.placed) firstRow = juce::jmin(firstRow, other.row);
        int lastUsed = height;
        for (const auto& other : others)
            if (other.placed) { cells[other.key] = { other.column, height + 1 + (other.row - firstRow) }; lastUsed = juce::jmax(lastUsed, height + 1 + (other.row - firstRow)); }
        for (const auto& other : others)
            if (!other.placed) { cells[other.key] = { next % columns, lastUsed + 1 + next / columns }; ++next; }
    }
    firstColumnCheckPending.erase(manual);
    juce::StringArray told;
    for (const auto* part : { &left, &right })
        for (const auto& item : *part) told.add(item.caption + " = " + StopKinds::nameOf(item.kind));
    CrashHandler::note("Grid of division " + juce::String(manual) + " ordered, the flues at the " + (fluesAtBottom ? "bottom" : "top") + ": "
        + juce::String((int)left.size()) + " button(s) over " + juce::String(leftColumns) + " column(s) at the left, " + juce::String((int)right.size()) + " over "
        + juce::String(rightColumns) + " at the right, " + juce::String(height) + " row(s)"
        + (substitutes.isEmpty() ? juce::String() : "; at the left in the place of a principal (or a chorus reed) that is not there: " + substitutes.joinIntoString(", "))
        + balanced + " - " + told.joinIntoString("; "));
    if (uiContainer != nullptr && uiViewport != nullptr) rebuildUI(*uiContainer, *uiViewport);
    if (stateChanged) stateChanged();
}

void Voicer::restoreGridBeforeOrdering(int manual)
{
    const auto kept = gridBeforeOrdering.find(manual);
    if (kept == gridBeforeOrdering.end()) return;
    stopCells[manual] = kept->second;
    gridBeforeOrdering.erase(kept);
    CrashHandler::note("Grid of division " + juce::String(manual) + ": as it was before the ordering");
    if (uiContainer != nullptr && uiViewport != nullptr) rebuildUI(*uiContainer, *uiViewport);
    if (stateChanged) stateChanged();
}

void Voicer::freeCellClicked(int manual, int column, int row, juce::Point<int> screenPosition)
{
    if (!arrangeMode) return;
    juce::PopupMenu menu;
    menu.addItem(1, "New stop folder here");
    // Ready-made stops the loaded folder trees hold but this division does not:
    // placed here whole (every perspective of theirs).
    std::vector<juce::String> ready;
    if (readyStopNames) ready = readyStopNames(manual);
    static constexpr int readyBase = 1000;
    if (!ready.empty())
    {
        juce::PopupMenu stops;
        for (size_t i = 0; i < ready.size(); ++i) stops.addItem(readyBase + (int)i, ready[i]);
        menu.addSubMenu("New stop here (from the loaded folders)", stops);
    }
    // The division's pooled items (stops and transmissions taken off its grid).
    std::vector<juce::String> pooled;
    if (auto found = hiddenStops.find(manual); found != hiddenStops.end())
        for (const auto& key : found->second)
        {
            Stop* stop = nullptr;
            int index = -1;
            if (!resolveItem(manual, key, stop, index)) continue;
            pooled.push_back(key);
            menu.addItem((int)pooled.size() + 1, "Place \"" + (index >= 0 ? transmissionLabel(stop, index) : stop->displayName()) + "\" here (from the pool)");
        }
    juce::Component::SafePointer<juce::Component> safeContainer(uiContainer.getComponent());
    // The target component gives the menu the window's interface size; the area then places it at the mouse.
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(uiContainer.getComponent())
            .withTargetScreenArea({ screenPosition.x, screenPosition.y, 1, 1 }),
        [this, safeContainer, manual, column, row, pooled, ready](int result)
        {
            if (safeContainer == nullptr || result <= 0 || !arrangeMode) return;
            // The arrange mode goes on (the owner adds the stop in place and rebuilds
            // the grid); only the drag state is dropped.
            if (result == 1)
            {
                dropStopReferences();
                if (newStopFolderRequest)
                    juce::MessageManager::callAsync([this, manual, column, row] { if (newStopFolderRequest) newStopFolderRequest(manual, column, row); });
                return;
            }
            if (result >= readyBase && result - readyBase < (int)ready.size())
            {
                const juce::String name = ready[(size_t)(result - readyBase)];
                dropStopReferences();
                if (newStopRequest)
                    juce::MessageManager::callAsync([this, manual, column, row, name] { if (newStopRequest) newStopRequest(manual, column, row, name); });
                return;
            }
            const size_t which = (size_t)(result - 2);
            if (which >= pooled.size()) return;
            stopCells[manual][pooled[which]] = { column, row };
            setStopHidden(manual, pooled[which], false);   // loads its samples again when it had none
            if (stateChanged) stateChanged();
            if (uiContainer != nullptr && uiViewport != nullptr) rebuildUI(*uiContainer, *uiViewport);
        });
}

void Voicer::removeItem(int manual, const juce::String& key)
{
    Stop* stop = nullptr;
    int index = -1;
    if (!resolveItem(manual, key, stop, index)) return;
    if (index >= 0) { removeTransmission(stop, index); return; }   // a transmission simply goes (rebuilds asynchronously)
    stopCells[manual].erase(key);
    hiddenStops[manual].erase(key);
    // The arrange mode stays: the owner removes the stop alone (nothing else is
    // reloaded) and rebuilds the grid; the drag state must not point at the row.
    resetDwell();
    lastHover.active = false;
    if (indentMarker != nullptr) indentMarker->setVisible(false);
    if (removeStopRequest)
    {
        Stop* leaving = stop;
        juce::MessageManager::callAsync([this, leaving] { if (removeStopRequest) removeStopRequest(leaving); });
    }
}

void Voicer::forgetStop(Stop* stop)
{
    if (stop == nullptr) return;
    forgetTransmissionCells(stop);
    if (scrollTarget == stop) scrollTarget = nullptr;
    resetDwell();
    lastHover.active = false;
}

void Voicer::dropStopReferences()
{
    scrollTarget = nullptr;
    resetDwell();
    lastHover.active = false;
    if (indentMarker != nullptr) indentMarker->setVisible(false);
}

void Voicer::dropItem(int manual, const juce::String& key, juce::Component* row, juce::Point<int> screenPosition, bool duplicate)
{
    if (row == nullptr || key.isEmpty() || uiContainer == nullptr || uiViewport == nullptr) return;
    // screenPosition is the centre of the dragged button (or of its travelling
    // copy); it decides the target cell - in any division, on either screen
    // (every cell lies in the container of its division's screen).
    const CompactCell* target = nullptr;
    const CompactCell* origin = nullptr;
    for (const auto& cell : compactCells)
    {
        auto* cellContainer = containerOf(cell.manual);
        if (cellContainer == nullptr) cellContainer = uiContainer;
        const auto centre = cellContainer->getLocalPoint(nullptr, screenPosition);
        if (cell.bounds.contains(centre)) target = &cell;
        if (cell.manual == manual && cell.key == key) origin = &cell;
    }
    // No cell there: any spot inside a division's column still counts - below
    // the last row the cell is computed from the grid's geometry (empty rows
    // above it are allowed), so an item can be put anywhere and stays there.
    CompactCell virtualCell;
    if (target == nullptr)
        for (int m = 0; m < SamplerEngine::maxManuals && target == nullptr; ++m)
        {
            const auto& geo = gridGeometry[(size_t)m];
            if (!geo.valid || geo.columns <= 0) continue;
            auto* cellContainer = containerOf(m);
            if (cellContainer == nullptr) cellContainer = uiContainer;
            const auto local = cellContainer->getLocalPoint(nullptr, screenPosition);
            const bool inColumns = local.x >= geo.x && local.x < geo.x + geo.columns * geo.drawWidth;
            if (!inColumns || local.y < geo.bottom) continue;
            virtualCell.key = {};
            virtualCell.manual = m;
            virtualCell.column = juce::jlimit(0, geo.columns - 1, (local.x - geo.x) / juce::jmax(1, geo.drawWidth));
            virtualCell.row = geo.rows + (local.y - geo.bottom) / juce::jmax(1, geo.cellHeight);
            target = &virtualCell;
        }
    auto rebuildLater = [this]
    {
        // After the mouse event has finished (the dragged row is destroyed by the
        // rebuild); this also snaps the row back when dropped outside the grid.
        juce::MessageManager::callAsync([this]
        {
            if (uiContainer != nullptr && uiViewport != nullptr) rebuildUI(*uiContainer, *uiViewport);
        });
    };
    // The dragged item: a stop of this division, or one of its transmissions.
    Stop* source = nullptr;
    int sourceIndex = -1;   // transmission index when the item is a transmission
    if (!resolveItem(manual, key, source, sourceIndex)) { rebuildLater(); return; }
    // Dropped on the open voicing of a stop folder, or armed by the rest-and-pull-down
    // gesture over any stop's button: the item is indented under that stop (this
    // comes before the cells: the band is no cell).
    // A copy (a new extension or transmission) dropped there is created straight
    // under that stop; a stop folder cannot be copied, so a dragged folder is no copy.
    hoverCopy = duplicate;
    StopRow* masterRow = indentTargetAt(manual, key, screenPosition);
    if (masterRow == nullptr && dwell.armed) masterRow = dwell.row.getComponent();
    else if (masterRow == nullptr)
    {
        // Dropped over another stop's button without the gesture: said in the log (0.8.210, the user's "the stop
        // folder is not made, the stop jumps back") - the drop then goes on to the cells as before.
        if (auto* over = dwellCandidateAt(manual, key, screenPosition))
            CrashHandler::note("Grid drop over the button of \"" + over->getStop()->name + "\" without the indent gesture (rest there until the orange bar shows, pull down onto it): no stop folder - the cells decide");
    }
    resetDwell();
    lastHover.active = false;
    if (masterRow != nullptr)
    {
        Stop* master = masterRow->getStop();
        if (indentMarker != nullptr) indentMarker->setVisible(false);
        if (duplicate)
        {
            // A new transmission of the stop into the master's division, indented under
            // the master at once (with the transposition and volume of a dragged transmission).
            const int shift = sourceIndex >= 0 ? source->transmissions[(size_t)sourceIndex].shift : 0;
            const int index = engine.addTransmission(source, master->primaryManual, shift);
            if (index >= 0)
            {
                std::vector<Stop::Transmission> list = source->transmissions;
                auto& t = list[(size_t)index];
                if (sourceIndex >= 0) t.db = source->transmissions[(size_t)sourceIndex].db;
                t.groupMaster = master->name;
                engine.replaceTransmissions(source, list);
                if (source->samplesUnloaded) engine.reloadStopSamples(source);   // a pooled stop must sound through it
                CrashHandler::note("Grid: new transmission of " + source->name + " (shift " + juce::String(shift)
                    + ") indented under \"" + master->name + "\" in division " + juce::String(master->primaryManual));
                master->voicingExpanded = true;   // the result in sight (0.8.238): the folder opens, the new transmission stands under it
            }
            if (stateChanged) stateChanged();
            rebuildLater();
            return;
        }
        if (sourceIndex < 0 && (!groupChildren(source).empty() || !groupChildTransmissions(source).empty()))
        {
            // A stop folder dropped under a stop: its items go under that stop and the
            // folder dissolves (one level only) - after a question, since an empty
            // folder is removed by it. "Cancel" leaves everything as it was.
            juce::StringArray names;
            for (auto* child : groupChildren(source)) names.add(child->displayName());
            for (const auto& [s, idx] : groupChildTransmissions(source)) names.add(transmissionLabel(s, idx));
            Stop* folder = source;
            juce::Component* parent = uiContainer != nullptr ? uiContainer->getTopLevelComponent() : nullptr;
            juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::QuestionIcon, "Merge stop folder",
                mergeFolderText(folder->name, folder->alias, !folder->container, names, master->displayName()), "Merge", "Cancel", parent,
                juce::ModalCallbackFunction::create([this, folder, master, manual, key, rebuildLater](int result)
                {
                    bool folderAlive = false, masterAlive = false;
                    for (auto* s : engine.getStops()) { if (s == folder) folderAlive = true; if (s == master) masterAlive = true; }
                    if (result == 0 || !folderAlive || !masterAlive) { rebuildLater(); return; }
                    // The folder's child transmissions move under the target (their division too when it differs).
                    for (const auto& [s, idx] : groupChildTransmissions(folder))
                    {
                        std::vector<Stop::Transmission> list = s->transmissions;
                        if (idx < 0 || idx >= (int)list.size()) continue;
                        const int oldManual = list[(size_t)idx].manual;
                        const bool moved = oldManual != master->primaryManual;
                        list[(size_t)idx].groupMaster = master->name;
                        list[(size_t)idx].manual = master->primaryManual;
                        engine.replaceTransmissions(s, list);
                        if (moved) moveTransmissionCell(s, idx, oldManual);   // 0.9.7: its cell follows it
                    }
                    stopCells[manual].erase(key);
                    hiddenStops[manual].erase(key);
                    if (master->primaryManual != manual)
                    {
                        retargetSavedStop(folder->name, manual, master->primaryManual);
                        for (auto* child : groupChildren(folder)) retargetSavedStop(child->name, manual, master->primaryManual);
                    }
                    if (stateChanged) stateChanged();
                    dropStopReferences();   // the arrange mode goes on; the owner merges in place and rebuilds the grid
                    if (mergeStopFolderRequest)
                        juce::MessageManager::callAsync([this, folder, master] { if (mergeStopFolderRequest) mergeStopFolderRequest(folder, master); });
                    else rebuildLater();
                }));
            return;
        }
        if (sourceIndex >= 0)
        {
            // A transmission: into the master's division when needed, then under the master.
            std::vector<Stop::Transmission> list = source->transmissions;
            auto& t = list[(size_t)sourceIndex];
            const int oldManual = t.manual;
            const bool moved = oldManual != master->primaryManual;
            t.manual = master->primaryManual;
            t.groupMaster = master->name;
            engine.replaceTransmissions(source, list);
            stopCells[manual].erase(key); hiddenStops[manual].erase(key);   // under the master now: no cell of its own
            juce::ignoreUnused(moved, oldManual);
            master->voicingExpanded = true;   // the result in sight (0.8.238)
            if (stateChanged) stateChanged();
            rebuildLater();
            return;
        }
        stopCells[manual].erase(key);
        hiddenStops[manual].erase(key);
        if (master->primaryManual != manual) retargetSavedStop(source->name, manual, master->primaryManual);
        dropStopReferences();   // the arrange mode goes on; the owner indents in place and rebuilds the grid
        if (indentStopRequest)
        {
            Stop* moving = source;
            juce::MessageManager::callAsync([this, moving, master] { if (indentStopRequest) indentStopRequest(moving, master); });
        }
        else rebuildLater();
        return;
    }
    if (indentMarker != nullptr) indentMarker->setVisible(false);
    if (target == nullptr) { rebuildLater(); return; }
    // A narrow window shows fewer columns than the stored layout has (the
    // rightmost columns are zipped into their neighbours). A drop then refers to
    // the columns and rows on the screen, so the stored cells of the divisions
    // concerned are rewritten to what is visible first; otherwise the dropped
    // item would land in the hidden wide layout and seem to jump back.
    for (const int m : { manual, target->manual })
        for (const auto& cell : compactCells)
            if (cell.manual == m && cell.key.isNotEmpty()) stopCells[m][cell.key] = { cell.column, cell.row };
    const std::pair<int, int> cell{ target->column, target->row };
    const bool cellFree = target->key.isEmpty();
    CrashHandler::note("Grid drop: " + key + " from division " + juce::String(manual) + " at screen " + screenPosition.toString()
        + " -> division " + juce::String(target->manual) + " cell " + juce::String(cell.first) + "," + juce::String(cell.second)
        + (target == &virtualCell ? " (below the last row)" : cellFree ? " (free)" : " (occupied by " + target->key + ")") + (duplicate ? ", a copy" : ""));

    // A stop folder's child dropped on a cell leaves the folder and takes the cell.
    if (!duplicate && sourceIndex >= 0 && source->transmissions[(size_t)sourceIndex].groupMaster.isNotEmpty())
    {
        std::vector<Stop::Transmission> list = source->transmissions;
        auto& t = list[(size_t)sourceIndex];
        const int oldManual = t.manual;
        const bool moved = oldManual != target->manual;
        t.groupMaster.clear();
        t.manual = target->manual;
        engine.replaceTransmissions(source, list);
        if (moved) { stopCells[oldManual].erase(key); hiddenStops[oldManual].erase(key); }   // 0.9.7: it takes the cell it was dropped on in the new division
        if (cellFree) stopCells[target->manual][key] = cell;
        if (stateChanged) stateChanged();
        rebuildLater();
        return;
    }
    if (!duplicate && sourceIndex < 0 && source->groupMaster.isNotEmpty() && target->manual == manual)
    {
        if (cellFree) stopCells[manual][key] = cell;
        hiddenStops[manual].erase(key);
        dropStopReferences();   // the arrange mode goes on; the owner un-indents in place and rebuilds the grid
        if (outdentStopRequest)
        {
            Stop* leaving = source;
            juce::MessageManager::callAsync([this, leaving] { if (outdentStopRequest) outdentStopRequest(leaving); });
        }
        else rebuildLater();
        return;
    }

    if (duplicate)
    {
        // A copy: a new transmission of the stop into the target division (its own
        // division included), with the transposition of a dragged transmission.
        const int shift = sourceIndex >= 0 ? source->transmissions[(size_t)sourceIndex].shift : 0;
        const int index = engine.addTransmission(source, target->manual, shift);
        if (index < 0 && source->noiseButton != 0)   // 0.9.131: said, not silent
            CrashHandler::note("Grid: no transmission of \"" + source->name + "\" - the button of a noise has none (move the button itself where you want it)");
        if (index >= 0)
        {
            if (sourceIndex >= 0)
            {
                const juce::ScopedLock lock(engine.getLock());
                source->transmissions[(size_t)index].db = source->transmissions[(size_t)sourceIndex].db;
            }
            if (source->samplesUnloaded) engine.reloadStopSamples(source);   // a pooled stop must sound through it
            if (cellFree) stopCells[target->manual][transmissionKey(source, index)] = cell;
        }
        if (stateChanged) stateChanged();
        rebuildLater();
        return;
    }
    if (target->manual == manual)
    {
        if (target->key != key)
        {
            auto& cells = stopCells[manual];
            // An occupied cell swaps: the other item takes the dragged item's old cell.
            if (target->key.isNotEmpty() && origin != nullptr)
                cells[target->key] = { origin->column, origin->row };
            cells[key] = cell;
        }
        rebuildLater();
        return;
    }
    // Another division.
    if (sourceIndex >= 0)
    {
        // A transmission moves: the same one made in the new division, the old one removed.
        const auto old = source->transmissions[(size_t)sourceIndex];
        const int index = engine.addTransmission(source, target->manual, old.shift);
        if (index >= 0)
        {
            {
                const juce::ScopedLock lock(engine.getLock());
                auto& moved = source->transmissions[(size_t)index];
                moved.db = old.db; moved.keyDb = old.keyDb; moved.keyTone = old.keyTone; moved.attackKeyMs = old.attackKeyMs; moved.attackChiffOff = old.attackChiffOff; moved.alias = old.alias; moved.showFootage = old.showFootage;
            }
            removeTransmission(source, sourceIndex);   // rebuilds asynchronously; later indices move down
            const int newIndex = index > sourceIndex ? index - 1 : index;
            if (cellFree) stopCells[target->manual][transmissionKey(source, newIndex)] = cell;
            if (old.enabled) engine.setTransmissionEnabled(source, newIndex, true);
        }
        if (stateChanged) stateChanged();
        rebuildLater();
        return;
    }
    // A stop moves house: its grid cell and saved voicing go with it, the owner
    // moves its table row and reloads both divisions.
    stopCells[manual].erase(key);
    hiddenStops[manual].erase(key);
    // The cell waits for the owner (0.8.230): the stop may take another name in the
    // target division ("Principal8 (2)" when the name is taken there), and a cell
    // written under the old name overwrote the cell of the target's own stop of that
    // name. The owner names the stop, then stopMovedToDivision() places the cell and
    // retargets the saved state (the children too).
    pendingMoveCell = cellFree ? std::optional<std::pair<int, int>>(cell) : std::nullopt;
    // The arrange mode goes on (0.8.153): the owner moves the stop in place and
    // rebuilds the grid - the exit dated from the days the move reloaded both
    // divisions, and the user arranging several stops lost the mode at each.
    dropStopReferences();
    if (moveStopRequest)
    {
        Stop* moving = source;
        const int destination = target->manual;
        juce::MessageManager::callAsync([this, moving, destination] { if (moveStopRequest) moveStopRequest(moving, destination); });
    }
    else rebuildLater();
}

juce::String Voicer::mergeFolderText(const juce::String& folderName, const juce::String& folderAlias, bool folderHasPipes,
    const juce::StringArray& children, const juce::String& targetName)
{
    const juce::String button = "\"" + folderName + "\"" + (folderAlias.isNotEmpty() ? " (alias \"" + folderAlias + "\")" : juce::String());
    juce::String text = button + " is a stop folder with " + juce::String(children.size()) + " item(s):\n  " + children.joinIntoString("\n  ")
        + "\n\nIndented under \"" + targetName + "\", these become children of \"" + targetName + "\" and the folder dissolves (folders have one level only).\n";
    if (folderHasPipes)
        text << "\"" << folderName << "\" keeps its own pipes and becomes a child of \"" << targetName << "\" as well.";
    else
        text << "The folder button " << button << " has no pipes of its own and would be left with nothing: it is removed.";
    text << "\n\nMerge?";
    return text;
}

void Voicer::stopMovedToDivision(int from, const juce::String& oldName, int to, const juce::String& newName, bool takesDroppedCell)
{
    const juce::String oldPrefix = "tr:" + juce::String(from) + ":" + oldName, newPrefix = "tr:" + juce::String(to) + ":" + newName;
    auto renamedKey = [&](const juce::String& key) -> juce::String
    {
        if (key == oldPrefix) return newPrefix;
        if (key.startsWith(oldPrefix + "#")) return newPrefix + key.substring(oldPrefix.length());
        return {};
    };
    for (auto& division : stopCells)
    {
        std::vector<std::pair<juce::String, std::pair<int, int>>> moved;
        for (const auto& cell : division.second) if (renamedKey(cell.first).isNotEmpty()) moved.push_back(cell);
        for (const auto& [key, cell] : moved) { division.second.erase(key); division.second[renamedKey(key)] = cell; }
    }
    for (auto& division : hiddenStops)
    {
        std::vector<juce::String> moved;
        for (const auto& key : division.second) if (renamedKey(key).isNotEmpty()) moved.push_back(key);
        for (const auto& key : moved) { division.second.erase(key); division.second.insert(renamedKey(key)); }
    }
    if (takesDroppedCell && pendingMoveCell.has_value())
    {
        stopCells[to][newName] = *pendingMoveCell;
        pendingMoveCell.reset();
    }
    // One retarget per stop: the saved state of (oldName, from) is read as (newName, to).
    stateRetargets.erase(std::remove_if(stateRetargets.begin(), stateRetargets.end(),
        [&](const StateRetarget& r) { return r.name == oldName && r.from == from; }), stateRetargets.end());
    stateRetargets.push_back({ oldName, from, to, newName == oldName ? juce::String() : newName });
}

juce::String Voicer::transmissionKey(const Stop* stop, int index)
{
    // Distinct from any stop name of the receiving division. 0.9.7: "#<id>" - the
    // transmission's permanent id, so the key survives moves and removals (the
    // ordinal keys of older states are translated at load, see loadState).
    if (stop == nullptr || index < 0 || index >= (int)stop->transmissions.size()) return {};
    const int id = stop->transmissions[(size_t)index].id;
    if (id > 0) return "tr:" + juce::String(stop->primaryManual) + ":" + stop->name + "#" + juce::String(id);
    const int ordinal = juce::jmax(0, stop->transmissionOrdinal(index));   // not assigned yet (never after the engine took the list)
    return "tr:" + juce::String(stop->primaryManual) + ":" + stop->name + (ordinal > 0 ? "#" + juce::String(ordinal) : juce::String());
}

juce::String Voicer::transmissionLabel(const Stop* stop, int index)
{
    if (stop == nullptr) return {};
    if (index < 0 || index >= (int)stop->transmissions.size()) return stop->displayName() + " (Trsm.)";
    // One caption for the button, the Stop List rows and the dump (the alias rule lives there).
    return SamplerEngine::transmissionCaption(stop, stop->transmissions[(size_t)index]);
}

void Voicer::removeTransmission(Stop* stop, int index)
{
    if (stop == nullptr || index < 0 || index >= (int)stop->transmissions.size()) return;
    const int targetManual = stop->transmissions[(size_t)index].manual;
    // Its grid cell and pool entry in the target division go with it; the other
    // transmissions keep their keys (0.9.7: the key is the permanent id, no shifting).
    const auto key = transmissionKey(stop, index);
    stopCells[targetManual].erase(key);
    hiddenStops[targetManual].erase(key);
    engine.removeTransmission(stop, index);   // switches it off first (pipes released properly)
    // Callers may sit inside a control of the current UI: rebuild afterwards.
    juce::MessageManager::callAsync([this]
    {
        if (uiContainer != nullptr && uiViewport != nullptr) rebuildUI(*uiContainer, *uiViewport);
    });
    if (stateChanged) stateChanged();
}

bool Voicer::isStopHidden(int manual, const juce::String& name) const
{
    const auto it = hiddenStops.find(manual);
    return it != hiddenStops.end() && it->second.count(name) != 0;
}

void Voicer::setStopHidden(int manual, const juce::String& name, bool hidden)
{
    auto& pool = hiddenStops[manual];
    if (hidden) pool.insert(name); else pool.erase(name);
    // RAM: a pooled stop without transmissions releases its samples; a stop put
    // back on the grid loads them again. Stops with transmissions stay loaded
    // because their transmissions keep sounding.
    for (auto* stop : engine.getStops())
    {
        if (stop->primaryManual != manual || stop->name != name) continue;
        if (stop->tremmedManual >= 0) continue;   // 0.9.150: a recording's place in the memory is its own button's business
        if (hidden && stop->transmissions.empty()) engine.unloadStopSamples(stop);
        else if (!hidden && stop->samplesUnloaded) engine.reloadStopSamples(stop);
    }
    // Keep the loaders informed for future folder loads.
    std::map<int, std::set<juce::String>> pooled;
    for (const auto& division : hiddenStops)
        for (const auto& pooledName : division.second)
        {
            bool hasTransmissions = false;
            for (auto* stop : engine.getStops())
                if (stop->primaryManual == division.first && stop->name == pooledName && !stop->transmissions.empty())
                    hasTransmissions = true;
            if (!hasTransmissions && !pooledName.startsWith("tr:")) pooled[division.first].insert(pooledName);
        }
    engine.setPooledStopNames(std::move(pooled));
    if (uiContainer != nullptr && uiViewport != nullptr) rebuildUI(*uiContainer, *uiViewport);
    if (stateChanged) stateChanged();
}

juce::var Voicer::createState() const
{
    juce::DynamicObject::Ptr root = new juce::DynamicObject();
    juce::Array<juce::var> stopsArray;

    for (auto* stop : engine.getStops())
    {
        juce::DynamicObject::Ptr stopObj = new juce::DynamicObject();
        stopObj->setProperty(juce::Identifier("name"), stop->name);
        stopObj->setProperty("perspective", stop->perspective);
        stopObj->setProperty("alias", stop->alias);
        if (!stop->showRankCount) stopObj->setProperty("showRankCount", false);   // a stop folder's "[II]" switched off (0.8.146)
        if (!stop->showFootage) stopObj->setProperty("showFootage", false);       // 0.9.153: the button without a footage
        if (!stop->folderRowOn) stopObj->setProperty("folderRowOff", true);       // 0.9.161: a stop folder's row switched off (its own switch)
        if (stop->oneShotManual >= 0) stopObj->setProperty("oneShot", stop->oneShotManual == 1);   // 0.9.118: the row's One-shot switch (it was in the Save Voicing file alone)
        if (stop->releaseCrossfade != 1.0f) stopObj->setProperty("releaseCrossfade", (double)stop->releaseCrossfade);   // 0.9.118: the row's Release xfade
        stopObj->setProperty(juce::Identifier("globalDb"), stop->db);
        stopObj->setProperty(juce::Identifier("gainDb"), stop->gainDb);
        stopObj->setProperty(juce::Identifier("attackMs"), stop->attackMs);
        stopObj->setProperty(juce::Identifier("attackFadeoutMs"), stop->attackFadeoutMs);
        if (stop->attackDelayMs > 0.0f) stopObj->setProperty("attackDelayMs", (double)stop->attackDelayMs);   // 0.9.77
        stopObj->setProperty("randomPitchErrorCents", stop->randomPitchErrorCents);
        stopObj->setProperty("formantFollowPct", juce::roundToInt(stop->formantFollow * 100.0f));
        // Undulation is saved only when the user set it; otherwise the value the
        // loader detects from the samples applies (also to celestes recognised later).
        if (stop->undulationManual)
        {
            stopObj->setProperty("undulationBeats", stop->undulationBeats);
            stopObj->setProperty("undulationManual", true);
        }
        stopObj->setProperty(juce::Identifier("primaryManual"), stop->primaryManual);
        stopObj->setProperty("transmissions", transmissionsToVar(stop));
        if (stop->nextTransmissionId > 0) stopObj->setProperty("nextTransmissionId", stop->nextTransmissionId);   // 0.9.7: ids are never reused
        juce::Array<juce::var> ranks;
        auto addRankState = [&ranks](const Stop* rank)
        {
            juce::DynamicObject::Ptr state = new juce::DynamicObject();
            state->setProperty("perspective", rank->perspective);
            state->setProperty("enabled", rank->rankEnabled);
            ranks.add(juce::var(state.get()));
        };
        addRankState(stop);
        for (const auto& rank : stop->ranks) addRankState(rank.get());
        stopObj->setProperty("ranks", ranks);

        juce::DynamicObject::Ptr perNoteObj = new juce::DynamicObject();
        juce::DynamicObject::Ptr perNoteToneObj = new juce::DynamicObject();
        for (const int note : stop->voicedNotes())
        {
            perNoteObj->setProperty(juce::Identifier(juce::String(note)), stop->getNoteDb(note));
            perNoteToneObj->setProperty(juce::Identifier(juce::String(note)), stop->getNoteToneDb(note));
        }
        stopObj->setProperty(juce::Identifier("perNoteDb"), juce::var(perNoteObj.get()));
        stopObj->setProperty("perNoteTone", juce::var(perNoteToneObj.get()));
        if (stop->anyNoteAttack())   // 0.9.79 (#228): "Attack per key", the non-zero keys only
        {
            auto attackObj = std::make_unique<juce::DynamicObject>();
            for (int note = 0; note < 128; ++note)
                if (stop->getNoteAttackMs(note) != 0.0f) attackObj->setProperty(juce::Identifier(juce::String(note)), (double)stop->getNoteAttackMs(note));
            stopObj->setProperty("perNoteAttackMs", juce::var(attackObj.release()));
        }
        if (stop->attackChiffOff.any()) stopObj->setProperty("attackChiffOff", Stop::keyListOf(stop->attackChiffOff));   // 0.9.214
        if (!stop->attackRandomize) stopObj->setProperty("attackRandomize", false);
        {
            juce::Array<juce::var> off;
            for (int pipe = 0; pipe < 128; ++pipe) if (stop->pipeDisabled.test((size_t)pipe)) off.add(pipe);
            if (!off.isEmpty()) stopObj->setProperty("disabledPipes", off);
        }
        {
            // Velocity layers ("_NNN" files) switched off in the voicing, by their maxVelocity; 128 = the plain files.
            juce::Array<juce::var> off;
            for (int v = 1; v < 128; ++v) if (stop->velocityLayerDisabled.test((size_t)v)) off.add(v);
            if (stop->plainLayerDisabled()) off.add(128);
            if (!off.isEmpty()) stopObj->setProperty("disabledVelocityLayers", off);
        }
        stopsArray.add(juce::var(stopObj.get()));
    }
    // The stops of the loaded state the engine does not hold: their entries go
    // back unchanged (a stop that exists now wins over its kept entry).
    for (const auto& kept : retainedStopStates)
    {
        const auto name = kept.getProperty("name", "").toString();
        const int manual = (int)kept.getProperty("primaryManual", 0);
        bool present = false;
        for (auto* stop : engine.getStops())
            if (stop->name == name && stop->primaryManual == manual) { present = true; break; }
        if (!present) stopsArray.add(kept);
    }
    root->setProperty(juce::Identifier("stops"), stopsArray);
    // Grid cells of the stops per division (arranged by dragging): "column,row".
    juce::DynamicObject::Ptr gridObj = new juce::DynamicObject();
    for (const auto& division : stopCells)
    {
        if (division.second.empty()) continue;
        juce::DynamicObject::Ptr cellsObj = new juce::DynamicObject();
        for (const auto& cell : division.second)
            cellsObj->setProperty(juce::Identifier(cell.first),
                juce::String(cell.second.first) + "," + juce::String(cell.second.second));
        gridObj->setProperty(juce::Identifier(juce::String(division.first)), juce::var(cellsObj.get()));
    }
    root->setProperty("stopGrid", juce::var(gridObj.get()));
    // 0.9.4: the columns each division's cells were laid out over (the one-column relayout
    // rule at the next load applies only to cells made with a single column).
    juce::DynamicObject::Ptr columnsObj = new juce::DynamicObject();
    for (const auto& division : stopCells)
    {
        if (division.second.empty() || division.first < 0 || division.first >= SamplerEngine::maxManuals) continue;
        int columns = placementColumnsSeen[division.first];
        if (columns <= 0) { const auto saved = savedGridColumns.find(division.first); columns = saved != savedGridColumns.end() ? saved->second : 0; }
        if (columns > 0) columnsObj->setProperty(juce::Identifier(juce::String(division.first)), columns);
    }
    root->setProperty("stopGridColumns", juce::var(columnsObj.get()));
    {   // 0.9.79 (#233): the couplers' cells per division {division: {coupler id: "col,row"}}
        juce::DynamicObject::Ptr couplersObj = new juce::DynamicObject();
        for (const auto& division : couplerCells)
        {
            if (division.second.empty()) continue;
            juce::DynamicObject::Ptr cellsObj = new juce::DynamicObject();
            for (const auto& cell : division.second)
                cellsObj->setProperty(juce::Identifier(cell.first), juce::String(cell.second.first) + "," + juce::String(cell.second.second));
            couplersObj->setProperty(juce::Identifier(juce::String(division.first)), juce::var(cellsObj.get()));
        }
        root->setProperty("couplerGrid", juce::var(couplersObj.get()));
    }
    // Stops taken off the grid ("stop pool") per division.
    juce::DynamicObject::Ptr poolObj = new juce::DynamicObject();
    for (const auto& division : hiddenStops)
    {
        if (division.second.empty()) continue;
        juce::Array<juce::var> names;
        for (const auto& name : division.second) names.add(name);
        poolObj->setProperty(juce::Identifier(juce::String(division.first)), names);
    }
    root->setProperty("stopPool", juce::var(poolObj.get()));
    return juce::var(root.get());
}

void Voicer::saveState(const juce::File& file)
{
    file.replaceWithText(juce::JSON::toString(createState(), true));
}

namespace
{
    // 0.9.7: a state saved before the permanent transmission ids. Every transmission without an
    // "id" gets one (in list order, from the stop's counter), and the grid/pool keys of those
    // transmissions - "tr:<home>:<name>" for the first one into a division, "#<ordinal>" for the
    // next - become "#<id>". Done once; the next save writes the ids.
    void migrateTransmissionIds(juce::var& parsed)
    {
        auto* stops = parsed.getProperty("stops", juce::var()).getArray();
        if (stops == nullptr) return;
        std::map<int, std::map<juce::String, juce::String>> renames;   // receiving division -> old key -> new key
        int assigned = 0;
        for (auto& stopVar : *stops)
        {
            auto* obj = stopVar.getDynamicObject();
            if (obj == nullptr) continue;
            auto* list = obj->getProperty("transmissions").getArray();
            if (list == nullptr) continue;
            bool missing = false;
            int next = (int)obj->getProperty("nextTransmissionId");
            for (const auto& t : *list) { const int id = (int)t.getProperty("id", 0); if (id <= 0) missing = true; next = juce::jmax(next, id); }
            if (!missing) continue;
            const int home = (int)obj->getProperty("primaryManual");
            const juce::String prefix = "tr:" + juce::String(home) + ":" + obj->getProperty("name").toString();
            std::array<int, SamplerEngine::maxManuals> ordinals{};
            for (auto& t : *list)
            {
                auto* tObj = t.getDynamicObject();
                if (tObj == nullptr) continue;
                const int manual = juce::jlimit(0, SamplerEngine::maxManuals - 1, (int)tObj->getProperty("manual"));
                const int ordinal = ordinals[(size_t)manual]++;
                int id = (int)tObj->getProperty("id");
                if (id <= 0) { id = ++next; tObj->setProperty("id", id); ++assigned; }
                renames[manual][prefix + (ordinal > 0 ? "#" + juce::String(ordinal) : juce::String())] = prefix + "#" + juce::String(id);
            }
            obj->setProperty("nextTransmissionId", next);
        }
        if (assigned == 0) return;
        if (auto* grid = parsed.getProperty("stopGrid", juce::var()).getDynamicObject())
        {
            std::vector<std::pair<juce::Identifier, juce::var>> replaced;
            for (const auto& division : grid->getProperties())
            {
                const auto byDivision = renames.find(division.name.toString().getIntValue());
                auto* cells = division.value.getDynamicObject();
                if (byDivision == renames.end() || cells == nullptr) continue;
                juce::DynamicObject::Ptr fresh = new juce::DynamicObject();
                for (const auto& cell : cells->getProperties())
                {
                    const auto renamed = byDivision->second.find(cell.name.toString());
                    fresh->setProperty(renamed != byDivision->second.end() ? juce::Identifier(renamed->second) : cell.name, cell.value);
                }
                replaced.push_back({ division.name, juce::var(fresh.get()) });
            }
            for (const auto& [name, value] : replaced) grid->setProperty(name, value);
        }
        if (auto* pool = parsed.getProperty("stopPool", juce::var()).getDynamicObject())
        {
            std::vector<std::pair<juce::Identifier, juce::var>> replaced;
            for (const auto& division : pool->getProperties())
            {
                const auto byDivision = renames.find(division.name.toString().getIntValue());
                auto* names = division.value.getArray();
                if (byDivision == renames.end() || names == nullptr) continue;
                juce::Array<juce::var> fresh;
                for (const auto& name : *names)
                {
                    const auto renamed = byDivision->second.find(name.toString());
                    fresh.add(renamed != byDivision->second.end() ? juce::var(renamed->second) : name);
                }
                replaced.push_back({ division.name, juce::var(fresh) });
            }
            for (const auto& [name, value] : replaced) pool->setProperty(name, value);
        }
        CrashHandler::note("Transmission ids assigned to a state saved without them: " + juce::String(assigned) + " transmission(s); the grid and pool keys follow");
    }
}

void Voicer::loadState(const juce::File& file)
{
    if (!file.existsAsFile()) return;

    auto text = file.loadFileAsString();
    auto parsed = juce::JSON::parse(text);
    if (!parsed.isObject()) return;
    migrateTransmissionIds(parsed);   // 0.9.7
    // 0.9.79 (#233): the couplers' cells (absent in older files: the couplers take the first free cells in order).
    couplerCells.clear();
    if (auto* couplersObj = parsed.getProperty("couplerGrid", juce::var()).getDynamicObject())
        for (const auto& division : couplersObj->getProperties())
            if (auto* cellsObj = division.value.getDynamicObject())
                for (const auto& cell : cellsObj->getProperties())
                {
                    const auto text = cell.value.toString();
                    const int column = text.upToFirstOccurrenceOf(",", false, false).getIntValue();
                    const int row = text.fromFirstOccurrenceOf(",", false, false).getIntValue();
                    if (column >= 0 && row >= 0) couplerCells[division.name.toString().getIntValue()][cell.name.toString()] = { column, row };
                }

    if (auto* gridObj = parsed.getProperty("stopGrid", juce::var()).getDynamicObject())
    {
        stopCells.clear();
        gridBeforeOrdering.clear();   // 0.9.205: the step back of "Stop order" belongs to the organ it was made in
        savedGridColumns.clear();
        firstColumnCheckPending.clear();
        if (auto* columnsObj = parsed.getProperty("stopGridColumns", juce::var()).getDynamicObject())   // 0.9.4
            for (const auto& division : columnsObj->getProperties())
                savedGridColumns[division.name.toString().getIntValue()] = (int)division.value;
        for (const auto& division : gridObj->getProperties())
        {
            firstColumnCheckPending.insert(division.name.toString().getIntValue());
            auto& cells = stopCells[division.name.toString().getIntValue()];
            if (auto* cellsObj = division.value.getDynamicObject())
                for (const auto& cell : cellsObj->getProperties())
                {
                    const auto parts = juce::StringArray::fromTokens(cell.value.toString(), ",", "");
                    if (parts.size() == 2)
                        cells[cell.name.toString()] = { parts[0].getIntValue(), parts[1].getIntValue() };
                }
        }
        // Callers usually rebuild the UI before loading the state; lay the
        // stops out again in the loaded order once this call has finished.
        if (uiContainer != nullptr && uiViewport != nullptr)
            juce::MessageManager::callAsync([this]
            {
                if (uiContainer != nullptr && uiViewport != nullptr) rebuildUI(*uiContainer, *uiViewport);
            });
    }

    if (auto* poolObj = parsed.getProperty("stopPool", juce::var()).getDynamicObject())
    {
        hiddenStops.clear();
        for (const auto& division : poolObj->getProperties())
            if (auto* array = division.value.getArray())
                for (const auto& name : *array)
                    hiddenStops[division.name.toString().getIntValue()].insert(name.toString());
    }
    // Pooled stops without transmissions are not loaded into RAM at all. The
    // transmission masks come from this state too (the stops may not exist yet).
    {
        std::map<int, std::set<juce::String>> pooled;
        if (auto* stopsInState = parsed.getProperty("stops", juce::var()).getArray())
            for (const auto& stopVar : *stopsInState)
            {
                const auto name = stopVar.getProperty("name", "").toString();
                const int manual = juce::jlimit(0, SamplerEngine::maxManuals - 1, (int)stopVar.getProperty("primaryManual", 0));
                if (transmissionsFromVar(stopVar, manual).empty() && isStopHidden(manual, name)) pooled[manual].insert(name);
            }
        engine.setPooledStopNames(std::move(pooled));
    }

    auto stopsArray = parsed.getProperty(juce::Identifier("stops"), juce::var());
    if (!stopsArray.isArray()) return;
    // Stops moved between divisions since the state was saved: their saved
    // entries are read as belonging to the new division (once).
    const std::vector<StateRetarget> retargets = std::move(stateRetargets);
    stateRetargets.clear();
    retainedStopStates.clear();
    juce::StringArray retainedNames;

    for (const auto& stopVar : *stopsArray.getArray())
    {
        if (!stopVar.isObject()) continue;
        auto stopObj = stopVar.getDynamicObject();
        if (!stopObj) continue;

        juce::String name;
        if (stopObj->hasProperty(juce::Identifier("name")))
            name = stopObj->getProperty(juce::Identifier("name")).toString();
        const auto savedPerspective = stopObj->hasProperty("perspective")
            ? canonicalPerspectiveName(stopObj->getProperty("perspective").toString()) : juce::String();

        double globalDb = 0.0;
        if (stopObj->hasProperty(juce::Identifier("globalDb")))
            globalDb = stopObj->getProperty(juce::Identifier("globalDb"));

        double gainDb = 0.0;
        if (stopObj->hasProperty(juce::Identifier("gainDb")))
            gainDb = stopObj->getProperty(juce::Identifier("gainDb"));

        double attackMs = 0.0;
        if (stopObj->hasProperty(juce::Identifier("attackMs")))
            attackMs = stopObj->getProperty(juce::Identifier("attackMs"));

        double attackFadeoutMs = 0.0;
        if (stopObj->hasProperty(juce::Identifier("attackFadeoutMs")))
            attackFadeoutMs = stopObj->getProperty(juce::Identifier("attackFadeoutMs"));
        const float randomPitchErrorCents = stopObj->hasProperty("randomPitchErrorCents")
            ? (float)(double)stopObj->getProperty("randomPitchErrorCents") : 4.0f;
        int legacyMask = stopObj->hasProperty(juce::Identifier("manualMask"))
            ? (int)stopObj->getProperty(juce::Identifier("manualMask")) : 1;
        int primaryManual = stopObj->hasProperty(juce::Identifier("primaryManual"))
            ? (int)stopObj->getProperty(juce::Identifier("primaryManual"))
            : [legacyMask]
              {
                  for (int i = 0; i < SamplerEngine::maxManuals; ++i)
                      if ((legacyMask & (1 << i)) != 0) return i;
                  return 0;
              }();
        for (const auto& retarget : retargets)
            if (retarget.name == name && retarget.from == primaryManual)
            {
                primaryManual = retarget.to;
                if (retarget.newName.isNotEmpty()) name = retarget.newName;   // renamed on the move (0.8.230)
                break;
            }
        juce::DynamicObject::Ptr perNoteObj = nullptr;
        if (stopObj->hasProperty(juce::Identifier("perNoteDb")))
        {
            auto perNoteVar = stopObj->getProperty(juce::Identifier("perNoteDb"));
            if (perNoteVar.isObject())
                perNoteObj = perNoteVar.getDynamicObject();
        }

        // The stop the entry belongs to: by name and division; among several of
        // that name the one of the saved primary perspective, else any - the
        // primary perspective may have changed since the save, the voicing and
        // the transmissions are still this stop's.
        Stop* matchedStop = nullptr;
        {
            const int wantedManual = juce::jlimit(0, SamplerEngine::maxManuals - 1, primaryManual);
            Stop* byName = nullptr;
            for (auto* stop : engine.getStops())
                if (stop->name == name && stop->primaryManual == wantedManual)
                {
                    if (savedPerspective.isEmpty() || stop->perspective.equalsIgnoreCase(savedPerspective)) { matchedStop = stop; break; }
                    if (byName == nullptr) byName = stop;
                }
            if (matchedStop == nullptr) matchedStop = byName;
        }
        bool matched = false;
        for (auto* stop : engine.getStops())
        {
            if (stop == matchedStop)
            {
                matched = true;
                stop->setDb((float)globalDb);
                stop->gainDb = (float)gainDb;
                stop->attackMs = (float)attackMs;
                stop->attackFadeoutMs = (float)attackFadeoutMs;
                stop->attackDelayMs = stopObj->hasProperty("attackDelayMs") ? juce::jlimit(0.0f, 500.0f, (float)(double)stopObj->getProperty("attackDelayMs")) : 0.0f;   // 0.9.77
                stop->alias = stopObj->getProperty("alias").toString();
                stop->showRankCount = !stopObj->hasProperty("showRankCount") || (bool)stopObj->getProperty("showRankCount");
                stop->showFootage = !stopObj->hasProperty("showFootage") || (bool)stopObj->getProperty("showFootage");   // 0.9.153
                engine.setFolderRowOn(stop, !(bool)stopObj->getProperty("folderRowOff"));   // 0.9.161 (absent = on: in an older file every row sounds with its folder)
                {   // 0.9.118: the row's One-shot switch and Release xfade (absent = by the patterns / x1)
                    const int oneShot = stopObj->hasProperty("oneShot") ? ((bool)stopObj->getProperty("oneShot") ? 1 : 0) : -1;
                    if (oneShot != stop->oneShotManual) engine.setStopOneShot(stop, oneShot);
                    engine.setStopReleaseCrossfade(stop, stopObj->hasProperty("releaseCrossfade") ? (float)(double)stopObj->getProperty("releaseCrossfade") : 1.0f);
                }
                engine.setStopRandomPitchError(stop, randomPitchErrorCents, true);
                // The formant share of the filled pipes: set before any copy is built (no rebuild here).
                {
                    juce::ScopedLock sl(engine.getLock());
                    stop->formantFollow = juce::jlimit(0.0f, 1.0f, stopObj->hasProperty("formantFollowPct")
                        ? (float)(double)stopObj->getProperty("formantFollowPct") / 100.0f : SamplerEngine::defaultFormantFollow);
                }
                // A saved undulation overrides the detected one only when the user set
                // it ("undulationManual"); older states saved every value, so a saved
                // 0 from them is taken as "automatic" and the detection stays.
                if (stopObj->hasProperty("undulationBeats"))
                {
                    const float saved = (float)(double)stopObj->getProperty("undulationBeats");
                    const bool manual = (bool)stopObj->getProperty("undulationManual") || std::abs(saved) > 1.0e-3f;
                    if (manual)
                    {
                        stop->undulationManual = true;
                        engine.setStopUndulation(stop, saved);
                    }
                }
                stop->nextTransmissionId = juce::jmax(stop->nextTransmissionId, (int)stopObj->getProperty("nextTransmissionId"));   // 0.9.7
                engine.replaceTransmissions(stop, transmissionsFromVar(stopVar, stop->primaryManual));
                // Loading a folder/state always starts with a compact stop list, the
                // per-key rows folded too (0.9.118: what is unfolded is not saved).
                stop->voicingExpanded = false;
                stop->volumeKeysExpanded = false;
                stop->toneKeysExpanded = false;
                const auto ranks = stopObj->hasProperty("ranks")
                    ? stopObj->getProperty("ranks") : juce::var();
                if (ranks.isArray())
                    for (const auto& state : *ranks.getArray())
                    {
                        const auto perspective = canonicalPerspectiveName(
                            state.getProperty("perspective", "").toString());
                        auto apply = [&](Stop* rank)
                        {
                            if (rank->perspective.equalsIgnoreCase(perspective))
                                rank->rankEnabled = state.getProperty("enabled", true);
                        };
                        apply(stop);
                        for (auto& rank : stop->ranks) apply(rank.get());
                    }
                if (perNoteObj)
                {
                    for (const auto& prop : perNoteObj->getProperties())
                    {
                        int note = prop.name.toString().getIntValue();
                        float db = (float)(double)prop.value;
                        {
                            juce::ScopedLock sl(engine.getLock());
                            stop->setNoteDb(note, db);
                        }
                    }
                }
                {
                    juce::ScopedLock sl(engine.getLock());
                    stop->resetNoteTone();
                    if (auto* toneObj = stopObj->getProperty("perNoteTone").getDynamicObject())
                        for (const auto& prop : toneObj->getProperties())
                            stop->setNoteToneDb(prop.name.toString().getIntValue(), (float)(double)prop.value);
                    // 0.9.79 (#228): "Attack per key"; an older file's per-stop "attackDelayMs" (0.9.77) fills every key.
                    stop->attackKeyMs.fill(0.0f);
                    if (auto* attackObj = stopObj->getProperty("perNoteAttackMs").getDynamicObject())
                        for (const auto& prop : attackObj->getProperties())
                            stop->setNoteAttackMs(prop.name.toString().getIntValue(), (float)(double)prop.value);
                    else if (stop->attackDelayMs > 0.0f)
                        for (int note = 0; note < 128; ++note) stop->setNoteAttackMs(note, stop->attackDelayMs);
                    stop->attackChiffOff = Stop::keysOfList(stopObj->getProperty("attackChiffOff"));   // 0.9.214 (absent = every cut key with its beginning)
                    stop->attackRandomize = !stopObj->hasProperty("attackRandomize") || (bool)stopObj->getProperty("attackRandomize");
                    stop->attackKeysExpanded = false;
                }
                // Pipes switched off in the voicing.
                {
                    std::bitset<128> wanted;
                    if (auto* off = stopObj->getProperty("disabledPipes").getArray())
                        for (const auto& pipe : *off)
                            if ((int)pipe >= 0 && (int)pipe < 128) wanted.set((size_t)(int)pipe);
                    for (int pipe = 0; pipe < 128; ++pipe)
                        if (wanted.test((size_t)pipe) != stop->pipeDisabled.test((size_t)pipe))
                            engine.setPipeEnabled(stop, pipe, !wanted.test((size_t)pipe));
                }
                // Velocity layers switched off in the voicing.
                {
                    std::bitset<128> wanted;   // bit 0 = the plain files (saved as 128)
                    if (auto* off = stopObj->getProperty("disabledVelocityLayers").getArray())
                        for (const auto& v : *off)
                        {
                            if ((int)v == 128) wanted.set(Stop::plainLayerBit);
                            else if ((int)v >= 1 && (int)v < 128) wanted.set((size_t)(int)v);
                        }
                    for (int v = 0; v < 128; ++v)
                        if (wanted.test((size_t)v) != stop->velocityLayerDisabled.test((size_t)v))
                            engine.setVelocityLayerEnabled(stop, v == 0 ? 128 : v, !wanted.test((size_t)v));
                }
                break;
            }
        }
        if (!matched && name.isNotEmpty())
        {
            // No such stop right now (its folders were not found, its tree is not
            // loaded): the entry is kept as it is - under the division it was moved
            // to, if it was - and written back by createState. Dropping it here used
            // to lose the stop's voicing and the transmissions it carried (a stop
            // folder's grouped transmissions among them) on the next save.
            juce::var kept = stopVar;
            if (primaryManual != (int)stopVar.getProperty("primaryManual", -1))
            {
                juce::DynamicObject::Ptr copy = new juce::DynamicObject(*stopObj);
                copy->setProperty("primaryManual", primaryManual);
                kept = juce::var(copy.get());
            }
            retainedStopStates.push_back(kept);
            retainedNames.add(name + " (division " + juce::String(primaryManual) + ")");
        }
    }
    if (!retainedNames.isEmpty())
        CrashHandler::note("Voicing state: " + juce::String(retainedNames.size()) + " stop(s) not loaded, their voicing and transmissions kept: "
            + retainedNames.joinIntoString(", "));

    for (auto* row : stopRows)
        row->updateFromStop();
}

juce::String Voicer::stopListMarkdown() const
{
    struct Item { int y, x; juce::String caption; };
    std::map<int, std::vector<Item>> divisions;
    for (auto* row : stopRows)
    {
        if (row == nullptr || !row->isVisible()) continue;
        const Stop* stop = row->getStop();
        if (stop == nullptr) continue;
        if (auto* t = row->transmission()) { if (t->groupMaster.isNotEmpty()) continue; }   // nested in a stop folder
        else if (stop->groupMaster.isNotEmpty()) continue;
        divisions[row->divisionIndex()].push_back({ row->getY(), row->getX(), row->caption() });
    }
    size_t longest = 0;
    for (auto& [manual, items] : divisions)
    {
        std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.y != b.y ? a.y < b.y : a.x < b.x; });
        longest = std::max(longest, items.size());
    }
    auto cell = [](juce::String text)
    {
        text = text.replace("|", "\\|").trim();
        while (text.contains("  ")) text = text.replace("  ", " ");   // "Cornet  [III]" on the button
        return text;
    };
    juce::String header = "|", rule = "|";
    for (const auto& [manual, items] : divisions)
    {
        header << " " << (manual == 0 ? juce::String("Pedal") : romanNumeral(manual)) << " |";
        rule << "---|";
    }
    juce::String table = header + "\n" + rule + "\n";
    for (size_t i = 0; i < longest; ++i)
    {
        table << "|";
        for (const auto& [manual, items] : divisions)
            table << " " << (i < items.size() ? cell(items[i].caption) : juce::String()) << " |";
        table << "\n";
    }
    int total = 0;
    for (const auto& [manual, items] : divisions) total += (int)items.size();
    return "Stop List rows: " + juce::String(total) + "\n\n" + table;
}

std::vector<Voicer::GridItem> Voicer::gridItems() const
{
    struct Placed { int y, x; GridItem item; };
    std::vector<Placed> placed;
    for (auto* row : stopRows)
    {
        if (row == nullptr || !row->isVisible()) continue;
        Stop* stop = row->getStop();
        if (stop == nullptr) continue;
        GridItem item;
        item.manual = row->divisionIndex();
        item.stop = stop;
        item.caption = row->caption();
        item.enabled = row->routeEnabled();
        if (auto* t = row->transmission())
        {
            if (t->groupMaster.isNotEmpty()) continue;   // nested in a stop folder: the folder is the item
            item.transmission = row->getTransmissionIndex();
        }
        else
        {
            if (stop->groupMaster.isNotEmpty()) continue;
            if (stop->container)
            {
                // A stop folder counts when something under it sounds.
                item.folder = true;
                if (groupChildren(stop).empty() && groupChildTransmissions(stop).empty()) continue;
            }
        }
        placed.push_back({ row->getY(), row->getX(), item });
    }
    std::stable_sort(placed.begin(), placed.end(), [](const Placed& a, const Placed& b)
    {
        if (a.item.manual != b.item.manual) return a.item.manual < b.item.manual;
        return a.y != b.y ? a.y < b.y : a.x < b.x;
    });
    std::vector<GridItem> items;
    items.reserve(placed.size());
    for (auto& p : placed) items.push_back(p.item);
    return items;
}

bool Voicer::wheelBlockedAt(juce::Point<int> screenPosition) const
{
    // The wheel belongs to the sliders only inside the rectangle of an open
    // voicing (a stop's or a transmission's row with its per-key sliders);
    // everywhere else - the rest of the division's column included - it
    // scrolls the workspace, as it does with every voicing folded.
    for (auto* row : stopRows)
        if (row != nullptr && row->isShowing() && row->isExpanded() && row->getScreenBounds().contains(screenPosition))
            return true;
    return false;
}

std::vector<Stop*> Voicer::groupChildren(const Stop* master) const
{
    std::vector<Stop*> children;
    if (master == nullptr || master->groupMaster.isNotEmpty()) return children;   // one level only
    for (auto* stop : engine.getStops())
        if (stop != master && stop->primaryManual == master->primaryManual && stop->groupMaster == master->name
            && stop->tremmedManual < 0)   // 0.9.150: a recording with a tremulant is no rank of the folder - it stands under its own stop (nestedRows)
            children.push_back(stop);
    return children;
}

// 0.9.150: the rows that stand under a button's open voicing, in the tree's order - the button's own recordings with a
// tremulant (level 2, parent -1), then every child (level 1) followed by its recordings (level 2, parent = the child's
// place in the list).
std::vector<Voicer::NestedRow> Voicer::nestedRows(const Stop* master) const
{
    std::vector<NestedRow> rows;
    if (master == nullptr || master->groupMaster.isNotEmpty()) return rows;
    for (auto* recording : master->tremmedAlternates) rows.push_back({ recording, 2, -1 });
    for (auto* child : groupChildren(master))
    {
        const int place = (int)rows.size();
        rows.push_back({ child, 1, -1 });
        for (auto* recording : child->tremmedAlternates) rows.push_back({ recording, 2, place });
    }
    // A recording whose stop is not there (its row stands under nothing that plays): shown all the same, so it can be seen and moved.
    for (auto* stop : engine.getStops())
        if (stop != master && stop->primaryManual == master->primaryManual && stop->groupMaster == master->name && stop->tremmedManual >= 0 && stop->tremmedOfPtr == nullptr)
            rows.push_back({ stop, 2, -1 });
    return rows;
}

std::vector<std::pair<Stop*, int>> Voicer::groupChildTransmissions(const Stop* master) const
{
    std::vector<std::pair<Stop*, int>> children;
    if (master == nullptr || master->groupMaster.isNotEmpty()) return children;
    for (auto* stop : engine.getStops())
        for (int index = 0; index < (int)stop->transmissions.size(); ++index)
        {
            const auto& t = stop->transmissions[(size_t)index];
            if (t.manual == master->primaryManual && t.groupMaster == master->name) children.push_back({ stop, index });
        }
    return children;
}

bool Voicer::gridCellOf(int manual, const juce::String& key, int& column, int& row) const
{
    const auto division = stopCells.find(manual);
    if (division == stopCells.end()) return false;
    const auto cell = division->second.find(key);
    if (cell == division->second.end()) return false;
    column = cell->second.first;
    row = cell->second.second;
    return true;
}

void Voicer::setArrangeOrder(int manual, std::vector<juce::String> keys)
{
    stopCells[manual].clear();   // every item of the division is placed afresh
    arrangeOrders[manual] = std::move(keys);
}

void Voicer::forgetTransmissionCells(const Stop* stop)
{
    if (stop == nullptr) return;
    const juce::String prefix = "tr:" + juce::String(stop->primaryManual) + ":" + stop->name;
    for (auto& division : stopCells)
        for (auto it = division.second.begin(); it != division.second.end();)
            it = it->first == prefix || it->first.startsWith(prefix + "#") ? division.second.erase(it) : std::next(it);
    for (auto& division : hiddenStops)
        for (auto it = division.second.begin(); it != division.second.end();)
            it = *it == prefix || it->startsWith(prefix + "#") ? division.second.erase(it) : std::next(it);
}

void Voicer::moveTransmissionCell(const Stop* stop, int index, int oldManual)
{
    // 0.9.7: the key is the permanent id, so the cell of a transmission that changed
    // division simply moves to the new division's map (unless the drop gave it one there).
    if (stop == nullptr || index < 0 || index >= (int)stop->transmissions.size()) return;
    const int newManual = stop->transmissions[(size_t)index].manual;
    if (newManual == oldManual) return;
    const auto key = transmissionKey(stop, index);
    if (auto cells = stopCells.find(oldManual); cells != stopCells.end())
        if (auto it = cells->second.find(key); it != cells->second.end())
        {
            if (stopCells[newManual].count(key) == 0) stopCells[newManual][key] = it->second;
            cells->second.erase(it);
        }
    if (auto hidden = hiddenStops.find(oldManual); hidden != hiddenStops.end())
        if (hidden->second.erase(key) > 0) hiddenStops[newManual].insert(key);
}

void Voicer::forgetGridCells(int manual)
{
    auto found = stopCells.find(manual);
    if (found == stopCells.end()) return;
    for (auto it = found->second.begin(); it != found->second.end();)
        it = it->first.startsWith("tr:") ? std::next(it) : found->second.erase(it);
}

void Voicer::swapDivisions(int a, int b)
{
    if (a == b) return;
    std::swap(stopCells[a], stopCells[b]);
    std::swap(hiddenStops[a], hiddenStops[b]);
    // Transmission keys name the home division of their stop ("tr:<manual>:<name>").
    const juce::String keyA = "tr:" + juce::String(a) + ":", keyB = "tr:" + juce::String(b) + ":";
    auto renamed = [&](const juce::String& key)
    {
        if (key.startsWith(keyA)) return keyB + key.substring(keyA.length());
        if (key.startsWith(keyB)) return keyA + key.substring(keyB.length());
        return key;
    };
    for (auto& division : stopCells)
    {
        std::map<juce::String, std::pair<int, int>> cells;
        for (const auto& cell : division.second) cells[renamed(cell.first)] = cell.second;
        division.second = std::move(cells);
    }
    for (auto& division : hiddenStops)
    {
        std::set<juce::String> pool;
        for (const auto& key : division.second) pool.insert(renamed(key));
        division.second = std::move(pool);
    }
    // 0.9.82 (the user: "i spojky by se měly symetricky prohodit"): the coupler cells of the two divisions change
    // hands, and every coupler id "<target>-<source>-<type>" names the swapped divisions.
    auto renamedCoupler = [a, b](const juce::String& id)
    {
        auto tokens = juce::StringArray::fromTokens(id, "-", "");
        if (tokens.size() < 3) return id;
        auto swapped = [a, b](int manual) { return manual == a ? b : (manual == b ? a : manual); };
        tokens.set(0, juce::String(swapped(tokens[0].getIntValue())));
        tokens.set(1, juce::String(swapped(tokens[1].getIntValue())));
        return tokens.joinIntoString("-");
    };
    std::swap(couplerCells[a], couplerCells[b]);
    for (auto& division : couplerCells)
    {
        std::map<juce::String, std::pair<int, int>> cells;
        for (const auto& cell : division.second) cells[renamedCoupler(cell.first)] = cell.second;
        division.second = std::move(cells);
    }
}

void Voicer::refreshUndulationLabels()
{
    for (auto* row : stopRows) row->refreshUndulationLabel();
}

void Voicer::resetAll(bool resetGrid)
{
    if (resetGrid)
    {
        stopCells.clear();   // stops return to their load order
        hiddenStops.clear(); // and the stop pool is emptied
        engine.setPooledStopNames({});
        for (auto* stop : engine.getStops())
            if (stop->samplesUnloaded && stop->tremmedManual < 0) engine.reloadStopSamples(stop);   // 0.9.150: never a recording switched off at its button
    }
    exitArrangeMode();
    for (auto* stop : engine.getStops())
    {
        for (int pipe = 0; pipe < 128; ++pipe)
            if (stop->pipeDisabled.test((size_t)pipe)) engine.setPipeEnabled(stop, pipe, true);
        {
            juce::ScopedLock sl(engine.getLock());
            stop->resetNoteDb();
            stop->resetNoteTone();
            for (auto& t : stop->transmissions) { t.keyDb.fill(0.0f); t.keyTone.fill(0.0f); t.attackKeyMs.fill(0.0f); t.attackChiffOff.reset(); }
            stop->gainDb = 0.0f;
            stop->attackMs = 75.0f;
            stop->attackDelayMs = 0.0f;   // 0.9.77
            stop->attackKeyMs.fill(0.0f); stop->attackRandomize = true;   // 0.9.79 (#228)
            stop->attackChiffOff.reset();   // 0.9.214
            stop->attackFadeoutMs = 75.0f;
        }
    }
    // A row of a stop the engine no longer holds is left alone (0.9.34: after "Unload
    // everything" of the global reset the rows still pointed at the stops just handed
    // to the freeing thread - updateFromStop read freed memory and the program fell).
    for (auto* row : stopRows)
        if (engine.getStops().contains(row->getStop())) row->updateFromStop();
}

void Voicer::updateStopStates()
{
    for (auto* row : stopRows)
        row->updateFromStop();
}

void Voicer::setNoteActive(int note, bool active)
{
    // Use MessageManager::callAsync to ensure UI updates happen on the main thread
    juce::MessageManager::callAsync([this, note, active] {
        for (auto* row : stopRows)
            row->setNoteActive(note, active);
        });
}

void Voicer::setNoteActive(int manual, int note, bool active)
{
    // 0.9.53 (the user): the green thumb shows the tone that really sounds - the note routed to the
    // division after the couplers (unison AND octave couplers light both keys, Unison Off only the
    // coupled one), on the rows sounding in that division alone (a transmission's row: its target).
    juce::MessageManager::callAsync([this, manual, note, active] {
        int rows = 0;
        for (auto* row : stopRows)
            if (row->soundingManual() == manual) { row->setNoteActive(note, active); ++rows; }
        static const bool logLights = std::getenv("ORGAN_LOG_NOTE_LIGHTS") != nullptr;   // dev: which keys light where
        if (logLights) CrashHandler::note("Key " + juce::String(note) + " of division " + juce::String(manual) + (active ? " lit" : " dark") + " on " + juce::String(rows) + " row(s)");
        });
}

void Voicer::pulseManualActivity(int manual)
{
    // Called from the MIDI thread: only touch atomics here. The section
    // headers poll this value from their own GUI timer.
    if (manual < 0 || manual >= SamplerEngine::maxManuals) return;
    manualActivityUntil[(size_t)manual].store(juce::Time::getMillisecondCounterHiRes() + 120.0,
        std::memory_order_relaxed);
}
