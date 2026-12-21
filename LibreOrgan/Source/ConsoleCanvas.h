#pragma once
// 0.9.192 "MIDI HARDWARE" AS THE CONSOLE STANDS (the user's design of 21 Dec 2026, in ten rounds).
// Left: the DEVICES - a MIDI in and a MIDI out each. Right: a canvas of floating CARDS, dragged by their heading to where
// they stand on the console. A card is a part of the hardware: a group of switches (the model's Group), a pedal / roller /
// fader (Value), a display, a signal (a lamp or relay without a button), a keyboard; the colours have one card.
// Nothing moves outside the two modes, which use the stop grid's own vocabulary (running frames, dashed free places,
// the red cross, a drag, Shift = as well):
//   "Build your console"  - the HARDWARE: draw a card's shape and press its switches, crosses remove, a switch is
//                           dragged to another place or card, the corner gives another shape;
//   "Arrange this organ"  - which stop stands on which switch for the loaded organ.
// The model is MidiPanel.h's (MidiPanelHost); the older window (MidiPanelDialog.h) stays as the "List view".

class ConsoleCanvasContent final : public juce::Component, private juce::Timer
{
public:
    explicit ConsoleCanvasContent(MainComponent& ownerToUse) : owner(ownerToUse), canvas(*this)
    {
        auto button = [this](juce::TextButton& b, const juce::String& text, const juce::String& tip, std::function<void()> click)
        {
            b.setButtonText(text);
            b.setTooltip(tip);
            b.getProperties().set("manualChapter", "MIDI hardware");
            b.onClick = std::move(click);
            addAndMakeVisible(b);
        };
        button(addDeviceButton, "+ Add device  v", "A device = a MIDI in and a MIDI out. Ready-made hardware comes with its switches; a custom console or panel is learned.", [this] { addDeviceMenu(); });
        button(buildButton, "Build your console", "The HARDWARE: what stands where on the console. Draw a card and press its switches; the red crosses remove; drag a switch to another place or card; pull a card's corner for another shape. A click beside ends it.",
               [this] { setMode(mode == 1 ? 0 : 1); });
        button(arrangeButton, "Arrange this organ", "Which stop stands on which switch for the organ that is loaded: drag a stop onto another switch (Shift or the right button: it stands there as well); the red cross takes it off. A click beside ends it.",
               [this] { setMode(mode == 2 ? 0 : 2); });
        button(addSwitchesButton, "+ Switches ...", "A new card of switches: drag out its shape on the free console, then press the switches one after another. The device is found by the MIDI input they come from.", [this] { armSwitches(); });
        button(addValueButton, "+ Pedal, roller, fader ...", "A new card for something that is moved: move it and it is learned; then click its caption and choose what it moves.", [this] { armValue({ -1, -1 }); });
        button(addDisplayButton, "+ Display ...", "A new display of the chosen device (click a device at the left first).", [this] { addDisplay({ -1, -1 }); });
        button(addSignalButton, "+ Signal ...", "Something the console gets although no button stands for it: the amplifiers' relay, a lamp \"recording\" ... - of the chosen device.", [this] { addSignal({ -1, -1 }); });
        button(automaticButton, "Automatic order", "Every stop back where the cards' \"holds\" put it (this organ's own places are forgotten).", [this]
        {
            for (auto& p : host().panels) host().automaticOrder(p);
            told("Automatic order: every stop stands where the cards' \"holds\" say.");
        });
        button(numbersButton, "Show the numbers", "Every display shows its own number for a few seconds.", [this] { for (auto& p : host().panels) host().showDisplayNumbers(p); });
        button(refreshButton, "Refresh LEDs and displays", "Everything is sent to every device again.", [this]
        {
            const int open = host().sendEverythingAgain();
            told(open > 0 ? "Sent again to " + juce::String(open) + " device(s)." : juce::String("Nothing could be sent: no device has an open MIDI out."));
        });
        button(monitorButton, "MIDI monitor", "Every MIDI message in and out, with what the program did with it.", [this] { owner.showMidiMonitor(); });
        button(listButton, "List view ...", "The same hardware as lists: messages typed by hand, switches added by their numbers.", [this] { owner.showMidiHardwareList(); });
        buildButton.setClickingTogglesState(false);
        for (auto* l : { &devicesTitle, &addTitle, &stateLabel, &chosenLabel })
        {
            l->setColour(juce::Label::textColourId, juce::Colours::white);
            addAndMakeVisible(*l);
        }
        devicesTitle.setText("Devices", juce::dontSendNotification);
        devicesTitle.setFont(juce::Font(juce::FontOptions(16.0f, juce::Font::bold)));
        devicesTitle.setColour(juce::Label::textColourId, onColour());
        addTitle.setText("Add to the console", juce::dontSendNotification);
        addTitle.setFont(juce::Font(juce::FontOptions(16.0f, juce::Font::bold)));
        addTitle.setColour(juce::Label::textColourId, onColour());
        stateLabel.setFont(juce::Font(juce::FontOptions(12.5f)));
        stateLabel.setJustificationType(juce::Justification::topLeft);
        stateLabel.setMinimumHorizontalScale(1.0f);
        chosenLabel.setFont(juce::Font(juce::FontOptions(12.5f)));
        chosenLabel.setJustificationType(juce::Justification::topLeft);
        chosenLabel.setMinimumHorizontalScale(1.0f);
        addAndMakeVisible(deviceView);
        deviceView.setViewedComponent(&deviceList, false);
        deviceView.setScrollBarsShown(true, false);
        addAndMakeVisible(canvasView);
        canvasView.setViewedComponent(&canvas, false);
        canvas.getProperties().set("manualChapter", "MIDI hardware");
        setSize(1400, 860);
        rebuildDevices();
        rebuild();
        startTimerHz(25);
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        host().canvasTestAct = [safe](const juce::StringArray& f) { if (safe != nullptr) safe->testAct(f); };
    }

    ~ConsoleCanvasContent() override { host().canvasTestAct = nullptr; host().endAnyLearning(); host().endLearning(); }

    MidiPanelHost& host() const { return *owner.midiPanel; }

    // --- for the tests (ORGAN_TEST_MIDI_PANEL acts "canvas|...")
    void testAct(const juce::StringArray& f)
    {
        const auto act = f[2];
        if (act == "mode") setMode(f[3].getIntValue());
        else if (act == "draw") { setMode(1); beginDraft({ f[3].getIntValue(), f[4].getIntValue(), 10, 10 }, juce::jmax(1, f[5].getIntValue()), juce::jmax(1, f[6].getIntValue())); }
        else if (act == "value") armValue({ f[3].getIntValue(), f[4].getIntValue() });
        else if (act == "display") { chosenDevice = f[3].getIntValue(); addDisplay({ f[4].getIntValue(), f[5].getIntValue() }); }
        else if (act == "signal") { chosenDevice = f[3].getIntValue(); addSignal({ f[4].getIntValue(), f[5].getIntValue() }); }
        else if (act == "stop") stopLearning();
        else if (act == "click" || act == "drag")
        {
            // "canvas|click|<x>|<y>[|right]", "canvas|drag|<x>|<y>|<to x>|<to y>[|shift|right]": through the canvas's own mouse handlers
            const bool drag = act == "drag";
            const juce::Point<float> a((float) f[3].getIntValue(), (float) f[4].getIntValue());
            const juce::Point<float> b = drag ? juce::Point<float>((float) f[5].getIntValue(), (float) f[6].getIntValue()) : a;
            const auto flag = f[drag ? 7 : 5];
            const juce::ModifierKeys mods(flag == "right" ? juce::ModifierKeys::rightButtonModifier
                                        : flag == "shift" ? (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier) : juce::ModifierKeys::leftButtonModifier);
            const auto source = juce::Desktop::getInstance().getMainMouseSource();
            const auto now = juce::Time::getCurrentTime();
            auto event = [&](juce::Point<float> p, bool dragged) { return juce::MouseEvent(source, p, mods, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &canvas, &canvas, now, a, now, 1, dragged); };
            canvasDown(event(a, false));
            if (drag) { canvasDrag(event((a + b) * 0.5f, true)); canvasDrag(event(b, true)); }
            canvasUp(event(b, drag));
            CrashHandler::note("Console canvas: " + f.joinIntoString(" ", 2) + " done; mode " + juce::String(mode) + ", " + juce::String((int) cards.size()) + " card(s)");
        }
        else if (act == "state")
        {
            juce::StringArray lines;
            for (auto& c : cards) lines.add(juce::String(c.kind) + ":" + juce::String(c.panel) + ":" + juce::String(c.index) + "@" + c.bounds.toString() + " cells " + juce::String((int) c.cells.size()));
            CrashHandler::note("Console canvas: mode " + juce::String(mode) + ", " + juce::String((int) cards.size()) + " card(s): " + lines.joinIntoString(" | ").substring(0, 1500));
        }
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(8);
        auto strip = area.removeFromLeft(stripWidth);
        area.removeFromLeft(8);
        canvasView.setBounds(area);
        fitCanvas();
        devicesTitle.setBounds(strip.removeFromTop(24));
        auto bottom = strip.removeFromBottom(juce::jmin(strip.getHeight() - 120, 470));
        deviceView.setBounds(strip);
        deviceList.setSize(stripWidth - 12, juce::jmax(10, deviceList.getHeight()));
        auto row = [&bottom](int h) { auto r = bottom.removeFromTop(h); bottom.removeFromTop(5); return r; };
        addDeviceButton.setBounds(row(28));
        bottom.removeFromTop(4);
        {
            auto modes = row(30);
            buildButton.setBounds(modes.removeFromLeft(modes.getWidth() / 2 - 2));
            modes.removeFromLeft(4);
            arrangeButton.setBounds(modes);
        }
        addTitle.setBounds(row(22));
        addSwitchesButton.setBounds(row(26));
        addValueButton.setBounds(row(26));
        {
            auto two = row(26);
            addDisplayButton.setBounds(two.removeFromLeft(two.getWidth() / 2 - 2));
            two.removeFromLeft(4);
            addSignalButton.setBounds(two);
        }
        bottom.removeFromTop(4);
        {
            auto two = row(26);
            automaticButton.setBounds(two.removeFromLeft(two.getWidth() / 2 - 2));
            two.removeFromLeft(4);
            numbersButton.setBounds(two);
        }
        refreshButton.setBounds(row(26));
        {
            auto two = row(26);
            monitorButton.setBounds(two.removeFromLeft(two.getWidth() / 2 - 2));
            two.removeFromLeft(4);
            listButton.setBounds(two);
        }
        chosenLabel.setBounds(row(70));
        stateLabel.setBounds(bottom);
    }

private:
    //==========================================================================
    // the cards
    enum Kind { switches = 0, value, display, signal, keyboard, coloursCard, learnedValue, bindings };
    struct Card
    {
        int kind = switches, panel = -1, index = -1;     // index: the group / value / display / signal (-1 = the amplifiers) / division
        juce::String key;                                // a learned controller's target
        juce::Rectangle<int> bounds;
        std::vector<juce::Rectangle<int>> cells;         // switches: the places; a display: its lines; the colours: the dots
        std::vector<int> cellPosition;                   // switches: the device's position of every place (-1 = the spare place)
        int cols = 1, rows = 1;
        bool launchpad = false;
    };
    std::vector<Card> cards;

    static constexpr int stripWidth = 256, headH = 24, cellW = 92, cellH = 40, cellGap = 4, padSize = 58;

    static juce::Colour deviceColour(int index)
    {
        static const juce::uint32 list[6] = { 0xffffa500, 0xff78c8ff, 0xff7be07b, 0xffff8ad0, 0xffe8e060, 0xffb99cff };
        return juce::Colour(list[((index % 6) + 6) % 6]);
    }

    juce::Colour roleColour(const juce::String& role) const
    {
        auto& c = host().colours;
        if (role.startsWith("free:division:")) return MidiPanelContent::colourOfCode(c.divisions[juce::jlimit(0, 7, role.getTrailingIntValue())]);
        if (role.startsWith("dpistons:")) return MidiPanelContent::colourOfCode(c.divisions[juce::jlimit(0, 7, role.getTrailingIntValue())]);
        if (role.startsWith("free:couplers")) return MidiPanelContent::colourOfCode(c.couplers);
        if (role == "free:tremulants") return MidiPanelContent::colourOfCode(c.tremulants);
        if (role == "free:noises") return MidiPanelContent::colourOfCode(c.noises);
        if (role == "pistons" || role == "functions") return MidiPanelContent::colourOfCode(c.buttons);
        return juce::Colours::grey;
    }

    static juce::String holdsText(const juce::String& role)
    {
        if (role == "free:all") return "anything";
        if (role.startsWith("free:division:")) return MidiPanel::divisionNumeral(role.getTrailingIntValue());
        if (role.startsWith("free:divisions:")) return MidiPanelContent::divisionsText(role.fromLastOccurrenceOf(":", false, false));
        if (role.startsWith("free:couplers:")) return "couplers " + MidiPanel::divisionNumeral(role.getTrailingIntValue());
        if (role == "free:couplers") return "couplers";
        if (role == "free:tremulants") return "tremulants";
        if (role == "free:noises") return "noises";
        if (role == "pistons") return "combinations";
        if (role.startsWith("dpistons:")) return "comb. of " + MidiPanel::divisionNumeral(role.getTrailingIntValue());
        if (role == "functions") return "functions";
        if (role == "own") return "each its own";
        return role;
    }

    // where a card stands (x < 0: not placed yet)
    juce::Point<int> placeOf(const Card& c) const
    {
        auto& h = host();
        auto named = [&h](const juce::String& key) { const auto found = h.places.find(key); return found != h.places.end() ? found->second : juce::Point<int>(-1, -1); };
        if (c.panel >= 0 && c.panel < (int) h.panels.size())
        {
            auto& p = h.panels[(size_t) c.panel];
            if (c.kind == switches) return { p.groups[(size_t) c.index].x, p.groups[(size_t) c.index].y };
            if (c.kind == value) return { p.values[(size_t) c.index].x, p.values[(size_t) c.index].y };
            if (c.kind == display) return { p.displays[(size_t) c.index].x, p.displays[(size_t) c.index].y };
            if (c.kind == signal) return c.index < 0 ? juce::Point<int>(p.readyX, p.readyY) : juce::Point<int>(p.signals[(size_t) c.index].x, p.signals[(size_t) c.index].y);
        }
        if (c.kind == keyboard) return named("keyboard:" + juce::String(c.index));
        if (c.kind == coloursCard) return named("colours");
        if (c.kind == learnedValue) return named("learned:" + c.key);
        if (c.kind == bindings) return named("bindings");
        return { -1, -1 };
    }

    void setPlace(const Card& c, juce::Point<int> at)
    {
        auto& h = host();
        at = { juce::jmax(4, at.x), juce::jmax(4, at.y) };
        if (c.panel >= 0 && c.panel < (int) h.panels.size())
        {
            auto& p = h.panels[(size_t) c.panel];
            if (c.kind == switches) { p.groups[(size_t) c.index].x = at.x; p.groups[(size_t) c.index].y = at.y; }
            else if (c.kind == value) { p.values[(size_t) c.index].x = at.x; p.values[(size_t) c.index].y = at.y; }
            else if (c.kind == display) { p.displays[(size_t) c.index].x = at.x; p.displays[(size_t) c.index].y = at.y; }
            else if (c.kind == signal) { if (c.index < 0) { p.readyX = at.x; p.readyY = at.y; } else { p.signals[(size_t) c.index].x = at.x; p.signals[(size_t) c.index].y = at.y; } }
        }
        else if (c.kind == keyboard) h.places["keyboard:" + juce::String(c.index)] = at;
        else if (c.kind == coloursCard) h.places["colours"] = at;
        else if (c.kind == learnedValue) h.places["learned:" + c.key] = at;
        else if (c.kind == bindings) h.places["bindings"] = at;
    }

    void store() { host().save(); shownVersion = ++host().version; }

    // the shape of a card of switches: its places in the order of the device's positions
    void shapeSwitches(Card& c, const MidiPanel::Panel& p, int group)
    {
        std::vector<int> members;
        for (int i = 0; i < (int) p.positions.size(); ++i) if (p.positions[(size_t) i].group == group) members.push_back(i);
        const auto& g = p.groups[(size_t) group];
        c.launchpad = p.lamps != 0 && members.size() == 80 && g.role == "own";
        if (c.launchpad)
        {
            // as the device stands on the desk: the round buttons of the top row, the 8 x 8 pads, the right column
            c.cols = 9; c.rows = 9;
            for (int k = 0; k < 80; ++k)
            {
                const int col = k < 8 ? k : k < 72 ? (k - 8) % 8 : 8;
                const int row = k < 8 ? 0 : k < 72 ? 1 + (k - 8) / 8 : 1 + (k - 72);
                c.cells.push_back({ 6 + col * (padSize + cellGap), headH + 4 + row * (padSize + cellGap), padSize, padSize });
                c.cellPosition.push_back(members[(size_t) k]);
            }
            c.bounds.setSize(12 + 9 * (padSize + cellGap), headH + 10 + 9 * (padSize + cellGap));
            return;
        }
        const int count = (int) members.size();
        const auto hint = hintRows.find({ c.panel, group });
        const bool learningHere = learningCard == std::make_pair(c.panel, group);
        const int cols = g.columns > 0 ? g.columns : juce::jlimit(1, 8, count);
        // while the console is built: one free place more (click it and press the switch); a card that is being
        // learned keeps the shape it was drawn with until its places are full
        int shown = count + (mode == 1 ? 1 : 0);
        if (learningHere && hint != hintRows.end()) shown = juce::jmax(shown, cols * hint->second);
        shown = juce::jmax(1, shown);
        const int rows = juce::jmax(1, (shown + cols - 1) / cols);
        c.cols = cols; c.rows = rows;
        for (int k = 0; k < shown; ++k)
        {
            const int col = g.byColumns ? k / rows : k % cols, row = g.byColumns ? k % rows : k / cols;
            c.cells.push_back({ 6 + col * (cellW + cellGap), headH + 4 + row * (cellH + cellGap), cellW, cellH });
            c.cellPosition.push_back(k < count ? members[(size_t) k] : -1);
        }
        // wide enough for its name and its "holds"
        const int headWidth = 44 + juce::roundToInt(juce::GlyphArrangement::getStringWidth(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)), g.name))
                            + juce::roundToInt(juce::GlyphArrangement::getStringWidth(juce::Font(juce::FontOptions(11.5f)), holdsText(g.role) + "  v")) + 44;
        c.bounds.setSize(juce::jmax(juce::jmin(headWidth, 420), 12 + cols * (cellW + cellGap) - cellGap), headH + 8 + rows * (cellH + cellGap));
    }

    // every card from the model; cards that have no place yet get the first free one
    void rebuild()
    {
        auto& h = host();
        shownVersion = h.version;
        cards.clear();
        for (int pi = 0; pi < (int) h.panels.size(); ++pi)
        {
            auto& p = h.panels[(size_t) pi];
            for (int g = 0; g < (int) p.groups.size(); ++g)
            {
                bool any = false;
                for (auto& q : p.positions) if (q.group == g) any = true;
                if (!any && p.groups[(size_t) g].x < 0) continue;   // the empty first group of a device that was never drawn
                Card c; c.kind = switches; c.panel = pi; c.index = g;
                shapeSwitches(c, p, g);
                cards.push_back(c);
            }
            for (int i = 0; i < (int) p.values.size(); ++i) { Card c; c.kind = value; c.panel = pi; c.index = i; c.bounds.setSize(74, 124); cards.push_back(c); }
            for (int i = 0; i < (int) p.displays.size(); ++i)
            {
                Card c; c.kind = display; c.panel = pi; c.index = i;
                const auto& d = p.displays[(size_t) i];
                const int lines = d.lineCount(), lineH = d.kind == 3 ? 15 : 20, side = d.kind == 3 ? 24 : 8;
                c.bounds.setSize(d.kind == 3 ? 280 : 232, headH + 12 + lines * lineH);
                for (int l = 0; l < lines; ++l) c.cells.push_back({ side, headH + 4 + l * lineH, c.bounds.getWidth() - 2 * side, lineH });
                cards.push_back(c);
            }
            if (p.readyHex.trim().isNotEmpty() || p.readyX >= 0) { Card c; c.kind = signal; c.panel = pi; c.index = -1; c.bounds.setSize(236, 112); cards.push_back(c); }
            for (int i = 0; i < (int) p.signals.size(); ++i) { Card c; c.kind = signal; c.panel = pi; c.index = i; c.bounds.setSize(236, 112); cards.push_back(c); }
        }
        for (int d = 0; d <= owner.manualCount && d < SamplerEngine::maxManuals; ++d) { Card c; c.kind = keyboard; c.index = d; c.bounds.setSize(330, 74); cards.push_back(c); }
        {
            Card c; c.kind = coloursCard; c.bounds.setSize(20 + 6 * 90, 104);
            for (int i = 0; i < 18; ++i) c.cells.push_back({ 10 + (i % 6) * 90, headH + 4 + (i / 6) * 24, 86, 20 });
            cards.push_back(c);
        }
        learnedSwitches.clear();
        for (auto& view : h.learnedViews())
        {
            if (!view.continuous) { learnedSwitches.push_back(view); continue; }
            Card c; c.kind = learnedValue; c.key = view.target; c.bounds.setSize(150, 62); cards.push_back(c);
        }
        if (!learnedSwitches.empty())
        {
            Card c; c.kind = bindings;
            const int cols = juce::jlimit(1, 6, (int) learnedSwitches.size()), rows = ((int) learnedSwitches.size() + cols - 1) / cols;
            for (int k = 0; k < (int) learnedSwitches.size(); ++k) c.cells.push_back({ 6 + (k % cols) * (cellW + cellGap), headH + 4 + (k / cols) * (cellH + cellGap), cellW, cellH });
            c.bounds.setSize(juce::jmax(230, 12 + cols * (cellW + cellGap) - cellGap), headH + 8 + rows * (cellH + cellGap));
            cards.push_back(c);
        }
        // the places
        bool placedAny = false;
        std::vector<juce::Rectangle<int>> taken;
        for (auto& c : cards) { const auto at = placeOf(c); if (at.x >= 0) { c.bounds.setPosition(at); taken.push_back(c.bounds.expanded(8)); } }
        const int flowWidth = juce::jmax(700, canvasView.getWidth() - 30);
        for (auto& c : cards)
        {
            if (placeOf(c).x >= 0) continue;
            juce::Point<int> at(12, 12);
            bool found = false;
            for (int y = 12; y < 6000 && !found; y += 14)
                for (int x = 12; x + c.bounds.getWidth() < flowWidth && !found; x += 14)
                {
                    const auto r = c.bounds.withPosition(x, y);
                    bool free = true;
                    for (auto& t : taken) if (t.intersects(r)) { free = false; break; }
                    if (free) { at = { x, y }; found = true; }
                }
            c.bounds.setPosition(at);
            taken.push_back(c.bounds.expanded(8));
            setPlace(c, at);
            placedAny = true;
        }
        if (placedAny) { h.save(); }
        fitCanvas();
        canvas.repaint();
        updateChosen();
    }

    void fitCanvas()
    {
        // as large as the window shows, and as far as the cards reach (a card dragged to an edge makes room beyond it)
        int w = canvasView.getWidth() - canvasView.getScrollBarThickness() - 2, hgt = canvasView.getHeight() - canvasView.getScrollBarThickness() - 2;
        for (auto& c : cards) { w = juce::jmax(w, c.bounds.getRight() + 24); hgt = juce::jmax(hgt, c.bounds.getBottom() + 24); }
        if (draft.active) { w = juce::jmax(w, draft.area.getRight() + 24); hgt = juce::jmax(hgt, draft.area.getBottom() + 24); }
        if (canvas.getWidth() != w || canvas.getHeight() != hgt) canvas.setSize(w, hgt);
    }

    //==========================================================================
    // the strip of devices
    struct DeviceRow final : juce::Component
    {
        DeviceRow(ConsoleCanvasContent& c, int panelIndex) : content(c), index(panelIndex)
        {
            name.setEditable(false, true, false);
            name.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
            name.setColour(juce::Label::textColourId, juce::Colours::white);
            name.setTooltip("The device's name - double-click to change it. Click the card to choose the device (new displays and signals are its).");
            name.onTextChange = [this] { if (auto* p = panel()) { p->name = name.getText().trim().isEmpty() ? juce::String("Device") : name.getText().trim(); content.host().save(); ++content.host().version; } };
            addAndMakeVisible(name);
            for (auto* l : { &inLabel, &outLabel, &ledLabel, &pageLabel }) { l->setFont(juce::Font(juce::FontOptions(12.0f))); l->setColour(juce::Label::textColourId, juce::Colours::lightgrey); addAndMakeVisible(*l); }
            inLabel.setText("MIDI in", juce::dontSendNotification);
            outLabel.setText("MIDI out", juce::dontSendNotification);
            ledLabel.setText("LEDs", juce::dontSendNotification);
            in.setTooltip("Where this device's switches, pedals and keys come from.");
            out.setTooltip("Where this device's LEDs, names and texts go.");
            leds.addItem("On / off", 1); leds.addItem("Launchpad colours", 2); leds.addItem("first Launchpads", 3);
            leds.setTooltip("What the device's LEDs take: on / off, or a Novation Launchpad's colours.");
            for (auto* b : { &in, &out, &leds }) addAndMakeVisible(*b);
            in.onChange = [this] { if (auto* p = panel()) { p->inName = in.getSelectedId() <= 1 ? juce::String() : in.getText(); CrashHandler::note("MIDI hardware \"" + p->name + "\": MIDI in set to " + (p->inName.isEmpty() ? juce::String("(none)") : p->inName)); content.host().changed(); } };
            out.onChange = [this] { if (auto* p = panel()) { p->outName = out.getSelectedId() <= 1 ? juce::String() : out.getText(); CrashHandler::note("MIDI hardware \"" + p->name + "\": MIDI out set to " + (p->outName.isEmpty() ? juce::String("(none)") : p->outName)); content.host().changed(); } };
            leds.onChange = [this] { if (auto* p = panel()) { p->lamps = juce::jlimit(0, 2, leds.getSelectedId() - 1); content.host().changed(); } };
            remove.setButtonText("x");
            remove.setTooltip("Remove this device with everything that is its (its cards, its displays).");
            remove.onClick = [this] { content.removeDevice(index); };
            addAndMakeVisible(remove);
            pageDown.setButtonText("<"); pageUp.setButtonText(">");
            pageDown.onClick = [this] { if (auto* p = panel()) content.host().turnPage(*p, -1); };
            pageUp.onClick = [this] { if (auto* p = panel()) content.host().turnPage(*p, 1); };
            addChildComponent(pageDown); addChildComponent(pageUp);
            setSize(200, 132);
        }
        MidiPanel::Panel* panel() const { auto& ps = content.host().panels; return index >= 0 && index < (int) ps.size() ? &ps[(size_t) index] : nullptr; }
        void paint(juce::Graphics& g) override
        {
            const bool chosen = content.chosenDevice == index;
            g.setColour(juce::Colour(0xff3a3e40));
            g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(1.0f), 7.0f);
            g.setColour(chosen ? onColour() : juce::Colours::grey);
            g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.0f), 7.0f, chosen ? 2.0f : 1.0f);
            g.setColour(deviceColour(index));
            g.fillEllipse(8.0f, 9.0f, 11.0f, 11.0f);
        }
        void mouseDown(const juce::MouseEvent&) override { content.chosenDevice = index; content.deviceList.repaint(); content.updateChosen(); }
        void resized() override
        {
            auto r = getLocalBounds().reduced(6, 4);
            auto top = r.removeFromTop(22);
            top.removeFromLeft(18);
            remove.setBounds(top.removeFromRight(22));
            name.setBounds(top);
            auto line = [&r](juce::Label& l, juce::ComboBox& b) { auto row = r.removeFromTop(24); r.removeFromTop(2); l.setBounds(row.removeFromLeft(58)); b.setBounds(row); };
            line(inLabel, in); line(outLabel, out); line(ledLabel, leds);
            auto pages = r.removeFromTop(20);
            pageDown.setBounds(pages.removeFromLeft(22)); pageUp.setBounds(pages.removeFromRight(22)); pageLabel.setBounds(pages);
        }
        void refresh()
        {
            auto* p = panel();
            if (p == nullptr) return;
            if (!name.isBeingEdited() && name.getText() != p->name) name.setText(p->name, juce::dontSendNotification);
            auto fill = [](juce::ComboBox& box, const juce::StringArray& ports, const juce::String& wanted)
            {
                if (box.isPopupActive()) return;
                juce::StringArray items{ "(none)" };
                items.addArray(ports);
                if (wanted.isNotEmpty() && !ports.contains(wanted)) items.add(wanted);
                juce::StringArray now;
                for (int i = 0; i < box.getNumItems(); ++i) now.add(box.getItemText(i));
                if (now != items) { box.clear(juce::dontSendNotification); for (int i = 0; i < items.size(); ++i) box.addItem(items[i], i + 1); }
                box.setSelectedItemIndex(wanted.isEmpty() ? 0 : items.indexOf(wanted), juce::dontSendNotification);
                // a port that is not chosen is the first thing to do: the box says so
                box.setColour(juce::ComboBox::outlineColourId, wanted.isEmpty() ? onColour() : juce::Colours::grey);
            };
            fill(in, content.host().inputNames, p->inName);
            fill(out, content.host().outputNames, p->outName);
            if (!leds.isPopupActive()) leds.setSelectedId(p->lamps + 1, juce::dontSendNotification);
            const bool paged = p->pages > 1;
            pageDown.setVisible(paged); pageUp.setVisible(paged);
            const auto text = paged ? "page " + juce::String(p->page + 1) + " of " + juce::String(p->pages)
                            : p->outName.isEmpty() ? juce::String("no MIDI out: nothing is sent")
                            : content.host().portOpen(*p) ? juce::String("MIDI out open; status messages: always") : juce::String("its MIDI out is not there now");
            if (pageLabel.getText() != text) pageLabel.setText(text, juce::dontSendNotification);
        }
        ConsoleCanvasContent& content;
        int index;
        juce::Label name, inLabel, outLabel, ledLabel, pageLabel;
        juce::ComboBox in, out, leds;
        juce::TextButton remove, pageDown, pageUp;
    };

    void rebuildDevices()
    {
        deviceRows.clear();
        int y = 0;
        for (int i = 0; i < (int) host().panels.size(); ++i)
        {
            auto* row = deviceRows.add(new DeviceRow(*this, i));
            row->setBounds(0, y, stripWidth - 14, 132);
            deviceList.addAndMakeVisible(row);
            row->refresh();
            y += 138;
        }
        deviceList.setSize(stripWidth - 12, juce::jmax(10, y));
        deviceCount = (int) host().panels.size();
        if (chosenDevice >= deviceCount) chosenDevice = deviceCount - 1;
    }

    void removeDevice(int index)
    {
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        if (index < 0 || index >= (int) host().panels.size()) return;
        const auto name = host().panels[(size_t) index].name;
        juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::QuestionIcon, "Remove the device", "Remove \"" + name + "\" with its cards, displays and signals?", "Remove", "Cancel", this,
            juce::ModalCallbackFunction::create([safe, index, name](int result)
            {
                if (safe == nullptr || result != 1 || index >= (int) safe->host().panels.size() || safe->host().panels[(size_t) index].name != name) return;
                safe->stopLearning();
                safe->host().panels.erase(safe->host().panels.begin() + index);
                safe->host().changed();
                CrashHandler::note("MIDI hardware: device \"" + name + "\" removed");
                safe->rebuildDevices(); safe->rebuild();
            }));
    }

    void addDeviceMenu()
    {
        juce::PopupMenu menu;
        menu.addSectionHeader("Ready-made hardware");
        menu.addItem(2, "Tabula Magna  (40 tabs with displays)");
        menu.addItem(3, "Novation Launchpad X / Mini Mk3 / Pro");
        menu.addItem(4, "Novation Launchpad Mk2");
        menu.addItem(5, "Novation Launchpad / S / Mini  (the first ones)");
        menu.addSectionHeader("Custom");
        menu.addItem(1, "Custom console or panel  (its switches are learned)");
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&addDeviceButton), [safe](int chosen)
        {
            if (safe == nullptr || chosen == 0) return;
            safe->chosenDevice = safe->host().addDevice(chosen - 1);
            safe->rebuildDevices(); safe->rebuild();
            auto& p = safe->host().panels[(size_t) safe->chosenDevice];
            safe->told("\"" + p.name + "\" added." + (p.inName.isEmpty() ? " Choose its MIDI in and MIDI out (the orange boxes) - or just draw a card and press a switch: a custom device is found by where the press comes from." : " Its MIDI in and out were found by the port's name."));
        });
    }

    //==========================================================================
    // messages, modes, learning
    void told(const juce::String& text) { toldText = text; toldUntilMs = juce::Time::getMillisecondCounterHiRes() + 12000.0; stateLabel.setText(text, juce::dontSendNotification); }

    void setMode(int fresh)
    {
        if (mode == fresh) return;
        stopLearning();
        mode = fresh;
        armed = 0;
        buildButton.setColour(juce::TextButton::buttonColourId, mode == 1 ? onColour() : findColour(juce::TextButton::buttonColourId, true));
        arrangeButton.setColour(juce::TextButton::buttonColourId, mode == 2 ? onColour() : findColour(juce::TextButton::buttonColourId, true));
        buildButton.setColour(juce::TextButton::textColourOffId, mode == 1 ? juce::Colours::black : juce::Colours::white);
        arrangeButton.setColour(juce::TextButton::textColourOffId, mode == 2 ? juce::Colours::black : juce::Colours::white);
        CrashHandler::note(juce::String("MIDI hardware: ") + (mode == 1 ? "Build your console" : mode == 2 ? "Arrange this organ" : "no mode (nothing moves)"));
        told(mode == 1 ? "Build your console: the hardware. Crosses remove, a dashed place is clicked and its switch pressed, a switch is dragged to another place or card, a card's corner gives another shape. A click beside ends it."
           : mode == 2 ? "Arrange this organ: drag a stop onto another switch (Shift or the right button: it stands there as well); the cross takes it off its switch. A click beside ends it."
           : juce::String("Nothing moves now. A card is dragged by its heading; a click on a switch shows what it is."));
        rebuild();
    }

    void stopLearning()
    {
        host().endAnyLearning();
        host().endLearning();
        draft.active = false;
        learningCard = { -1, -1 };
        hintRows.clear();
        armed = 0;
    }

    void armSwitches()
    {
        setMode(1);
        armed = 1;
        told("Drag out the card's shape on the free console (so many in a row, so many rows) - then press its switches one after another.");
    }

    // the drawn shape waits for the first press: the device is found by the MIDI input it comes from
    void beginDraft(juce::Rectangle<int> area, int cols, int rows)
    {
        stopLearning();
        draft.active = true; draft.value = false; draft.cols = cols; draft.rows = rows;
        draft.area = area.withSize(12 + cols * (cellW + cellGap) - cellGap, headH + 8 + rows * (cellH + cellGap));
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        host().beginAnyLearning(false, [safe](const juce::String& identifier, MidiPanel::Event event) { if (safe != nullptr) safe->draftPressed(identifier, event); });
        told("Press the first switch of the new card (" + juce::String(cols) + " in a row, " + juce::String(rows) + " row(s)). The device is found by the MIDI input the press comes from.");
        fitCanvas();
        canvas.repaint();
    }

    void draftPressed(const juce::String& identifier, const MidiPanel::Event& event)
    {
        auto& h = host();
        const int p = h.deviceOfInput(identifier, true);
        if (p < 0) { told("That MIDI input is not known to the system now."); return; }
        auto& panel = h.panels[(size_t) p];
        if (event.kind == MidiPanel::Msg::note)
        {
            const int key = h.keyboardPlaying(panel.inIdentifier, event.channel, event.number);
            if (key >= 0) { told("NOT learned: " + MidiPanelHost::clashAdvice(key, event.number)); return; }
        }
        MidiPanel::Msg m; m.kind = event.kind; m.channel = event.channel; m.number = event.number;
        for (int i = 0; i < (int) panel.positions.size(); ++i)
            if (panel.positions[(size_t) i].in == m) { told(m.text() + " is a switch of \"" + panel.name + "\" already - press another, or remove that one first."); return; }
        // the card: the device's first one when it has no switch and stands nowhere yet (a device just made), else a new one
        int group = -1;
        if (panel.groups.size() == 1 && panel.groups[0].x < 0)
        {
            bool any = false;
            for (auto& q : panel.positions) if (q.group == 0) any = true;
            if (!any) { group = 0; panel.groups[0].name = "Switches"; panel.groups[0].role = "free:all"; }
        }
        if (group < 0) group = h.addGroup(panel, "Switches", "free:all");
        auto& g = panel.groups[(size_t) group];
        g.x = draft.area.getX(); g.y = draft.area.getY(); g.columns = draft.cols;
        hintRows[{ p, group }] = draft.rows;
        learningCard = { p, group };
        draft.active = false;
        h.endAnyLearning();
        h.learnInto(p, group, event);
        chosenDevice = p;
        CrashHandler::note("MIDI hardware: a new card of \"" + panel.name + "\" (" + juce::String(draft.cols) + " x " + juce::String(draft.rows) + ") begins with " + m.text());
        told("\"" + panel.name + "\": the first switch is learned. Press the next ones in their order; a click on a waiting place skips it (a gap); a click beside the card ends.");
        rebuildDevices(); rebuild();
    }

    void armValue(juce::Point<int> at)
    {
        stopLearning();
        draft.active = true; draft.value = true;
        if (at.x < 0) at = freePlace({ 74, 124 });
        draft.area = { at.x, at.y, 74, 124 };
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        host().beginAnyLearning(true, [safe](const juce::String& identifier, MidiPanel::Event event)
        {
            if (safe == nullptr) return;
            auto& h = safe->host();
            const int p = h.deviceOfInput(identifier, true);
            if (p < 0) return;
            auto& panel = h.panels[(size_t) p];
            MidiPanel::Msg m; m.kind = event.kind; m.channel = event.channel; m.number = event.number;
            for (auto& v : panel.values) if (v.in == m) { safe->told(m.text() + " is a pedal / roller / fader of \"" + panel.name + "\" already."); return; }
            MidiPanel::Value v;
            v.item = "nothing"; v.in = v.out = m; v.x = safe->draft.area.getX(); v.y = safe->draft.area.getY();
            panel.values.push_back(v);
            safe->stopLearning();
            h.changed();
            safe->chosenDevice = p;
            CrashHandler::note("MIDI hardware: a pedal / roller / fader of \"" + panel.name + "\" learned: " + m.text());
            safe->told("Learned: " + m.text() + " of \"" + panel.name + "\". Click its caption and choose what it moves.");
            safe->rebuildDevices(); safe->rebuild();
        });
        told("Move the pedal, the roller or the fader - it is learned by what it sends.");
        fitCanvas();
        canvas.repaint();
    }

    juce::Point<int> freePlace(juce::Point<int> size) const
    {
        const int width = juce::jmax(700, canvasView.getWidth() - 30);
        for (int y = 12; y < 6000; y += 14)
            for (int x = 12; x + size.x < width; x += 14)
            {
                const juce::Rectangle<int> r(x, y, size.x, size.y);
                bool free = true;
                for (auto& c : cards) if (c.bounds.expanded(8).intersects(r)) { free = false; break; }
                if (free) return { x, y };
            }
        return { 12, 12 };
    }

    MidiPanel::Panel* devicePanel()
    {
        auto& ps = host().panels;
        if (chosenDevice < 0 && ps.size() == 1) chosenDevice = 0;
        if (chosenDevice < 0 || chosenDevice >= (int) ps.size()) { told(ps.empty() ? "Add a device first (\"+ Add device\")." : "Click the device at the left that it belongs to, then again."); return nullptr; }
        return &ps[(size_t) chosenDevice];
    }

    void addDisplay(juce::Point<int> at)
    {
        auto* p = devicePanel();
        if (p == nullptr) return;
        MidiPanel::Display d;
        std::set<int> used;
        for (auto& panel : host().panels) { for (auto& q : panel.positions) used.insert(q.address); for (auto& e : panel.displays) for (int a = 0; a < e.addressCount(); ++a) used.insert(e.address + a); }
        d.address = 1;
        while (used.count(d.address) != 0) ++d.address;
        d.lines[0].item = "organStatus";
        if (at.x < 0) at = freePlace({ 232, 76 });
        d.x = at.x; d.y = at.y;
        p->displays.push_back(d);
        host().changed();
        told("Display " + juce::String(d.address) + " of \"" + p->name + "\" added. Click a line to choose what it shows; click its heading for its kind and its number (\"Show the numbers\" makes every display say its own).");
        rebuild();
    }

    void addSignal(juce::Point<int> at)
    {
        auto* p = devicePanel();
        if (p == nullptr) return;
        if (at.x < 0) at = freePlace({ 236, 112 });
        if (p->readyHex.trim().isEmpty() && p->readyX < 0) { p->readyX = at.x; p->readyY = at.y; told("The amplifiers' signal of \"" + p->name + "\": click \"sends\" and type what the relay listens to, e.g.  note 5 99"); }
        else { MidiPanel::Signal s; s.x = at.x; s.y = at.y; p->signals.push_back(s); told("A signal of \"" + p->name + "\": click \"ON while\" to choose its state, \"sends\" to type its message."); }
        host().changed();
        rebuild();
    }

    void askText(const juce::String& title, const juce::String& message, const juce::String& initial, std::function<void(const juce::String&)> then, bool emptyAllowed = false)
    {
        auto* window = new juce::AlertWindow(title, message, juce::MessageBoxIconType::NoIcon, this);
        window->addTextEditor("text", initial);
        window->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
        window->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        window->enterModalState(true, juce::ModalCallbackFunction::create([safe, window, then, emptyAllowed](int result)
        {
            const auto text = window->getTextEditorContents("text").trim();
            if (safe != nullptr && result == 1 && (emptyAllowed || text.isNotEmpty())) then(text);
        }), true);
    }

    //==========================================================================
    // the canvas
    struct Hit { int card = -1, part = 0, index = -1; };   // part: 1 heading, 2 a place, 3 the corner, 4 the heading's cross, 5 a place's cross, 6 "holds", 7 the counting arrow, 8 another part of the card
    juce::Rectangle<int> headRect(const Card& c) const { return c.bounds.withHeight(headH); }
    juce::Rectangle<int> headCross(const Card& c) const { return { c.bounds.getX() + 4, c.bounds.getY() + 4, 16, 16 }; }
    juce::Rectangle<int> cornerRect(const Card& c) const { return { c.bounds.getRight() - 14, c.bounds.getBottom() - 14, 14, 14 }; }
    juce::Rectangle<int> arrowRect(const Card& c) const { return { c.bounds.getRight() - 24, c.bounds.getY() + 3, 20, 18 }; }
    juce::Rectangle<int> holdsRect(const Card& c) const { return { c.bounds.getRight() - 24 - 110, c.bounds.getY() + 3, 108, 18 }; }
    juce::Rectangle<int> cellRect(const Card& c, int k) const { return c.cells[(size_t) k].translated(c.bounds.getX(), c.bounds.getY()); }
    static juce::Rectangle<int> crossOf(juce::Rectangle<int> cell) { return { cell.getX() + 1, cell.getY() + 1, 15, 15 }; }

    Hit hitAt(juce::Point<int> p) const
    {
        for (int i = (int) cards.size() - 1; i >= 0; --i)
        {
            const auto& c = cards[(size_t) i];
            if (!c.bounds.expanded(2).contains(p)) continue;
            Hit h; h.card = i; h.part = 8;
            const bool removable = c.kind == switches || c.kind == value || c.kind == display || c.kind == signal;
            if (mode == 1 && removable && headCross(c).contains(p)) { h.part = 4; return h; }
            if (c.kind == switches && !c.launchpad)
            {
                if (mode == 1 && cornerRect(c).contains(p)) { h.part = 3; return h; }
                if (mode == 1 && arrowRect(c).contains(p)) { h.part = 7; return h; }
                if (holdsRect(c).contains(p)) { h.part = 6; return h; }
            }
            for (int k = 0; k < (int) c.cells.size(); ++k)
            {
                const auto r = cellRect(c, k);
                if (!r.contains(p)) continue;
                h.part = 2; h.index = k;
                if (c.kind == switches && (mode == 2 || (mode == 1 && !c.launchpad)) && crossOf(r).contains(p) && c.cellPosition[(size_t) k] >= 0) h.part = 5;
                return h;
            }
            if (headRect(c).contains(p)) h.part = 1;
            return h;
        }
        return {};
    }

    struct Canvas final : juce::Component, juce::SettableTooltipClient
    {
        explicit Canvas(ConsoleCanvasContent& c) : content(c) { setWantsKeyboardFocus(true); }
        void paint(juce::Graphics& g) override { content.paintCanvas(g); }
        void mouseDown(const juce::MouseEvent& e) override { content.canvasDown(e); }
        void mouseDrag(const juce::MouseEvent& e) override { content.canvasDrag(e); }
        void mouseUp(const juce::MouseEvent& e) override { content.canvasUp(e); }
        void mouseDoubleClick(const juce::MouseEvent& e) override { content.canvasDoubleClick(e); }
        bool keyPressed(const juce::KeyPress& key) override { if (key == juce::KeyPress::escapeKey) { content.stopLearning(); content.setMode(0); return true; } return false; }
        ConsoleCanvasContent& content;
    };

    static void drawCross(juce::Graphics& g, juce::Rectangle<int> r)
    {
        g.setColour(juce::Colours::red);
        g.fillRoundedRectangle(r.toFloat(), 3.0f);
        g.setColour(juce::Colours::white);
        const auto f = r.toFloat().reduced(4.0f);
        g.drawLine(f.getX(), f.getY(), f.getRight(), f.getBottom(), 2.0f);
        g.drawLine(f.getRight(), f.getY(), f.getX(), f.getBottom(), 2.0f);
    }

    void paintCardBase(juce::Graphics& g, const Card& c, juce::Colour outline, const juce::String& title, const juce::String& right, juce::Colour rightColour, int device)
    {
        const bool chosen = chosenCard >= 0 && chosenCard < (int) cards.size() && &cards[(size_t) chosenCard] == &c;
        g.setColour(juce::Colour(0xff3a3e40));
        g.fillRoundedRectangle(c.bounds.toFloat(), 7.0f);
        g.setColour(outline);
        g.drawRoundedRectangle(c.bounds.toFloat().reduced(1.0f), 7.0f, chosen ? 3.0f : 2.0f);
        int x = c.bounds.getX() + 8;
        const bool cross = mode == 1 && (c.kind == switches || c.kind == value || c.kind == display || c.kind == signal);
        if (cross) { drawCross(g, headCross(c)); x += 16; }
        if (device >= 0) { g.setColour(deviceColour(device)); g.fillEllipse((float) x, (float) c.bounds.getY() + 8.0f, 9.0f, 9.0f); x += 13; }
        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
        const juce::Font rightFont(juce::FontOptions(11.5f));
        const int rightWidth = right.isEmpty() ? 0 : juce::jmin(112, juce::roundToInt(juce::GlyphArrangement::getStringWidth(rightFont, right)) + 8);
        g.drawText(title, x, c.bounds.getY() + 3, juce::jmax(10, c.bounds.getRight() - x - rightWidth - 26), 18, juce::Justification::centredLeft, true);
        if (right.isNotEmpty())
        {
            g.setColour(rightColour);
            g.setFont(rightFont);
            g.drawText(right, holdsRect(c), juce::Justification::centredRight, true);
        }
        if (mode == 1) ArrangeFrame::takeable(g, c.bounds.toFloat().expanded(3.0f), ArrangeFrame::phase());
    }

    void paintCanvas(juce::Graphics& g)
    {
        auto& h = host();
        g.fillAll(juce::Colour(0xff464646));
        if (cards.empty() && !draft.active)
        {
            g.setColour(juce::Colours::lightgrey);
            g.setFont(juce::Font(juce::FontOptions(15.0f)));
            g.drawFittedText("The console as it stands.\n\"+ Add device\" for ready-made hardware (Tabula Magna, Launchpad) - or \"+ Switches\": draw a card and press its switches.\n"
                             "Whatever is learned by a right click on the organ's own console appears here by itself.", getLocalBounds().withTrimmedLeft(0).reduced(40).withHeight(120), juce::Justification::topLeft, 4);
        }
        int learnAt = 0;
        const bool learning = h.isLearning(learnAt);
        for (int ci = 0; ci < (int) cards.size(); ++ci)
        {
            const auto& c = cards[(size_t) ci];
            if (!g.clipRegionIntersects(c.bounds.expanded(6))) continue;
            if (c.kind == switches) paintSwitches(g, c, learning, learnAt);
            else if (c.kind == value) paintValue(g, c);
            else if (c.kind == display) paintDisplay(g, c);
            else if (c.kind == signal) paintSignal(g, c);
            else if (c.kind == keyboard) paintKeyboard(g, c);
            else if (c.kind == coloursCard) paintColours(g, c);
            else if (c.kind == learnedValue) paintLearnedValue(g, c);
            else if (c.kind == bindings) paintBindings(g, c);
        }
        if (draft.active)
        {
            // a card that waits for its first press (or a pedal for its first move): dashed, orange
            g.setColour(onColour());
            juce::Path path; path.addRoundedRectangle(draft.area.toFloat(), 7.0f);
            ArrangeFrame::strokeDashes(g, path, 7.0f, 5.0f, ArrangeFrame::phase(), 2.0f);
            g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
            if (draft.value) g.drawFittedText("move it", draft.area, juce::Justification::centred, 2);
            else
            {
                g.drawText("press its first switch", draft.area.withHeight(headH).reduced(8, 0), juce::Justification::centredLeft, true);
                for (int k = 0; k < draft.cols * draft.rows; ++k)
                    ArrangeFrame::freeCell(g, juce::Rectangle<int>(draft.area.getX() + 6 + (k % draft.cols) * (cellW + cellGap), draft.area.getY() + headH + 4 + (k / draft.cols) * (cellH + cellGap), cellW, cellH).toFloat());
            }
        }
        if (drawing)
        {
            g.setColour(onColour());
            juce::Path path; path.addRectangle(drawRect.toFloat());
            ArrangeFrame::strokeDashes(g, path, 7.0f, 5.0f, 0.0f, 2.0f);
            g.setColour(juce::Colours::black.withAlpha(0.85f));
            const juce::Rectangle<int> note(drawRect.getRight() + 8, drawRect.getBottom() - 24, 70, 24);
            g.fillRoundedRectangle(note.toFloat(), 5.0f);
            g.setColour(onColour());
            g.setFont(juce::Font(juce::FontOptions(15.0f, juce::Font::bold)));
            g.drawText(juce::String(drawCols) + " x " + juce::String(drawRows), note, juce::Justification::centred);
        }
        if (dragKind != 0 && dragGhost.isValid())
        {
            g.setOpacity(0.8f);
            g.drawImageAt(dragGhost, dragPoint.x - dragGhost.getWidth() / 2, dragPoint.y - dragGhost.getHeight() / 2);
            g.setOpacity(1.0f);
            if (dragAlso) { g.setColour(onColour()); g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold))); g.drawText("+ as well", dragPoint.x + 30, dragPoint.y - 8, 90, 16, juce::Justification::centredLeft); }
            const auto target = hitAt(dragPoint);
            if (target.card >= 0 && target.part == 2) { g.setColour(onColour()); g.drawRoundedRectangle(cellRect(cards[(size_t) target.card], target.index).toFloat().expanded(2.0f), 5.0f, 2.5f); }
        }
    }

    void paintSwitches(juce::Graphics& g, const Card& c, bool learning, int learnAt)
    {
        auto& h = host();
        auto& p = h.panels[(size_t) c.panel];
        const auto& group = p.groups[(size_t) c.index];
        paintCardBase(g, c, roleColour(group.role), group.name, c.launchpad ? juce::String() : holdsText(group.role) + "  v", roleColour(group.role).brighter(0.2f), c.panel);
        if (mode == 1 && !c.launchpad)
        {
            g.setColour(juce::Colours::lightgrey);
            g.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
            g.drawText(group.byColumns ? juce::String::fromUTF8("\xe2\x86\x93") : juce::String::fromUTF8("\xe2\x86\x92"), arrowRect(c), juce::Justification::centred);
            juce::Path corner; const auto r = cornerRect(c).toFloat();
            corner.addTriangle(r.getRight(), r.getY(), r.getRight(), r.getBottom(), r.getX(), r.getBottom());
            g.setColour(juce::Colours::grey); g.fillPath(corner);
        }
        const bool learnsHere = learningCard == std::make_pair(c.panel, c.index);
        bool waitingShown = false;
        for (int k = 0; k < (int) c.cells.size(); ++k)
        {
            const auto r = cellRect(c, k);
            const int pos = c.cellPosition[(size_t) k];
            const bool round = c.launchpad && (k < 8 || k >= 72);
            if (pos < 0 || p.positions[(size_t) pos].isGap())
            {
                // a free place: the one that waits for a press is orange
                const bool waits = (pos < 0 && learnsHere && !waitingShown) || (pos >= 0 && learning && h.learningPanel == c.panel && learnAt == pos);
                if (pos < 0 && learnsHere) waitingShown = true;
                if (waits)
                {
                    g.setColour(onColour());
                    g.drawRoundedRectangle(r.toFloat().reduced(1.0f), 4.0f, 2.5f);
                    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
                    g.drawText("press it", r, juce::Justification::centred);
                }
                else ArrangeFrame::freeCell(g, r.toFloat().reduced(1.0f));
                continue;
            }
            const auto shown = h.shownAt(p, pos);
            const auto& position = p.positions[(size_t) pos];
            const bool clash = pos < (int) p.clash.size() && p.clash[(size_t) pos] != 0;
            const auto colour = MidiPanelContent::colourOfCode(shown.colour);
            g.setColour(shown.on ? (p.lamps != 0 ? colour : onColour()) : juce::Colour(0xff263238));
            if (round) g.fillEllipse(r.toFloat().reduced(5.0f)); else g.fillRoundedRectangle(r.toFloat(), 4.0f);
            g.setColour(clash ? juce::Colours::red : chosenCell == std::make_pair(c.panel, pos) ? onColour() : juce::Colours::grey);
            if (round) g.drawEllipse(r.toFloat().reduced(5.0f), 1.0f); else g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 4.0f, clash || chosenCell == std::make_pair(c.panel, pos) ? 2.0f : 1.0f);
            const bool dark = shown.on;
            g.setColour(dark ? juce::Colours::black : shown.caption.isEmpty() ? juce::Colours::grey : (shown.colour != 0 ? colour : juce::Colours::white));
            g.setFont(juce::Font(juce::FontOptions(c.launchpad ? 9.5f : 11.0f, juce::Font::bold)));
            if (mode == 1 && !c.launchpad)
            {
                g.drawText(shown.caption.isEmpty() ? juce::String("(free)") : shown.caption, r.reduced(3, 0).withTrimmedBottom(14).withTrimmedLeft(12), juce::Justification::centred, true);
                g.setFont(juce::Font(juce::FontOptions(9.5f)));
                g.setColour(clash ? juce::Colours::red : dark ? juce::Colours::black : juce::Colours::lightgrey);
                g.drawText(clash ? position.in.text() + " = key of " + MidiPanel::divisionNumeral(p.clash[(size_t) pos] - 1) : position.in.text(), r.reduced(3, 1).removeFromBottom(13), juce::Justification::centred, true);
            }
            else if (shown.caption.isEmpty()) g.drawText(mode == 2 && position.isFree() ? "(free)" : "", r, juce::Justification::centred);
            else g.drawFittedText(shown.line2.isEmpty() ? shown.line1 : (round && shown.line1 == "Combination" ? juce::String("Comb.") : shown.line1) + "\n" + shown.line2,
                                  r.reduced(round ? 7 : 2, 1), juce::Justification::centred, 2, 0.8f);
            // what can be taken now: every switch while the console is built (ready-made hardware is what it is),
            // a stop on its switch while the organ is arranged
            if ((mode == 2 && position.isFree()) || (mode == 1 && !c.launchpad))
            {
                ArrangeFrame::takeable(g, r.toFloat().reduced(2.5f), ArrangeFrame::phase() + (float) k * 3.0f);
                if (mode == 1 || (position.isFree() && shown.caption.isNotEmpty())) drawCross(g, crossOf(r));
            }
        }
    }

    void paintValue(juce::Graphics& g, const Card& c)
    {
        auto& p = host().panels[(size_t) c.panel];
        const auto& v = p.values[(size_t) c.index];
        // outlined in the colour of what it moves (a swell: its division's)
        const auto outline = v.item == "swell" ? MidiPanelContent::colourOfCode(host().colours.divisions[juce::jlimit(0, 7, v.division)])
                           : v.item == "crescendo" ? MidiPanelContent::colourOfCode(host().colours.crescendo) : juce::Colours::grey;
        paintCardBase(g, c, outline, {}, {}, juce::Colours::grey, c.panel);
        int whole = -1;
        const double x = v.item == "nothing" ? 0.0 : juce::jlimit(0.0, 1.0, host().valueOf(v.item, v.division, whole));
        const juce::Rectangle<int> bar(c.bounds.getCentreX() - 8, c.bounds.getY() + headH + 2, 16, 62);
        g.setColour(juce::Colour(0xff263238)); g.fillRect(bar);
        g.setColour(juce::Colour(0xff3c82be)); g.fillRect(bar.withTop(bar.getBottom() - juce::roundToInt(x * bar.getHeight())));
        g.setColour(v.item == "nothing" ? onColour() : juce::Colours::white);
        g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        g.drawFittedText(v.item == "nothing" ? juce::String("click:\nwhat it moves") : MidiPanelHost::valueName(v) + (v.inverse ? juce::String("\n(inverse)") : juce::String()),
                         c.bounds.withTop(bar.getBottom() + 2).reduced(3, 2), juce::Justification::centred, 2, 0.8f);
    }

    void paintDisplay(juce::Graphics& g, const Card& c)
    {
        auto& p = host().panels[(size_t) c.panel];
        const auto& d = p.displays[(size_t) c.index];
        static const char* const kinds[] = { "2 x 16", "MiDisp", "MiDisp3", "KWIKAMO", "Sowa gen. 2" };
        paintCardBase(g, c, juce::Colours::grey, "Display " + juce::String(d.address), juce::String(kinds[juce::jlimit(0, 4, d.kind)]) + "  v", juce::Colours::lightgrey, c.panel);
        if (c.cells.empty()) return;
        const auto screen = cellRect(c, 0).getUnion(cellRect(c, (int) c.cells.size() - 1)).expanded(2);
        g.setColour(juce::Colour(0xff080a08)); g.fillRect(screen);
        for (int l = 0; l < (int) c.cells.size(); ++l)
        {
            juce::String text; int colour = 1; bool bar = false; double barValue = 0.0;
            if (d.kind == 4)
            {
                const auto sent = p.sowaSent.find(d.address * 16 + l);
                const auto state = sent != p.sowaSent.end() ? sent->second : juce::String();
                colour = state.getIntValue();
                text = state.fromFirstOccurrenceOf("|", false, false).fromFirstOccurrenceOf("|", false, false);
                if (text.startsWithChar((juce::juce_wchar) 1)) { bar = true; barValue = text.substring(1).getIntValue() / 100.0; }
            }
            else
            {
                const auto sent = p.displaySent.find(d.address + l / 2);
                const auto fields = sent != p.displaySent.end() ? juce::StringArray::fromTokens(sent->second, "|", "") : juce::StringArray();
                colour = fields.size() > 0 ? fields[0].getIntValue() : 1;
                text = fields.size() > 1 + (l % 2) ? fields[1 + (l % 2)] : juce::String();
            }
            const auto r = cellRect(c, l);
            g.setColour(MidiPanelContent::colourOfCode(colour == 0 ? 1 : colour));
            if (bar) { g.drawRect(r.reduced(4, 4)); g.fillRect(r.reduced(6, 6).withWidth(juce::roundToInt((r.getWidth() - 12) * juce::jlimit(0.0, 1.0, barValue)))); }
            else
            {
                g.setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), d.kind == 3 ? 12.0f : 14.0f, juce::Font::bold)));
                g.drawText(text, r.reduced(4, 0), juce::Justification::centredLeft, false);
            }
            if (text.isEmpty() && l < (int) d.lines.size() && d.lines[(size_t) l].item == "blank") { g.setColour(juce::Colours::grey); g.setFont(juce::Font(juce::FontOptions(10.5f))); g.drawText("click: what this line shows", r.reduced(4, 0), juce::Justification::centredLeft, true); }
        }
        if (d.kind == 3)
            for (int m = 0; m < 8 && m < (int) d.marks.size(); ++m)
            {
                const auto r = markRect(c, m).toFloat();
                g.setColour(host().markState(d.marks[(size_t) m].item) ? juce::Colour(0xff3ce65a) : juce::Colour(0xff283c2c));
                g.fillEllipse(r);
                g.setColour(juce::Colours::grey); g.drawEllipse(r, 1.0f);
            }
    }
    juce::Rectangle<int> markRect(const Card& c, int m) const { return { m % 2 == 0 ? c.bounds.getX() + 6 : c.bounds.getRight() - 20, c.bounds.getY() + headH + 10 + (m / 2) * 28, 14, 14 }; }

    // the parts of a signal's card
    juce::Rectangle<int> signalRow(const Card& c, int n) const { return { c.bounds.getX() + 8, c.bounds.getY() + headH + 2 + n * 21, c.bounds.getWidth() - 62, 19 }; }
    juce::Rectangle<int> signalButton(const Card& c, int n) const { return { c.bounds.getX() + 8 + n * 82, c.bounds.getBottom() - 24, 78, 20 }; }

    void paintSignal(juce::Graphics& g, const Card& c)
    {
        auto& h = host();
        auto& p = h.panels[(size_t) c.panel];
        const bool amplifiers = c.index < 0;
        const auto when = amplifiers ? juce::String("ready") : p.signals[(size_t) c.index].when;
        const auto on = amplifiers ? p.readyHex : p.signals[(size_t) c.index].on;
        const auto off = amplifiers ? p.endHex : p.signals[(size_t) c.index].off;
        paintCardBase(g, c, juce::Colours::grey, amplifiers ? juce::String("Amplifiers") : p.signals[(size_t) c.index].name, {}, juce::Colours::grey, c.panel);
        const bool lit = h.markState(when) && on.trim().isNotEmpty();
        const juce::Rectangle<float> lamp((float) c.bounds.getRight() - 44.0f, (float) c.bounds.getY() + headH + 4.0f, 32.0f, 32.0f);
        g.setColour(lit ? juce::Colour(0xff3ce65a) : juce::Colour(0xff283c2c)); g.fillEllipse(lamp);
        g.setColour(juce::Colours::grey); g.drawEllipse(lamp, 1.0f);
        g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        g.setColour(lit ? juce::Colour(0xff8cff9c) : juce::Colours::lightgrey);
        g.drawText(lit ? "ON" : "off", lamp.toNearestInt().translated(0, 32).withHeight(14), juce::Justification::centred);
        static const std::map<juce::String, juce::String> names{ { "ready", "everything is ready" }, { "recording", "recording" }, { "set", "Set is lit" }, { "clipping", "the output clips" },
                                                                   { "crescendo", "the crescendo is on" }, { "loading", "the organ is loading" }, { "messages", "a new message waits" } };
        const auto named = names.find(when);
        const juce::String rows[3] = { "ON while:  " + (named != names.end() ? named->second : when) + (amplifiers ? juce::String() : juce::String("  v")),
                                       "sends:  " + (on.trim().isEmpty() ? juce::String("(click and type, e.g. note 5 99)") : on),
                                       "at the end:  " + (off.trim().isEmpty() ? juce::String("(the same, off)") : off) };
        g.setFont(juce::Font(juce::FontOptions(11.5f)));
        for (int n = 0; n < 3; ++n)
        {
            g.setColour(n == 1 && on.trim().isEmpty() ? onColour() : juce::Colours::white);
            g.drawText(rows[n], signalRow(c, n), juce::Justification::centredLeft, true);
        }
        for (int n = 0; n < 2; ++n)
        {
            const auto r = signalButton(c, n);
            g.setColour(juce::Colour(0xff263238)); g.fillRoundedRectangle(r.toFloat(), 5.0f);
            g.setColour(juce::Colours::grey); g.drawRoundedRectangle(r.toFloat(), 5.0f, 1.0f);
            g.setColour(juce::Colours::white); g.drawText(n == 0 ? "ON now" : "OFF now", r, juce::Justification::centred);
        }
    }

    void paintKeyboard(juce::Graphics& g, const Card& c)
    {
        const auto& config = owner.manualConfigs[(size_t) c.index];
        const auto deviceName = config.deviceIdentifier.isEmpty() ? juce::String("no MIDI device yet") : host().inputNameOf(config.deviceIdentifier);
        int stage = 0;
        const bool learns = host().keyboardLearningNow(stage) == c.index;
        paintCardBase(g, c, learns ? onColour() : juce::Colours::grey, MidiPanel::divisionNumeral(c.index) + (config.alias.isNotEmpty() ? " " + config.alias : juce::String()), {}, juce::Colours::grey, -1);
        const juce::Rectangle<int> keys(c.bounds.getX() + 8, c.bounds.getY() + headH + 2, c.bounds.getWidth() - 16, 22);
        g.setColour(juce::Colour(0xffe6e6e6)); g.fillRect(keys);
        const float unit = (float) keys.getWidth() / 128.0f;
        g.setColour(juce::Colours::black.withAlpha(0.55f));
        g.fillRect(juce::Rectangle<float>((float) keys.getX(), (float) keys.getY(), unit * (float) config.compassLow, (float) keys.getHeight()));
        g.fillRect(juce::Rectangle<float>((float) keys.getX() + unit * (float) (config.compassHigh + 1), (float) keys.getY(), unit * (float) (127 - config.compassHigh), (float) keys.getHeight()));
        g.setColour(juce::Colours::black);
        for (int n = 0; n < 128; ++n) if (juce::MidiMessage::isMidiNoteBlack(n)) g.fillRect(juce::Rectangle<float>((float) keys.getX() + unit * (float) n, (float) keys.getY(), unit, 13.0f));
        g.setColour(learns ? onColour() : juce::Colours::lightgrey);
        g.setFont(juce::Font(juce::FontOptions(11.5f)));
        g.drawText(learns ? juce::String("press its ") + (stage == 0 ? "LOWEST" : "HIGHEST") + " key"
                          : (deviceName.isEmpty() ? juce::String("(its device is not there now)") : deviceName) + ", channel " + juce::String(config.midiChannel) + ", keys " + juce::String(config.compassLow) + "-" + juce::String(config.compassHigh),
                   c.bounds.withTop(keys.getBottom() + 2).reduced(8, 2), juce::Justification::centredLeft, true);
    }

    static juce::String colourName(int i)
    {
        if (i < 8) return MidiPanel::divisionNumeral(i);
        static const char* const names[] = { "couplers", "tremulants", "noises", "buttons", "ON", "crescendo", "combination", "organ", "other", "" };
        return names[juce::jlimit(0, 9, i - 8)];
    }
    int& colourValue(int i)
    {
        auto& c = host().colours;
        if (i < 8) return c.divisions[i];
        int* const list[] = { &c.couplers, &c.tremulants, &c.noises, &c.buttons, &c.on, &c.crescendo, &c.combination, &c.organ, &c.other };
        return *list[juce::jlimit(0, 8, i - 8)];
    }

    void paintColours(juce::Graphics& g, const Card& c)
    {
        paintCardBase(g, c, juce::Colours::grey, "Colours  (the whole console) - click a dot", {}, juce::Colours::grey, -1);
        g.setFont(juce::Font(juce::FontOptions(11.0f)));
        for (int i = 0; i < 17; ++i)
        {
            const auto r = cellRect(c, i);
            const int code = colourValue(i);
            g.setColour(i == 12 && code == 0 ? juce::Colour(0xff505050) : MidiPanelContent::colourOfCode(code));
            g.fillEllipse((float) r.getX(), (float) r.getY() + 3.0f, 14.0f, 14.0f);
            g.setColour(juce::Colours::grey); g.drawEllipse((float) r.getX(), (float) r.getY() + 3.0f, 14.0f, 14.0f, 1.0f);
            g.setColour(juce::Colours::white);
            g.drawText(colourName(i), r.withTrimmedLeft(18), juce::Justification::centredLeft, true);
        }
    }

    void paintLearnedValue(juce::Graphics& g, const Card& c)
    {
        paintCardBase(g, c, juce::Colours::grey, "learned on the console", {}, juce::Colours::grey, -1);
        for (auto& view : host().learnedViews())
            if (view.target == c.key)
            {
                g.setColour(juce::Colours::white);
                g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
                g.drawText(view.caption + (view.inverse ? "  (inverse)" : ""), c.bounds.withTop(c.bounds.getY() + headH).withHeight(17).reduced(8, 0), juce::Justification::centredLeft, true);
                g.setColour(juce::Colours::lightgrey);
                g.setFont(juce::Font(juce::FontOptions(10.5f)));
                g.drawText(view.message + "  " + view.device, c.bounds.withTop(c.bounds.getY() + headH + 17).withHeight(16).reduced(8, 0), juce::Justification::centredLeft, true);
            }
    }

    void paintBindings(juce::Graphics& g, const Card& c)
    {
        paintCardBase(g, c, juce::Colours::grey, "Learned on the console (earlier)", {}, juce::Colours::grey, -1);
        for (int k = 0; k < (int) c.cells.size() && k < (int) learnedSwitches.size(); ++k)
        {
            const auto r = cellRect(c, k);
            const auto& view = learnedSwitches[(size_t) k];
            g.setColour(view.on ? onColour() : juce::Colour(0xff263238)); g.fillRoundedRectangle(r.toFloat(), 4.0f);
            g.setColour(juce::Colours::grey); g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 4.0f, 1.0f);
            g.setColour(view.on ? juce::Colours::black : view.there ? juce::Colours::white : juce::Colours::grey);
            g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
            g.drawText(view.caption, r.reduced(3, 0).withTrimmedBottom(14), juce::Justification::centred, true);
            g.setFont(juce::Font(juce::FontOptions(9.5f)));
            g.drawText(view.message, r.reduced(3, 1).removeFromBottom(13), juce::Justification::centred, true);
        }
    }

    //==========================================================================
    // the mouse
    void canvasDown(const juce::MouseEvent& e)
    {
        canvas.grabKeyboardFocus();
        pressPoint = e.getPosition();
        pressHit = hitAt(pressPoint);
        pressMs = juce::Time::getMillisecondCounterHiRes();
        dragKind = 0; drawing = false; moved = false;
        if (e.mods.isPopupMenu() && !(mode == 2 && pressHit.part == 2)) { contextMenu(pressHit, pressPoint); pressHit = {}; pressMs = 0.0; return; }
        dragAlso = e.mods.isShiftDown() || e.mods.isRightButtonDown();
        if (pressHit.card >= 0) pressOffset = pressPoint - cards[(size_t) pressHit.card].bounds.getPosition();
    }

    void canvasDrag(const juce::MouseEvent& e)
    {
        const auto at = e.getPosition();
        if (!moved && at.getDistanceFrom(pressPoint) < 6) return;
        if (!moved)
        {
            moved = true; pressMs = 0.0;
            if (pressHit.card < 0)
            {
                if (mode == 1) drawing = true;   // "Build your console": a drag on the free console draws a new card of switches
            }
            else
            {
                const auto& c = cards[(size_t) pressHit.card];
                if (pressHit.part == 1 || (pressHit.part == 8 && c.kind != switches) || (pressHit.part == 2 && c.kind != switches && mode == 0)) dragKind = 1;   // the card, by its heading
                else if (pressHit.part == 3) dragKind = 4;                                                         // its corner: another shape
                else if (pressHit.part == 2 && c.kind == switches && !c.launchpad && mode == 1 && c.cellPosition[(size_t) pressHit.index] >= 0) dragKind = 2;   // a switch
                else if (pressHit.part == 2 && c.kind == switches && mode == 2 && c.cellPosition[(size_t) pressHit.index] >= 0
                         && host().panels[(size_t) c.panel].positions[(size_t) c.cellPosition[(size_t) pressHit.index]].isFree()) dragKind = 3;                  // a stop
                else if (pressHit.part == 2 || pressHit.part == 8) dragKind = c.kind == switches && mode != 0 ? 0 : 1;
                if (dragKind == 2 || dragKind == 3) dragGhost = canvas.createComponentSnapshot(cellRect(c, pressHit.index), true, 1.0f);
            }
        }
        dragPoint = at;
        if (drawing)
        {
            drawRect = juce::Rectangle<int>(pressPoint, at);
            drawCols = juce::jlimit(1, 24, (drawRect.getWidth() + cellGap) / (cellW + cellGap));
            drawRows = juce::jlimit(1, 24, (drawRect.getHeight() - headH + cellGap) / (cellH + cellGap));
        }
        else if (dragKind == 1 && pressHit.card >= 0) cards[(size_t) pressHit.card].bounds.setPosition(juce::jmax(4, at.x - pressOffset.x), juce::jmax(4, at.y - pressOffset.y));
        else if (dragKind == 4 && pressHit.card >= 0)
        {
            auto& c = cards[(size_t) pressHit.card];
            auto& group = host().panels[(size_t) c.panel].groups[(size_t) c.index];
            const int cols = juce::jlimit(1, 24, (at.x - c.bounds.getX() - 12 + cellW / 2 + cellGap) / (cellW + cellGap));
            if (cols != group.columns) { group.columns = cols; const auto place = c.bounds.getPosition(); c.cells.clear(); c.cellPosition.clear(); shapeSwitches(c, host().panels[(size_t) c.panel], c.index); c.bounds.setPosition(place); }
        }
        if (e.mods.isShiftDown()) dragAlso = true;
        canvas.repaint();
    }

    void canvasUp(const juce::MouseEvent& e)
    {
        const auto at = e.getPosition();
        const auto hit = pressHit;
        const int kind = dragKind;
        const bool wasDrawing = drawing;
        dragKind = 0; drawing = false; pressMs = 0.0; dragGhost = {};
        if (wasDrawing) { armed = 0; beginDraft(juce::Rectangle<int>(pressPoint, at).withSize(10, 10).withPosition(juce::jmin(pressPoint.x, at.x), juce::jmin(pressPoint.y, at.y)), drawCols, drawRows); return; }
        if (!moved) { if (hit.card >= 0 || !e.mods.isPopupMenu()) clicked(hit, at); return; }
        if (hit.card < 0 || hit.card >= (int) cards.size()) { canvas.repaint(); return; }
        auto& h = host();
        const auto c = cards[(size_t) hit.card];   // a copy: the cards are made anew below
        if (kind == 1) { setPlace(c, c.bounds.getPosition()); store(); fitCanvas(); canvas.repaint(); return; }
        if (kind == 4) { h.save(); ++h.version; rebuild(); return; }
        const auto target = hitAt(at);
        if (kind == 2)   // a switch to another place: of its card, of another card of its device, or onto the free console (a new card)
        {
            const int from = c.cellPosition[(size_t) hit.index];
            auto& panel = h.panels[(size_t) c.panel];
            if (target.card < 0)
            {
                const auto old = panel.groups[(size_t) c.index];
                const int group = h.addGroup(panel, "Switches", old.role);
                panel.groups[(size_t) group].x = juce::jmax(4, at.x - cellW / 2); panel.groups[(size_t) group].y = juce::jmax(4, at.y - headH - cellH / 2);
                panel.groups[(size_t) group].momentary = old.momentary;
                h.movePosition(panel, from, group, -1);
                told("A new card begins there. Double-click its name; click \"holds\" to say what it is for.");
            }
            else
            {
                const auto& t = cards[(size_t) target.card];
                if (t.kind != switches || t.launchpad) { rebuild(); return; }
                if (t.panel != c.panel) { told("A switch stays with its device: it comes in through that device's MIDI in."); rebuild(); return; }
                const int before = target.part == 2 || target.part == 5 ? t.cellPosition[(size_t) target.index] : -1;
                if (before == from) { rebuild(); return; }
                h.movePosition(panel, from, t.index, before);
            }
            rebuild();
            return;
        }
        if (kind == 3)   // a stop onto another switch
        {
            if (target.card >= 0 && (target.part == 2 || target.part == 5) && cards[(size_t) target.card].kind == switches)
            {
                const auto& t = cards[(size_t) target.card];
                const int to = t.cellPosition[(size_t) target.index];
                if (to >= 0) h.placeThing(c.panel, c.cellPosition[(size_t) hit.index], t.panel, to, dragAlso);
            }
            rebuild();
            return;
        }
        canvas.repaint();
    }

    void canvasDoubleClick(const juce::MouseEvent& e)
    {
        const auto hit = hitAt(e.getPosition());
        if (hit.card < 0 || hit.part != 1) return;
        const auto c = cards[(size_t) hit.card];
        if (c.kind == switches)
            askText("The card's name", "What this part of the console is called (\"Left jamb\", \"Under manual II\"):", host().panels[(size_t) c.panel].groups[(size_t) c.index].name, [this, c](const juce::String& name)
            {
                auto& ps = host().panels;
                if (c.panel < (int) ps.size() && c.index < (int) ps[(size_t) c.panel].groups.size()) { ps[(size_t) c.panel].groups[(size_t) c.index].name = name; store(); rebuild(); }
            });
        else if (c.kind == signal && c.index >= 0)
            askText("The signal's name", "What it is (\"Recording lamp\"):", host().panels[(size_t) c.panel].signals[(size_t) c.index].name, [this, c](const juce::String& name)
            {
                auto& ps = host().panels;
                if (c.panel < (int) ps.size() && c.index < (int) ps[(size_t) c.panel].signals.size()) { ps[(size_t) c.panel].signals[(size_t) c.index].name = name; store(); rebuild(); }
            });
    }

    // a click (no drag)
    void clicked(const Hit& hit, juce::Point<int> at)
    {
        auto& h = host();
        if (hit.card < 0)
        {
            // beside everything: the learning ends; a mode ends (as a click on the free workspace ends the arranging of the stop grid)
            int learnAt = 0, stage = 0;
            if (draft.active || learningCard.first >= 0 || h.anyLearningNow() || h.isLearning(learnAt) || h.keyboardLearningNow(stage) >= 0)
            {
                stopLearning();
                if (h.keyboardLearningNow(stage) >= 0) h.endKeyboardLearning();
                told("Learning ended.");
                rebuild();
            }
            else if (armed != 0) armed = 0;
            else if (mode != 0) setMode(0);
            chosenCard = -1; chosenCell = { -1, -1 };
            updateChosen(); canvas.repaint();
            return;
        }
        const auto c = cards[(size_t) hit.card];
        chosenCard = hit.card;
        if (c.panel >= 0) { chosenDevice = c.panel; deviceList.repaint(); }
        if (hit.part == 4) { removeCard(c); return; }
        if (c.kind == switches) clickedSwitches(c, hit, at);
        else if (c.kind == value) valueMenu(c);
        else if (c.kind == display) clickedDisplay(c, hit, at);
        else if (c.kind == signal) clickedSignal(c, at);
        else if (c.kind == keyboard) keyboardMenu(c);
        else if (c.kind == coloursCard) { if (hit.part == 2 && hit.index < 17) colourMenu(hit.index); }
        else if (c.kind == learnedValue) learnedMenu(c.key);
        else if (c.kind == bindings) { if (hit.part == 2 && hit.index < (int) learnedSwitches.size()) learnedMenu(learnedSwitches[(size_t) hit.index].target); }
        updateChosen();
        canvas.repaint();
    }

    void clickedSwitches(const Card& c, const Hit& hit, juce::Point<int>)
    {
        auto& h = host();
        auto& panel = h.panels[(size_t) c.panel];
        if (hit.part == 6) { roleMenu(c); return; }
        if (hit.part == 7) { panel.groups[(size_t) c.index].byColumns = !panel.groups[(size_t) c.index].byColumns; store(); rebuild(); return; }
        if (hit.part != 2 && hit.part != 5) { chosenCell = { -1, -1 }; return; }
        const int pos = c.cellPosition[(size_t) hit.index];
        if (mode == 1)
        {
            if (hit.part == 5 && pos >= 0)
            {
                CrashHandler::note("MIDI hardware: switch " + juce::String(pos + 1) + " of \"" + panel.name + "\" (" + panel.positions[(size_t) pos].in.text() + ") removed");
                stopLearning();
                h.erasePosition(panel, pos);
                h.changed();
                rebuild();
                return;
            }
            if (pos < 0)
            {
                // the spare place: while the card is learned a click skips it (a gap); else the card begins to learn here
                if (learningCard == std::make_pair(c.panel, c.index)) { h.addGap(panel, c.index); h.beginLearningGroup(c.panel, c.index); told("A gap: that place stays free. Press the next switch."); }
                else { stopLearning(); learningCard = { c.panel, c.index }; h.beginLearningGroup(c.panel, c.index); told("Press the switch that stands there (and the next ones); a click beside the card ends."); }
                rebuild();
                return;
            }
            if (panel.positions[(size_t) pos].isGap()) { stopLearning(); h.beginLearning(c.panel, pos, false); told("Press the switch that stands on that place."); rebuild(); return; }
        }
        if (mode == 2 && pos >= 0 && panel.positions[(size_t) pos].isFree())
        {
            const bool holds = pos < (int) panel.content.size() && h.itemOf(panel.content[(size_t) pos]) != nullptr;
            if (hit.part == 5 && holds) { h.setContent(panel, pos, {}); rebuild(); return; }   // the cross: the stop is taken off this switch
            if (!holds) { contentMenu(c.panel, pos); return; }                                  // a free switch: the list
        }
        chosenCell = { c.panel, pos };
    }

    void removeCard(const Card& c)
    {
        auto& h = host();
        auto& panel = h.panels[(size_t) c.panel];
        stopLearning();
        if (c.kind == value) { panel.values.erase(panel.values.begin() + c.index); h.changed(); rebuild(); return; }
        if (c.kind == display) { panel.displays.erase(panel.displays.begin() + c.index); h.changed(); rebuild(); return; }
        if (c.kind == signal)
        {
            if (c.index < 0) { panel.readyHex.clear(); panel.endHex.clear(); panel.readyX = panel.readyY = -1; }
            else panel.signals.erase(panel.signals.begin() + c.index);
            h.changed(); rebuild(); return;
        }
        int count = 0;
        for (auto& q : panel.positions) if (q.group == c.index) ++count;
        auto remove = [this, c]
        {
            auto& hh = host();
            if (c.panel >= (int) hh.panels.size()) return;
            auto& p = hh.panels[(size_t) c.panel];
            if (c.index >= (int) p.groups.size()) return;
            for (int i = (int) p.positions.size() - 1; i >= 0; --i) if (p.positions[(size_t) i].group == c.index) hh.erasePosition(p, i);
            if (p.groups.size() > 1)
            {
                p.groups.erase(p.groups.begin() + c.index);
                for (auto& q : p.positions) if (q.group > c.index) --q.group;
            }
            else { p.groups[0].x = p.groups[0].y = -1; }
            hh.changed();
            CrashHandler::note("MIDI hardware: a card of \"" + p.name + "\" removed");
            rebuild();
        };
        if (count == 0) { remove(); return; }
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::QuestionIcon, "Remove the card", "Remove \"" + panel.groups[(size_t) c.index].name + "\" with its " + juce::String(count) + " switch(es)?", "Remove", "Cancel", this,
            juce::ModalCallbackFunction::create([safe, remove](int result) { if (safe != nullptr && result == 1) remove(); }));
    }

    //==========================================================================
    // the menus (every choice by a click)
    void contextMenu(const Hit& hit, juce::Point<int> at)
    {
        juce::PopupMenu menu;
        menu.addItem(1, mode == 1 ? "Leave \"Build your console\"" : "Build your console (the hardware)");
        menu.addItem(2, mode == 2 ? "Leave \"Arrange this organ\"" : "Arrange this organ (which stop on which switch)");
        if (hit.card < 0)
        {
            menu.addSeparator();
            menu.addItem(10, "Switches here  (drag out their shape, then press them)");
            menu.addItem(11, "Pedal, roller, fader here  (move it)");
            menu.addItem(12, "Display here");
            menu.addItem(13, "Signal here  (amplifiers, a lamp ...)");
        }
        else if (cards[(size_t) hit.card].kind == switches && hit.part == 2 && cards[(size_t) hit.card].cellPosition[(size_t) hit.index] >= 0)
        {
            menu.addSeparator();
            menu.addItem(20, "Learn this switch again (press it)");
            menu.addItem(21, "Blink its LED");
        }
        menu.addSeparator();
        menu.addItem(30, "Manual: MIDI hardware");
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        const auto c = hit.card >= 0 ? cards[(size_t) hit.card] : Card();
        menu.showMenuAsync(juce::PopupMenu::Options(), [safe, hit, at, c](int chosen)
        {
            if (safe == nullptr || chosen == 0) return;
            auto& h = safe->host();
            if (chosen == 1) safe->setMode(safe->mode == 1 ? 0 : 1);
            else if (chosen == 2) safe->setMode(safe->mode == 2 ? 0 : 2);
            else if (chosen == 10) { safe->setMode(1); safe->beginDraft({ at.x, at.y, 10, 10 }, 4, 2); safe->told("A card of 4 x 2 waits there for its first press - or draw another shape with \"+ Switches\". Press its first switch."); }
            else if (chosen == 11) safe->armValue(at);
            else if (chosen == 12) safe->addDisplay(at);
            else if (chosen == 13) safe->addSignal(at);
            else if (chosen == 20 && c.panel < (int) h.panels.size()) { safe->stopLearning(); h.beginLearning(c.panel, c.cellPosition[(size_t) hit.index], false); safe->told("Press that switch."); }
            else if (chosen == 21 && c.panel < (int) h.panels.size()) h.blinkLed(h.panels[(size_t) c.panel], c.cellPosition[(size_t) hit.index]);
            else if (chosen == 30) safe->owner.showManualSection("MIDI hardware");
        });
    }

    void roleMenu(const Card& c)
    {
        auto& panel = host().panels[(size_t) c.panel];
        const auto role = panel.groups[(size_t) c.index].role;
        juce::StringArray divisionsNow;
        if (role.startsWith("free:division:")) divisionsNow.add(juce::String(role.getTrailingIntValue()));
        else if (role.startsWith("free:divisions:")) divisionsNow = juce::StringArray::fromTokens(role.fromLastOccurrenceOf(":", false, false), ",", "");
        juce::PopupMenu menu, stops, couplers, divisional;
        menu.addSectionHeader("\"" + panel.groups[(size_t) c.index].name + "\" holds");
        for (int d = 0; d < 8; ++d) stops.addItem(100 + d, MidiPanel::divisionNumeral(d), true, divisionsNow.contains(juce::String(d)));
        menu.addSubMenu("Stops and tremulant of  (tick one division or several)", stops);
        couplers.addItem(200, "every keyboard", true, role == "free:couplers");
        for (int d = 0; d < 8; ++d) couplers.addItem(201 + d, "the keyboard " + MidiPanel::divisionNumeral(d), true, role == "free:couplers:" + juce::String(d));
        menu.addSubMenu("Couplers of", couplers);
        for (int d = 0; d < 8; ++d) divisional.addItem(300 + d, MidiPanel::divisionNumeral(d), true, role == "dpistons:" + juce::String(d));
        menu.addSubMenu("Divisional combinations 1, 2, 3 ... of", divisional);
        menu.addItem(5, "Combinations 0, 1, 2 ...", true, role == "pistons");
        menu.addItem(6, "Functions: Set, Cancel, <<, >>, bank, HR ...", true, role == "functions");
        menu.addItem(3, "Tremulants alone", true, role == "free:tremulants");
        menu.addItem(4, "Noises (blower, Zimbelstern ...)", true, role == "free:noises");
        menu.addItem(1, "Anything, in the grid's order", true, role == "free:all");
        menu.addSeparator();
        menu.addItem(7, "Each press flips (its switches send presses only)", true, panel.groups[(size_t) c.index].momentary);
        const int function = role.startsWith("free:division:") || role.startsWith("dpistons:") ? role.getTrailingIntValue() : role.startsWith("free:couplers") ? 8 : role == "free:tremulants" ? 9 : role == "free:noises" ? 10
                           : role == "pistons" || role == "functions" ? 11 : -1;
        if (function >= 0) { juce::PopupMenu palette; addPalette(palette, 400, colourValue(function)); menu.addSubMenu("Its colour (the outline, the LEDs and names that can show it)", palette); }
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options(), [safe, c, divisionsNow, function](int chosen)
        {
            if (safe == nullptr || chosen == 0) return;
            auto& h = safe->host();
            if (c.panel >= (int) h.panels.size() || c.index >= (int) h.panels[(size_t) c.panel].groups.size()) return;
            auto& panel = h.panels[(size_t) c.panel];
            juce::String fresh;
            if (chosen == 1) fresh = "free:all";
            else if (chosen >= 100 && chosen < 108)
            {
                auto list = divisionsNow;
                const auto d = juce::String(chosen - 100);
                if (list.contains(d)) list.removeString(d); else list.add(d);
                list.sortNatural();
                fresh = list.isEmpty() ? juce::String("free:all") : list.size() == 1 ? "free:division:" + list[0] : "free:divisions:" + list.joinIntoString(",");
            }
            else if (chosen == 200) fresh = "free:couplers";
            else if (chosen > 200 && chosen <= 208) fresh = "free:couplers:" + juce::String(chosen - 201);
            else if (chosen >= 300 && chosen < 308) fresh = "dpistons:" + juce::String(chosen - 300);
            else if (chosen == 3) fresh = "free:tremulants";
            else if (chosen == 4) fresh = "free:noises";
            else if (chosen == 5) fresh = "pistons";
            else if (chosen == 6) fresh = "functions";
            else if (chosen == 7) { h.setGroupMomentary(panel, c.index, !panel.groups[(size_t) c.index].momentary); safe->rebuild(); return; }
            else if (chosen >= 400 && chosen < 408 && function >= 0) { safe->colourValue(function) = chosen - 400; h.changed(); safe->rebuild(); return; }
            if (fresh.isEmpty()) return;
            h.setGroupRole(panel, c.index, fresh);
            h.fitRoles(panel);
            h.changed();
            safe->rebuild();
        });
    }

    static void addPalette(juce::PopupMenu& menu, int firstId, int current)
    {
        static const char* const names[] = { "none / its own", "white", "red", "green", "yellow", "blue", "magenta", "cyan" };
        for (int code = 1; code < 8; ++code) menu.addColouredItem(firstId + code, names[code], MidiPanelContent::colourOfCode(code), true, current == code);
    }

    void colourMenu(int index)
    {
        juce::PopupMenu menu;
        menu.addSectionHeader("The colour of: " + colourName(index));
        if (index == 12) menu.addItem(500, "its own colour (the lamp tells that it is on)", true, colourValue(index) == 0);
        addPalette(menu, 500, colourValue(index));
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options(), [safe, index](int chosen)
        {
            if (safe == nullptr || chosen < 500) return;
            safe->colourValue(index) = chosen - 500;
            safe->host().changed();
            safe->rebuild();
        });
    }

    void contentMenu(int panelIndex, int pos)
    {
        juce::PopupMenu menu, byDivision[8], couplers, tremulants, noises;
        const auto& items = host().currentItems();
        for (int i = 0; i < (int) items.size(); ++i)
        {
            const auto& item = items[(size_t) i];
            auto& target = item.kind == 1 ? couplers : item.kind == 2 ? tremulants : item.kind == 3 ? noises : byDivision[juce::jlimit(0, 7, item.division)];
            target.addItem(100 + i, item.caption);
        }
        menu.addSectionHeader("What stands on this switch for this organ");
        for (int d = 0; d < 8; ++d) if (byDivision[d].getNumItems() > 0) menu.addSubMenu("Stops of " + MidiPanel::divisionNumeral(d), byDivision[d]);
        if (couplers.getNumItems() > 0) menu.addSubMenu("Couplers", couplers);
        if (tremulants.getNumItems() > 0) menu.addSubMenu("Tremulants", tremulants);
        if (noises.getNumItems() > 0) menu.addSubMenu("Noises", noises);
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options(), [safe, panelIndex, pos](int chosen)
        {
            if (safe == nullptr || chosen < 100) return;
            auto& h = safe->host();
            const auto& items = h.currentItems();
            if (panelIndex < (int) h.panels.size() && chosen - 100 < (int) items.size()) h.setContent(h.panels[(size_t) panelIndex], pos, items[(size_t) (chosen - 100)].key, true);
            safe->rebuild();
        });
    }

    void valueMenu(const Card& c)
    {
        auto& v = host().panels[(size_t) c.panel].values[(size_t) c.index];
        juce::PopupMenu menu, swells;
        menu.addSectionHeader("It moves  (" + v.in.text() + ")");
        menu.addItem(1, "the crescendo", true, v.item == "crescendo");
        for (int d = 0; d <= owner.manualCount && d < 8; ++d) swells.addItem(10 + d, MidiPanel::divisionNumeral(d), true, v.item == "swell" && v.division == d);
        menu.addSubMenu("the swell of", swells);
        menu.addItem(2, "the master volume", true, v.item == "master");
        menu.addItem(3, "nothing", true, v.item == "nothing");
        menu.addSeparator();
        menu.addItem(4, "Inverse (it sends its highest value when closed)", true, v.inverse);
        menu.addItem(5, "Learn it again (move it)");
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options(), [safe, c](int chosen)
        {
            if (safe == nullptr || chosen == 0) return;
            auto& h = safe->host();
            if (c.panel >= (int) h.panels.size() || c.index >= (int) h.panels[(size_t) c.panel].values.size()) return;
            auto& v = h.panels[(size_t) c.panel].values[(size_t) c.index];
            if (chosen == 1) v.item = "crescendo";
            else if (chosen == 2) v.item = "master";
            else if (chosen == 3) v.item = "nothing";
            else if (chosen >= 10 && chosen < 18) { v.item = "swell"; v.division = chosen - 10; }
            else if (chosen == 4) v.inverse = !v.inverse;
            else if (chosen == 5) { safe->stopLearning(); h.beginLearning(c.panel, -1 - c.index, false); safe->told("Move it."); return; }
            h.changed();
            safe->rebuild();
        });
    }

    void clickedDisplay(const Card& c, const Hit& hit, juce::Point<int> at)
    {
        auto& d = host().panels[(size_t) c.panel].displays[(size_t) c.index];
        if (d.kind == 3)
            for (int m = 0; m < 8 && m < (int) d.marks.size(); ++m) if (markRect(c, m).expanded(3).contains(at)) { markMenu(c, m); return; }
        if (hit.part == 2) { lineMenu(c, hit.index); return; }
        juce::PopupMenu menu, kinds, numbers;
        for (int k = 0; k < MidiPanel::displayKindNames().size(); ++k) kinds.addItem(100 + k, MidiPanel::displayKindNames()[k], true, d.kind == k);
        menu.addSubMenu("What kind of display it is", kinds);
        for (int n = 1; n <= 100; ++n) numbers.addItem(200 + n, juce::String(n), true, d.address == n);
        menu.addSubMenu("Its number  (now " + juce::String(d.address) + ")", numbers);
        menu.addItem(1, "Show its number on the display itself");
        if (d.kind == 4) { juce::PopupMenu rows; for (int n = 1; n <= 8; ++n) rows.addItem(300 + n, juce::String(n), true, d.rows == n); menu.addSubMenu("Lines", rows); }
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options(), [safe, c](int chosen)
        {
            if (safe == nullptr || chosen == 0) return;
            auto& h = safe->host();
            if (c.panel >= (int) h.panels.size() || c.index >= (int) h.panels[(size_t) c.panel].displays.size()) return;
            auto& panel = h.panels[(size_t) c.panel];
            auto& d = panel.displays[(size_t) c.index];
            if (chosen == 1) { h.showDisplayAddress(panel, d); return; }
            if (chosen >= 100 && chosen < 105) { d.kind = chosen - 100; d.fit(); }
            else if (chosen > 200 && chosen <= 300) d.address = chosen - 200;
            else if (chosen > 300 && chosen <= 308) { d.rows = chosen - 300; d.fit(); }
            h.changed();
            safe->rebuild();
        });
    }

    void lineMenu(const Card& c, int lineIndex)
    {
        auto& d = host().panels[(size_t) c.panel].displays[(size_t) c.index];
        if (lineIndex >= (int) d.lines.size()) return;
        const auto& line = d.lines[(size_t) lineIndex];
        auto ticked = [&line](const juce::String& item, int division)
        {
            auto same = [&](const MidiPanel::LineItem& t) { return t.item == item && (!item.startsWith("swell") || item == "swellMoved" || t.division == division); };
            if (same(line)) return true;
            for (auto& m : line.more) if (same(m)) return true;
            return false;
        };
        juce::PopupMenu menu;
        menu.addSectionHeader("Line " + juce::String(lineIndex + 1) + " shows  (several ticked: the one that changed last)");
        const auto& items = MidiPanelContent::lineItems();
        for (int i = 0; i < (int) items.size(); ++i)
        {
            const juce::String id(items[(size_t) i].id);
            if (id == "blank") continue;
            if (id == "swellPercent" || id == "swellValue" || id == "swellBar")
            {
                juce::PopupMenu sub;
                for (int dv = 0; dv <= owner.manualCount && dv < 8; ++dv) sub.addItem(1000 + i * 10 + dv, MidiPanel::divisionNumeral(dv), true, ticked(id, dv));
                menu.addSubMenu(items[(size_t) i].label, sub);
            }
            else menu.addItem(100 + i, id == "text" ? juce::String("A text of my own ...") : juce::String(items[(size_t) i].label), true, ticked(id, 0));
        }
        menu.addSeparator();
        menu.addItem(1, "Nothing");
        if (d.kind == 4) { juce::PopupMenu sizes; for (int f = 1; f <= 5; ++f) sizes.addItem(900 + f, juce::String(f), true, line.font == f); menu.addSubMenu("Letter size", sizes); }
        { juce::PopupMenu palette; const int function = MidiPanel::Colours::functionOf(line); addPalette(palette, 950, colourValue(function < 8 ? function : function == 8 ? 13 : function == 9 ? 14 : function == 10 ? 15 : 16));
          menu.addSubMenu("The colour of what it shows", palette); }
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options(), [safe, c, lineIndex](int chosen)
        {
            if (safe == nullptr || chosen == 0) return;
            auto& h = safe->host();
            if (c.panel >= (int) h.panels.size() || c.index >= (int) h.panels[(size_t) c.panel].displays.size()) return;
            auto& d = h.panels[(size_t) c.panel].displays[(size_t) c.index];
            if (lineIndex >= (int) d.lines.size()) return;
            auto& line = d.lines[(size_t) lineIndex];
            const auto& items = MidiPanelContent::lineItems();
            auto toggle = [&line](const juce::String& item, int division, const juce::String& text)
            {
                auto same = [&](const MidiPanel::LineItem& t) { return t.item == item && (!item.startsWith("swell") || item == "swellMoved" || t.division == division); };
                if (same(line))
                {
                    if (line.more.empty()) { line.item = "blank"; line.text.clear(); }
                    else { static_cast<MidiPanel::LineItem&>(line) = line.more.front(); line.more.erase(line.more.begin()); }
                    return;
                }
                for (size_t m = 0; m < line.more.size(); ++m) if (same(line.more[m])) { line.more.erase(line.more.begin() + (int) m); return; }
                MidiPanel::LineItem fresh; fresh.item = item; fresh.division = division; fresh.text = text;
                if (line.item == "blank") static_cast<MidiPanel::LineItem&>(line) = fresh;
                else if (line.more.size() < 8) line.more.push_back(fresh);
            };
            if (chosen == 1) { line.item = "blank"; line.text.clear(); line.more.clear(); }
            else if (chosen >= 900 && chosen <= 905) line.font = chosen - 900;
            else if (chosen > 950 && chosen < 958)
            {
                const int function = MidiPanel::Colours::functionOf(line);
                safe->colourValue(function < 8 ? function : function == 8 ? 13 : function == 9 ? 14 : function == 10 ? 15 : 16) = chosen - 950;
            }
            else if (chosen >= 1000) toggle(items[(size_t) ((chosen - 1000) / 10)].id, (chosen - 1000) % 10, {});
            else if (chosen >= 100 && chosen - 100 < (int) items.size())
            {
                const juce::String id(items[(size_t) (chosen - 100)].id);
                if (id == "text")
                {
                    safe->askText("A text of my own", "The text this line shows (16 characters):", line.item == "text" ? line.text : juce::String(), [safe, c, lineIndex](const juce::String& text)
                    {
                        auto& hh = safe->host();
                        if (c.panel >= (int) hh.panels.size() || c.index >= (int) hh.panels[(size_t) c.panel].displays.size()) return;
                        auto& l = hh.panels[(size_t) c.panel].displays[(size_t) c.index].lines[(size_t) lineIndex];
                        l.item = "text"; l.text = text; l.more.clear();
                        hh.changed(); safe->rebuild();
                    });
                    return;
                }
                toggle(id, 0, {});
            }
            h.changed();
            safe->rebuild();
        });
    }

    void markMenu(const Card& c, int markIndex)
    {
        auto& d = host().panels[(size_t) c.panel].displays[(size_t) c.index];
        juce::PopupMenu menu;
        menu.addSectionHeader("Mark " + juce::String(markIndex + 1) + " is ON while  (" + d.marks[(size_t) markIndex].out.text() + ")");
        const auto& items = MidiPanelContent::markItems();
        for (int i = 0; i < (int) items.size(); ++i) menu.addItem(100 + i, items[(size_t) i].label, true, d.marks[(size_t) markIndex].item == items[(size_t) i].id);
        menu.addSeparator();
        menu.addItem(1, "Its message ... (e.g. note 1 60)");
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options(), [safe, c, markIndex](int chosen)
        {
            if (safe == nullptr || chosen == 0) return;
            auto& h = safe->host();
            if (c.panel >= (int) h.panels.size() || c.index >= (int) h.panels[(size_t) c.panel].displays.size()) return;
            auto& mark = h.panels[(size_t) c.panel].displays[(size_t) c.index].marks[(size_t) markIndex];
            if (chosen == 1)
            {
                safe->askText("The mark's message", "The note that lights this mark: note <channel> <number>", mark.out.text(), [safe, c, markIndex](const juce::String& text)
                {
                    auto& hh = safe->host();
                    if (c.panel >= (int) hh.panels.size() || c.index >= (int) hh.panels[(size_t) c.panel].displays.size()) return;
                    hh.panels[(size_t) c.panel].displays[(size_t) c.index].marks[(size_t) markIndex].out = MidiPanel::Msg::parse(text);
                    hh.changed(); safe->rebuild();
                });
                return;
            }
            mark.item = MidiPanelContent::markItems()[(size_t) (chosen - 100)].id;
            h.changed();
            safe->rebuild();
        });
    }

    void clickedSignal(const Card& c, juce::Point<int> at)
    {
        auto& h = host();
        auto& panel = h.panels[(size_t) c.panel];
        const bool amplifiers = c.index < 0;
        for (int n = 0; n < 2; ++n)
            if (signalButton(c, n).contains(at))
            {
                int sent = 0;
                if (amplifiers) sent = h.sendSignalNow(panel, n == 0);
                else if (h.portOpen(panel))
                {
                    const auto& s = panel.signals[(size_t) c.index];
                    auto list = n == 0 ? MidiPanelHost::signalMessages(s.on, true) : s.off.trim().isNotEmpty() ? MidiPanelHost::signalMessages(s.off, false) : MidiPanelHost::signalMessages(s.on, false);
                    sent = (int) list.size();
                    if (sent > 0) h.sender.post(panel.port, 0, {}, std::move(list), true);
                }
                told(sent > 0 ? juce::String(n == 0 ? "ON" : "OFF") + " sent (" + juce::String(sent) + " message(s))." : juce::String("Nothing was sent: no message is set, or the device's MIDI out is not open."));
                return;
            }
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        if (signalRow(c, 0).contains(at) && !amplifiers)
        {
            juce::PopupMenu menu;
            menu.addSectionHeader("ON while");
            const auto& items = MidiPanelContent::markItems();
            for (int i = 1; i < (int) items.size(); ++i) menu.addItem(100 + i, items[(size_t) i].label, true, panel.signals[(size_t) c.index].when == items[(size_t) i].id);
            menu.showMenuAsync(juce::PopupMenu::Options(), [safe, c](int chosen)
            {
                if (safe == nullptr || chosen < 100) return;
                auto& hh = safe->host();
                if (c.panel >= (int) hh.panels.size() || c.index >= (int) hh.panels[(size_t) c.panel].signals.size()) return;
                hh.panels[(size_t) c.panel].signals[(size_t) c.index].when = MidiPanelContent::markItems()[(size_t) (chosen - 100)].id;
                hh.changed(); safe->rebuild();
            });
            return;
        }
        for (int n = 1; n < 3; ++n)
            if (signalRow(c, n).contains(at))
            {
                const auto now = amplifiers ? (n == 1 ? panel.readyHex : panel.endHex) : (n == 1 ? panel.signals[(size_t) c.index].on : panel.signals[(size_t) c.index].off);
                askText(n == 1 ? "What it sends" : "What it sends at the end",
                        n == 1 ? "The switch the relay or lamp listens to: note <channel> <number>, cc <channel> <number>, nrpn <channel> <number> - it goes ON and OFF by itself.\nOr raw messages in hex, separated by commas."
                               : "Empty: the same switch, off. Or raw messages in hex for the unload and the end (e.g. 84 63 00).", now, [safe, c, n, amplifiers](const juce::String& text)
                {
                    auto& hh = safe->host();
                    if (c.panel >= (int) hh.panels.size()) return;
                    auto& p = hh.panels[(size_t) c.panel];
                    if (amplifiers) (n == 1 ? p.readyHex : p.endHex) = text;
                    else if (c.index < (int) p.signals.size()) (n == 1 ? p.signals[(size_t) c.index].on : p.signals[(size_t) c.index].off) = text;
                    hh.changed(); safe->rebuild();
                }, true);
                return;
            }
    }

    void keyboardMenu(const Card& c)
    {
        juce::PopupMenu menu;
        menu.addItem(1, "Learn this keyboard: press its LOWEST key, then its HIGHEST");
        menu.addItem(2, "Divisions dialog of " + MidiPanel::divisionNumeral(c.index) + " ...");
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        const int division = c.index;
        menu.showMenuAsync(juce::PopupMenu::Options(), [safe, division](int chosen)
        {
            if (safe == nullptr) return;
            if (chosen == 1) { safe->stopLearning(); safe->host().beginKeyboardLearning(division); safe->told("Press the LOWEST key of the keyboard of " + MidiPanel::divisionNumeral(division) + ", then its HIGHEST."); }
            else if (chosen == 2) safe->owner.showKeyboardsDialog(division);
        });
    }

    void learnedMenu(const juce::String& target)
    {
        bool inverse = false, continuous = false;
        juce::String caption = target;
        for (auto& view : host().learnedViews()) if (view.target == target) { inverse = view.inverse; continuous = view.continuous; caption = view.caption; }
        juce::PopupMenu menu;
        menu.addSectionHeader(caption + " - learned by a right click on the console");
        if (continuous) menu.addItem(1, "Inverse MIDI value", true, inverse);
        menu.addItem(2, "Clear this MIDI assignment");
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options(), [safe, target, inverse](int chosen)
        {
            if (safe == nullptr || chosen == 0) return;
            if (chosen == 1) safe->owner.setMidiBindingInverse(target, !inverse);
            else if (chosen == 2) safe->owner.clearMidiBinding(target);
            juce::Timer::callAfterDelay(200, [safe] { if (safe != nullptr) safe->rebuild(); });
        });
    }

    //==========================================================================
    void updateChosen()
    {
        juce::String text;
        auto& h = host();
        if (chosenCell.first >= 0 && chosenCell.first < (int) h.panels.size() && chosenCell.second >= 0 && chosenCell.second < (int) h.panels[(size_t) chosenCell.first].positions.size())
        {
            const auto& p = h.panels[(size_t) chosenCell.first];
            const auto& q = p.positions[(size_t) chosenCell.second];
            const auto shown = h.shownAt(p, chosenCell.second);
            text = "Switch " + juce::String(chosenCell.second + 1) + " of \"" + p.name + "\"\nholds: " + (shown.caption.isEmpty() ? juce::String("nothing now") : shown.caption)
                 + "\nsends " + q.in.text() + ", LED " + q.out.text() + (q.address > 0 ? ", display " + juce::String(q.address) : juce::String()) + (q.momentary ? "\neach press flips" : "");
        }
        else text = "Click a switch: what it is.\nDrag a card by its heading to where it stands.";
        if (chosenLabel.getText() != text) chosenLabel.setText(text, juce::dontSendNotification);
    }

    void timerCallback() override
    {
        if (!isShowing()) return;
        auto& h = host();
        const double now = juce::Time::getMillisecondCounterHiRes();
        if ((int) h.panels.size() != deviceCount) rebuildDevices();
        if (h.version != shownVersion && dragKind == 0 && !drawing) rebuild();
        if (++slow >= 6)
        {
            slow = 0;
            for (auto* row : deviceRows) row->refresh();
            if (h.lastLearned.isNotEmpty() && h.lastLearned != lastLearnedShown) { lastLearnedShown = h.lastLearned; told(h.lastLearned); }
            if (toldText.isNotEmpty() && now > toldUntilMs) { toldText.clear(); stateLabel.setText({}, juce::dontSendNotification); }
            if (mode == 0 && dragKind == 0) canvas.repaint();   // the lamps, the values, the displays as they are now
        }
        // a 2 s press enters the mode, as on the stop grid: on a card's heading "Build your console", on a switch "Arrange this organ"
        if (pressMs > 0.0 && !moved && now - pressMs >= 2000.0 && mode == 0 && pressHit.card >= 0)
        {
            pressMs = 0.0;
            setMode(pressHit.part == 2 && cards[(size_t) pressHit.card].kind == switches ? 2 : 1);
        }
        if (mode != 0 || draft.active || dragKind != 0 || drawing) canvas.repaint();
    }

    MainComponent& owner;
    Canvas canvas;
    juce::Viewport canvasView, deviceView;
    juce::Component deviceList;
    juce::OwnedArray<DeviceRow> deviceRows;
    juce::TextButton addDeviceButton, buildButton, arrangeButton, addSwitchesButton, addValueButton, addDisplayButton, addSignalButton, automaticButton, numbersButton, refreshButton, monitorButton, listButton;
    juce::Label devicesTitle, addTitle, stateLabel, chosenLabel;
    std::vector<MidiPanelHost::LearnedView> learnedSwitches;
    int mode = 0;            // 0 nothing moves, 1 Build your console, 2 Arrange this organ
    int armed = 0;           // 1: the next drag on the free console draws a card of switches
    int chosenDevice = -1, chosenCard = -1, deviceCount = -1, shownVersion = -1, slow = 0;
    std::pair<int, int> chosenCell{ -1, -1 }, learningCard{ -1, -1 };
    std::map<std::pair<int, int>, int> hintRows;   // a card that is being learned: the rows it was drawn with
    struct Draft { bool active = false, value = false; juce::Rectangle<int> area; int cols = 1, rows = 1; } draft;
    Hit pressHit;
    juce::Point<int> pressPoint, pressOffset, dragPoint;
    double pressMs = 0.0, toldUntilMs = 0.0;
    bool moved = false, drawing = false, dragAlso = false;
    int dragKind = 0;        // 1 a card, 2 a switch, 3 a stop, 4 a card's corner
    juce::Image dragGhost;
    juce::Rectangle<int> drawRect;
    int drawCols = 1, drawRows = 1;
    juce::String toldText, lastLearnedShown;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ConsoleCanvasContent)
};
