#pragma once
// "MIDI HARDWARE" AS THE CONSOLE STANDS (0.9.192; reworked in 0.9.193 on the user's first try of it).
// Left: the DEVICES - a MIDI in and a MIDI out each. Right: a canvas of floating CARDS, dragged by their heading to where
// they stand on the console: switches, continuous controllers (pedals, rollers, faders, knobs), displays, signals, the
// physical keyboards, the colours. Ready-made hardware (Tabula Magna, a Launchpad) is ONE card, drawn as it stands;
// nothing is added to it or taken from it - only a custom device is built.
// WHAT A SWITCH HOLDS is the switch's own: it is MARKED with the mouse over any switches, in any shape; the marked
// ones get an outline and the colour of what they hold. A card is not one thing.
// Three modes, with the stop grid's vocabulary (running frames, dashed free places, the red cross, a drag):
//   "Build the console"            - the HARDWARE (custom devices): cards, switches, controllers, keyboards;
//   "Mark what the switches hold"  - drag over switches, release, choose;
//   "Place the stops"              - which stop stands on which switch for the loaded organ (Shift = as well).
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
        button(buildButton, "Build the console  (the hardware)", "The hardware of this computer, once: add devices, cards of switches, continuous controllers, displays, signals, keyboards; the red crosses remove. Ready-made hardware (Tabula Magna, Launchpad) is what it is.",
               [this] { setMode(mode == 1 ? 0 : 1); });
        button(markButton, "Mark what the switches hold", "Drag the mouse over any switches (any shape; Shift adds, a click takes one), release, and choose what they hold: the stops of a division, couplers, combinations ... They get an outline and that colour.",
               [this] { setMode(mode == 3 ? 0 : 3); });
        // 0.9.195: whom a mark is for - the hardware (every organ), or the loaded organ alone
        button(scopeAllButton, "For every organ", "The mark is the hardware's: it holds for every organ (a full outline).", [this] { markForOrgan = false; showModeButtons(); });
        button(scopeOrganButton, "Only this organ", "The mark is the loaded organ's own (a dashed outline): the other organs keep the hardware's mark. For an organ of another size - a jamb for III that holds more stops of I on a two-manual organ.", [this]
        {
            if (owner.currentConfigurationName.isEmpty()) { told("No organ is loaded: a mark can only be the hardware's now."); return; }
            markForOrgan = true; showModeButtons();
        });
        button(placeButton, "Place the stops  (this organ)", "Which stop stands on which switch for the organ that is loaded: drag a stop onto another switch (Shift or the right button: it stands there as well); the red cross takes it off.",
               [this] { setMode(mode == 2 ? 0 : 2); });
        // 0.9.213 (the user: no "devices" - he sees buttons, pedals and displays): the left column only ADDS - a card, or
        // ready-made hardware as one card. The ports are every card's own ("MIDI" in its heading).
        button(addTabulaButton, "+ Tabula Magna", "Ready-made hardware as one card: 40 tabs in 5 rows of 8 with their names, and its 5 panel displays. Its ports are found by their name, else chosen on the card (\"MIDI\").", [this] { addReadyMade(1); });
        button(addLaunchXButton, "+ Launchpad X / Mini Mk3 / Pro", "A Novation Launchpad X, Mini Mk3 or Pro as one card, drawn as it stands.", [this] { addReadyMade(2); });
        button(addLaunchMk2Button, "+ Launchpad Mk2", "A Novation Launchpad Mk2 as one card.", [this] { addReadyMade(3); });
        button(addLaunchFirstButton, "+ Launchpad, S, Mini", "One of the first Novation Launchpads (Launchpad, S, Mini) as one card.", [this] { addReadyMade(4); });
        button(undoButton, "Undo", "One step back: what was removed last (a card, a switch, a controller) is there again.", [this]
        {
            stopLearning(); marked.clear(); portsOpen = {};
            const auto what = host().undoWhat;
            if (host().undo()) { chosenCard = -1; chosenCell = { -1, -1 }; chosenDevice = -1; rebuild(); told("Back again: " + what + "."); }
            else told("Nothing was removed since the window was opened.");
        });
        button(addSwitchesButton, "+ Switches ...", "A new card of switches: say how many in a row and how many rows (or draw the shape on the free console), then press the switches one after another - the card takes the MIDI in they come from.", [this] { askSwitches(); });
        button(addValuesButton, "+ Continuous controllers ...", "Pedals, rollers, faders, knobs: a card of one or several. Say how many, then move them one after another; a click on one says what it moves.", [this] { askControllers(); });
        button(addDisplayButton, "+ Display", "A new text display. It takes the MIDI out of the card you clicked last (else of the first card that has one) - change it by \"MIDI\" in its heading.", [this] { addDisplay({ -1, -1 }); });
        button(addSignalButton, "+ Signal", "A relay or a lamp without a button - the amplifiers, \"recording\" ... It takes the MIDI out of the card you clicked last - change it by \"MIDI\" in its heading.", [this] { addSignal({ -1, -1 }); });
        button(addKeyboardButton, "+ Keyboard", "A physical keyboard of the console: press its lowest key, then its highest. Then click \"plays\" on its card and choose the divisions - as many as wanted.", [this]
        {
            stopLearning();
            const int k = host().addKeyboard();
            host().beginKeyboardHardwareLearning(k);
            told("\"" + host().keyboards[(size_t) k].name + "\": press its LOWEST key, then its HIGHEST.");
            rebuild();
        });
        button(automaticButton, "Automatic order", "Every stop back where the marks put it (this organ's own places are forgotten).", [this]
        {
            for (auto& p : host().panels) host().automaticOrder(p);
            told("Automatic order: every stop stands where the marks say.");
        });
        button(numbersButton, "Display numbers", "Every display reads its own number for six seconds - on the hardware and on its card here: so you see which display is which.", [this]
        {
            int open = 0, displays = 0;
            for (auto& p : host().panels) { host().showDisplayNumbers(p); displays += (int) p.displays.size(); if (host().portOpen(p)) ++open; }
            told(displays == 0 ? juce::String("There is no display yet (\"+ Display\", or a Tabula Magna).")
                               : "Every display reads its own number for six seconds - on its card here" + (open > 0 ? juce::String(" and on the hardware.") : juce::String("; nothing went to the hardware: no device has an open MIDI out.")));
        });
        button(refreshButton, "Refresh LEDs and displays", "Everything is sent to every device again.", [this]
        {
            const int open = host().sendEverythingAgain();
            told(open > 0 ? "Sent again to " + juce::String(open) + " device(s)." : juce::String("Nothing could be sent: no device has an open MIDI out."));
        });
        button(monitorButton, "MIDI monitor", "Every MIDI message in and out, with what the program did with it.", [this] { owner.showMidiMonitor(); });
        button(listButton, "List view ...", "The same hardware as lists: messages typed by hand, switches added by their numbers.", [this] { owner.showMidiHardwareList(); });
        button(sizeButton, "Size", "The cards large or compact.", [this] { host().compact = !host().compact; host().save(); rebuild(); });
        button(saveFileButton, "Save to a file ...", "The whole MIDI hardware - devices, cards, what the switches hold, displays, signals, keyboards, colours, every organ's own places - saved as one file: a backup, or for another computer with the same console.", [this] { saveToFile(); });
        button(loadFileButton, "Load from a file ...", "The whole MIDI hardware loaded from a file saved here. It REPLACES what is described now (which is kept beside the settings as \"MidiPanels before the last load.json\").", [this] { loadFromFile(); });
        for (auto* l : { &devicesTitle, &readyTitle, &stateLabel, &chosenLabel })
        {
            l->setColour(juce::Label::textColourId, juce::Colours::white);
            addAndMakeVisible(*l);
        }
        devicesTitle.setText("Add to the console", juce::dontSendNotification);
        readyTitle.setText("Add ready-made hardware", juce::dontSendNotification);
        for (auto* l : { &devicesTitle, &readyTitle })
        {
            l->setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
            l->setColour(juce::Label::textColourId, onColour());
        }
        for (auto* l : { &stateLabel, &chosenLabel })
        {
            l->setFont(juce::Font(juce::FontOptions(12.5f)));
            l->setJustificationType(juce::Justification::topLeft);
            l->setMinimumHorizontalScale(1.0f);
        }
        addAndMakeVisible(canvasView);
        canvasView.setViewedComponent(&canvas, false);
        canvas.getProperties().set("manualChapter", "MIDI hardware");
        setSize(1400, 880);
        host().ensureKeyboards();
        rebuildDevices();
        rebuild();
        startTimerHz(25);
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        host().canvasTestAct = [safe](const juce::StringArray& f) { if (safe != nullptr) safe->testAct(f); };
        if (host().panels.empty()) setMode(1);   // nothing is described yet: the hardware comes first
        else showModeButtons();
    }

    ~ConsoleCanvasContent() override { host().canvasTestAct = nullptr; host().endAnyLearning(); host().endLearning(); }

    MidiPanelHost& host() const { return *owner.midiPanel; }

    // --- for the tests (ORGAN_TEST_MIDI_PANEL acts "canvas|...")
    void testAct(const juce::StringArray& f)
    {
        const auto act = f[2];
        if (act == "mode") setMode(f[3].getIntValue());
        else if (act == "draw") { setMode(1); beginDraft({ f[3].getIntValue(), f[4].getIntValue(), 10, 10 }, juce::jmax(1, f[5].getIntValue()), juce::jmax(1, f[6].getIntValue())); }
        else if (act == "place") { setMode(1); placeSwitchesDraft(juce::jmax(1, f[3].getIntValue()), juce::jmax(1, f[4].getIntValue())); }   // as "Place it" of "+ Switches"
        else if (act == "values") { setMode(1); beginValuesDraft({ f[3].getIntValue(), f[4].getIntValue() }, juce::jmax(1, f[5].getIntValue()), juce::jmax(1, f[6].getIntValue())); }
        else if (act == "display") { chosenDevice = f[3].getIntValue(); addDisplay({ f[4].getIntValue(), f[5].getIntValue() }); }
        else if (act == "signal") { chosenDevice = f[3].getIntValue(); addSignal({ f[4].getIntValue(), f[5].getIntValue() }); }
        else if (act == "stop") stopLearning();
        else if (act == "holds") testHolds = f[3];   // what the next marking with the mouse chooses (instead of the menu)
        else if (act == "fold")
        {
            auto& ps = host().panels;
            const int p = f[3].getIntValue(), g = f[4].getIntValue();
            if (p < (int) ps.size() && g < (int) ps[(size_t) p].groups.size()) { ps[(size_t) p].groups[(size_t) g].folded = !ps[(size_t) p].groups[(size_t) g].folded; store(); rebuild(); }
        }
        // 0.9.213: "canvas|ports|<card>" (its "MIDI": the ports unfold), "canvas|port|<card>|in / out / leds|<port name or LED kind>[|all]"
        // (a port chosen; "all" = for every card that used the old one), "canvas|foldcard|<card>", "canvas|removecard|<card>" (its red
        // cross), "canvas|undo", "canvas|ready|<1 Tabula, 2-4 Launchpads>", "canvas|turn|<card>|<+1 / -1>" (its page arrows); <card> =
        // its number in "canvas|state"
        else if (act == "ports" || act == "port" || act == "foldcard" || act == "removecard" || act == "turn")
        {
            const int ci = f[3].getIntValue();
            if (ci < 0 || ci >= (int) cards.size()) { note("test: no card " + f[3]); return; }
            const auto c = cards[(size_t) ci];
            if (act == "ports") { portsOpen.kind = c.kind; portsOpen.panel = c.panel; portsOpen.index = c.index; canvas.repaint(); }
            else if (act == "foldcard") toggleFold(c);
            else if (act == "removecard") removeCard(c);
            else if (act == "turn") { if (c.panel >= 0) host().turnPage(host().panels[(size_t) c.panel], f[4].getIntValue()); }
            else setPort(c, f[4] == "in" ? 0 : f[4] == "out" ? 1 : 2, f[4] == "leds" ? juce::String() : f[5], f[5].getIntValue(), f[6] == "all");
        }
        else if (act == "undo") undoButton.onClick();
        else if (act == "ready") addReadyMade(juce::jlimit(1, 4, f[3].getIntValue()));
        else if (act == "compact") { host().compact = f[3].getIntValue() != 0; rebuild(); }
        else if (act == "scope") { markForOrgan = f[3].getIntValue() != 0; showModeButtons(); }   // 1 = marks for this organ alone
        else if (act == "arm") { setMode(1); armed = f[3].getIntValue(); }                        // 1 the next drag draws switches, 2 controllers
        else if (act == "automatic") automaticButton.onClick();
        else if (act == "savefile") savedTo(juce::File(f[3]));
        else if (act == "loadfile") loadedFrom(juce::File(f[3]));
        else if (act == "numbers") numbersButton.onClick();
        else if (act == "signalnow") { for (auto& c : cards) if (c.kind == signal) { clickedSignal(c, signalButton(c, 0).getCentre()); break; } }
        else if (act == "addkeyboard") addKeyboardButton.onClick();
        else if (act == "plays") { const bool done = host().setKeyboardPlays(f[3].getIntValue(), f[4].getIntValue(), f[5].getIntValue() != 0); note("test: plays " + f[3] + " " + f[4] + " " + f[5] + (done ? " done" : " NOT done")); rebuild(); }
        else if (act == "valueitem")
        {
            auto& ps = host().panels;
            const int p = f[3].getIntValue(), v = f[4].getIntValue();
            if (p < (int) ps.size() && v < (int) ps[(size_t) p].values.size()) setValuePurpose(p, v, f[5], f[6].getIntValue(), f[7]);
        }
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
            if (drag) { canvasDrag(event(a + (b - a) * 0.34f, true)); canvasDrag(event(a + (b - a) * 0.67f, true)); canvasDrag(event(b, true)); }
            canvasUp(event(b, drag));
            note("test: " + f.joinIntoString(" ", 2) + " done; mode " + juce::String(mode) + ", " + juce::String((int) cards.size()) + " card(s)");
        }
        else if (act == "state")
        {
            juce::StringArray lines;
            static const char* const kindNames[] = { "switches", "controller", "display", "signal", "keyboard", "colours", "learned", "bindings", "controllers" };
            for (int i = 0; i < (int) cards.size(); ++i)
            {
                const auto& c = cards[(size_t) i];
                const auto ports = portsOf(c);
                lines.add("#" + juce::String(i) + " " + kindNames[juce::jlimit(0, 8, c.kind)] + " " + juce::String(c.panel) + ":" + juce::String(c.index) + "@" + c.bounds.toString() + " cells " + juce::String((int) c.cells.size())
                          + (c.folded ? " FOLDED" : "") + (hasPorts(c) ? " in[" + ports.inName + "] out[" + ports.outName + "]" + (ports.missing ? " MISSING" : "") : juce::String()));
            }
            CrashHandler::note("Console canvas: mode " + juce::String(mode) + ", page " + juce::String(host().consolePage + 1) + " of " + juce::String(host().consolePages) + ", " + juce::String((int) cards.size()) + " card(s): " + lines.joinIntoString(" | ").substring(0, 2600));
            for (int p = 0; p < (int) host().panels.size(); ++p)
            {
                juce::String roles;
                auto& panel = host().panels[(size_t) p];
                for (int i = 0; i < (int) panel.positions.size(); ++i) roles << " " << (i + 1) << "=" << panel.positions[(size_t) i].role << (panel.positions[(size_t) i].own ? "*[hardware " + panel.positions[(size_t) i].hardwareRole + "]" : juce::String());
                juce::String values;
                for (auto& v : panel.values) values << " [" << v.in.text() << " " << v.item << (v.item == "target" ? " " + v.target : juce::String()) << " g" << v.group << "]";
                CrashHandler::note("Console canvas: roles of \"" + panel.name + "\" (kind " + juce::String(panel.kind) + "):" + roles.substring(0, 1500) + " values:" + values.substring(0, 600));
            }
            juce::String kb;
            for (int k = 0; k < (int) host().keyboards.size(); ++k)
            {
                kb << " [" << host().keyboards[(size_t) k].name << " " << host().keyboards[(size_t) k].inName << " ch " << host().keyboards[(size_t) k].channel << " plays";
                for (int d = 0; d <= owner.manualCount; ++d) if (host().keyboardPlays(k, d)) kb << " " << d;
                kb << "]";
            }
            CrashHandler::note("Console canvas: keyboards:" + kb);
        }
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(8);
        auto strip = area.removeFromLeft(stripWidth);
        area.removeFromLeft(8);
        canvasView.setBounds(area);
        fitCanvas();
        // 0.9.213: the left column is buttons alone - what is added (a card, ready-made hardware), the three modes, the rest
        auto bottom = strip;
        auto row = [&bottom](int h) { auto r = bottom.removeFromTop(h); bottom.removeFromTop(5); return r; };
        auto pair = [&row](juce::Component& a, juce::Component& b) { auto two = row(26); a.setBounds(two.removeFromLeft(two.getWidth() / 2 - 2)); two.removeFromLeft(4); b.setBounds(two); };
        devicesTitle.setBounds(row(20));
        addSwitchesButton.setBounds(row(26));
        addValuesButton.setBounds(row(26));
        {
            auto three = row(26);
            const int each = (three.getWidth() - 8) / 3;
            addDisplayButton.setBounds(three.removeFromLeft(each)); three.removeFromLeft(4);
            addSignalButton.setBounds(three.removeFromLeft(each)); three.removeFromLeft(4);
            addKeyboardButton.setBounds(three);
        }
        bottom.removeFromTop(4);
        readyTitle.setBounds(row(20));
        addTabulaButton.setBounds(row(26));
        addLaunchXButton.setBounds(row(26));
        pair(addLaunchMk2Button, addLaunchFirstButton);
        bottom.removeFromTop(8);
        buildButton.setBounds(row(28));
        markButton.setBounds(row(28));
        scopeAllButton.setVisible(mode == 3); scopeOrganButton.setVisible(mode == 3);
        if (mode == 3) pair(scopeAllButton, scopeOrganButton);
        placeButton.setBounds(row(28));
        bottom.removeFromTop(8);
        pair(automaticButton, numbersButton);
        refreshButton.setBounds(row(26));
        pair(undoButton, sizeButton);
        pair(monitorButton, listButton);
        pair(saveFileButton, loadFileButton);
        chosenLabel.setBounds(row(60));
        stateLabel.setBounds(bottom);
    }

private:
    //==========================================================================
    // the cards
    enum Kind { switches = 0, value, display, signal, keyboard, coloursCard, learnedValue, bindings, values };
    struct Card
    {
        int kind = switches, panel = -1, index = -1;     // index: the group / value / display / signal (-1 = the amplifiers) / keyboard / value group
        juce::String key;                                // a learned controller's target
        juce::Rectangle<int> bounds;
        std::vector<juce::Rectangle<int>> cells;         // switches: the places; a display: its lines; the colours: the dots; a keyboard: the divisions; values: the controllers
        std::vector<int> cellPosition;                   // switches: the device's position of every place (-1 = a free place); values: the value's index
        std::vector<juce::Point<int>> cellGrid;          // switches: the column and row of every place (for the outlines of what is marked)
        std::vector<juce::Rectangle<int>> lineRects;     // a ready-made unit's own displays: their lines ...
        std::vector<std::pair<int, int>> lineOf;         // ... and which display and line each is
        int cols = 1, rows = 1, top = 0, unit = 0;       // unit: 1 a Tabula Magna, 2 a Launchpad (ready-made: not rebuilt)
        int perLine = 1;                                 // switches: how many in a row (counted by columns: in a column)
        bool folded = false;
    };
    std::vector<Card> cards;

    static constexpr int stripWidth = 262, headH = 24, holdsH = 26, cellGap = 4;
    int cw() const { return host().compact ? 68 : 92; }
    int ch() const { return host().compact ? 30 : 40; }
    int pad() const { return host().compact ? 44 : 58; }
    float cellFont() const { return host().compact ? 9.5f : 11.0f; }

    void note(const juce::String& text) const { CrashHandler::note("MIDI hardware: " + text); }
    juce::PopupMenu::Options menuAtMouse()
    {
        const auto mouse = juce::Desktop::getMousePosition();
        return juce::PopupMenu::Options().withTargetComponent(&canvas).withTargetScreenArea({ mouse.x, mouse.y, 1, 1 });
    }

    static juce::Colour deviceColour(int index)
    {
        static const juce::uint32 list[6] = { 0xffffa500, 0xff78c8ff, 0xff7be07b, 0xffff8ad0, 0xffe8e060, 0xffb99cff };
        return juce::Colour(list[((index % 6) + 6) % 6]);
    }

    // --- the colours by function: 0-7 a division, 8 couplers, 9 tremulants, 10 noises, 11 buttons, 12 ON, 13 crescendo, 14 combination, 15 organ, 16 other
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
    int colourCode(int i) const
    {
        const auto& c = host().colours;
        if (i < 8) return c.divisions[juce::jlimit(0, 7, i)];
        const int list[] = { c.couplers, c.tremulants, c.noises, c.buttons, c.on, c.crescendo, c.combination, c.organ, c.other };
        return list[juce::jlimit(0, 8, i - 8)];
    }

    // --- what a zone (the kind of a switch's role) is called and which colour it has
    static int functionOfZone(const juce::String& zone)
    {
        if (zone.startsWith("free:division:") || zone.startsWith("dpistons:")) return juce::jlimit(0, 7, zone.getTrailingIntValue());
        if (zone.startsWith("free:divisions:")) return juce::jlimit(0, 7, zone.fromLastOccurrenceOf(":", false, false).getIntValue());
        if (zone.startsWith("free:couplers")) return 8;
        if (zone == "free:tremulants") return 9;
        if (zone == "free:noises") return 10;
        if (zone == "pistons" || zone == "functions") return 11;
        return -1;
    }
    juce::Colour zoneColour(const juce::String& zone) const
    {
        const int function = functionOfZone(zone);
        return function < 0 ? juce::Colours::grey : MidiPanelContent::colourOfCode(colourCode(function));
    }
    static juce::String holdsLong(const juce::String& zone)
    {
        if (zone == "free:all") return "Anything (the organ fills them)";
        if (zone.startsWith("free:division:")) return "Stops and tremulant of  " + MidiPanel::divisionNumeral(zone.getTrailingIntValue());
        if (zone.startsWith("free:divisions:")) return "Stops and tremulants of  " + MidiPanelContent::divisionsText(zone.fromLastOccurrenceOf(":", false, false));
        if (zone.startsWith("free:couplers:")) return "Couplers of  " + MidiPanel::divisionNumeral(zone.getTrailingIntValue());
        if (zone == "free:couplers") return "Couplers";
        if (zone == "free:tremulants") return "Tremulants";
        if (zone == "free:noises") return "Noises";
        if (zone == "pistons") return "Combinations";
        if (zone.startsWith("dpistons:")) return "Divisional combinations of  " + MidiPanel::divisionNumeral(zone.getTrailingIntValue());
        if (zone == "functions") return "Functions (Set, Cancel, <<, >> ...)";
        if (zone == "own") return "Each its own (learned on the organ's console)";
        if (zone == "none") return "Nothing";
        return zone;
    }
    static juce::String holdsShort(const juce::String& zone)
    {
        if (zone.startsWith("free:division:")) return MidiPanel::divisionNumeral(zone.getTrailingIntValue()) + "  stops";
        if (zone.startsWith("free:divisions:")) return MidiPanelContent::divisionsText(zone.fromLastOccurrenceOf(":", false, false));
        if (zone.startsWith("free:couplers:")) return "couplers of " + MidiPanel::divisionNumeral(zone.getTrailingIntValue());
        if (zone == "free:couplers") return "couplers";
        if (zone == "free:tremulants") return "tremulants";
        if (zone == "free:noises") return "noises";
        if (zone == "pistons") return "combinations";
        if (zone.startsWith("dpistons:")) return "comb. of " + MidiPanel::divisionNumeral(zone.getTrailingIntValue());
        if (zone == "functions") return "functions";
        return {};
    }
    // what a card of switches holds as a whole: its one zone, or "" when its switches are marked for several things
    static juce::String zoneOfCard(const MidiPanel::Panel& p, int group)
    {
        juce::String all;
        for (auto& q : p.positions)
        {
            if (q.group != group || q.isGap()) continue;
            const auto zone = MidiPanel::zoneOfRole(q.role);
            if (all.isEmpty()) all = zone; else if (all != zone) return {};
        }
        return all.isEmpty() ? p.groups[(size_t) group].role : all;
    }

    // where a card stands (x < 0: not placed yet)
    juce::Point<int> placeOf(const Card& c) const
    {
        auto& h = host();
        auto named = [&h](const juce::String& key) { const auto found = h.places.find(key); return found != h.places.end() ? found->second : juce::Point<int>(-1, -1); };
        if (c.kind == keyboard) return c.index < (int) h.keyboards.size() ? juce::Point<int>(h.keyboards[(size_t) c.index].x, h.keyboards[(size_t) c.index].y) : juce::Point<int>(-1, -1);
        if (c.panel >= 0 && c.panel < (int) h.panels.size())
        {
            auto& p = h.panels[(size_t) c.panel];
            if (c.kind == switches) return { p.groups[(size_t) c.index].x, p.groups[(size_t) c.index].y };
            if (c.kind == value) return { p.values[(size_t) c.index].x, p.values[(size_t) c.index].y };
            if (c.kind == values) return { p.valueGroups[(size_t) c.index].x, p.valueGroups[(size_t) c.index].y };
            if (c.kind == display) return { p.displays[(size_t) c.index].x, p.displays[(size_t) c.index].y };
            if (c.kind == signal) return c.index < 0 ? juce::Point<int>(p.readyX, p.readyY) : juce::Point<int>(p.signals[(size_t) c.index].x, p.signals[(size_t) c.index].y);
        }
        if (c.kind == coloursCard) return named("colours");
        if (c.kind == learnedValue) return named("learned:" + c.key);
        if (c.kind == bindings) return named("bindings");
        return { -1, -1 };
    }

    void setPlace(const Card& c, juce::Point<int> at)
    {
        auto& h = host();
        at = { juce::jmax(4, at.x), juce::jmax(4, at.y) };
        if (c.kind == keyboard) { if (c.index < (int) h.keyboards.size()) { h.keyboards[(size_t) c.index].x = at.x; h.keyboards[(size_t) c.index].y = at.y; } }
        else if (c.panel >= 0 && c.panel < (int) h.panels.size())
        {
            auto& p = h.panels[(size_t) c.panel];
            if (c.kind == switches) { p.groups[(size_t) c.index].x = at.x; p.groups[(size_t) c.index].y = at.y; }
            else if (c.kind == value) { p.values[(size_t) c.index].x = at.x; p.values[(size_t) c.index].y = at.y; }
            else if (c.kind == values) { p.valueGroups[(size_t) c.index].x = at.x; p.valueGroups[(size_t) c.index].y = at.y; }
            else if (c.kind == display) { p.displays[(size_t) c.index].x = at.x; p.displays[(size_t) c.index].y = at.y; }
            else if (c.kind == signal) { if (c.index < 0) { p.readyX = at.x; p.readyY = at.y; } else { p.signals[(size_t) c.index].x = at.x; p.signals[(size_t) c.index].y = at.y; } }
        }
        else if (c.kind == coloursCard) h.places["colours"] = at;
        else if (c.kind == learnedValue) h.places["learned:" + c.key] = at;
        else if (c.kind == bindings) h.places["bindings"] = at;
    }

    void store() { host().save(); shownVersion = ++host().version; }

    static bool unitDisplay(const MidiPanel::Panel& p, const MidiPanel::Display& d) { return p.kind == 1 && d.address >= 41 && d.address <= 45 && d.kind != 3 && d.kind != 4; }

    // the shape of a card of switches: its places in the order of the device's positions
    void shapeSwitches(Card& c, const MidiPanel::Panel& p, int group)
    {
        std::vector<int> members;
        for (int i = 0; i < (int) p.positions.size(); ++i) if (p.positions[(size_t) i].group == group) members.push_back(i);
        const auto& g = p.groups[(size_t) group];
        const int count = (int) members.size();
        c.unit = p.kind == 2 && count == 80 ? 2 : p.kind == 1 && count == 40 ? 1 : 0;
        c.folded = g.folded;
        const auto title = c.unit != 0 ? p.name : g.name;
        const auto zone = zoneOfCard(p, group);
        const int headWidth = 60 + juce::roundToInt(juce::GlyphArrangement::getStringWidth(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)), title)) + 120;
        const int holdsWidth = 90 + juce::roundToInt(juce::GlyphArrangement::getStringWidth(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)), zone.isEmpty() ? juce::String("several things - marked on the switches") : holdsLong(zone)));
        if (c.folded) { c.bounds.setSize(juce::jmax(420, headWidth + holdsWidth), 30); return; }
        // the same shape in every mode (a card must not grow over its neighbours): while the console is built, the
        // line under the heading carries the hardware's controls instead of "Holds"
        c.top = headH + holdsH + 6;
        if (c.unit == 2)
        {
            // as the device stands on the desk: the round buttons of the top row, the 8 x 8 pads, the right column
            c.cols = 9; c.rows = 9;
            for (int k = 0; k < 80; ++k)
            {
                const int col = k < 8 ? k : k < 72 ? (k - 8) % 8 : 8;
                const int row = k < 8 ? 0 : k < 72 ? 1 + (k - 8) / 8 : 1 + (k - 72);
                c.cells.push_back({ 8 + col * (pad() + cellGap), c.top + row * (pad() + cellGap), pad(), pad() });
                c.cellPosition.push_back(members[(size_t) k]);
                c.cellGrid.push_back({ col, row });
            }
            c.bounds.setSize(juce::jmax(holdsWidth, 16 + 9 * (pad() + cellGap)), c.top + 8 + 9 * (pad() + cellGap));
            return;
        }
        const auto hint = hintRows.find({ c.panel, group });
        const bool learningHere = learningCard == std::make_pair(c.panel, group);
        // "In a row n" counts by rows; counted by columns the same number is how many stand in a COLUMN (0.9.194:
        // it was columns always - eight in a row turned into columns of two)
        const bool byColumns = g.byColumns && c.unit == 0;
        const int perLine = c.unit == 1 ? 8 : g.columns > 0 ? g.columns : juce::jlimit(1, 8, count);
        // while the console is built: one free place more (click it and press the switch) - where it does not make
        // the card larger (a card keeps its shape in every mode); a card that is being learned keeps the shape it
        // was drawn with until its places are full
        const bool spare = mode == 1 && c.unit == 0 && (count % perLine != 0 || count == 0 || learningHere);
        int shown = count + (spare ? 1 : 0);
        if (learningHere && hint != hintRows.end()) shown = juce::jmax(shown, perLine * hint->second);
        shown = juce::jmax(1, shown);
        const int lines = juce::jmax(1, (shown + perLine - 1) / perLine);
        const int cols = byColumns ? lines : perLine, rows = byColumns ? juce::jmin(perLine, shown) : lines;
        c.cols = cols; c.rows = rows; c.perLine = perLine;
        for (int k = 0; k < shown; ++k)
        {
            const int col = byColumns ? k / rows : k % cols, row = byColumns ? k % rows : k / cols;
            c.cells.push_back({ 8 + col * (cw() + cellGap), c.top + row * (ch() + cellGap), cw(), ch() });
            c.cellPosition.push_back(k < count ? members[(size_t) k] : -1);
            c.cellGrid.push_back({ col, row });
        }
        const int width = juce::jmax(juce::jmax(c.unit == 0 ? 364 : 0, juce::jmin(juce::jmax(headWidth, holdsWidth), 460)), 16 + cols * (cw() + cellGap) - cellGap);
        int height = c.top + 8 + rows * (ch() + cellGap);
        if (c.unit == 1)
        {
            // the strip of panel displays along the bottom, as on the unit: two lines each, every line its own
            int n = 0;
            for (auto& d : p.displays) if (unitDisplay(p, d)) ++n;
            const int each = n > 0 ? (width - 16 - (n - 1) * 4) / n : 0;
            int k = 0;
            for (int di = 0; di < (int) p.displays.size(); ++di)
            {
                if (!unitDisplay(p, p.displays[(size_t) di])) continue;
                for (int l = 0; l < 2; ++l)
                {
                    c.lineRects.push_back({ 8 + k * (each + 4), height + 16 + l * 22, each, 21 });
                    c.lineOf.push_back({ di, l });
                }
                ++k;
            }
            if (n > 0) height += 16 + 44 + 6;
        }
        c.bounds.setSize(width, height);
    }

    // every card from the model; cards that have no place yet get the first free one
    void rebuild()
    {
        auto& h = host();
        shownVersion = h.version;
        shownSignature = signature();
        cards.clear();
        marked.erase(std::remove_if(marked.begin(), marked.end(), [&h](const std::pair<int, int>& m) { return m.first >= (int) h.panels.size() || m.second >= (int) h.panels[(size_t) m.first].positions.size(); }), marked.end());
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
            for (int g = 0; g < (int) p.valueGroups.size(); ++g)
            {
                Card c; c.kind = values; c.panel = pi; c.index = g;
                const auto& group = p.valueGroups[(size_t) g];
                c.folded = group.folded;
                std::vector<int> members;
                for (int i = 0; i < (int) p.values.size(); ++i) if (p.values[(size_t) i].group == g) members.push_back(i);
                int shown = (int) members.size();
                if (learningValues.panel == pi && learningValues.group == g) shown = juce::jmin(juce::jmax(shown + 1, learningValues.total), shown + 12);
                shown = juce::jmax(1, shown);
                const int cols = group.columns > 0 ? group.columns : juce::jlimit(1, 9, shown);
                const int cellW = 78, cellHgt = group.look == 1 ? 112 : 84;
                c.top = headH + holdsH + 6;   // the line under the heading: knobs / faders, and the hardware's controls while the console is built
                if (c.folded) c.bounds.setSize(420, 30);
                else
                {
                    for (int k = 0; k < shown; ++k)
                    {
                        c.cells.push_back({ 8 + (k % cols) * (cellW + cellGap), c.top + (k / cols) * (cellHgt + cellGap), cellW, cellHgt });
                        c.cellPosition.push_back(k < (int) members.size() ? members[(size_t) k] : -1);
                    }
                    c.cols = cols; c.rows = (shown + cols - 1) / cols;
                    c.bounds.setSize(juce::jmax(250, 16 + cols * (cellW + cellGap) - cellGap), c.top + 8 + c.rows * (cellHgt + cellGap));
                }
                cards.push_back(c);
            }
            for (int i = 0; i < (int) p.values.size(); ++i)
                if (p.values[(size_t) i].group < 0)
                {
                    Card c; c.kind = value; c.panel = pi; c.index = i; c.folded = p.values[(size_t) i].folded;
                    c.bounds.setSize(150, c.folded ? 30 : 116);   // 0.9.213: wide enough for the heading's MIDI, fold and cross
                    cards.push_back(c);
                }
            for (int i = 0; i < (int) p.displays.size(); ++i)
            {
                const auto& d = p.displays[(size_t) i];
                if (unitDisplay(p, d)) continue;   // it stands on the unit's own card
                Card c; c.kind = display; c.panel = pi; c.index = i;
                const int lines = d.lineCount(), lineH = d.kind == 3 ? 17 : 23, side = d.kind == 3 ? 24 : 8;
                c.folded = d.folded;
                c.bounds.setSize(d.kind == 3 ? 400 : 360, c.folded ? 30 : headH + 12 + lines * lineH);
                if (!c.folded) for (int l = 0; l < lines; ++l) c.cells.push_back({ side, headH + 4 + l * lineH, c.bounds.getWidth() - 2 * side, lineH - 1 });
                cards.push_back(c);
            }
            if (p.readyHex.trim().isNotEmpty() || p.readyX >= 0) { Card c; c.kind = signal; c.panel = pi; c.index = -1; c.folded = p.readyFolded; c.bounds.setSize(250, c.folded ? 30 : 112); cards.push_back(c); }
            for (int i = 0; i < (int) p.signals.size(); ++i) { Card c; c.kind = signal; c.panel = pi; c.index = i; c.folded = p.signals[(size_t) i].folded; c.bounds.setSize(250, c.folded ? 30 : 112); cards.push_back(c); }
        }
        for (int k = 0; k < (int) h.keyboards.size(); ++k)
        {
            Card c; c.kind = keyboard; c.index = k; c.folded = h.keyboards[(size_t) k].folded;
            c.bounds.setSize(340, c.folded ? 30 : 114);
            if (!c.folded) c.cells.push_back({ 8, 82, 324, 24 });   // 0.9.212: one line "plays: P. I. v" (a click: the divisions) - no tick boxes
            cards.push_back(c);
        }
        {
            Card c; c.kind = coloursCard; c.folded = h.foldedCards.count("colours") != 0;
            c.bounds.setSize(20 + 6 * 90, c.folded ? 30 : 104);
            if (!c.folded) for (int i = 0; i < 18; ++i) c.cells.push_back({ 10 + (i % 6) * 90, headH + 4 + (i / 6) * 24, 86, 20 });
            cards.push_back(c);
        }
        learnedSwitches.clear();
        for (auto& view : h.learnedViews())
        {
            if (!view.continuous) { learnedSwitches.push_back(view); continue; }
            Card c; c.kind = learnedValue; c.key = view.target; c.bounds.setSize(170, 62); cards.push_back(c);
        }
        if (!learnedSwitches.empty())
        {
            Card c; c.kind = bindings; c.folded = h.foldedCards.count("bindings") != 0;
            const int cols = juce::jlimit(1, 6, (int) learnedSwitches.size()), rows = ((int) learnedSwitches.size() + cols - 1) / cols;
            if (!c.folded) for (int k = 0; k < (int) learnedSwitches.size(); ++k) c.cells.push_back({ 6 + (k % cols) * (cw() + cellGap), headH + 4 + (k / cols) * (ch() + cellGap), cw(), ch() });
            c.bounds.setSize(juce::jmax(300, 12 + cols * (cw() + cellGap) - cellGap), c.folded ? 30 : headH + 8 + rows * (ch() + cellGap));
            cards.push_back(c);
        }
        // the places
        bool placedAny = false;
        std::vector<juce::Rectangle<int>> taken;
        for (auto& c : cards)
        {
            const auto at = placeOf(c);
            if (at.x < 0) continue;
            c.bounds.setPosition(at);
            // cards never lie over one another: one that would (it grew, or an older file) stands at the nearest free place
            const auto free = nearestFree(c.bounds, taken);
            if (free != at) { c.bounds.setPosition(free); setPlace(c, free); placedAny = true; }
            taken.push_back(c.bounds.expanded(6));
        }
        const int flowWidth = juce::jmax(700, canvasView.getWidth() - 30);
        for (auto& c : cards)
        {
            if (placeOf(c).x >= 0) continue;
            juce::Point<int> at(12, 12);
            bool found = false;
            for (int y = 12; y < 8000 && !found; y += 14)
                for (int x = 12; (x == 12 || x + c.bounds.getWidth() < flowWidth) && !found; x += 14)   // 0.9.212: a card wider than the window is tried at the left edge all the same (such cards all came up at 12, 12 over one another)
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
        if (placedAny) h.save();
        if (portsCard() < 0) portsOpen = {};   // the card whose ports were unfolded is gone
        sizeButton.setButtonText(h.compact ? "Cards: compact" : "Cards: normal");
        undoButton.setEnabled(h.undoText.isNotEmpty());
        fitCanvas();
        canvas.repaint();
        updateChosen();
    }

    int signature() const { return owner.manualCount * 1000 + (int) host().keyboards.size() * 10 + (host().compact ? 1 : 0); }

    void fitCanvas()
    {
        // as large as the window shows, and as far as the cards reach (a card dragged to an edge makes room beyond it)
        int w = canvasView.getWidth() - canvasView.getScrollBarThickness() - 2, hgt = canvasView.getHeight() - canvasView.getScrollBarThickness() - 2;
        for (auto& c : cards) { w = juce::jmax(w, c.bounds.getRight() + 24); hgt = juce::jmax(hgt, c.bounds.getBottom() + 24); }
        if (draft.active) { w = juce::jmax(w, draft.area.getRight() + 24); hgt = juce::jmax(hgt, draft.area.getBottom() + 24); }
        if (canvas.getWidth() != w || canvas.getHeight() != hgt) canvas.setSize(w, hgt);
    }

    //==========================================================================
    // 0.9.213: no strip of devices (the user: "zadne zarizeni"). Inside, `chosenDevice` is the panel - the ports - of
    // the card clicked last: a new display or signal takes them.
    void rebuildDevices() {}

    // Ready-made hardware as ONE card (kind 1 a Tabula Magna, 2 a Launchpad X / Mini Mk3 / Pro, 3 a Launchpad Mk2,
    // 4 a Launchpad / S / Mini): it comes whole, its ports found by their name.
    void addReadyMade(int kind)
    {
        stopLearning();
        portsOpen = {};
        chosenDevice = host().addDevice(kind);
        rebuild();
        auto& p = host().panels[(size_t) chosenDevice];
        // its card says at once what is missing
        for (auto& c : cards) if (c.kind == switches && c.panel == chosenDevice && (p.inName.isEmpty() || p.outName.isEmpty())) { portsOpen.kind = c.kind; portsOpen.panel = c.panel; portsOpen.index = c.index; }
        told("\"" + p.name + "\" added as one card." + (p.inName.isEmpty() || p.outName.isEmpty() ? " Its ports were not found by their name: choose its MIDI in and MIDI out (the orange lines under its heading)." : " Its MIDI in and out were found by the port's name."));
        canvas.repaint();
    }
    //==========================================================================
    // messages, modes, learning
    void told(const juce::String& text) { toldText = text; toldUntilMs = juce::Time::getMillisecondCounterHiRes() + 14000.0; stateLabel.setText(text, juce::dontSendNotification); }

    // --- 0.9.194: the whole MIDI hardware as a file (a backup; describing a console is a lot of work)
    juce::File hardwareFolder() const { return owner.configurationsDirectory().getParentDirectory(); }
    void savedTo(const juce::File& target)
    {
        told(host().exportTo(target) ? "The whole MIDI hardware is saved in " + target.getFullPathName() + "." : "NOT saved: " + target.getFullPathName() + " could not be written.");
    }
    void loadedFrom(const juce::File& source)
    {
        stopLearning();
        marked.clear();
        chosenCard = -1; chosenCell = { -1, -1 }; chosenDevice = -1;
        const auto why = host().importFrom(source);
        rebuildDevices(); rebuild();
        told(why.isEmpty() ? "The MIDI hardware of " + source.getFileName() + " is loaded (" + juce::String((int) host().panels.size()) + " device(s)). What was here before is kept beside the settings as \"MidiPanels before the last load.json\"."
                           : "NOT loaded: " + why);
    }
    void saveToFile()
    {
        fileChooser = std::make_unique<juce::FileChooser>("Save the whole MIDI hardware", hardwareFolder().getChildFile("MIDI hardware.json"), "*.json");
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        fileChooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [safe](const juce::FileChooser& chooser)
        {
            const auto target = chooser.getResult();
            if (safe != nullptr && target != juce::File()) safe->savedTo(target.withFileExtension("json"));
        });
    }
    void loadFromFile()
    {
        fileChooser = std::make_unique<juce::FileChooser>("Load the whole MIDI hardware (it replaces what is described now)", hardwareFolder(), "*.json");
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe](const juce::FileChooser& chooser)
        {
            const auto source = chooser.getResult();
            if (safe != nullptr && source.existsAsFile()) safe->loadedFrom(source);
        });
    }

    void showModeButtons()
    {
        auto light = [this](juce::TextButton& b, bool on)
        {
            b.setColour(juce::TextButton::buttonColourId, on ? onColour() : findColour(juce::TextButton::buttonColourId, true));
            b.setColour(juce::TextButton::textColourOffId, on ? juce::Colours::black : juce::Colours::white);
        };
        light(buildButton, mode == 1); light(markButton, mode == 3); light(placeButton, mode == 2);
        if (owner.currentConfigurationName.isEmpty()) markForOrgan = false;
        light(scopeAllButton, !markForOrgan); light(scopeOrganButton, markForOrgan);
        scopeOrganButton.setButtonText(owner.currentConfigurationName.isEmpty() ? juce::String("Only this organ") : "Only " + owner.currentConfigurationName.upToFirstOccurrenceOf(".", false, false).substring(0, 14));
        // 0.9.228: the lit button says how its mode is left
        buildButton.setButtonText(mode == 1 ? "Building the console - click to end" : "Build the console  (the hardware)");
        markButton.setButtonText(mode == 3 ? "Marking what they hold - click to end" : "Mark what the switches hold");
        placeButton.setButtonText(mode == 2 ? juce::String("Placing the stops - click to end")
                                            : "Place the stops  (" + (owner.currentConfigurationName.isEmpty() ? juce::String("no organ is loaded") : owner.currentConfigurationName.upToFirstOccurrenceOf(".", false, false)) + ")");
        resized();
    }

    void setMode(int fresh)
    {
        if (mode == fresh) return;
        if (fresh == 2 || fresh == 3)
        {
            // 0.9.228 (the user: a click on "Mark what the switches hold" threw a waiting card away without a word,
            // and with no switch on the console the mode had nothing to work on): a card that waits for its switches
            // stays, and a mode that works on switches needs one
            auto& h = host();
            if (draft.active || learningCard.first >= 0 || learningValues.panel >= 0)
            {
                note("the mode is not changed: a card waits for its switches or controllers");
                told("A card is being learned: press its switches (move its controllers) first, or click beside the cards to end that. Then choose this.");
                return;
            }
            bool anySwitch = false;
            for (auto& p : h.panels) for (auto& q : p.positions) if (!q.isGap()) anySwitch = true;
            if (!anySwitch)
            {
                note("the mode is not entered: the console has no switch yet");
                told("There is no switch on the console yet. \"+ Switches ...\" first: say how many, then press them one after another.");
                return;
            }
        }
        stopLearning();
        mode = fresh;
        armed = 0;
        marked.clear();
        showModeButtons();
        note(mode == 1 ? "Build the console" : mode == 2 ? "Place the stops" : mode == 3 ? "Mark what the switches hold" : "no mode (nothing moves)");
        told(mode == 1 ? "Build the console - the hardware, once for this computer. Add what stands on the console (the buttons below); crosses remove; a dashed place is clicked and its switch pressed; a switch is dragged to another place or card. Ready-made hardware is not rebuilt."
           : mode == 3 ? "Mark what the switches hold: drag over any switches - any shape (Shift adds, a click takes one) - release and choose. They get an outline and the colour of what they hold."
           : mode == 2 ? "Place the stops of this organ: drag a stop onto another switch (Shift or the right button: it stands there as well); the cross takes it off its switch; a click on a free switch offers the list."
           : juce::String("Nothing moves now. A card is dragged by its heading; a click on a switch says what it is."));
        rebuild();
    }

    void stopLearning()
    {
        auto& h = host();
        h.endAnyLearning();
        h.endLearning();
        int stage = 0;
        if (h.keyboardLearningNow(stage) >= 0) h.endKeyboardLearning();
        draft.active = false;
        learningCard = { -1, -1 };
        learningValues = {};
        hintRows.clear();
        armed = 0;
    }

    // --- the shape by numbers, or drawn
    void askNumbers(const juce::String& title, const juce::String& message, const juce::String& firstName, const juce::String& first, const juce::String& secondName, const juce::String& second,
                    bool drawToo, std::function<void(int, int, bool)> then)
    {
        auto* window = new juce::AlertWindow(title, message, juce::MessageBoxIconType::NoIcon, this);
        window->addTextEditor("a", first, firstName);
        window->addTextEditor("b", second, secondName);
        window->addButton("Place it", 1, juce::KeyPress(juce::KeyPress::returnKey));
        if (drawToo) window->addButton("Draw its shape with the mouse", 2);
        window->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        window->enterModalState(true, juce::ModalCallbackFunction::create([safe, window, then](int result)
        {
            if (safe == nullptr || result == 0) return;
            then(juce::jlimit(1, 128, window->getTextEditorContents("a").getIntValue()), juce::jlimit(1, 64, window->getTextEditorContents("b").getIntValue()), result == 2);
        }), true);
    }

    void askSwitches()
    {
        setMode(1);
        askNumbers("New card of switches", "How the switches stand on the console. Then press them one after another:\nthe device is found by the MIDI input they come from.", "in a row:", "8", "rows:", "1", true,
            [this](int inARow, int rows, bool draw)
            {
                if (draw) { armed = 1; told("Drag out the card's shape on the free console (so many in a row, so many rows) - then press its switches one after another."); return; }
                placeSwitchesDraft(inARow, rows);
            });
    }
    // "Place it": the new card of switches at the first free place of the console
    void placeSwitchesDraft(int inARow, int rows)
    {
        const auto at = freePlace({ 16 + inARow * (cw() + cellGap), headH + holdsH + 14 + rows * (ch() + cellGap) });
        beginDraft({ at.x, at.y, 10, 10 }, inARow, rows);
        note("the new card of " + juce::String(inARow) + " x " + juce::String(rows) + " switches placed at " + juce::String(at.x) + ", " + juce::String(at.y)
             + " (the console shows " + juce::String(canvasView.getWidth()) + " px of width)");
    }

    void askControllers()
    {
        setMode(1);
        // 0.9.196 (the user: "proč je to jinak u switches a jinak u CC?"): the same questions and the same ways as a
        // card of switches - in a row, rows; placed, or its shape drawn with the mouse
        askNumbers("New card of continuous controllers", "How the pedals, rollers, faders or knobs stand on the console. Then move them one after another:\nthe device is found by the MIDI input they come from.", "in a row:", "1", "rows:", "1", true,
            [this](int inARow, int rows, bool draw)
            {
                if (draw) { armed = 2; told("Drag out the card's shape on the free console (so many in a row, so many rows) - then move its controllers one after another."); return; }
                beginValuesDraft(freePlace({ 16 + inARow * 82, headH + holdsH + 14 + rows * 88 }), inARow * rows, inARow);
            });
    }

    // the drawn shape waits for the first press: the device is found by the MIDI input it comes from
    void beginDraft(juce::Rectangle<int> area, int cols, int rows)
    {
        stopLearning();
        draft.active = true; draft.value = false; draft.cols = cols; draft.rows = rows;
        draft.area = area.withSize(16 + cols * (cw() + cellGap) - cellGap, headH + holdsH + 14 + rows * (ch() + cellGap));
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        host().beginAnyLearning(false, [safe](const juce::String& identifier, MidiPanel::Event event) { if (safe != nullptr) safe->draftPressed(identifier, event); });
        note("a card of " + juce::String(cols) + " x " + juce::String(rows) + " switches waits for its first press");
        told("Press the first switch of the new card (" + juce::String(cols) + " in a row, " + juce::String(rows) + " row(s)). The device is found by the MIDI input the press comes from.");
        fitCanvas();
        canvas.repaint();
    }

    void draftPressed(const juce::String& identifier, const MidiPanel::Event& event)
    {
        auto& h = host();
        // 0.9.228: a key of a keyboard is refused before anything is made for its MIDI input (a refused press left a device behind)
        if (event.kind == MidiPanel::Msg::note)
        {
            const int key = h.keyboardPlaying(identifier, event.channel, event.number);
            if (key >= 0) { told("NOT learned: " + MidiPanelHost::clashAdvice(key, event.number)); return; }
        }
        const int p = h.deviceOfInput(identifier, true);
        if (p < 0) { told("That MIDI input is not known to the system now."); return; }
        auto& panel = h.panels[(size_t) p];
        if (panel.kind != 0) { told("That press came from \"" + panel.name + "\" - ready-made hardware: nothing is added to it."); return; }
        const MidiPanel::Msg m = event.message();   // 0.9.223: with its value when the press teaches a switch told by its value
        for (int i = 0; i < (int) panel.positions.size(); ++i)
            if (panel.positions[(size_t) i].in == m) { told(m.text() + " is a switch of \"" + panel.name + "\" already - press another, or remove that one first."); return; }
        // the card: the device's first one when it has no switch and stands nowhere yet (a device just made), else a new one
        int group = -1;
        if (panel.groups.size() == 1 && panel.groups[0].x < 0 && panel.positions.empty()) { group = 0; panel.groups[0].name = "Switches"; panel.groups[0].role = "free:all"; }
        if (group < 0) group = h.addGroup(panel, "Switches", "free:all");
        auto& g = panel.groups[(size_t) group];
        g.x = draft.area.getX(); g.y = draft.area.getY(); g.columns = draft.cols; g.undecided = true;
        hintRows[{ p, group }] = draft.rows;
        learningCard = { p, group };
        draft.active = false;
        h.endAnyLearning();
        h.learnInto(p, group, event);
        chosenDevice = p;
        note("a new card of \"" + panel.name + "\" (" + juce::String(draft.cols) + " x " + juce::String(draft.rows) + ") begins with " + m.text());
        told("\"" + panel.name + "\": the first switch is learned. Press the next ones in their order; a click on a waiting place skips it; a click beside the card ends. Then mark what they hold.");
        rebuildDevices(); rebuild();
    }

    // --- a card of continuous controllers: it waits for the first one to move, then for the next ones
    void beginValuesDraft(juce::Point<int> at, int count, int cols)
    {
        stopLearning();
        cols = juce::jmax(1, juce::jmin(cols, count));
        if (at.x < 0) at = freePlace({ 16 + cols * 82, 130 });
        draft.active = true; draft.value = true; draft.cols = cols; draft.rows = (count + cols - 1) / cols; draft.count = count;
        draft.area = { at.x, at.y, juce::jmax(250, 16 + cols * 82 - 4), headH + holdsH + 14 + draft.rows * 88 };
        continueValueLearning();
        note("a card of " + juce::String(count) + " continuous controller(s) waits for the first to move");
        told("Move the first one - a pedal, a roller, a fader, a knob, a pitch wheel. The device is found by the MIDI input it comes from.");
        fitCanvas();
        canvas.repaint();
    }

    void continueValueLearning()
    {
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        host().beginAnyLearning(true, [safe](const juce::String& identifier, MidiPanel::Event event) { if (safe != nullptr) safe->valueMoved(identifier, event); });
    }

    void valueMoved(const juce::String& identifier, const MidiPanel::Event& event)
    {
        auto& h = host();
        const int p = h.deviceOfInput(identifier, true);
        if (p < 0) return;
        auto& panel = h.panels[(size_t) p];
        if (panel.kind != 0) { told("That came from \"" + panel.name + "\" - ready-made hardware: nothing is added to it."); return; }
        MidiPanel::Msg m; m.kind = event.kind; m.channel = event.channel; m.number = event.number;
        for (auto& v : panel.values)
            if (v.in == m)
            {
                // the one just learned still moves: it is not the next one
                if (draft.active) told(m.text() + " is a continuous controller of \"" + panel.name + "\" already - move another.");
                return;
            }
        if (draft.active)
        {
            learningValues.panel = p; learningValues.group = h.addValueGroup(panel, draft.area.getX(), draft.area.getY(), draft.cols); learningValues.total = draft.count;
            draft.active = false;
        }
        else if (learningValues.panel != p) { told("That came from another device than this card's - move one of \"" + h.panels[(size_t) juce::jlimit(0, (int) h.panels.size() - 1, learningValues.panel)].name + "\"."); return; }
        MidiPanel::Value v;
        v.item = "nothing"; v.in = v.out = m; v.group = learningValues.group;
        v.raw = event.wide >= 0 ? (float) event.wide / 16383.0f : (float) event.value / 127.0f;
        panel.values.push_back(v);
        int have = 0;
        for (auto& each : panel.values) if (each.group == learningValues.group) ++have;
        const int total = learningValues.total;
        const bool done = have >= total;
        note("continuous controller " + juce::String(have) + " of \"" + panel.name + "\" learned: " + m.text());
        chosenDevice = p;
        if (done) { stopLearning(); told("Learned: " + m.text() + ". All " + juce::String(have) + " are learned - click one and choose what it moves."); }
        else told("Learned: " + m.text() + " (" + juce::String(have) + (total < 64 ? " of " + juce::String(total) : juce::String()) + "). Move the next one; a click beside ends.");
        h.changed();
        if (!done) continueValueLearning();   // changed() looked at the ports; the learning goes on
        rebuildDevices(); rebuild();
    }

    // the place nearest to where a card is wanted at which it covers none of `taken`
    static juce::Point<int> nearestFree(juce::Rectangle<int> wanted, const std::vector<juce::Rectangle<int>>& taken)
    {
        auto freeAt = [&](int x, int y)
        {
            if (x < 4 || y < 4) return false;
            const auto r = wanted.withPosition(x, y);
            for (auto& t : taken) if (t.intersects(r)) return false;
            return true;
        };
        const int x0 = juce::jmax(4, wanted.getX()), y0 = juce::jmax(4, wanted.getY());
        if (freeAt(x0, y0)) return { x0, y0 };
        for (int radius = 10; radius < 4000; radius += 10)
            for (int dy = -radius; dy <= radius; dy += 10)
                for (int dx = -radius; dx <= radius; dx += 10)
                {
                    if (std::abs(dx) != radius && std::abs(dy) != radius) continue;
                    if (freeAt(x0 + dx, y0 + dy)) return { x0 + dx, y0 + dy };
                }
        return { x0, y0 };
    }

    juce::Point<int> freePlace(juce::Point<int> size) const
    {
        // 0.9.225 (#400: a card of eleven switches in a row was drawn over the Colours card): a card wider than the
        // visible console found no place at all - the search never tried one - and got the corner, where a card
        // stands. Its left edge is tried in every line all the same (the console scrolls sideways), and what is
        // given back is never a taken place: at the worst the line under every card.
        const int width = juce::jmax(700, canvasView.getWidth() - 30);
        for (int y = 12; y < 8000; y += 14)
            for (int x = 12; x == 12 || x + size.x < width; x += 14)
            {
                const juce::Rectangle<int> r(x, y, size.x, size.y);
                bool free = true;
                for (auto& c : cards) if (c.bounds.expanded(8).intersects(r)) { free = false; break; }
                if (free) return { x, y };
            }
        int below = 12;
        for (auto& c : cards) below = juce::jmax(below, c.bounds.getBottom() + 12);
        return { 12, below };
    }

    // 0.9.213: the ports a new display or signal takes - those of the card clicked last, else of the first card that has
    // a MIDI out, else none yet (its card says so in orange and they are chosen there). Never asked for.
    MidiPanel::Panel* customDevice(const juce::String&)
    {
        auto& ps = host().panels;
        if (chosenDevice >= 0 && chosenDevice < (int) ps.size() && ps[(size_t) chosenDevice].kind == 0) return &ps[(size_t) chosenDevice];
        for (int i = 0; i < (int) ps.size(); ++i) if (ps[(size_t) i].kind == 0 && ps[(size_t) i].outName.isNotEmpty()) { chosenDevice = i; return &ps[(size_t) i]; }
        for (int i = 0; i < (int) ps.size(); ++i) if (ps[(size_t) i].kind == 0) { chosenDevice = i; return &ps[(size_t) i]; }
        chosenDevice = host().panelWithPorts({}, {}, -1);
        return &host().panels[(size_t) chosenDevice];
    }
    // the new card's ports are unfolded when one is missing
    void showPortsOfNew(int kind, int panel, int index)
    {
        for (auto& c : cards)
            if (c.kind == kind && c.panel == panel && c.index == index && portsOf(c).missing) { portsOpen.kind = kind; portsOpen.panel = panel; portsOpen.index = index; canvas.repaint(); }
    }

    void addDisplay(juce::Point<int> at)
    {
        auto* p = customDevice("A display");
        if (p == nullptr) return;
        MidiPanel::Display d;
        std::set<int> used;
        for (auto& panel : host().panels) { for (auto& q : panel.positions) used.insert(q.address); for (auto& e : panel.displays) for (int a = 0; a < e.addressCount(); ++a) used.insert(e.address + a); }
        d.address = 1;
        while (used.count(d.address) != 0) ++d.address;
        d.lines[0].item = "organStatus";
        if (at.x < 0) at = freePlace({ 360, 84 });
        d.x = at.x; d.y = at.y;
        p->displays.push_back(d);
        const int index = (int) p->displays.size() - 1, panel = chosenDevice;
        host().changed();
        note("display " + juce::String(d.address) + " added (MIDI out " + (p->outName.isEmpty() ? juce::String("not chosen yet") : p->outName) + ")");
        told("Display " + juce::String(d.address) + " added" + (p->outName.isEmpty() ? juce::String(" - choose its MIDI out (the orange line under its heading).") : ", MIDI out " + p->outName + " (\"MIDI\" in its heading changes it).")
             + " Click a LINE to choose what it shows; click its heading for its kind and its number.");
        rebuild();
        showPortsOfNew(display, panel, index);
    }

    void addSignal(juce::Point<int> at)
    {
        auto* p = customDevice("A signal");
        if (p == nullptr) return;
        if (at.x < 0) at = freePlace({ 236, 112 });
        // 0.9.194: a signal comes with a message (a card that sent nothing said nothing either) - a note that goes on and off
        // the console's first signal is the amplifiers' (0.9.213: of the whole console - a second "Amplifiers" was made for every device)
        bool amplifiersThere = false;
        int signalsThere = 0;
        for (auto& each : host().panels) { amplifiersThere = amplifiersThere || each.readyHex.trim().isNotEmpty() || each.readyX >= 0; signalsThere += (int) each.signals.size(); }
        const auto out = p->outName.isEmpty() ? juce::String("choose its MIDI out (the orange line under its heading)") : "it goes out through " + p->outName + " (\"MIDI\" in its heading changes it)";
        int index = -1;
        const int panel = chosenDevice;
        if (!amplifiersThere)
        {
            p->readyX = at.x; p->readyY = at.y; p->readyHex = "note 16 127";
            told("The amplifiers' signal: ON when everything is ready, OFF when the organ is unloaded or the program ends. It sends \"note 16 127\" - click \"sends\" for what your relay listens to; " + out + ".");
        }
        else
        {
            MidiPanel::Signal s; s.x = at.x; s.y = at.y; s.on = "note 16 " + juce::String(juce::jmax(1, 126 - signalsThere));
            p->signals.push_back(s);
            index = (int) p->signals.size() - 1;
            told("A signal: click \"ON while\" for its state (recording, Set ...), \"sends\" for its message (now " + s.on + "); " + out + ".");
        }
        host().changed();
        rebuild();
        showPortsOfNew(signal, panel, index);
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
    // part: 1 heading, 2 a place, 3 the corner, 4 the heading's cross, 5 a place's cross, 6 "holds", 7 the counting arrow, 8 another part of the card,
    //       9 a line of a unit's own display, 10 the fold, 11 one fewer in a row, 12 one more, 13 learn more, 14 the look (knobs / faders),
    //       15 the right edge, 16 the bottom edge (a card of switches while the console is built: pulled = another shape)
    struct Hit { int card = -1, part = 0, index = -1; };
    bool buildLine(const Card& c) const { return mode == 1 && !c.folded && ((c.kind == switches && c.unit == 0) || c.kind == values); }
    // 0.9.213 EVERY CARD'S HEADING ENDS THE SAME WAY, always (no mode, no right click): [pages] [MIDI] [fold] [red cross].
    // The cross removes the card (ready-made hardware whole); what belongs to the whole console (the colours, what was
    // learned on the organ's console) has no cross. "MIDI" = the card's own ports: grey when they are fine, orange when
    // one is missing; a click unfolds them under the heading.
    static bool removable(const Card& c) { return c.kind == switches || c.kind == value || c.kind == values || c.kind == display || c.kind == signal || c.kind == keyboard; }
    static bool foldable(const Card& c) { return c.kind != learnedValue; }
    static bool hasPorts(const Card& c) { return c.kind == switches || c.kind == value || c.kind == values || c.kind == display || c.kind == signal || c.kind == keyboard; }
    int headLine(const Card& c) const { return c.folded ? 30 : headH; }
    juce::Rectangle<int> headRect(const Card& c) const { return c.bounds.withHeight(headLine(c)); }
    juce::Rectangle<int> headCross(const Card& c) const { return { c.bounds.getRight() - 22, c.bounds.getY() + (headLine(c) - 16) / 2, 16, 16 }; }
    juce::Rectangle<int> foldRect(const Card& c) const { return { c.bounds.getRight() - (removable(c) ? 44 : 24), c.bounds.getY() + (headLine(c) - 16) / 2, 18, 16 }; }
    juce::Rectangle<int> midiRect(const Card& c) const { return { foldRect(c).getX() - 44, c.bounds.getY() + (headLine(c) - 16) / 2, 40, 16 }; }
    // the pages of the whole console: on the cards of switches that are filled by the organ (free places), when there are several
    bool paged(const Card& c) const
    {
        if (c.kind != switches || host().consolePages <= 1 || c.panel < 0 || c.panel >= (int) host().panels.size()) return false;
        for (auto& q : host().panels[(size_t) c.panel].positions) if (q.group == c.index && q.isFree()) return true;
        return false;
    }
    juce::Rectangle<int> pageRect(const Card& c, int which) const   // 0 back, 1 the text, 2 on
    {
        const int right = midiRect(c).getX() - 6;
        return which == 2 ? juce::Rectangle<int>(right - 16, c.bounds.getY() + (headLine(c) - 16) / 2, 16, 16)
             : which == 1 ? juce::Rectangle<int>(right - 16 - 34, c.bounds.getY() + (headLine(c) - 16) / 2, 34, 16)
                          : juce::Rectangle<int>(right - 16 - 34 - 16, c.bounds.getY() + (headLine(c) - 16) / 2, 16, 16);
    }
    // where the heading's own things begin (the name and its note end before it)
    int headRight(const Card& c) const { return paged(c) ? pageRect(c, 0).getX() - 4 : hasPorts(c) ? midiRect(c).getX() - 4 : foldable(c) ? foldRect(c).getX() - 4 : c.bounds.getRight() - 8; }

    // --- the ports of a card (inside: of its panel; a keyboard has its own MIDI in)
    struct CardPorts { bool in = false, out = false, leds = false; juce::String inName, outName; int lamps = 0; bool missing = false; juce::String why; };
    CardPorts portsOf(const Card& c) const
    {
        CardPorts ports;
        auto& h = host();
        if (c.kind == keyboard)
        {
            if (c.index < 0 || c.index >= (int) h.keyboards.size()) return ports;
            ports.in = true; ports.inName = h.keyboards[(size_t) c.index].inName;
            if (ports.inName.isEmpty()) { ports.missing = true; ports.why = "its MIDI in is not chosen (Learn finds it)"; }
            else if (ports.inName != MidiPanelHost::anyDeviceName() && !h.inputNames.contains(ports.inName)) { ports.missing = true; ports.why = "its MIDI in " + ports.inName + " is not there now"; }
            return ports;
        }
        if (!hasPorts(c) || c.panel < 0 || c.panel >= (int) h.panels.size()) return ports;
        const auto& p = h.panels[(size_t) c.panel];
        ports.in = c.kind == switches || c.kind == values || c.kind == value;
        ports.out = true;
        ports.leds = c.kind == switches && c.unit == 0;
        ports.inName = p.inName; ports.outName = p.outName; ports.lamps = p.lamps;
        const bool needsOut = c.kind == display || c.kind == signal || (c.kind == switches && c.unit != 0);
        if (ports.in && ports.inName.isEmpty()) { ports.missing = true; ports.why = "its MIDI in is not chosen"; }
        else if (ports.in && ports.inName != MidiPanelHost::anyDeviceName() && !h.inputNames.contains(ports.inName)) { ports.missing = true; ports.why = "its MIDI in " + ports.inName + " is not there now"; }
        else if (needsOut && ports.outName.isEmpty()) { ports.missing = true; ports.why = "its MIDI out is not chosen: nothing is sent"; }
        else if (ports.outName.isNotEmpty() && !h.outputNames.contains(ports.outName)) { ports.missing = true; ports.why = "its MIDI out " + ports.outName + " is not there now"; }
        return ports;
    }
    juce::Rectangle<int> holdsRect(const Card& c) const { return { c.bounds.getX() + 8, c.bounds.getY() + headH + 1, juce::jmin(c.bounds.getWidth() - 16, 440), holdsH - 4 }; }
    // the line under the heading: of a card of switches "Holds" (while the console is built: the hardware's controls
    // instead); of a card of controllers knobs / faders at the left and, while it is built, the controls after it
    juce::Rectangle<int> buildRect(const Card& c) const { return { c.bounds.getX() + 8, c.bounds.getY() + headH + 1, c.bounds.getWidth() - 16, holdsH - 4 }; }
    int buildOffset(const Card& c) const { return c.kind == switches ? 70 : 78; }
    juce::Rectangle<int> rightEdge(const Card& c) const { return { c.bounds.getRight() - 6, c.bounds.getY() + c.top, 8, juce::jmax(0, c.bounds.getHeight() - c.top - 14) }; }
    juce::Rectangle<int> bottomEdge(const Card& c) const { return { c.bounds.getX() + 8, c.bounds.getBottom() - 6, juce::jmax(0, c.bounds.getWidth() - 24), 8 }; }
    juce::Rectangle<int> minusRect(const Card& c) const { return buildRect(c).withX(buildRect(c).getX() + buildOffset(c)).withWidth(20); }
    juce::Rectangle<int> plusRect(const Card& c) const { return buildRect(c).withX(buildRect(c).getX() + buildOffset(c) + 46).withWidth(20); }
    juce::Rectangle<int> arrowRect(const Card& c) const { return buildRect(c).withX(buildRect(c).getX() + buildOffset(c) + 72).withWidth(c.kind == switches ? 88 : 0); }
    juce::Rectangle<int> learnRect(const Card& c) const
    {
        const auto b = buildRect(c);
        const int offset = buildOffset(c) + 72 + (c.kind == switches ? 94 : 0);
        return b.withX(b.getX() + offset).withWidth(juce::jmax(0, juce::jmin(c.kind == switches ? 112 : 86, b.getWidth() - offset)));
    }
    juce::Rectangle<int> lookRect(const Card& c) const { return buildRect(c).withWidth(72); }
    juce::Rectangle<int> cornerRect(const Card& c) const { return { c.bounds.getRight() - 14, c.bounds.getBottom() - 14, 14, 14 }; }
    juce::Rectangle<int> cellRect(const Card& c, int k) const { return c.cells[(size_t) k].translated(c.bounds.getX(), c.bounds.getY()); }
    static juce::Rectangle<int> crossOf(juce::Rectangle<int> cell) { return { cell.getX() + 1, cell.getY() + 1, 15, 15 }; }

    // --- the ports of ONE card unfolded under its heading (a click on "MIDI"): a line per port, a click chooses
    struct PortsOpen { int kind = -1, panel = -1, index = -1; } portsOpen;
    int portsCard() const
    {
        if (portsOpen.kind < 0) return -1;
        for (int i = 0; i < (int) cards.size(); ++i)
            if (cards[(size_t) i].kind == portsOpen.kind && cards[(size_t) i].panel == portsOpen.panel && cards[(size_t) i].index == portsOpen.index) return i;
        return -1;
    }
    std::vector<int> portRows(const Card& c) const   // 0 MIDI in, 1 MIDI out, 2 LEDs
    {
        const auto ports = portsOf(c);
        std::vector<int> rows;
        if (ports.in) rows.push_back(0);
        if (ports.out) rows.push_back(1);
        if (ports.leds) rows.push_back(2);
        return rows;
    }
    juce::Rectangle<int> portsBox(const Card& c) const
    {
        const int rows = (int) portRows(c).size();
        return { juce::jmax(4, c.bounds.getRight() - 340), c.bounds.getY() + headLine(c) + 1, 340, 10 + rows * 26 + (portsOf(c).missing ? 18 : 0) };
    }
    juce::Rectangle<int> portRowRect(const Card& c, int n) const { const auto b = portsBox(c); return { b.getX() + 6, b.getY() + 5 + n * 26, b.getWidth() - 12, 23 }; }

    void paintPortsBox(juce::Graphics& g)
    {
        const int ci = portsCard();
        if (ci < 0) return;
        const auto& c = cards[(size_t) ci];
        const auto ports = portsOf(c);
        const auto box = portsBox(c);
        g.setColour(juce::Colours::black.withAlpha(0.35f)); g.fillRoundedRectangle(box.toFloat().translated(2.0f, 3.0f), 6.0f);
        g.setColour(juce::Colour(0xff2c3236)); g.fillRoundedRectangle(box.toFloat(), 6.0f);
        g.setColour(ports.missing ? onColour() : juce::Colours::lightgrey); g.drawRoundedRectangle(box.toFloat().reduced(0.5f), 6.0f, 1.5f);
        const auto rows = portRows(c);
        static const char* const ledNames[] = { "on / off", "a Launchpad's colours", "the first Launchpads' colours" };
        for (int n = 0; n < (int) rows.size(); ++n)
        {
            const auto r = portRowRect(c, n);
            const int which = rows[(size_t) n];
            const auto name = which == 0 ? ports.inName : which == 1 ? ports.outName : juce::String(ledNames[juce::jlimit(0, 2, ports.lamps)]);
            // 0.9.228: "Any device" as a MIDI in is always there (the row read "Any device (not there now)" in orange)
            const bool there = which == 2 || (which == 0 && name == MidiPanelHost::anyDeviceName())
                               || (name.isNotEmpty() && (which == 0 ? host().inputNames : host().outputNames).contains(name));
            g.setColour(juce::Colours::lightgrey); g.setFont(juce::Font(juce::FontOptions(12.5f)));
            g.drawText(which == 0 ? "MIDI in" : which == 1 ? "MIDI out" : "LEDs", r.withWidth(62), juce::Justification::centredLeft);
            const auto value = r.withTrimmedLeft(64);
            const bool wanted = which == 0 || (which == 1 && (c.kind == display || c.kind == signal || (c.kind == switches && c.unit != 0)));
            g.setColour(juce::Colour(0xff1c2124)); g.fillRoundedRectangle(value.toFloat(), 3.0f);
            g.setColour(!there && (wanted || name.isNotEmpty()) ? onColour() : juce::Colours::grey); g.drawRoundedRectangle(value.toFloat().reduced(0.5f), 3.0f, 1.0f);
            g.setColour(name.isEmpty() ? (wanted ? onColour() : juce::Colours::grey) : there ? juce::Colours::white : onColour());
            g.setFont(juce::Font(juce::FontOptions(12.5f, juce::Font::bold)));
            g.drawText(name.isEmpty() ? (which == 1 && !wanted ? juce::String("(none - no LEDs)") : juce::String("(choose)")) : there ? name : name + "  (not there now)", value.reduced(7, 0).withTrimmedRight(14), juce::Justification::centredLeft, true);
            g.setColour(juce::Colours::lightgrey); g.setFont(juce::Font(juce::FontOptions(11.0f)));
            g.drawText("v", value.reduced(6, 0), juce::Justification::centredRight);
        }
        if (ports.missing)
        {
            g.setColour(onColour()); g.setFont(juce::Font(juce::FontOptions(11.5f)));
            g.drawText(ports.why, box.withTop(box.getBottom() - 20).reduced(8, 0), juce::Justification::centredLeft, true);
        }
    }

    // how many cards use a port (the keyboards count for a MIDI in)
    int usersOfPort(bool input, const juce::String& name) const
    {
        if (name.isEmpty()) return 0;
        int count = 0;
        for (auto& p : host().panels) if ((input ? p.inName : p.outName) == name) count += host().cardsOf(p);
        if (input) for (auto& k : host().keyboards) if (k.inName == name) ++count;
        return count;
    }

    void portMenu(const Card& c, int which)
    {
        auto& h = host();
        const auto ports = portsOf(c);
        juce::PopupMenu menu;
        juce::StringArray names;
        juce::String now;
        if (which == 2)
        {
            menu.addSectionHeader("What the LEDs of these switches take");
            menu.addItem(1, "On / off", true, ports.lamps == 0);
            menu.addItem(2, "A Launchpad's colours (Mk2, X, Mini Mk3, Pro)", true, ports.lamps == 1);
            menu.addItem(3, "The first Launchpads' colours (Launchpad, S, Mini)", true, ports.lamps == 2);
        }
        else
        {
            const bool input = which == 0;
            names = input ? h.inputNames : h.outputNames;
            now = input ? ports.inName : ports.outName;
            menu.addSectionHeader(input ? "MIDI in - where this card's messages come from" : "MIDI out - where its LEDs, names and texts go");
            menu.addItem(10, "(none)", true, now.isEmpty());
            for (int i = 0; i < names.size(); ++i) menu.addItem(100 + i, names[i], true, names[i] == now);
            // 0.9.220: its messages from every MIDI input (a console whose port changes with the USB socket)
            const bool anyNow = input && now == MidiPanelHost::anyDeviceName();
            if (input && (c.kind == keyboard || c.unit == 0)) menu.addItem(12, MidiPanelHost::anyDeviceName() + "  (from every MIDI input)", true, anyNow);
            if (now.isNotEmpty() && !names.contains(now) && !anyNow) menu.addItem(11, now + "  (not there now)", false, true);
            const int users = usersOfPort(input, now);
            if (users > 1)
            {
                // another MIDI interface took the place of the old one: every card at once
                juce::PopupMenu all;
                all.addItem(1010, "(none)");
                for (int i = 0; i < names.size(); ++i) all.addItem(1100 + i, names[i], names[i] != now, names[i] == now);
                menu.addSeparator();
                menu.addSubMenu("For all " + juce::String(users) + " cards that use " + now, all);
            }
        }
        note("menu: the " + juce::String(which == 0 ? "MIDI in" : which == 1 ? "MIDI out" : "LEDs") + " of a card");
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        menu.showMenuAsync(menuAtMouse(), [safe, c, which, names, now](int chosen)
        {
            if (safe == nullptr || chosen == 0) return;
            if (which == 2) { safe->setPort(c, 2, {}, chosen - 1, false); return; }
            const bool everywhere = chosen >= 1000;
            const int id = everywhere ? chosen - 1000 : chosen;
            const auto port = id == 10 ? juce::String() : id == 12 ? MidiPanelHost::anyDeviceName() : id >= 100 && id - 100 < names.size() ? names[id - 100] : now;
            safe->setPort(c, which, port, 0, everywhere);
        });
    }

    // a port of a card is chosen (which: 0 MIDI in, 1 MIDI out, 2 LEDs); `everywhere`: for every card that used the old port
    void setPort(const Card& c, int which, const juce::String& port, int lamps, bool everywhere)
    {
        auto& h = host();
        stopLearning();
        marked.clear();
        chosenCell = { -1, -1 };
        const auto before = portsOf(c);
        if (which != 2 && everywhere)
        {
            const int count = h.replacePortEverywhere(which == 0, which == 0 ? before.inName : before.outName, port);
            told(juce::String(count) + " card(s) use the MIDI " + (which == 0 ? "in " : "out ") + (port.isEmpty() ? juce::String("(none)") : port) + " now.");
        }
        else if (c.kind == keyboard)
        {
            if (which == 0) h.setKeyboardInput(c.index, port);
        }
        else
        {
            const int kind = c.kind == switches ? 0 : c.kind == values ? 1 : c.kind == value ? 2 : c.kind == display ? 3 : 4;
            const auto moved = h.setCardPort(kind, c.panel, c.index, which, port, lamps);
            if (portsOpen.kind == c.kind) { portsOpen.panel = moved.first; portsOpen.index = moved.second; }
            chosenDevice = moved.first;
        }
        rebuild();
    }

    Hit hitAt(juce::Point<int> p) const
    {
        for (int i = (int) cards.size() - 1; i >= 0; --i)
        {
            const auto& c = cards[(size_t) i];
            if (!c.bounds.expanded(2).contains(p)) continue;
            Hit h; h.card = i; h.part = 8;
            if (removable(c) && headCross(c).contains(p)) { h.part = 4; return h; }
            if (foldable(c) && foldRect(c).contains(p)) { h.part = 10; return h; }
            if (hasPorts(c) && midiRect(c).contains(p)) { h.part = 17; return h; }
            if (paged(c))
            {
                if (pageRect(c, 0).contains(p)) { h.part = 18; return h; }
                if (pageRect(c, 2).contains(p)) { h.part = 19; return h; }
            }
            if (c.folded) { h.part = 1; return h; }
            if (c.kind == values && lookRect(c).contains(p)) { h.part = 14; return h; }
            if (c.kind == switches && !buildLine(c) && holdsRect(c).contains(p)) { h.part = 6; return h; }
            if (buildLine(c))
            {
                if (minusRect(c).contains(p)) { h.part = 11; return h; }
                if (plusRect(c).contains(p)) { h.part = 12; return h; }
                if (c.kind == switches && arrowRect(c).contains(p)) { h.part = 7; return h; }
                if (learnRect(c).contains(p)) { h.part = 13; return h; }
                if (cornerRect(c).contains(p)) { h.part = 3; return h; }      // 0.9.196: a card of controllers is pulled as a card of switches is
                if (rightEdge(c).contains(p)) { h.part = 15; return h; }
                if (bottomEdge(c).contains(p)) { h.part = 16; return h; }
            }
            for (int k = 0; k < (int) c.lineRects.size(); ++k)
                if (c.lineRects[(size_t) k].translated(c.bounds.getX(), c.bounds.getY()).contains(p)) { h.part = 9; h.index = k; return h; }
            for (int k = 0; k < (int) c.cells.size(); ++k)
            {
                const auto r = cellRect(c, k);
                if (!r.contains(p)) continue;
                h.part = 2; h.index = k;
                const bool crossed = (c.kind == switches && (mode == 2 || (mode == 1 && c.unit == 0))) || (c.kind == values && mode == 1);
                if (crossed && crossOf(r).contains(p) && c.cellPosition[(size_t) k] >= 0) h.part = 5;
                return h;
            }
            if (headRect(c).contains(p)) h.part = 1;
            return h;
        }
        return {};
    }

    struct Canvas final : juce::Component, juce::TooltipClient
    {
        explicit Canvas(ConsoleCanvasContent& c) : content(c) { setWantsKeyboardFocus(true); }
        void paint(juce::Graphics& g) override { content.paintCanvas(g); }
        juce::String getTooltip() override { return content.tipAt(getMouseXYRelative()); }
        void mouseMove(const juce::MouseEvent& e) override { content.canvasMove(e); }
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
    static void drawSmallButton(juce::Graphics& g, juce::Rectangle<int> r, const juce::String& text, bool lit = false)
    {
        g.setColour(juce::Colour(0xff263238)); g.fillRoundedRectangle(r.toFloat(), 4.0f);
        g.setColour(lit ? onColour() : juce::Colours::grey); g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 4.0f, 1.0f);
        g.setColour(lit ? onColour() : juce::Colours::white); g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
        g.drawText(text, r, juce::Justification::centred, true);
    }

    // the card's ground, its heading (cross, device dot, name, a note, the fold) and its running frame
    void paintCardBase(juce::Graphics& g, const Card& c, juce::Colour outline, const juce::String& title, const juce::String& noteText, int = -1, bool = false)
    {
        const bool chosen = chosenCard >= 0 && chosenCard < (int) cards.size() && &cards[(size_t) chosenCard] == &c;
        g.setColour(juce::Colour(0xff3a3e40));
        g.fillRoundedRectangle(c.bounds.toFloat(), 7.0f);
        g.setColour(outline);
        g.drawRoundedRectangle(c.bounds.toFloat().reduced(1.0f), 7.0f, chosen ? 3.0f : 2.0f);
        const int x = c.bounds.getX() + 8;
        const int lineH = headLine(c);
        g.setColour(juce::Colours::white);
        const juce::Font titleFont(juce::FontOptions(14.0f, juce::Font::bold));
        g.setFont(titleFont);
        const int right = headRight(c);
        const int titleWidth = juce::jmax(0, juce::jmin(right - x, juce::roundToInt(juce::GlyphArrangement::getStringWidth(titleFont, title)) + 4));
        g.drawText(title, x, c.bounds.getY(), titleWidth, lineH, juce::Justification::centredLeft, true);
        if (noteText.isNotEmpty() && right - x - titleWidth > 30)
        {
            g.setColour(juce::Colours::lightgrey);
            g.setFont(juce::Font(juce::FontOptions(11.5f)));
            g.drawText(noteText, x + titleWidth + 8, c.bounds.getY(), right - x - titleWidth - 10, lineH, juce::Justification::centredLeft, true);
        }
        // 0.9.213: the same end of every heading, always there - pages, MIDI, fold, the red cross
        if (paged(c))
        {
            drawSmallButton(g, pageRect(c, 0), "<");
            drawSmallButton(g, pageRect(c, 2), ">");
            g.setColour(juce::Colours::white); g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
            g.drawText(juce::String(host().consolePage + 1) + "/" + juce::String(host().consolePages), pageRect(c, 1), juce::Justification::centred);
        }
        if (hasPorts(c))
        {
            const auto ports = portsOf(c);
            const bool open = portsOpen.kind == c.kind && portsOpen.panel == c.panel && portsOpen.index == c.index;
            const auto r = midiRect(c);
            g.setColour(juce::Colour(0xff263238)); g.fillRoundedRectangle(r.toFloat(), 3.0f);
            g.setColour(ports.missing ? onColour() : open ? juce::Colours::white : juce::Colours::grey);
            g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 3.0f, ports.missing || open ? 1.5f : 1.0f);
            g.setColour(ports.missing ? onColour() : juce::Colours::lightgrey);
            g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
            g.drawText("MIDI", r, juce::Justification::centred);
        }
        if (foldable(c))
        {
            const auto r = foldRect(c);
            g.setColour(juce::Colour(0xff555a5d)); g.fillRoundedRectangle(r.toFloat(), 3.0f);
            g.setColour(juce::Colours::white);
            g.fillRect(r.getX() + 4, r.getCentreY() - 1, r.getWidth() - 8, 2);
            if (c.folded) g.fillRect(r.getCentreX() - 1, r.getY() + 3, 2, r.getHeight() - 6);   // folded: a plus
        }
        if (removable(c)) drawCross(g, headCross(c));
        if (mode == 1) ArrangeFrame::takeable(g, c.bounds.toFloat().expanded(3.0f), ArrangeFrame::phase());
    }

    void paintCanvas(juce::Graphics& g)
    {
        auto& h = host();
        g.fillAll(juce::Colour(0xff464646));
        if (h.panels.empty() && !draft.active)
        {
            g.setColour(juce::Colours::lightgrey);
            g.setFont(juce::Font(juce::FontOptions(15.0f)));
            g.drawFittedText("The console as it stands: cards of what you see on it.\nAt the left: \"+ Switches\" (say how many and press them), pedals and knobs, displays, signals, keyboards - or ready-made hardware (Tabula Magna, Launchpad) as one card.\n"
                             "Every card has its ports under \"MIDI\" in its heading and a red cross to remove it. Whatever is learned by a right click on the organ's own console appears here by itself.",
                             canvas.getLocalBounds().reduced(40).withTop(juce::jmax(0, canvas.getHeight() - 160)), juce::Justification::bottomLeft, 5);
        }
        int learnAt = 0;
        const bool learning = h.isLearning(learnAt);
        for (int ci = 0; ci < (int) cards.size(); ++ci)
        {
            const auto& c = cards[(size_t) ci];
            if (!g.clipRegionIntersects(c.bounds.expanded(6))) continue;
            if (c.kind == switches) paintSwitches(g, c, learning, learnAt);
            else if (c.kind == values) paintValues(g, c);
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
            // a card that waits for its first press (or the first controller to move): dashed, orange
            g.setColour(onColour());
            juce::Path path; path.addRoundedRectangle(draft.area.toFloat(), 7.0f);
            ArrangeFrame::strokeDashes(g, path, 7.0f, 5.0f, ArrangeFrame::phase(), 2.0f);
            g.setFont(juce::Font(juce::FontOptions(12.5f, juce::Font::bold)));
            g.drawText(draft.value ? "move the first one" : "press its first switch", draft.area.withHeight(headH).reduced(8, 0), juce::Justification::centredLeft, true);
            if (draft.value)
                for (int k = 0; k < draft.count; ++k)
                    ArrangeFrame::freeCell(g, juce::Rectangle<int>(draft.area.getX() + 8 + (k % draft.cols) * 82, draft.area.getY() + headH + holdsH + 6 + (k / draft.cols) * 88, 78, 84).toFloat());
            else
                for (int k = 0; k < draft.cols * draft.rows; ++k)
                    ArrangeFrame::freeCell(g, juce::Rectangle<int>(draft.area.getX() + 8 + (k % draft.cols) * (cw() + cellGap), draft.area.getY() + headH + holdsH + 6 + (k / draft.cols) * (ch() + cellGap), cw(), ch()).toFloat());
        }
        if (drawing)
        {
            g.setColour(onColour());
            juce::Path path; path.addRectangle(drawRect.toFloat());
            ArrangeFrame::strokeDashes(g, path, 7.0f, 5.0f, 0.0f, 2.0f);
            g.setColour(juce::Colours::black.withAlpha(0.85f));
            const juce::Rectangle<int> noteRect(drawRect.getRight() + 8, drawRect.getBottom() - 24, 70, 24);
            g.fillRoundedRectangle(noteRect.toFloat(), 5.0f);
            g.setColour(onColour());
            g.setFont(juce::Font(juce::FontOptions(15.0f, juce::Font::bold)));
            g.drawText(juce::String(drawCols) + " x " + juce::String(drawRows), noteRect, juce::Justification::centred);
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
        paintPortsBox(g);   // 0.9.213: the unfolded ports of one card lie over everything
    }

    void paintHolds(juce::Graphics& g, const Card& c, const MidiPanel::Panel& p)
    {
        const auto& group = p.groups[(size_t) c.index];
        const auto zone = zoneOfCard(p, c.index);
        const bool undecided = group.undecided && c.unit == 0;
        const auto colour = undecided ? onColour() : zone.isEmpty() ? juce::Colours::lightgrey : zoneColour(zone).brighter(0.15f);
        const auto r = holdsRect(c);
        g.setColour(colour.withMultipliedBrightness(0.25f).withAlpha(1.0f)); g.fillRoundedRectangle(r.toFloat(), 4.0f);
        g.setColour(colour); g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 4.0f, 1.5f);
        g.setColour(juce::Colours::lightgrey); g.setFont(juce::Font(juce::FontOptions(12.0f)));
        g.drawText("Holds:", r.withTrimmedLeft(7).withWidth(44), juce::Justification::centredLeft);
        g.setColour(colour); g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
        g.drawText(undecided ? juce::String("choose ...  (click, or mark some of the switches)") : zone.isEmpty() ? juce::String("several things - marked on the switches") : holdsLong(zone),
                   r.withTrimmedLeft(52).withTrimmedRight(18), juce::Justification::centredLeft, true);
        g.drawText("v", r.withTrimmedLeft(r.getWidth() - 18), juce::Justification::centred);
    }

    void paintBuildLine(juce::Graphics& g, const Card& c, int inARow, bool byColumns)
    {
        const auto b = buildRect(c);
        g.setColour(juce::Colours::white); g.setFont(juce::Font(juce::FontOptions(12.0f)));
        if (c.kind == switches) g.drawText(byColumns ? "In a column" : "In a row", b.withWidth(68), juce::Justification::centredLeft);
        drawSmallButton(g, minusRect(c), juce::String::fromUTF8("\xe2\x80\x93"));
        g.setColour(onColour()); g.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
        g.drawText(juce::String(inARow), juce::Rectangle<int>(minusRect(c).getRight(), b.getY(), plusRect(c).getX() - minusRect(c).getRight(), b.getHeight()), juce::Justification::centred);
        drawSmallButton(g, plusRect(c), "+");
        if (c.kind == switches) drawSmallButton(g, arrowRect(c), byColumns ? juce::String::fromUTF8("\xe2\x86\x93  by columns") : juce::String::fromUTF8("\xe2\x86\x92  by rows"));
        const bool learningThis = c.kind == switches ? learningCard == std::make_pair(c.panel, c.index) : (learningValues.panel == c.panel && learningValues.group == c.index);
        drawSmallButton(g, learnRect(c), learningThis ? juce::String("learning ...") : juce::String("+ Learn more"), true);
    }

    void paintSwitches(juce::Graphics& g, const Card& c, bool learning, int learnAt)
    {
        auto& h = host();
        auto& p = h.panels[(size_t) c.panel];
        const auto& group = p.groups[(size_t) c.index];
        const auto zoneAll = zoneOfCard(p, c.index);
        int count = 0;
        for (auto& q : p.positions) if (q.group == c.index && !q.isGap()) ++count;
        const auto title = c.unit != 0 ? p.name : group.name;
        const auto noteText = c.folded ? "holds: " + (zoneAll.isEmpty() ? juce::String("several things") : holdsLong(zoneAll)) + "   -   " + juce::String(count) + " switches"
                            : c.unit == 1 ? juce::String("40 tabs, 5 panel displays - ready-made") : c.unit == 2 ? juce::String("ready-made") : juce::String(count) + " switches";
        paintCardBase(g, c, zoneAll.isEmpty() ? juce::Colours::grey : zoneColour(zoneAll), title, noteText, c.panel, true);
        if (c.folded) return;
        if (!buildLine(c)) paintHolds(g, c, p);
        else
        {
            paintBuildLine(g, c, c.perLine, group.byColumns);
            juce::Path corner; const auto r = cornerRect(c).toFloat();
            corner.addTriangle(r.getRight(), r.getY(), r.getRight(), r.getBottom(), r.getX(), r.getBottom());
            g.setColour(juce::Colours::grey); g.fillPath(corner);
        }
        // what every place is marked for (for the outlines)
        std::map<std::pair<int, int>, juce::String> zoneAt;
        bool anyOwn = false;
        for (int k = 0; k < (int) c.cells.size(); ++k)
        {
            const int pos = c.cellPosition[(size_t) k];
            // 0.9.195: "*" at its end = the loaded organ's own mark (drawn dashed), else the hardware's
            zoneAt[{ c.cellGrid[(size_t) k].x, c.cellGrid[(size_t) k].y }] = pos >= 0 ? MidiPanel::zoneOfRole(p.positions[(size_t) pos].role) + (p.positions[(size_t) pos].own ? "*" : "") : juce::String("gap");
            anyOwn = anyOwn || (pos >= 0 && p.positions[(size_t) pos].own);
        }
        const bool learnsHere = learningCard == std::make_pair(c.panel, c.index);
        bool waitingShown = false;
        for (int k = 0; k < (int) c.cells.size(); ++k)
        {
            const auto r = cellRect(c, k);
            const int pos = c.cellPosition[(size_t) k];
            const bool round = c.unit == 2 && (k < 8 || k >= 72);
            if (pos < 0 || p.positions[(size_t) pos].isGap())
            {
                // a free place: the one that waits for a press is orange
                const bool waits = (pos < 0 && learnsHere && !waitingShown) || (pos >= 0 && learning && h.learningPanel == c.panel && learnAt == pos);
                if (pos < 0 && learnsHere) waitingShown = true;
                if (waits)
                {
                    g.setColour(onColour());
                    g.drawRoundedRectangle(r.toFloat().reduced(1.0f), 4.0f, 2.5f);
                    g.setFont(juce::Font(juce::FontOptions(cellFont(), juce::Font::bold)));
                    g.drawText("press it", r, juce::Justification::centred);
                }
                else ArrangeFrame::freeCell(g, r.toFloat().reduced(1.0f));
                continue;
            }
            auto shown = h.shownAt(p, pos);
            const auto& position = p.positions[(size_t) pos];
            // 0.9.212: a switch that holds nothing itself but operates things shows the first of them
            if (shown.caption.isEmpty() && shown.line1.isEmpty() && !position.also.isEmpty()) shown.caption = shown.line1 = h.captionOfTarget(position.also[0]);
            const auto zone = MidiPanel::zoneOfRole(position.role);
            const auto zc = zoneColour(zone);
            const bool tinted = functionOfZone(zone) >= 0;
            const bool clash = pos < (int) p.clash.size() && p.clash[(size_t) pos] != 0;
            const bool isMarked = std::find(marked.begin(), marked.end(), std::make_pair(c.panel, pos)) != marked.end();
            const bool isChosen = chosenCell == std::make_pair(c.panel, pos);
            const auto colour = MidiPanelContent::colourOfCode(shown.colour);
            g.setColour(shown.on ? (p.lamps != 0 ? colour : onColour()) : isMarked ? juce::Colour(0xff6e4c0a) : tinted ? juce::Colour(0xff263238).interpolatedWith(zc, 0.14f) : juce::Colour(0xff263238));
            if (round) g.fillEllipse(r.toFloat().reduced(5.0f)); else g.fillRoundedRectangle(r.toFloat(), 4.0f);
            g.setColour(clash ? juce::Colours::red : isMarked || isChosen ? onColour() : juce::Colour(0xff6a6a6a));
            const float thick = clash || isMarked || isChosen ? 2.0f : 1.0f;
            if (round) g.drawEllipse(r.toFloat().reduced(5.0f), thick); else g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 4.0f, thick);
            const bool dark = shown.on;
            g.setColour(dark ? juce::Colours::black : shown.caption.isEmpty() && shown.line1.isEmpty() ? juce::Colours::grey : (shown.colour != 0 ? colour : juce::Colours::white));
            g.setFont(juce::Font(juce::FontOptions(c.unit == 2 ? cellFont() - 1.5f : cellFont(), juce::Font::bold)));
            const auto empty = zone == "none" ? juce::String("(nothing)") : juce::String("(free)");
            const auto one = shown.caption.isNotEmpty() ? shown.caption : shown.line1.isNotEmpty() ? (shown.line1 + " " + shown.line2).trim() : empty;
            if (mode == 1 && c.unit == 0)
            {
                g.drawText(one, r.reduced(3, 0).withTrimmedBottom(13).withTrimmedLeft(12), juce::Justification::centred, true);
                g.setFont(juce::Font(juce::FontOptions(9.5f)));
                g.setColour(clash ? juce::Colours::red : dark ? juce::Colours::black : juce::Colours::lightgrey);
                g.drawText(clash ? position.in.text() + " = key of " + MidiPanel::divisionNumeral(p.clash[(size_t) pos] - 1) : position.in.text(), r.reduced(3, 1).removeFromBottom(13), juce::Justification::centred, true);
            }
            else if (shown.caption.isEmpty() && shown.line1.isEmpty()) g.drawText(position.isFree() || zone == "none" ? empty : juce::String(), r, juce::Justification::centred);
            else g.drawFittedText(shown.line2.isEmpty() ? shown.line1 : (round && shown.line1 == "Combination" ? juce::String("Comb.") : shown.line1) + "\n" + shown.line2,
                                  r.reduced(round ? 7 : 2, 1), juce::Justification::centred, 2, 0.8f);
            if (!position.also.isEmpty())   // 0.9.212: it operates further things - how many, in its corner
            {
                g.setColour(dark ? juce::Colours::black : onColour());
                g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
                g.drawText("+" + juce::String(position.also.size()), r.reduced(round ? 9 : 3, round ? 6 : 1).removeFromTop(11), juce::Justification::topRight);
            }
            // what can be taken now: every switch while a custom console is built, a stop on its switch while the stops are placed
            if ((mode == 2 && position.isFree()) || (mode == 1 && c.unit == 0))
            {
                ArrangeFrame::takeable(g, r.toFloat().reduced(2.5f), ArrangeFrame::phase() + (float) k * 3.0f);
                if (mode == 1 || (position.isFree() && shown.caption.isNotEmpty())) drawCross(g, crossOf(r));
            }
        }
        // the outlines of what is marked: every edge of a place whose neighbour holds something else; a small tag names it
        // A mark of the loaded organ's own (0.9.195) is DASHED and its tag says "this organ"; the hardware's is a full line.
        if (zoneAll.isEmpty() || anyOwn)
        {
            std::set<juce::String> labelled;
            for (int k = 0; k < (int) c.cells.size(); ++k)
            {
                const auto at = c.cellGrid[(size_t) k];
                const auto marked = zoneAt[{ at.x, at.y }];
                const bool ownMark = marked.endsWithChar('*');
                const auto zone = marked.upToLastOccurrenceOf("*", false, false);
                if (functionOfZone(zone) < 0 && !ownMark) continue;
                const auto r = cellRect(c, k).toFloat().expanded((float) cellGap * 0.5f);
                g.setColour(functionOfZone(zone) < 0 ? juce::Colours::lightgrey : zoneColour(zone));
                auto other = [&](int dx, int dy) { const auto found = zoneAt.find({ at.x + dx, at.y + dy }); return found == zoneAt.end() || found->second != marked; };
                auto edge = [&](juce::Rectangle<float> line, bool horizontal)
                {
                    if (!ownMark) { g.fillRect(line); return; }
                    const float length = horizontal ? line.getWidth() : line.getHeight();
                    for (float at2 = 0.0f; at2 < length; at2 += 12.0f)
                        g.fillRect(horizontal ? juce::Rectangle<float>(line.getX() + at2, line.getY(), juce::jmin(7.0f, length - at2), line.getHeight())
                                              : juce::Rectangle<float>(line.getX(), line.getY() + at2, line.getWidth(), juce::jmin(7.0f, length - at2)));
                };
                if (other(0, -1)) edge(juce::Rectangle<float>(r.getX(), r.getY() - 1.0f, r.getWidth(), 2.5f), true);
                if (other(0, 1)) edge(juce::Rectangle<float>(r.getX(), r.getBottom() - 1.5f, r.getWidth(), 2.5f), true);
                if (other(-1, 0)) edge(juce::Rectangle<float>(r.getX() - 1.0f, r.getY(), 2.5f, r.getHeight()), false);
                if (other(1, 0)) edge(juce::Rectangle<float>(r.getRight() - 1.5f, r.getY(), 2.5f, r.getHeight()), false);
            }
            for (int k = 0; k < (int) c.cells.size(); ++k)
            {
                const auto at = c.cellGrid[(size_t) k];
                const auto marked = zoneAt[{ at.x, at.y }];
                const bool ownMark = marked.endsWithChar('*');
                const auto zone = marked.upToLastOccurrenceOf("*", false, false);
                if ((functionOfZone(zone) < 0 && !ownMark) || labelled.count(marked) != 0) continue;
                labelled.insert(marked);
                // an own mark's tag is kept short (one switch is 92 px wide: "P. - this organ" fits, "P.  stops - this organ" ran under its neighbour's)
                const auto shortName = holdsShort(zone).isEmpty() ? (zone == "free:all" ? juce::String("anything") : zone == "none" ? juce::String("nothing") : zone) : holdsShort(zone);
                const auto text = ownMark ? shortName.replace("  stops", "") + " - this organ" : shortName;
                const juce::Font f(juce::FontOptions(10.0f, juce::Font::bold));
                const auto r = cellRect(c, k);
                const juce::Rectangle<int> tag(r.getX() + 16, r.getY() - 7, juce::roundToInt(juce::GlyphArrangement::getStringWidth(f, text)) + 10, 13);
                g.setColour(functionOfZone(zone) < 0 ? juce::Colours::lightgrey : zoneColour(zone)); g.fillRoundedRectangle(tag.toFloat(), 3.0f);
                g.setColour(juce::Colours::black); g.setFont(f); g.drawText(text, tag, juce::Justification::centred);
            }
        }
        // a ready-made unit's own displays: the strip along the bottom, every line its own
        if (!c.lineRects.empty())
        {
            g.setColour(juce::Colours::lightgrey); g.setFont(juce::Font(juce::FontOptions(10.5f)));
            for (int k = 0; k < (int) c.lineRects.size(); ++k)
                if (c.lineOf[(size_t) k].second == 0)
                {
                    const auto r = c.lineRects[(size_t) k].translated(c.bounds.getX(), c.bounds.getY());
                    g.drawText("display " + juce::String(p.displays[(size_t) c.lineOf[(size_t) k].first].address), r.getX(), r.getY() - 15, r.getWidth(), 13, juce::Justification::centredLeft, true);
                }
            for (int k = 0; k < (int) c.lineRects.size(); ++k)
                paintDisplayLine(g, c.lineRects[(size_t) k].translated(c.bounds.getX(), c.bounds.getY()), p, p.displays[(size_t) c.lineOf[(size_t) k].first], c.lineOf[(size_t) k].second, false);
        }
    }

    // what a line of a display shows, in a few words
    static juce::String whatOfLine(const MidiPanel::Line& line)
    {
        auto one = [](const MidiPanel::LineItem& item) -> juce::String
        {
            if (item.item == "blank") return {};
            if (item.item == "text") return "\"" + item.text + "\"";
            for (auto& choice : MidiPanelContent::lineItems())
                if (item.item == choice.id) return juce::String(choice.label).upToFirstOccurrenceOf(":", false, false).upToFirstOccurrenceOf("(", false, false).trim()
                                                   + (item.item.startsWith("swell") && item.item != "swellMoved" ? " " + MidiPanel::divisionNumeral(item.division) : juce::String());
            return item.item;
        };
        auto text = one(line);
        if (!line.more.empty()) text << " + " << (line.more.size() == 1 ? one(line.more.front()) : juce::String((int) line.more.size()) + " more") << " (changed last)";
        return text.isEmpty() ? juce::String("nothing - click") : text;
    }

    // one line of a display as its own row: its number, what the display reads, and at the right what the line shows
    void paintDisplayLine(juce::Graphics& g, juce::Rectangle<int> r, const MidiPanel::Panel& p, const MidiPanel::Display& d, int l, bool withWhat)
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
        g.setColour(juce::Colour(0xff080a08)); g.fillRect(r);
        g.setColour(juce::Colour(0xff5a5a5a)); g.drawRect(r);
        g.setColour(juce::Colours::grey); g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
        g.drawText(juce::String(l + 1), r.withWidth(14).translated(3, 0), juce::Justification::centredLeft);
        const auto body = r.withTrimmedLeft(16).reduced(2, 0);
        g.setColour(MidiPanelContent::colourOfCode(colour == 0 ? 1 : colour));
        const float size = juce::jmin(14.0f, (float) body.getWidth() / 9.6f);
        if (bar)
        {
            const int width = juce::jmin(body.getWidth(), 130);
            g.drawRect(body.withWidth(width).reduced(2, 4));
            g.fillRect(body.withWidth(juce::roundToInt(width * juce::jlimit(0.0, 1.0, barValue))).reduced(4, 6));
        }
        else
        {
            g.setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), size, juce::Font::bold)));
            g.drawText(text, body, juce::Justification::centredLeft, false);
        }
        if (l < (int) d.lines.size() && (withWhat || text.trim().isEmpty()))
        {
            const auto what = whatOfLine(d.lines[(size_t) l]) + "  v";
            const juce::Font f(juce::FontOptions(10.5f));
            const int w = juce::jmin(body.getWidth() - (text.trim().isEmpty() ? 0 : juce::roundToInt(16.5f * size * 0.6f)), juce::roundToInt(juce::GlyphArrangement::getStringWidth(f, what)) + 6);
            if (w > 30)
            {
                g.setColour(d.lines[(size_t) l].item == "blank" ? onColour() : juce::Colour(0xffaaaaaa)); g.setFont(f);
                g.drawText(what, body.withLeft(body.getRight() - w), juce::Justification::centredRight, true);
            }
        }
    }

    void paintDisplay(juce::Graphics& g, const Card& c)
    {
        auto& p = host().panels[(size_t) c.panel];
        const auto& d = p.displays[(size_t) c.index];
        static const char* const kinds[] = { "2 x 16", "Sowa MiDisp, 2 x 16", "Sowa MiDisp3", "Sowa KWIKAMO, 8 x 16", "Sowa gen. 2" };
        paintCardBase(g, c, juce::Colours::grey, "Display " + juce::String(d.address), juce::String(kinds[juce::jlimit(0, 4, d.kind)]) + "  v   (click: its kind and number)", c.panel);
        if (c.folded) return;
        for (int l = 0; l < (int) c.cells.size(); ++l) paintDisplayLine(g, cellRect(c, l), p, d, l, true);
        if (d.kind == 3)
            for (int m = 0; m < 8 && m < (int) d.marks.size(); ++m)
            {
                const auto r = markRect(c, m).toFloat();
                g.setColour(host().markState(d.marks[(size_t) m].item) ? juce::Colour(0xff3ce65a) : juce::Colour(0xff283c2c));
                g.fillEllipse(r);
                g.setColour(juce::Colours::grey); g.drawEllipse(r, 1.0f);
            }
    }
    juce::Rectangle<int> markRect(const Card& c, int m) const { return { m % 2 == 0 ? c.bounds.getX() + 6 : c.bounds.getRight() - 20, c.bounds.getY() + headH + 10 + (m / 2) * 32, 14, 14 }; }

    // --- continuous controllers
    double valueShown(const MidiPanel::Value& v) const
    {
        int whole = -1;
        if (v.item == "crescendo" || v.item == "swell" || v.item == "master") return juce::jlimit(0.0, 1.0, host().valueOf(v.item, v.division, whole));
        return v.raw < 0.0f ? 0.0 : (double) v.raw;
    }
    juce::Colour valueColour(const MidiPanel::Value& v) const
    {
        return v.item == "swell" ? MidiPanelContent::colourOfCode(colourCode(juce::jlimit(0, 7, v.division))) : v.item == "crescendo" ? MidiPanelContent::colourOfCode(colourCode(13)) : juce::Colours::grey;
    }
    void paintController(juce::Graphics& g, juce::Rectangle<int> r, const MidiPanel::Value& v, bool fader, bool crossed)
    {
        const double x = valueShown(v);
        const bool purpose = v.item != "nothing";
        g.setColour(juce::Colour(0xff263238)); g.fillRoundedRectangle(r.toFloat(), 4.0f);
        g.setColour(purpose ? valueColour(v) : onColour()); g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 4.0f, purpose ? 1.0f : 1.5f);
        const int captionH = 26;
        const auto body = r.withTrimmedBottom(captionH).reduced(4, 4);
        if (fader)
        {
            const juce::Rectangle<int> bar(body.getCentreX() - 7, body.getY(), 14, body.getHeight());
            g.setColour(juce::Colour(0xff141c20)); g.fillRect(bar);
            g.setColour(juce::Colour(0xff4696dc)); g.fillRect(bar.withTop(bar.getBottom() - juce::roundToInt(x * bar.getHeight())));
            g.setColour(juce::Colours::grey); g.drawRect(bar);
        }
        else
        {
            const float radius = (float) juce::jmin(body.getWidth(), body.getHeight()) * 0.5f - 1.0f;
            const auto centre = body.toFloat().getCentre();
            const float from = juce::MathConstants<float>::pi * 1.25f, sweep = juce::MathConstants<float>::pi * 1.5f;
            juce::Path track; track.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, from, from + sweep, true);
            g.setColour(juce::Colour(0xff141c20)); g.strokePath(track, juce::PathStrokeType(4.0f));
            juce::Path arc; arc.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, from, from + sweep * (float) x, true);
            g.setColour(juce::Colour(0xff4696dc)); g.strokePath(arc, juce::PathStrokeType(4.0f));
            const float angle = from + sweep * (float) x - juce::MathConstants<float>::halfPi;
            g.setColour(juce::Colours::white);
            g.drawLine(centre.x, centre.y, centre.x + (radius - 4.0f) * std::cos(angle), centre.y + (radius - 4.0f) * std::sin(angle), 2.0f);
        }
        // what it moves; until that is chosen: its message, and "click"
        // 0.9.212: while its travel is learned it says so; else the ends of its travel and how many things it moves besides
        g.setColour(purpose && !v.learningEnds ? juce::Colours::white : onColour());
        g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
        const juce::String more = v.also.empty() ? juce::String() : " +" + juce::String((int) v.also.size());
        const juce::String second = mode == 1 ? "\n" + v.in.text() : v.hasEnds() ? "\ntravels " + v.endsText() : juce::String();
        g.drawFittedText(v.learningEnds ? juce::String("move it fully\nboth ways")
                         : purpose ? MidiPanelHost::valueName(v) + more + (v.inverse ? juce::String(" (inv.)") : juce::String()) + second
                                   : v.in.text() + "\nclick to set", r.withTop(r.getBottom() - captionH).reduced(2, 0), juce::Justification::centred, 2, 0.8f);
        if (crossed) drawCross(g, crossOf(r));
    }

    void paintValues(juce::Graphics& g, const Card& c)
    {
        auto& p = host().panels[(size_t) c.panel];
        const auto& group = p.valueGroups[(size_t) c.index];
        int count = 0;
        for (auto& v : p.values) if (v.group == c.index) ++count;
        paintCardBase(g, c, juce::Colours::grey, group.name, c.folded ? juce::String(count) + (count == 1 ? " controller" : " controllers") : juce::String(), c.panel, true);
        if (c.folded) return;
        drawSmallButton(g, lookRect(c), group.look == 1 ? "faders  v" : "knobs  v");
        if (buildLine(c))
        {
            paintBuildLine(g, c, c.cols, false);
            juce::Path corner; const auto r = cornerRect(c).toFloat();
            corner.addTriangle(r.getRight(), r.getY(), r.getRight(), r.getBottom(), r.getX(), r.getBottom());
            g.setColour(juce::Colours::grey); g.fillPath(corner);
        }
        bool waitingShown = false;
        for (int k = 0; k < (int) c.cells.size(); ++k)
        {
            const auto r = cellRect(c, k);
            const int vi = c.cellPosition[(size_t) k];
            if (vi < 0)
            {
                if (!waitingShown && learningValues.panel == c.panel && learningValues.group == c.index)
                {
                    waitingShown = true;
                    g.setColour(onColour()); g.drawRoundedRectangle(r.toFloat().reduced(1.0f), 4.0f, 2.5f);
                    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold))); g.drawText("move it", r, juce::Justification::centred);
                }
                else ArrangeFrame::freeCell(g, r.toFloat().reduced(1.0f));
                continue;
            }
            const auto& v = p.values[(size_t) vi];
            paintController(g, r, v, (v.look >= 0 ? v.look : group.look) == 1, mode == 1);
        }
    }

    void paintValue(juce::Graphics& g, const Card& c)
    {
        auto& p = host().panels[(size_t) c.panel];
        const auto& v = p.values[(size_t) c.index];
        paintCardBase(g, c, valueColour(v), c.folded ? MidiPanelHost::valueName(v) : juce::String(), {}, c.panel);
        if (c.folded) return;
        paintController(g, c.bounds.withTrimmedTop(headH).reduced(4, 2), v, v.look != 0, false);
    }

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
        paintCardBase(g, c, juce::Colours::grey, amplifiers ? juce::String("Amplifiers") : p.signals[(size_t) c.index].name, {}, c.panel);
        if (c.folded) return;
        const bool lit = h.markState(when) && on.trim().isNotEmpty();
        const juce::Rectangle<float> lamp((float) c.bounds.getRight() - 44.0f, (float) c.bounds.getY() + headH + 4.0f, 32.0f, 32.0f);
        g.setColour(lit ? juce::Colour(0xff3ce65a) : juce::Colour(0xff283c2c)); g.fillEllipse(lamp);
        g.setColour(juce::Colours::grey); g.drawEllipse(lamp, 1.0f);
        g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        g.setColour(lit ? juce::Colour(0xff8cff9c) : juce::Colours::lightgrey);
        g.drawText(lit ? "ON" : "off", lamp.toNearestInt().translated(0, 32).withHeight(14), juce::Justification::centred);
        static const std::map<juce::String, juce::String> names{ { "ready", "everything is ready" }, { "recording", "recording" }, { "set", "Set is lit" }, { "clipping", "the output clips" },
                                                                   { "crescendo", "the crescendo is on" }, { "loading", "the organ is loading" }, { "messages", "a new message waits" },
                                                                   { "running", "the program runs" }, { "loaded", "an organ is loaded" }, { "error", "an error waits" }, { "none", "(choose)" } };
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
        for (int n = 0; n < 2; ++n) drawSmallButton(g, signalButton(c, n), n == 0 ? "ON now" : "OFF now");
    }

    // a physical keyboard of the console: its keys, where it comes from, and the divisions it plays (ticks - as many as wanted)
    void paintKeyboard(juce::Graphics& g, const Card& c)
    {
        auto& h = host();
        const auto& k = h.keyboards[(size_t) c.index];
        int stage = 0;
        const bool learns = h.keyboardLearningNow(stage) == 100 + c.index;
        const auto identifier = h.keyboardIdentifier(k);
        paintCardBase(g, c, learns ? onColour() : juce::Colours::grey, k.name, "keyboard - a click: Learn, its name", -1);
        if (c.folded) return;
        const juce::Rectangle<int> keys(c.bounds.getX() + 8, c.bounds.getY() + headH + 2, c.bounds.getWidth() - 16, 22);
        g.setColour(juce::Colour(0xffe6e6e6)); g.fillRect(keys);
        const float unit = (float) keys.getWidth() / 128.0f;
        g.setColour(juce::Colours::black.withAlpha(0.6f));
        // 0.9.228: the keys it HAS are light - learned by its lowest and highest key; not learned = every note is a key
        const int lowKey = k.learned ? k.low : 0, highKey = k.learned ? k.high : 127;
        g.fillRect(juce::Rectangle<float>((float) keys.getX(), (float) keys.getY(), unit * (float) lowKey, (float) keys.getHeight()));
        g.fillRect(juce::Rectangle<float>((float) keys.getX() + unit * (float) (highKey + 1), (float) keys.getY(), unit * (float) (127 - highKey), (float) keys.getHeight()));
        g.setColour(juce::Colours::black);
        for (int n = 0; n < 128; ++n) if (juce::MidiMessage::isMidiNoteBlack(n)) g.fillRect(juce::Rectangle<float>((float) keys.getX() + unit * (float) n, (float) keys.getY(), unit, 13.0f));
        g.setColour(learns || k.inName.isEmpty() || identifier.isEmpty() ? onColour() : juce::Colours::lightgrey);
        g.setFont(juce::Font(juce::FontOptions(11.5f)));
        g.drawText(learns ? juce::String("press its ") + (stage == 0 ? "LOWEST" : "HIGHEST") + " key"
                 : k.inName.isEmpty() ? juce::String("not learned yet - click: Learn")
                 : k.inName + ", channel " + juce::String(k.channel) + (k.learned ? ", keys " + juce::String(k.low) + "-" + juce::String(k.high) : juce::String(", its keys not learned: every note plays"))
                       + (identifier.isEmpty() ? "  (not there now)" : ""),
                   juce::Rectangle<int>(keys.getX(), keys.getBottom() + 2, keys.getWidth(), 16), juce::Justification::centredLeft, true);
        g.setColour(juce::Colours::white); g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
        // 0.9.212 (the user: no tick boxes): ONE line "plays:  P.  I.  v" as a card's "holds" - a click opens the list of the
        // divisions, each chosen there; the divisions it plays stand in their colours
        if (c.cells.empty()) return;
        const auto r = cellRect(c, 0);
        g.setColour(juce::Colour(0xff263238)); g.fillRoundedRectangle(r.toFloat(), 4.0f);
        g.setColour(juce::Colour(0xff5a5a5a)); g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 4.0f, 1.0f);
        g.setColour(juce::Colours::white);
        g.drawText("plays:", r.withTrimmedLeft(6).withWidth(48), juce::Justification::centredLeft);
        int x = r.getX() + 56;
        bool any = false;
        const juce::Font numeral(juce::FontOptions(13.0f, juce::Font::bold));
        for (int d = 0; d < juce::jmin(SamplerEngine::maxManuals, owner.manualCount + 1); ++d)
        {
            if (!h.keyboardPlays(c.index, d)) continue;
            const auto text = MidiPanel::divisionNumeral(d);
            const int w = juce::roundToInt(juce::GlyphArrangement::getStringWidth(numeral, text)) + 12;
            const juce::Rectangle<int> chip(x, r.getY() + 3, w, r.getHeight() - 6);
            if (chip.getRight() > r.getRight() - 20) break;
            const auto colour = MidiPanelContent::colourOfCode(colourCode(juce::jlimit(0, 7, d)));
            g.setColour(colour.withMultipliedBrightness(0.3f).withAlpha(1.0f)); g.fillRoundedRectangle(chip.toFloat(), 3.0f);
            g.setColour(colour); g.drawRoundedRectangle(chip.toFloat().reduced(0.5f), 3.0f, 1.0f);
            g.setFont(numeral); g.drawText(text, chip, juce::Justification::centred);
            x = chip.getRight() + 5;
            any = true;
        }
        if (!any) { g.setColour(onColour()); g.setFont(juce::Font(juce::FontOptions(12.0f))); g.drawText("no division - click", r.withTrimmedLeft(56), juce::Justification::centredLeft); }
        g.setColour(juce::Colours::lightgrey); g.setFont(numeral);
        g.drawText("v", r.withTrimmedRight(6), juce::Justification::centredRight);
    }

    // 0.9.212: which divisions a keyboard plays - a list, each division chosen by a click (was a row of tick boxes)
    void playsMenu(int keyboardIndex)
    {
        auto& h = host();
        if (keyboardIndex < 0 || keyboardIndex >= (int) h.keyboards.size()) return;
        juce::PopupMenu menu;
        menu.addSectionHeader("\"" + h.keyboards[(size_t) keyboardIndex].name + "\" plays  (for this organ)");
        for (int d = 0; d < juce::jmin(SamplerEngine::maxManuals, owner.manualCount + 1); ++d)
        {
            const auto alias = owner.manualConfigs[(size_t) d].alias.trim();
            menu.addItem(100 + d, MidiPanel::divisionNumeral(d) + (alias.isNotEmpty() ? "  " + alias : juce::String()), true, h.keyboardPlays(keyboardIndex, d));
        }
        note("menu: the divisions the keyboard " + h.keyboards[(size_t) keyboardIndex].name + " plays");
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        menu.showMenuAsync(menuAtMouse(), [safe, keyboardIndex](int chosen)
        {
            if (safe == nullptr || chosen < 100) return;
            if (keyboardIndex < (int) safe->host().keyboards.size()) safe->toggleKeyboardPlays(keyboardIndex, chosen - 100);
        });
    }

    void paintColours(juce::Graphics& g, const Card& c)
    {
        paintCardBase(g, c, juce::Colours::grey, "Colours", "of the whole console - click a dot", -1);
        if (c.folded) return;
        g.setFont(juce::Font(juce::FontOptions(11.0f)));
        for (int i = 0; i < 17; ++i)
        {
            const auto r = cellRect(c, i);
            const int code = colourCode(i);
            g.setColour(i == 12 && code == 0 ? juce::Colour(0xff505050) : MidiPanelContent::colourOfCode(code));
            g.fillEllipse((float) r.getX(), (float) r.getY() + 3.0f, 14.0f, 14.0f);
            g.setColour(juce::Colours::grey); g.drawEllipse((float) r.getX(), (float) r.getY() + 3.0f, 14.0f, 14.0f, 1.0f);
            g.setColour(juce::Colours::white);
            g.drawText(colourName(i), r.withTrimmedLeft(18), juce::Justification::centredLeft, true);
        }
    }

    void paintLearnedValue(juce::Graphics& g, const Card& c)
    {
        paintCardBase(g, c, juce::Colours::grey, "learned on the console", {}, -1);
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
        paintCardBase(g, c, juce::Colours::grey, "Learned on the console (earlier)", {}, -1);
        if (c.folded) return;
        for (int k = 0; k < (int) c.cells.size() && k < (int) learnedSwitches.size(); ++k)
        {
            const auto r = cellRect(c, k);
            const auto& view = learnedSwitches[(size_t) k];
            g.setColour(view.on ? onColour() : juce::Colour(0xff263238)); g.fillRoundedRectangle(r.toFloat(), 4.0f);
            g.setColour(juce::Colours::grey); g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 4.0f, 1.0f);
            g.setColour(view.on ? juce::Colours::black : view.there ? juce::Colours::white : juce::Colours::grey);
            g.setFont(juce::Font(juce::FontOptions(cellFont(), juce::Font::bold)));
            g.drawText(view.caption, r.reduced(3, 0).withTrimmedBottom(13), juce::Justification::centred, true);
            g.setFont(juce::Font(juce::FontOptions(9.5f)));
            g.drawText(view.message, r.reduced(3, 1).removeFromBottom(13), juce::Justification::centred, true);
        }
    }

    //==========================================================================
    // the mouse
    void addMarkedAt(juce::Point<int> p)
    {
        const auto hit = hitAt(p);
        if (hit.card < 0 || (hit.part != 2 && hit.part != 5)) return;
        const auto& c = cards[(size_t) hit.card];
        if (c.kind != switches) return;
        const int pos = c.cellPosition[(size_t) hit.index];
        if (pos < 0 || host().panels[(size_t) c.panel].positions[(size_t) pos].isGap()) return;
        const auto entry = std::make_pair(c.panel, pos);
        if (std::find(marked.begin(), marked.end(), entry) == marked.end()) marked.push_back(entry);
    }

    // the edges of a card of switches that can be pulled show it by the mouse's shape
    void canvasMove(const juce::MouseEvent& e)
    {
        const auto hit = hitAt(e.getPosition());
        canvas.setMouseCursor(hit.part == 3 ? juce::MouseCursor::BottomRightCornerResizeCursor : hit.part == 15 ? juce::MouseCursor::LeftRightResizeCursor
                              : hit.part == 16 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
    }

    // what the thing under the mouse is and what a click does there
    juce::String tipAt(juce::Point<int> p) const
    {
        const auto hit = hitAt(p);
        if (hit.card < 0) return {};
        const auto& c = cards[(size_t) hit.card];
        if (hit.part == 4) return c.kind == switches && c.unit != 0 ? "Remove this hardware whole (\"Undo\" at the left brings it back)." : "Remove this card (\"Undo\" at the left brings it back).";
        if (hit.part == 10) return c.folded ? "Unfold the card." : "Fold the card to one line.";
        if (hit.part == 17)
        {
            const auto ports = portsOf(c);
            return juce::String("The ports of this card - click to unfold them and choose.") + (ports.missing ? "  ORANGE: " + ports.why + "."
                   : "  Now: " + (ports.in ? "MIDI in " + ports.inName + (ports.out ? ", " : "") : juce::String()) + (ports.out ? "MIDI out " + (ports.outName.isEmpty() ? juce::String("none") : ports.outName) : juce::String()) + ".");
        }
        if (hit.part == 18 || hit.part == 19) return "The organ has more than the switches hold: the pages of the whole console (cards that hold the same thing page together).";
        if (c.kind == switches)
        {
            if (hit.part == 6) return "What ALL switches of this card hold - click to choose. For some of them only: \"Mark what the switches hold\" and drag over them.";
            if (hit.part == 11 || hit.part == 12) return "How many switches stand in a row (counted by columns: in a column).";
            if (hit.part == 7) return "The order the switches were pressed in: row after row, or column after column.";
            if (hit.part == 13) return "Press further switches of this card one after another - each is added at the end.";
            if (hit.part == 3 || hit.part == 15 || hit.part == 16) return "Pull: the switches are laid out to another shape.";
            if (hit.part == 9) return "A line of this display: click (or right-click) - what it shows, the display's number, its colour. A display of two lines has ONE colour: of the line that changed last.";
            if (hit.part == 1) return c.unit != 0 ? "Ready-made hardware: drag it to where it stands; double-click names it. Nothing is added to it or taken from it." : "Drag the card to where it stands on the console; double-click names it.";
            return {};
        }
        if (c.kind == values || c.kind == value)
        {
            if (hit.part == 14) return "Drawn as knobs or as faders.";
            if (hit.part == 3 || hit.part == 15 || hit.part == 16) return "Pull: the controllers are laid out to another shape.";
            if (hit.part == 11 || hit.part == 12) return "How many controllers stand in a row.";
            if (hit.part == 13) return "Move further controllers one after another - each is added.";
            if (hit.part == 2 || c.kind == value) return "A continuous controller (pedal, roller, fader, knob). Click: what it moves, Inverse, learn it again.";
            return "Continuous controllers that stand together. Double-click the heading to name the card.";
        }
        if (c.kind == display)
            return hit.part == 2 ? "A line of the display: click (or right-click) - what it shows; several things ticked: the one that changed last. A display of two lines has ONE colour: of the line that changed last."
                                 : "A text display, reading what the hardware reads. Click the heading: its kind, its number, \"show its number\".";
        if (c.kind == signal)
            return "A signal: a relay or a lamp without a button - the amplifiers, \"recording\" ... It is ON while its state lasts and sends its message through its MIDI out (\"MIDI\" in its heading): "
                   "click \"sends\" to choose a usual message or type your own (note / cc / nrpn with channel and number goes on and off by itself; or raw hex). \"ON now\" / \"OFF now\" try it.";
        if (c.kind == keyboard)
            return hit.part == 2 ? "The divisions this keyboard plays (remembered for this organ) - click to choose them. A keyboard may play several divisions; a division listens to one keyboard."
                                 : "A physical keyboard of the console. Click: Learn (its lowest key, then its highest), its name, remove.";
        if (c.kind == coloursCard) return "The colour of every kind of thing on LEDs, names and displays - click a dot.";
        return {};
    }

    void canvasDown(const juce::MouseEvent& e)
    {
        canvas.grabKeyboardFocus();
        pressPoint = e.getPosition();
        swallowUp = false;
        if (const int open = portsCard(); open >= 0)
        {
            // the unfolded ports of a card lie over what is under them: a click on a line chooses, a click beside closes
            const auto& c = cards[(size_t) open];
            if (portsBox(c).contains(pressPoint))
            {
                const auto rows = portRows(c);
                for (int n = 0; n < (int) rows.size(); ++n)
                    if (portRowRect(c, n).contains(pressPoint)) portMenu(c, rows[(size_t) n]);
                pressHit = {}; pressMs = 0.0; dragKind = 0; drawing = false; moved = false; marking = false;
                swallowUp = true;
                return;
            }
            if (!(hitAt(pressPoint).card == open && hitAt(pressPoint).part == 17)) { portsOpen = {}; canvas.repaint(); }
        }
        pressHit = hitAt(pressPoint);
        pressMs = juce::Time::getMillisecondCounterHiRes();
        dragKind = 0; drawing = false; moved = false; marking = false;
        const bool onSwitch = pressHit.card >= 0 && cards[(size_t) pressHit.card].kind == switches && (pressHit.part == 2 || pressHit.part == 5);
        if (mode == 3 && onSwitch && !e.mods.isPopupMenu())
        {
            // marking: what the mouse passes over is taken (Shift: added to what is marked already)
            if (!e.mods.isShiftDown()) marked.clear();
            marking = true;
            markLast = pressPoint;
            addMarkedAt(pressPoint);
            pressMs = 0.0;
            canvas.repaint();
            return;
        }
        if (e.mods.isPopupMenu() && !(mode == 2 && pressHit.part == 2)) { contextMenu(pressHit, pressPoint); pressHit = {}; pressMs = 0.0; return; }
        dragAlso = e.mods.isShiftDown() || e.mods.isRightButtonDown();
        if (pressHit.card >= 0) pressOffset = pressPoint - cards[(size_t) pressHit.card].bounds.getPosition();
    }

    void canvasDrag(const juce::MouseEvent& e)
    {
        const auto at = e.getPosition();
        if (swallowUp) return;
        if (marking)
        {
            const int steps = juce::jmax(1, at.getDistanceFrom(markLast) / 8);
            for (int s = 1; s <= steps; ++s)
                addMarkedAt({ markLast.x + (at.x - markLast.x) * s / steps, markLast.y + (at.y - markLast.y) * s / steps });
            markLast = at;
            moved = true;
            canvas.repaint();
            return;
        }
        if (!moved && at.getDistanceFrom(pressPoint) < 6) return;
        if (!moved)
        {
            moved = true; pressMs = 0.0;
            if (pressHit.card < 0)
            {
                // "Build the console": a drag on the free console draws a new card - of switches, or (after "+ Continuous
                // controllers ... > Draw its shape") of controllers
                if (mode == 1) { drawing = true; drawingValues = armed == 2; }
            }
            else
            {
                const auto& c = cards[(size_t) pressHit.card];
                const bool switchCell = pressHit.part == 2 && c.kind == switches && c.cellPosition[(size_t) pressHit.index] >= 0;
                if (pressHit.part == 1 || pressHit.part == 8) dragKind = 1;                                       // the card, by its heading (or its free ground)
                else if (pressHit.part == 2 && (c.kind == display || c.kind == coloursCard || c.kind == bindings) && mode == 0) dragKind = 1;
                else if (pressHit.part == 3) dragKind = 4;                                                         // its corner: another number in a row
                else if (pressHit.part == 15) dragKind = 5;                                                        // its right edge: so many columns
                else if (pressHit.part == 16) dragKind = 6;                                                        // its bottom edge: so many rows
                else if (switchCell && c.unit == 0 && mode == 1) dragKind = 2;                                    // a switch
                else if (switchCell && mode == 2 && host().panels[(size_t) c.panel].positions[(size_t) c.cellPosition[(size_t) pressHit.index]].isFree()) dragKind = 3;   // a stop
                if (dragKind == 2 || dragKind == 3) dragGhost = canvas.createComponentSnapshot(cellRect(c, pressHit.index), true, 1.0f);
            }
        }
        dragPoint = at;
        if (drawing)
        {
            drawRect = juce::Rectangle<int>(pressPoint, at);
            drawCols = juce::jlimit(1, 24, (drawRect.getWidth() + cellGap) / (drawingValues ? 78 + cellGap : cw() + cellGap));
            drawRows = juce::jlimit(1, 24, (drawRect.getHeight() - headH - holdsH + cellGap) / (drawingValues ? 84 + cellGap : ch() + cellGap));
        }
        else if (dragKind == 1 && pressHit.card >= 0) cards[(size_t) pressHit.card].bounds.setPosition(juce::jmax(4, at.x - pressOffset.x), juce::jmax(4, at.y - pressOffset.y));
        else if (dragKind >= 4 && dragKind <= 6 && pressHit.card >= 0)
        {
            // the card's corner or an edge pulled: its switches are laid out anew to the shape under the mouse
            auto& c = cards[(size_t) pressHit.card];
            auto& panel = host().panels[(size_t) c.panel];
            if (c.kind == values)
            {
                // a card of controllers the same way (it counts by rows)
                auto& controllers = panel.valueGroups[(size_t) c.index];
                int have = 0;
                for (auto& v : panel.values) if (v.group == c.index) ++have;
                have = juce::jmax(1, have);
                const int cellHeight = (controllers.look == 1 ? 112 : 84) + cellGap;
                const int wantedCols = juce::jlimit(1, 64, (at.x - c.bounds.getX() - 16 + 39 + cellGap) / (78 + cellGap));
                const int wantedRows = juce::jlimit(1, 64, (at.y - c.bounds.getY() - c.top - 8 + cellHeight / 2) / cellHeight);
                const int perLine = juce::jlimit(1, 64, dragKind == 6 ? (have + wantedRows - 1) / wantedRows : wantedCols);
                if (perLine != controllers.columns) { controllers.columns = perLine; rebuild(); }
                if (e.mods.isShiftDown()) dragAlso = true;
                canvas.repaint();
                return;
            }
            auto& group = panel.groups[(size_t) c.index];
            int count = 0;
            for (auto& q : panel.positions) if (q.group == c.index) ++count;
            count = juce::jmax(1, count);
            const int wantedCols = juce::jlimit(1, 64, (at.x - c.bounds.getX() - 16 + cw() / 2 + cellGap) / (cw() + cellGap));
            const int wantedRows = juce::jlimit(1, 64, (at.y - c.bounds.getY() - c.top - 8 + ch() / 2 + cellGap) / (ch() + cellGap));
            int perLine = group.byColumns ? wantedRows : wantedCols;                                                  // the corner
            if (dragKind == 5) perLine = group.byColumns ? (count + wantedCols - 1) / wantedCols : wantedCols;       // the right edge
            else if (dragKind == 6) perLine = group.byColumns ? wantedRows : (count + wantedRows - 1) / wantedRows;  // the bottom edge
            perLine = juce::jlimit(1, 64, perLine);
            if (perLine != group.columns) { group.columns = perLine; reshape(c); }
        }
        if (e.mods.isShiftDown()) dragAlso = true;
        canvas.repaint();
    }

    void reshape(Card& c)
    {
        const auto place = c.bounds.getPosition();
        c.cells.clear(); c.cellPosition.clear(); c.cellGrid.clear(); c.lineRects.clear(); c.lineOf.clear();
        shapeSwitches(c, host().panels[(size_t) c.panel], c.index);
        c.bounds.setPosition(place);
    }

    void canvasUp(const juce::MouseEvent& e)
    {
        const auto at = e.getPosition();
        if (swallowUp) { swallowUp = false; return; }
        if (marking)
        {
            marking = false;
            canvas.repaint();
            if (marked.empty()) return;
            if (testHolds.isNotEmpty()) { const auto holds = testHolds; testHolds.clear(); applyHolds(marked, holds, false); return; }
            holdsMenu(marked);
            return;
        }
        const auto hit = pressHit;
        const int kind = dragKind;
        const bool wasDrawing = drawing;
        dragKind = 0; drawing = false; pressMs = 0.0; dragGhost = {};
        if (wasDrawing)
        {
            const bool controllers = drawingValues;
            armed = 0; drawingValues = false;
            if (controllers) beginValuesDraft({ juce::jmin(pressPoint.x, at.x), juce::jmin(pressPoint.y, at.y) }, drawCols * drawRows, drawCols);
            else beginDraft({ juce::jmin(pressPoint.x, at.x), juce::jmin(pressPoint.y, at.y), 10, 10 }, drawCols, drawRows);
            return;
        }
        if (!moved) { if (hit.card >= 0 || !e.mods.isPopupMenu()) clicked(hit, at); return; }
        if (hit.card < 0 || hit.card >= (int) cards.size()) { canvas.repaint(); return; }
        auto& h = host();
        const auto c = cards[(size_t) hit.card];   // a copy: the cards are made anew below
        if (kind == 1)
        {
            // cards never lie over one another (one under another is lost): dropped on a card, it stands at the nearest free place
            std::vector<juce::Rectangle<int>> taken;
            for (int i = 0; i < (int) cards.size(); ++i) if (i != hit.card) taken.push_back(cards[(size_t) i].bounds.expanded(6));
            const auto free = nearestFree(c.bounds, taken);
            if (free != c.bounds.getPosition()) told("Cards do not lie over one another - it stands at the nearest free place.");
            setPlace(c, free);
            store();
            rebuild();
            return;
        }
        if (kind >= 4 && kind <= 6) { h.save(); ++h.version; rebuild(); return; }
        const auto target = hitAt(at);
        if (kind == 2)   // a switch to another place: of its card, of another card of its device, or onto the free console (a new card)
        {
            const int from = c.cellPosition[(size_t) hit.index];
            auto& panel = h.panels[(size_t) c.panel];
            if (target.card < 0)
            {
                const auto old = panel.groups[(size_t) c.index];
                const int group = h.addGroup(panel, "Switches", old.role);
                panel.groups[(size_t) group].x = juce::jmax(4, at.x - cw() / 2); panel.groups[(size_t) group].y = juce::jmax(4, at.y - headH - holdsH - ch() / 2);
                panel.groups[(size_t) group].momentary = old.momentary;
                h.movePosition(panel, from, group, -1);
                told("A new card begins there. Double-click its name to call it as it stands on the console.");
            }
            else
            {
                const auto& t = cards[(size_t) target.card];
                if (t.kind != switches || t.unit != 0) { rebuild(); return; }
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
        renameCard(cards[(size_t) hit.card]);
    }

    void renameCard(const Card& c)
    {
        auto& h = host();
        if (c.kind == switches && c.unit != 0)
            // ready-made hardware: its card carries the DEVICE's name (0.9.194: it could be changed at the left only)
            askText("The device's name", "What this device is called (\"Tabula Magna left\", \"Launchpad\"):", h.panels[(size_t) c.panel].name, [this, c](const juce::String& name)
            {
                auto& ps = host().panels;
                if (c.panel < (int) ps.size()) { ps[(size_t) c.panel].name = name; store(); rebuildDevices(); rebuild(); }
            });
        else if (c.kind == switches)
            askText("The card's name", "What this part of the console is called (\"Left jamb\", \"Under manual II\"):", h.panels[(size_t) c.panel].groups[(size_t) c.index].name, [this, c](const juce::String& name)
            {
                auto& ps = host().panels;
                if (c.panel < (int) ps.size() && c.index < (int) ps[(size_t) c.panel].groups.size()) { ps[(size_t) c.panel].groups[(size_t) c.index].name = name; store(); rebuild(); }
            });
        else if (c.kind == values)
            askText("The card's name", "What these controllers are called on your console (\"Knobs in the drawer\", \"Swell pedals\"):", h.panels[(size_t) c.panel].valueGroups[(size_t) c.index].name, [this, c](const juce::String& name)
            {
                auto& ps = host().panels;
                if (c.panel < (int) ps.size() && c.index < (int) ps[(size_t) c.panel].valueGroups.size()) { ps[(size_t) c.panel].valueGroups[(size_t) c.index].name = name; store(); rebuild(); }
            });
        else if (c.kind == keyboard)
            askText("The keyboard's name", "What this keyboard is called (\"Pedalboard\", \"Lower manual\"):", h.keyboards[(size_t) c.index].name, [this, c](const juce::String& name)
            {
                if (c.index < (int) host().keyboards.size()) { host().keyboards[(size_t) c.index].name = name; store(); rebuild(); }
            });
        else if (c.kind == signal && c.index >= 0)
            askText("The signal's name", "What it is (\"Recording lamp\"):", h.panels[(size_t) c.panel].signals[(size_t) c.index].name, [this, c](const juce::String& name)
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
            if (draft.active || learningCard.first >= 0 || learningValues.panel >= 0 || h.anyLearningNow() || h.isLearning(learnAt) || h.keyboardLearningNow(stage) >= 0)
            {
                stopLearning();
                told("Learning ended.");
                rebuild();
            }
            else if (armed != 0) armed = 0;
            else if (!marked.empty()) marked.clear();
            else if (mode != 0) setMode(0);
            chosenCard = -1; chosenCell = { -1, -1 };
            updateChosen(); canvas.repaint();
            return;
        }
        const auto c = cards[(size_t) hit.card];
        chosenCard = hit.card;
        if (c.panel >= 0) chosenDevice = c.panel;   // inside: the ports a new display or signal takes
        if (hit.part == 4) { removeCard(c); return; }
        if (hit.part == 10) { toggleFold(c); return; }
        if (hit.part == 17)
        {
            // "MIDI": the card's own ports unfold under its heading (and fold again)
            const bool open = portsOpen.kind == c.kind && portsOpen.panel == c.panel && portsOpen.index == c.index;
            if (open) portsOpen = {}; else { portsOpen.kind = c.kind; portsOpen.panel = c.panel; portsOpen.index = c.index; }
            const auto ports = portsOf(c);
            if (!open) told(ports.missing ? "This card: " + ports.why + ". Click a line to choose." : juce::String("The ports of this card - click a line to choose another. A card's MIDI in is also found by itself when its first switch is learned."));
            canvas.repaint();
            return;
        }
        if (hit.part == 18 || hit.part == 19) { h.turnPage(h.panels[(size_t) c.panel], hit.part == 19 ? 1 : -1); canvas.repaint(); return; }
        if (c.kind == switches) clickedSwitches(c, hit);
        else if (c.kind == values) clickedValues(c, hit);
        else if (c.kind == value) valueMenu(c.panel, c.index);
        else if (c.kind == display) { if (hit.part == 2) lineMenu(c.panel, c.index, hit.index); else clickedDisplay(c, at); }
        else if (c.kind == signal) clickedSignal(c, at);
        else if (c.kind == keyboard) { if (hit.part == 2) playsMenu(c.index); else keyboardMenu(c); }
        else if (c.kind == coloursCard) { if (hit.part == 2 && hit.index < 17) colourMenu(hit.index); }
        else if (c.kind == learnedValue) learnedMenu(c.key);
        else if (c.kind == bindings) { if (hit.part == 2 && hit.index < (int) learnedSwitches.size()) learnedMenu(learnedSwitches[(size_t) hit.index].target); }
        updateChosen();
        canvas.repaint();
    }

    void toggleFold(const Card& c)
    {
        // 0.9.213: every card folds to its heading
        auto& h = host();
        auto flip = [](bool& folded) { folded = !folded; };
        if (c.kind == keyboard) { if (c.index < (int) h.keyboards.size()) flip(h.keyboards[(size_t) c.index].folded); }
        else if (c.kind == coloursCard || c.kind == bindings)
        {
            const juce::String name = c.kind == coloursCard ? "colours" : "bindings";
            if (h.foldedCards.count(name) != 0) h.foldedCards.erase(name); else h.foldedCards.insert(name);
        }
        else if (c.panel >= 0 && c.panel < (int) h.panels.size())
        {
            auto& p = h.panels[(size_t) c.panel];
            if (c.kind == switches) flip(p.groups[(size_t) c.index].folded);
            else if (c.kind == values) flip(p.valueGroups[(size_t) c.index].folded);
            else if (c.kind == value) flip(p.values[(size_t) c.index].folded);
            else if (c.kind == display) flip(p.displays[(size_t) c.index].folded);
            else if (c.kind == signal) { if (c.index < 0) flip(p.readyFolded); else flip(p.signals[(size_t) c.index].folded); }
        }
        portsOpen = {};
        store(); rebuild();
    }

    void toggleKeyboardPlays(int keyboardIndex, int division)
    {
        auto& h = host();
        const bool on = !h.keyboardPlays(keyboardIndex, division);
        const auto& k = h.keyboards[(size_t) keyboardIndex];
        juce::String why;
        if (!h.setKeyboardPlays(keyboardIndex, division, on, &why))
            told(why.isNotEmpty() ? why
                 : k.inName.isEmpty() ? juce::String("This keyboard is not learned yet: click its card > Learn, then press its lowest and its highest key.")
                                      : "The MIDI input of this keyboard (" + k.inName + ") is not there now.");
        else told("\"" + k.name + "\" " + (on ? "plays " : "no longer plays ") + MidiPanel::divisionNumeral(division) + " - remembered for this organ. A keyboard may play several divisions, a division may have several keyboards.");
        rebuild();
    }

    void clickedSwitches(const Card& c, const Hit& hit)
    {
        auto& h = host();
        auto& panel = h.panels[(size_t) c.panel];
        auto& group = panel.groups[(size_t) c.index];
        if (hit.part == 6)
        {
            // "Holds" of the heading: all the card's switches at once
            std::vector<std::pair<int, int>> all;
            for (int i = 0; i < (int) panel.positions.size(); ++i) if (panel.positions[(size_t) i].group == c.index && !panel.positions[(size_t) i].isGap()) all.push_back({ c.panel, i });
            if (all.empty()) { told("This card has no switch yet."); return; }
            holdsMenu(all);
            return;
        }
        if (hit.part == 7) { group.byColumns = !group.byColumns; store(); rebuild(); return; }
        if (hit.part == 11 || hit.part == 12) { group.columns = juce::jlimit(1, 64, c.perLine + (hit.part == 12 ? 1 : -1)); store(); rebuild(); return; }
        if (hit.part == 13)
        {
            if (learningCard == std::make_pair(c.panel, c.index)) { stopLearning(); told("Learning ended."); }
            else
            {
                stopLearning();
                learningCard = { c.panel, c.index };
                h.beginLearningGroup(c.panel, c.index);
                note("learning more switches into \"" + group.name + "\"");
                told("Press the further switches of \"" + group.name + "\" one after another; a click beside the card ends.");
            }
            rebuild();
            return;
        }
        if (hit.part == 9) { lineMenu(c.panel, c.lineOf[(size_t) hit.index].first, c.lineOf[(size_t) hit.index].second); return; }
        if (hit.part != 2 && hit.part != 5) { chosenCell = { -1, -1 }; return; }
        const int pos = c.cellPosition[(size_t) hit.index];
        // 0.9.228: the dashed place of a card that has no switch yet is learned in every mode (the user: an empty card in
        // "Mark what the switches hold" took no click and no press) - the click goes over to "Build the console"
        if (mode != 1 && c.unit == 0 && pos < 0)
        {
            bool empty = true;
            for (auto& q : panel.positions) if (q.group == c.index) empty = false;
            if (empty)
            {
                setMode(1);
                learningCard = { c.panel, c.index };
                h.beginLearningGroup(c.panel, c.index);
                note("the empty card \"" + group.name + "\" learns its first switch");
                told("Press the first switch of \"" + group.name + "\" (and the next ones); a click beside the card ends.");
                rebuild();
                return;
            }
        }
        if (mode == 1 && c.unit == 0)
        {
            if (hit.part == 5 && pos >= 0)
            {
                note("switch " + juce::String(pos + 1) + " of \"" + panel.name + "\" (" + panel.positions[(size_t) pos].in.text() + ") removed");
                stopLearning();
                h.keepForUndo("the switch " + panel.positions[(size_t) pos].in.text());   // 0.9.213: one step back
                h.erasePosition(panel, pos);
                h.changed();
                told("The switch is removed. \"Undo\" (at the left) brings it back.");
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

    void clickedValues(const Card& c, const Hit& hit)
    {
        auto& h = host();
        auto& panel = h.panels[(size_t) c.panel];
        auto& group = panel.valueGroups[(size_t) c.index];
        if (hit.part == 14) { group.look = group.look == 1 ? 0 : 1; for (auto& v : panel.values) if (v.group == c.index) v.look = -1; store(); rebuild(); return; }
        if (hit.part == 11 || hit.part == 12) { group.columns = juce::jlimit(1, 64, c.cols + (hit.part == 12 ? 1 : -1)); store(); rebuild(); return; }
        if (hit.part == 13)
        {
            if (learningValues.panel == c.panel && learningValues.group == c.index) { stopLearning(); told("Learning ended."); }
            else
            {
                stopLearning();
                int have = 0;
                for (auto& v : panel.values) if (v.group == c.index) ++have;
                learningValues.panel = c.panel; learningValues.group = c.index; learningValues.total = have + 64;
                continueValueLearning();
                told("Move the further controllers of \"" + group.name + "\" one after another; a click beside ends.");
            }
            rebuild();
            return;
        }
        if (hit.part != 2 && hit.part != 5) return;
        const int vi = c.cellPosition[(size_t) hit.index];
        if (vi < 0) return;
        if (hit.part == 5)
        {
            note("continuous controller " + panel.values[(size_t) vi].in.text() + " of \"" + panel.name + "\" removed");
            stopLearning();
            h.keepForUndo("the controller " + panel.values[(size_t) vi].in.text());   // 0.9.213: one step back
            panel.values.erase(panel.values.begin() + vi);
            h.changed();
            told("The controller is removed. \"Undo\" (at the left) brings it back.");
            rebuild();
            return;
        }
        valueMenu(c.panel, vi);
    }

    // after anything was removed: ports that nothing uses any more go, everything is looked at anew
    void removed(const juce::String& what)
    {
        host().pruneEmptyPanels();
        host().changed();
        chosenCard = -1; chosenCell = { -1, -1 }; chosenDevice = -1;
        portsOpen = {};
        note(what + " removed");
        told(what + " removed. \"Undo\" (at the left) brings it back.");
        rebuild();
    }

    // 0.9.213 THE RED CROSS OF A CARD (always there). An empty card goes at once; one that holds learned things asks
    // first. What it was is kept for one step back ("Undo").
    void removeCard(const Card& c)
    {
        auto& h = host();
        stopLearning();
        marked.clear();
        portsOpen = {};
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        auto ask = [this, safe](const juce::String& title, const juce::String& question, std::function<void()> then)
        {
            juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::QuestionIcon, title, question, "Remove", "Cancel", this,
                juce::ModalCallbackFunction::create([safe, then](int result) { if (safe != nullptr && result == 1) then(); }));
        };
        if (c.kind == keyboard)
        {
            const auto name = h.keyboards[(size_t) c.index].name;
            ask("Remove the keyboard", "Remove \"" + name + "\"? The divisions it plays have no keyboard then.", [this, c, name]
            {
                auto& hh = host();
                if (c.index >= (int) hh.keyboards.size() || hh.keyboards[(size_t) c.index].name != name) return;
                hh.keepForUndo("the keyboard " + name);
                hh.removeKeyboard(c.index);
                removed("The keyboard \"" + name + "\"");
            });
            return;
        }
        if (c.panel < 0 || c.panel >= (int) h.panels.size()) return;
        auto& panel = h.panels[(size_t) c.panel];
        if (c.kind == switches && c.unit != 0)
        {
            // ready-made hardware is one thing: it goes whole, with its own displays
            const auto name = panel.name;
            ask("Remove the hardware", "Remove \"" + name + "\" (ready-made hardware) with everything of it?", [this, c, name]
            {
                auto& hh = host();
                if (c.panel >= (int) hh.panels.size() || hh.panels[(size_t) c.panel].name != name) return;
                hh.keepForUndo(name);
                hh.removePanel(c.panel);
                removed("\"" + name + "\"");
            });
            return;
        }
        if (c.kind == value)
        {
            h.keepForUndo("the controller");
            panel.values.erase(panel.values.begin() + c.index);
            removed("The controller");
            return;
        }
        if (c.kind == values)
        {
            const auto name = panel.valueGroups[(size_t) c.index].name;
            int count = 0;
            for (auto& v : panel.values) if (v.group == c.index) ++count;
            auto remove = [this, c, name]
            {
                auto& hh = host();
                if (c.panel >= (int) hh.panels.size() || c.index >= (int) hh.panels[(size_t) c.panel].valueGroups.size()) return;
                hh.keepForUndo("the card " + name);
                hh.removeValueGroup(hh.panels[(size_t) c.panel], c.index);
                removed("The card \"" + name + "\"");
            };
            if (count == 0) remove(); else ask("Remove the card", "Remove \"" + name + "\" with its " + juce::String(count) + " controller(s)?", remove);
            return;
        }
        if (c.kind == display)
        {
            const auto name = "Display " + juce::String(panel.displays[(size_t) c.index].address);
            h.keepForUndo(name);
            panel.displays.erase(panel.displays.begin() + c.index);
            removed(name);
            return;
        }
        if (c.kind == signal)
        {
            const auto name = c.index < 0 ? juce::String("Amplifiers") : panel.signals[(size_t) c.index].name;
            h.keepForUndo("the signal " + name);
            if (c.index < 0) { panel.readyHex.clear(); panel.endHex.clear(); panel.readyX = panel.readyY = -1; panel.readyFolded = false; }
            else panel.signals.erase(panel.signals.begin() + c.index);
            removed("The signal \"" + name + "\"");
            return;
        }
        if (c.kind != switches) return;
        int count = 0;
        for (auto& q : panel.positions) if (q.group == c.index && !q.isGap()) ++count;
        const auto name = panel.groups[(size_t) c.index].name;
        auto remove = [this, c, name]
        {
            auto& hh = host();
            if (c.panel >= (int) hh.panels.size()) return;
            auto& p = hh.panels[(size_t) c.panel];
            if (c.index >= (int) p.groups.size()) return;
            hh.keepForUndo("the card " + name);
            {
                MidiPanelHost::OrderKeeper keep(hh);
                for (int i = (int) p.positions.size() - 1; i >= 0; --i) if (p.positions[(size_t) i].group == c.index) hh.erasePosition(p, i);
            }
            if (p.groups.size() > 1)
            {
                p.groups.erase(p.groups.begin() + c.index);
                for (auto& q : p.positions) if (q.group > c.index) --q.group;
            }
            else p.groups[0] = MidiPanel::Group();
            removed("The card \"" + name + "\"");
        };
        if (count == 0) { remove(); return; }
        ask("Remove the card", "Remove \"" + name + "\" with its " + juce::String(count) + " switch(es)?", remove);
    }

    //==========================================================================
    // WHAT THE MARKED SWITCHES HOLD
    void applyHolds(std::vector<std::pair<int, int>> list, const juce::String& holds, bool continuing)
    {
        auto& h = host();
        std::map<int, std::vector<int>> byPanel;
        for (auto& m : list) byPanel[m.first].push_back(m.second);
        const bool organOnly = markForOrgan && owner.currentConfigurationName.isNotEmpty();
        for (auto& entry : byPanel)
            if (entry.first >= 0 && entry.first < (int) h.panels.size()) h.markPositions(h.panels[(size_t) entry.first], entry.second, holds, continuing, organOnly || holds == "hardware");
        marked.clear();
        told(holds == "hardware" ? juce::String((int) list.size()) + " switch(es) hold what the hardware's mark says again."
                                 : juce::String((int) list.size()) + " switch(es) hold: " + holdsLong(holds) + (organOnly ? " - for this organ alone (dashed)." : " - for every organ."));
        rebuild();
    }

    void holdsMenu(std::vector<std::pair<int, int>> list)
    {
        auto& h = host();
        if (list.empty()) return;
        // what they hold now (when they all hold the same)
        juce::String now;
        bool same = true, anyMomentary = false;
        int pistonsElsewhere = 0;
        std::map<int, int> dpistonsElsewhere;
        const std::set<std::pair<int, int>> chosen(list.begin(), list.end());
        for (auto& m : list)
        {
            if (m.first >= (int) h.panels.size() || m.second >= (int) h.panels[(size_t) m.first].positions.size()) return;
            const auto& q = h.panels[(size_t) m.first].positions[(size_t) m.second];
            const auto zone = MidiPanel::zoneOfRole(q.role);
            if (now.isEmpty()) now = zone; else if (now != zone) same = false;
            anyMomentary = anyMomentary || q.momentary;
        }
        if (!same) now.clear();
        const int panelIndex = list.front().first;
        const auto& panel = h.panels[(size_t) panelIndex];
        for (int i = 0; i < (int) panel.positions.size(); ++i)
        {
            if (chosen.count({ panelIndex, i }) != 0) continue;
            const auto& role = panel.positions[(size_t) i].role;
            if (role.startsWith("piston:")) pistonsElsewhere = juce::jmax(pistonsElsewhere, role.getTrailingIntValue() + 1);
            if (role.startsWith("dpiston:")) { const int d = MidiPanel::zoneOfRole(role).getTrailingIntValue(); dpistonsElsewhere[d] = juce::jmax(dpistonsElsewhere[d], role.getTrailingIntValue() + 1); }
        }
        juce::PopupMenu menu, stops, couplers, divisional, divisionalOn, one;
        // 0.9.195: whom the mark is for stands in the menu's heading (chosen at the left: for every organ / only this organ)
        const bool organOnly = markForOrgan && owner.currentConfigurationName.isNotEmpty();
        bool anyOwn = false;
        for (auto& m : list) anyOwn = anyOwn || h.panels[(size_t) m.first].positions[(size_t) m.second].own;
        menu.addSectionHeader((list.size() == 1 ? juce::String("This switch holds") : "These " + juce::String((int) list.size()) + " switches hold")
                              + (organOnly ? "  -  ONLY FOR " + owner.currentConfigurationName.upToFirstOccurrenceOf(".", false, false) : juce::String("  -  for every organ")));
        if (anyOwn) menu.addItem(8, "What the hardware's mark says  (this organ's own mark is taken away)");
        for (int d = 0; d < 8; ++d) stops.addItem(100 + d, MidiPanel::divisionNumeral(d), true, now == "free:division:" + juce::String(d));
        menu.addSubMenu("Stops and tremulant of", stops);
        couplers.addItem(200, "every keyboard", true, now == "free:couplers");
        for (int d = 0; d < 8; ++d) couplers.addItem(201 + d, "the keyboard " + MidiPanel::divisionNumeral(d), true, now == "free:couplers:" + juce::String(d));
        menu.addSubMenu("Couplers of", couplers);
        menu.addItem(5, "Combinations 0, 1, 2 ...", true, now == "pistons");
        if (pistonsElsewhere > 0) menu.addItem(15, "Combinations, going on:  " + juce::String(pistonsElsewhere) + ", " + juce::String(pistonsElsewhere + 1) + " ...");
        for (int d = 0; d < 8; ++d) divisional.addItem(300 + d, MidiPanel::divisionNumeral(d), true, now == "dpistons:" + juce::String(d));
        menu.addSubMenu("Divisional combinations 1, 2, 3 ... of", divisional);
        for (auto& entry : dpistonsElsewhere) divisionalOn.addItem(320 + entry.first, MidiPanel::divisionNumeral(entry.first) + ":  " + juce::String(entry.second + 1) + ", " + juce::String(entry.second + 2) + " ...");
        if (divisionalOn.getNumItems() > 0) menu.addSubMenu("Divisional combinations, going on", divisionalOn);
        menu.addItem(6, "Functions, in this order: Set, Cancel, <<, >>, Bank -, Bank +, Tutti, Crescendo, Page -, Page +, HR", true, now == "functions");
        menu.addItem(3, "Tremulants alone", true, now == "free:tremulants");
        menu.addItem(4, "Noises (blower, Zimbelstern ...)", true, now == "free:noises");
        menu.addItem(1, "Anything (the organ fills them in the grid's order)", true, now == "free:all");
        menu.addItem(2, "Nothing", true, now == "none");
        if (list.size() == 1)
        {
            // one switch: one function, or one combination, of its own
            static const char* const ids[] = { "set", "generalCancel", "previous", "next", "bankDown", "bankUp", "tutti", "crescendo", "pageDown", "pageUp", "handRegistration" };
            static const char* const names[] = { "Set", "General cancel", "<<  (previous combination)", ">>  (next combination)", "Bank -", "Bank +", "Tutti", "Crescendo on / off", "Page -", "Page +", "HR (back to the hand registration)" };
            const auto role = h.panels[(size_t) list.front().first].positions[(size_t) list.front().second].role;
            for (int k = 0; k < 11; ++k) one.addItem(600 + k, names[k], true, role == ids[k]);
            one.addSeparator();
            for (int k = 0; k < 20; ++k) one.addItem(700 + k, "Combination " + juce::String(k), true, role == "piston:" + juce::String(k));
            // 0.9.212 EVERYTHING OF THE PROGRAM (the user: what the program can do must be reachable from the console):
            // the top bar's buttons (Shut down PC, PANIC, Record ...), the next / previous temperament, a temperament
            const auto program = programTargets();
            juce::PopupMenu programMenu, temperamentMenu;
            for (int k = 0; k < (int) program.size(); ++k) programMenu.addItem(800 + k, program[(size_t) k].second, true, role == "target:" + program[(size_t) k].first);
            for (int k = 0; k < (int) owner.temperaments.size() && k < 90; ++k)
                temperamentMenu.addItem(900 + k, owner.temperaments[(size_t) k].name, true, role == "target:temperament:" + owner.temperaments[(size_t) k].name);
            programMenu.addSubMenu("The temperament", temperamentMenu);
            one.addSeparator();
            one.addSubMenu("Of the program", programMenu);
            menu.addSubMenu("This one switch is", one);
            // 0.9.212 ONE SWITCH, SEVERAL THINGS: what it operates besides - a click puts a thing beside, a second takes it away
            const auto& alsoNow = h.panels[(size_t) list.front().first].positions[(size_t) list.front().second].also;
            juce::PopupMenu also, alsoDivision[8], alsoCouplers, alsoTremulants, alsoNoises, alsoFunctions, alsoProgram, alsoTemperaments;
            // 0.9.220 (the user: a list with ticks, a click and the thing is gone - no "take away"): what it operates
            // besides stands first, ticked; under it the things one more can be chosen from
            for (int k = 0; k < alsoNow.size() && k < 12; ++k) also.addItem(2900 + k, h.captionOfTarget(alsoNow[k]), true, true);
            if (!alsoNow.isEmpty()) { also.addSeparator(); also.addSectionHeader("One more thing"); }
            const auto& items = h.currentItems();
            for (int i = 0; i < (int) items.size() && i < 480; ++i)
            {
                const auto target = MidiPanelHost::targetOfItem(items[(size_t) i]);
                if (target.isEmpty()) continue;
                auto& sub = items[(size_t) i].kind == 1 ? alsoCouplers : items[(size_t) i].kind == 2 ? alsoTremulants : items[(size_t) i].kind == 3 ? alsoNoises : alsoDivision[juce::jlimit(0, 7, items[(size_t) i].division)];
                sub.addItem(2000 + i, items[(size_t) i].caption, true, alsoNow.contains(target));
            }
            for (int d = 0; d < 8; ++d) if (alsoDivision[d].getNumItems() > 0) also.addSubMenu("Stops of " + MidiPanel::divisionNumeral(d), alsoDivision[d]);
            if (alsoCouplers.getNumItems() > 0) also.addSubMenu("Couplers", alsoCouplers);
            if (alsoTremulants.getNumItems() > 0) also.addSubMenu("Tremulants", alsoTremulants);
            if (alsoNoises.getNumItems() > 0) also.addSubMenu("Noises", alsoNoises);
            static const char* const functionIds[] = { "set", "generalCancel", "previous", "next", "bankDown", "bankUp", "tutti", "crescendo", "handRegistration" };
            static const char* const functionNames[] = { "Set", "General cancel", "<<  (previous combination)", ">>  (next combination)", "Bank -", "Bank +", "Tutti", "Crescendo on / off", "HR (back to the hand registration)" };
            for (int k = 0; k < 9; ++k) alsoFunctions.addItem(2500 + k, functionNames[k], true, alsoNow.contains(functionIds[k]));
            alsoFunctions.addSeparator();
            for (int k = 0; k < 20; ++k) alsoFunctions.addItem(2600 + k, "Combination " + juce::String(k), true, alsoNow.contains("piston:" + juce::String(k)));
            also.addSubMenu("Functions and combinations", alsoFunctions);
            for (int k = 0; k < (int) program.size(); ++k) alsoProgram.addItem(2700 + k, program[(size_t) k].second, true, alsoNow.contains(program[(size_t) k].first));
            for (int k = 0; k < (int) owner.temperaments.size() && k < 90; ++k)
                alsoTemperaments.addItem(2800 + k, owner.temperaments[(size_t) k].name, true, alsoNow.contains("temperament:" + owner.temperaments[(size_t) k].name));
            alsoProgram.addSubMenu("The temperament", alsoTemperaments);
            also.addSubMenu("Of the program", alsoProgram);
            menu.addSubMenu(alsoNow.isEmpty() ? juce::String("It also operates") : "It also operates  (" + juce::String(alsoNow.size()) + ")", also);
        }
        menu.addSeparator();
        menu.addItem(7, "Each press flips (they send presses only)", true, anyMomentary);
        const int function = functionOfZone(now);
        if (function >= 0) { juce::PopupMenu palette; addPalette(palette, 400, colourCode(function)); menu.addSubMenu("The colour of: " + holdsLong(now), palette); }
        note("menu: what " + juce::String((int) list.size()) + " switch(es) hold");
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        menu.showMenuAsync(menuAtMouse(), [safe, list, function, anyMomentary](int chosenId)
        {
            if (safe == nullptr) return;
            if (chosenId == 0) { safe->canvas.repaint(); return; }
            auto& hh = safe->host();
            juce::String holds;
            bool continuing = false;
            if (chosenId == 1) holds = "free:all";
            else if (chosenId == 8) holds = "hardware";
            else if (chosenId == 2) holds = "none";
            else if (chosenId == 3) holds = "free:tremulants";
            else if (chosenId == 4) holds = "free:noises";
            else if (chosenId == 5) holds = "pistons";
            else if (chosenId == 15) { holds = "pistons"; continuing = true; }
            else if (chosenId == 6) holds = "functions";
            else if (chosenId >= 100 && chosenId < 108) holds = "free:division:" + juce::String(chosenId - 100);
            else if (chosenId == 200) holds = "free:couplers";
            else if (chosenId > 200 && chosenId <= 208) holds = "free:couplers:" + juce::String(chosenId - 201);
            else if (chosenId >= 300 && chosenId < 308) holds = "dpistons:" + juce::String(chosenId - 300);
            else if (chosenId >= 320 && chosenId < 328) { holds = "dpistons:" + juce::String(chosenId - 320); continuing = true; }
            else if (chosenId == 7)
            {
                for (auto& m : list) if (m.first < (int) hh.panels.size() && m.second < (int) hh.panels[(size_t) m.first].positions.size()) hh.panels[(size_t) m.first].positions[(size_t) m.second].momentary = !anyMomentary;
                hh.changed(); safe->marked.clear(); safe->rebuild(); return;
            }
            else if (chosenId >= 400 && chosenId < 408 && function >= 0) { safe->colourValue(function) = chosenId - 400; hh.changed(); safe->marked.clear(); safe->rebuild(); return; }
            else if ((chosenId >= 600 && chosenId < 611) || (chosenId >= 700 && chosenId < 720))
            {
                static const char* const ids[] = { "set", "generalCancel", "previous", "next", "bankDown", "bankUp", "tutti", "crescendo", "pageDown", "pageUp", "handRegistration" };
                const auto m = list.front();
                if (m.first < (int) hh.panels.size()) hh.setPositionRole(hh.panels[(size_t) m.first], m.second, chosenId >= 700 ? "piston:" + juce::String(chosenId - 700) : juce::String(ids[chosenId - 600]));
                safe->marked.clear(); safe->rebuild(); return;
            }
            else if (chosenId >= 800 && chosenId < 1000)
            {
                // 0.9.212: a button of the program, or a temperament
                const auto program = safe->programTargets();
                const auto m = list.front();
                juce::String target;
                if (chosenId < 900) { if (chosenId - 800 < (int) program.size()) target = program[(size_t) (chosenId - 800)].first; }
                else if (chosenId - 900 < (int) safe->owner.temperaments.size()) target = "temperament:" + safe->owner.temperaments[(size_t) (chosenId - 900)].name;
                if (target.isNotEmpty() && m.first < (int) hh.panels.size())
                {
                    hh.setPositionRole(hh.panels[(size_t) m.first], m.second, "target:" + target);
                    // a button of the program is pressed, not held: a switch that sends on and off acts at its "on" alone
                    safe->note("switch " + juce::String(m.second + 1) + " is: " + hh.captionOfTarget(target));
                }
                safe->marked.clear(); safe->rebuild(); return;
            }
            else if (chosenId >= 2000 && chosenId < 3000)
            {
                const auto m = list.front();
                if (m.first >= (int) hh.panels.size() || m.second >= (int) hh.panels[(size_t) m.first].positions.size()) return;
                auto& panel = hh.panels[(size_t) m.first];
                static const char* const functionIds[] = { "set", "generalCancel", "previous", "next", "bankDown", "bankUp", "tutti", "crescendo", "handRegistration" };
                const auto program = safe->programTargets();
                const auto& items = hh.currentItems();
                juce::String target;
                if (chosenId < 2500) { if (chosenId - 2000 < (int) items.size()) target = MidiPanelHost::targetOfItem(items[(size_t) (chosenId - 2000)]); }
                else if (chosenId < 2509) target = functionIds[chosenId - 2500];
                else if (chosenId >= 2600 && chosenId < 2620) target = "piston:" + juce::String(chosenId - 2600);
                else if (chosenId >= 2700 && chosenId < 2800) { if (chosenId - 2700 < (int) program.size()) target = program[(size_t) (chosenId - 2700)].first; }
                else if (chosenId >= 2800 && chosenId < 2900) { if (chosenId - 2800 < (int) safe->owner.temperaments.size()) target = "temperament:" + safe->owner.temperaments[(size_t) (chosenId - 2800)].name; }
                else if (chosenId >= 2900 && chosenId - 2900 < panel.positions[(size_t) m.second].also.size()) target = panel.positions[(size_t) m.second].also[chosenId - 2900];
                if (target.isNotEmpty()) hh.toggleAlso(panel, m.second, target);
                safe->marked.clear(); safe->rebuild(); return;
            }
            if (holds.isNotEmpty()) safe->applyHolds(list, holds, continuing);
        });
    }

    // 0.9.212: what of the program a switch can be besides the organ's things - the two temperament steps and every
    // button of the top bar, shown there or not (Shut down PC, PANIC, Record, Load Configuration ...)
    std::vector<std::pair<juce::String, juce::String>> programTargets()
    {
        std::vector<std::pair<juce::String, juce::String>> list;
        list.push_back({ "temperament:+next", "Next temperament" });
        list.push_back({ "temperament:+previous", "Previous temperament" });
        // 0.9.223: the keyboard layouts that are stored (which keyboards play which division, as a whole)
        for (int i = 0; i < (int) owner.keyboardLayouts.size(); ++i)
            list.push_back({ "keyboardLayout:" + juce::String(i + 1), "Keyboard layout " + juce::String(i + 1) });
        if (owner.keyboardLayouts.size() > 1) list.push_back({ "keyboardLayout:+next", "Next keyboard layout" });
        for (auto& item : owner.builtInHeaderButtons())
        {
            const juce::String key(item.key);
            if (key == "messages" || key == "guidedTour") continue;   // shown by the program itself, never a button of the console
            list.push_back({ "header:" + key, juce::String(item.label) });
        }
        return list;
    }

    static void addPalette(juce::PopupMenu& menu, int firstId, int current)
    {
        static const char* const names[] = { "none / its own", "white", "red", "green", "yellow", "blue", "magenta", "cyan" };
        for (int code = 1; code < 8; ++code) menu.addColouredItem(firstId + code, names[code], MidiPanelContent::colourOfCode(code), true, current == code);
    }

    //==========================================================================
    // the other menus (every choice by a click)
    void contextMenu(const Hit& hit, juce::Point<int> at)
    {
        if (hit.card >= 0)
        {
            // a display answers the right button as the left one: its line's menu, its own menu (a unit's displays too)
            const auto& card = cards[(size_t) hit.card];
            if (card.kind == display) { if (hit.part == 2) lineMenu(card.panel, card.index, hit.index); else clickedDisplay(card, at); return; }
            if (card.kind == switches && hit.part == 9) { lineMenu(card.panel, card.lineOf[(size_t) hit.index].first, card.lineOf[(size_t) hit.index].second); return; }
        }
        juce::PopupMenu menu;
        menu.addItem(1, mode == 1 ? "Leave \"Build the console\"" : "Build the console (the hardware)");
        menu.addItem(3, mode == 3 ? "Leave \"Mark what the switches hold\"" : "Mark what the switches hold");
        menu.addItem(2, mode == 2 ? "Leave \"Place the stops\"" : "Place the stops (this organ)");
        if (hit.card < 0)
        {
            menu.addSeparator();
            menu.addItem(10, "Switches here ...");
            menu.addItem(11, "Continuous controllers here ...");
            menu.addItem(12, "Display here");
            menu.addItem(13, "Signal here  (amplifiers, a lamp ...)");
        }
        else if (cards[(size_t) hit.card].kind == switches && hit.part == 2 && cards[(size_t) hit.card].cellPosition[(size_t) hit.index] >= 0)
        {
            menu.addSeparator();
            menu.addItem(22, "What this switch holds ...");
            if (cards[(size_t) hit.card].unit == 0) menu.addItem(20, "Learn this switch again (press it)");
            menu.addItem(21, "Blink its LED");
        }
        menu.addSeparator();
        menu.addItem(30, "Manual: MIDI hardware");
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        const auto c = hit.card >= 0 ? cards[(size_t) hit.card] : Card();
        menu.showMenuAsync(menuAtMouse(), [safe, hit, at, c](int chosen)
        {
            if (safe == nullptr || chosen == 0) return;
            auto& h = safe->host();
            if (chosen == 1) safe->setMode(safe->mode == 1 ? 0 : 1);
            else if (chosen == 2) safe->setMode(safe->mode == 2 ? 0 : 2);
            else if (chosen == 3) safe->setMode(safe->mode == 3 ? 0 : 3);
            else if (chosen == 10) { safe->setMode(1); safe->beginDraft({ at.x, at.y, 10, 10 }, 8, 1); }
            else if (chosen == 11) { safe->setMode(1); safe->beginValuesDraft(at, 1, 1); }
            else if (chosen == 12) safe->addDisplay(at);
            else if (chosen == 13) safe->addSignal(at);
            else if (chosen == 20 && c.panel < (int) h.panels.size()) { safe->stopLearning(); h.beginLearning(c.panel, c.cellPosition[(size_t) hit.index], false); safe->told("Press that switch."); }
            else if (chosen == 21 && c.panel < (int) h.panels.size()) h.blinkLed(h.panels[(size_t) c.panel], c.cellPosition[(size_t) hit.index]);
            else if (chosen == 22 && c.panel < (int) h.panels.size()) safe->holdsMenu({ { c.panel, c.cellPosition[(size_t) hit.index] } });
            else if (chosen == 30) safe->owner.showManualSection("MIDI hardware");
        });
    }

    void colourMenu(int index)
    {
        juce::PopupMenu menu;
        menu.addSectionHeader("The colour of: " + colourName(index));
        if (index == 12) menu.addItem(500, "its own colour (the lamp tells that it is on)", true, colourCode(index) == 0);
        addPalette(menu, 500, colourCode(index));
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        menu.showMenuAsync(menuAtMouse(), [safe, index](int chosen)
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
        menu.showMenuAsync(menuAtMouse(), [safe, panelIndex, pos](int chosen)
        {
            if (safe == nullptr || chosen < 100) return;
            auto& h = safe->host();
            const auto& items = h.currentItems();
            if (panelIndex < (int) h.panels.size() && chosen - 100 < (int) items.size())
            {
                h.setContent(h.panels[(size_t) panelIndex], pos, items[(size_t) (chosen - 100)].key, true);
                h.switchFollowsContent(h.panels[(size_t) panelIndex], pos);
            }
            safe->rebuild();
        });
    }

    // what a continuous controller moves: `item` crescendo | swell | master | nothing | target (then `target` = the slider)
    void setValuePurpose(int panelIndex, int valueIndex, const juce::String& item, int division, const juce::String& target)
    {
        auto& h = host();
        if (panelIndex >= (int) h.panels.size() || valueIndex >= (int) h.panels[(size_t) panelIndex].values.size()) return;
        auto& v = h.panels[(size_t) panelIndex].values[(size_t) valueIndex];
        v.item = item; v.division = division; v.target = item == "target" ? target : juce::String();
        note("continuous controller " + v.in.text() + " of \"" + h.panels[(size_t) panelIndex].name + "\" moves: " + MidiPanelHost::valueName(v));
        h.changed();
        rebuild();
    }

    void valueMenu(int panelIndex, int valueIndex)
    {
        auto& panel = host().panels[(size_t) panelIndex];
        const auto v = panel.values[(size_t) valueIndex];
        const int divisions = juce::jmin(8, owner.manualCount + 1);
        static const char* const top[][2] = { { "pitch", "Pitch" }, { "sustainFade", "Sustain fade-out" }, { "releaseFade", "Release fade-in" }, { "releaseScale", "Release sample volume" }, { "attackTime", "Attack minimum time" },
                                              { "attackDelay", "Attack minimum delay" }, { "releaseCut", "Release cutting" }, { "releasePlayedFrom", "Release played from" } };
        static const char* const each[][2] = { { "volume", "Division volume" }, { "maxSwell", "Swell: attenuation when closed" }, { "tremulantRate", "Tremulant rate" }, { "tremulantDepth", "Tremulant depth" },
                                               { "windDepth", "Wind depth" }, { "windFrequency", "Wind oscillation frequency" }, { "windOscillations", "Wind: number of oscillations" }, { "windStrength", "Wind oscillation strength" } };
        juce::PopupMenu menu, swells, sliders, division;
        menu.addSectionHeader("It moves   (" + v.in.text() + ")");
        menu.addItem(1, "The crescendo", true, v.item == "crescendo");
        for (int d = 0; d < divisions; ++d) swells.addItem(10 + d, MidiPanel::divisionNumeral(d), true, v.item == "swell" && v.division == d);
        menu.addSubMenu("The swell of", swells);
        menu.addItem(2, "The master volume", true, v.item == "master");
        for (int k = 0; k < 8; ++k) sliders.addItem(100 + k, top[k][1], true, v.item == "target" && v.target == juce::String("slider:global:") + top[k][0]);
        menu.addSubMenu("A slider of the top row", sliders);
        for (int d = 0; d < divisions; ++d)
        {
            juce::PopupMenu sub;
            for (int k = 0; k < 8; ++k) sub.addItem(200 + d * 10 + k, each[k][1], true, v.item == "target" && v.target == "slider:division:" + juce::String(d) + ":" + each[k][0]);
            division.addSubMenu(MidiPanel::divisionNumeral(d), sub);
        }
        menu.addSubMenu("Of a division", division);
        menu.addItem(3, "Nothing", true, v.item == "nothing");
        {
            // 0.9.212 ONE CONTROLLER, SEVERAL THINGS: the same list once more - a click puts a thing beside, a second takes it away
            auto has = [&v](const juce::String& item, int d, const juce::String& target)
            {
                for (auto& a : v.also) if (a.item == item && (item != "swell" || a.division == d) && (item != "target" || a.target == target)) return true;
                return false;
            };
            juce::PopupMenu also, alsoSwells, alsoSliders, alsoDivision;
            also.addItem(1001, "The crescendo", true, has("crescendo", 0, {}));
            for (int d = 0; d < divisions; ++d) alsoSwells.addItem(1010 + d, MidiPanel::divisionNumeral(d), true, has("swell", d, {}));
            also.addSubMenu("The swell of", alsoSwells);
            also.addItem(1002, "The master volume", true, has("master", 0, {}));
            for (int k = 0; k < 8; ++k) alsoSliders.addItem(1100 + k, top[k][1], true, has("target", 0, juce::String("slider:global:") + top[k][0]));
            also.addSubMenu("A slider of the top row", alsoSliders);
            for (int d = 0; d < divisions; ++d)
            {
                juce::PopupMenu sub;
                for (int k = 0; k < 8; ++k) sub.addItem(1200 + d * 10 + k, each[k][1], true, has("target", 0, "slider:division:" + juce::String(d) + ":" + each[k][0]));
                alsoDivision.addSubMenu(MidiPanel::divisionNumeral(d), sub);
            }
            also.addSubMenu("Of a division", alsoDivision);
            juce::String now;
            for (auto& a : v.also) now << (now.isEmpty() ? "" : ", ") << MidiPanelHost::purposeName(a);
            menu.addSubMenu(now.isEmpty() ? juce::String("It also moves") : "It also moves:  " + now, also, v.item != "nothing");
        }
        menu.addSeparator();
        menu.addItem(8, v.learningEnds ? "Its ends are being learned - move it fully both ways (click: stop)" : "Learn its ends (move it fully both ways, then let it rest)", true, v.learningEnds);
        if (v.hasEnds()) menu.addItem(9, "Its whole range again (now it travels " + v.endsText() + " of 0-127)");
        menu.addItem(4, "Inverse (it sends its highest value when closed)", true, v.inverse);
        const int look = v.look >= 0 ? v.look : v.group >= 0 && v.group < (int) panel.valueGroups.size() ? panel.valueGroups[(size_t) v.group].look : 1;
        menu.addItem(6, "Drawn as a knob", true, look == 0);
        menu.addItem(7, "Drawn as a fader", true, look == 1);
        menu.addItem(5, "Learn it again (move it)");
        note("menu: what the continuous controller " + v.in.text() + " moves");
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        menu.showMenuAsync(menuAtMouse(), [safe, panelIndex, valueIndex](int chosen)
        {
            if (safe == nullptr || chosen == 0) return;
            auto& h = safe->host();
            if (panelIndex >= (int) h.panels.size() || valueIndex >= (int) h.panels[(size_t) panelIndex].values.size()) return;
            auto& v = h.panels[(size_t) panelIndex].values[(size_t) valueIndex];
            static const char* const top[] = { "pitch", "sustainFade", "releaseFade", "releaseScale", "attackTime", "attackDelay", "releaseCut", "releasePlayedFrom" };
            static const char* const each[] = { "volume", "maxSwell", "tremulantRate", "tremulantDepth", "windDepth", "windFrequency", "windOscillations", "windStrength" };
            const int division = v.division;
            if (chosen == 1) safe->setValuePurpose(panelIndex, valueIndex, "crescendo", division, {});
            else if (chosen == 2) safe->setValuePurpose(panelIndex, valueIndex, "master", division, {});
            else if (chosen == 3) safe->setValuePurpose(panelIndex, valueIndex, "nothing", division, {});
            else if (chosen >= 10 && chosen < 18) safe->setValuePurpose(panelIndex, valueIndex, "swell", chosen - 10, {});
            else if (chosen >= 100 && chosen < 108) safe->setValuePurpose(panelIndex, valueIndex, "target", division, juce::String("slider:global:") + top[chosen - 100]);
            else if (chosen >= 200 && chosen < 280) safe->setValuePurpose(panelIndex, valueIndex, "target", division, "slider:division:" + juce::String((chosen - 200) / 10) + ":" + each[juce::jlimit(0, 7, (chosen - 200) % 10)]);
            else if (chosen >= 1000 && chosen < 1300)
            {
                // 0.9.212: a thing beside (or taken away again)
                MidiPanel::Value::Purpose purpose;
                purpose.division = division;
                if (chosen == 1001) purpose.item = "crescendo";
                else if (chosen == 1002) purpose.item = "master";
                else if (chosen >= 1010 && chosen < 1018) { purpose.item = "swell"; purpose.division = chosen - 1010; }
                else if (chosen >= 1100 && chosen < 1108) { purpose.item = "target"; purpose.target = juce::String("slider:global:") + top[chosen - 1100]; }
                else if (chosen >= 1200 && chosen < 1280) { purpose.item = "target"; purpose.target = "slider:division:" + juce::String((chosen - 1200) / 10) + ":" + each[juce::jlimit(0, 7, (chosen - 1200) % 10)]; }
                if (purpose.item.isEmpty()) return;
                bool was = false;
                for (size_t a = 0; a < v.also.size(); ++a)
                    if (v.also[a].item == purpose.item && (purpose.item != "swell" || v.also[a].division == purpose.division) && (purpose.item != "target" || v.also[a].target == purpose.target))
                    { v.also.erase(v.also.begin() + (std::ptrdiff_t) a); was = true; break; }
                if (!was && v.also.size() < 8) v.also.push_back(purpose);
                safe->note("continuous controller " + v.in.text() + (was ? " no longer moves " : " moves as well: ") + MidiPanelHost::purposeName(purpose));
                h.changed(); safe->rebuild();
            }
            else if (chosen == 8)
            {
                if (v.learningEnds) { v.learningEnds = false; safe->rebuild(); }
                else { h.beginEndsLearning(panelIndex, valueIndex); safe->told("Move it fully both ways, then let it rest for two seconds."); safe->rebuild(); }
            }
            else if (chosen == 9) { h.setEnds(panelIndex, valueIndex, 0.0f, 1.0f); safe->rebuild(); }
            else if (chosen == 4) { v.inverse = !v.inverse; h.changed(); safe->rebuild(); }
            else if (chosen == 6 || chosen == 7) { v.look = chosen == 6 ? 0 : 1; safe->store(); safe->rebuild(); }
            else if (chosen == 5) { safe->stopLearning(); h.beginLearning(panelIndex, -1 - valueIndex, false); safe->told("Move it."); }
        });
    }

    void clickedDisplay(const Card& c, juce::Point<int> at)
    {
        auto& d = host().panels[(size_t) c.panel].displays[(size_t) c.index];
        if (d.kind == 3)
            for (int m = 0; m < 8 && m < (int) d.marks.size(); ++m) if (markRect(c, m).expanded(3).contains(at)) { markMenu(c, m); return; }
        juce::PopupMenu menu, kinds, numbers;
        for (int k = 0; k < MidiPanel::displayKindNames().size(); ++k) kinds.addItem(100 + k, MidiPanel::displayKindNames()[k], true, d.kind == k);
        menu.addSubMenu("What kind of display it is", kinds);
        for (int n = 1; n <= 100; ++n) numbers.addItem(200 + n, juce::String(n), true, d.address == n);
        menu.addSubMenu("Its number  (now " + juce::String(d.address) + ")", numbers);
        menu.addItem(1, "Show its number on the display itself");
        if (d.kind == 4) { juce::PopupMenu rows; for (int n = 1; n <= 8; ++n) rows.addItem(300 + n, juce::String(n), true, d.rows == n); menu.addSubMenu("Lines", rows); }
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        menu.showMenuAsync(menuAtMouse(), [safe, c](int chosen)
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

    // what a line of a display shows: tick one thing or several (several: the one that changed last)
    void lineMenu(int panelIndex, int displayIndex, int lineIndex)
    {
        auto& d = host().panels[(size_t) panelIndex].displays[(size_t) displayIndex];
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
        menu.addSectionHeader("Display " + juce::String(d.address) + ", line " + juce::String(lineIndex + 1) + " shows  (several ticked: the one that changed last)");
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
        menu.addItem(2, "Display " + juce::String(d.address) + ": show its number on the display itself");
        if (d.kind == 4) { juce::PopupMenu sizes; for (int f = 1; f <= 5; ++f) sizes.addItem(900 + f, juce::String(f), true, line.font == f); menu.addSubMenu("Letter size", sizes); }
        {
            juce::PopupMenu palette;
            const int function = MidiPanel::Colours::functionOf(line);
            addPalette(palette, 950, colourCode(function < 8 ? function : function == 8 ? 13 : function == 9 ? 14 : function == 10 ? 15 : 16));
            menu.addSubMenu("The colour of what it shows", palette);
        }
        note("menu: what line " + juce::String(lineIndex + 1) + " of display " + juce::String(d.address) + " shows");
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        menu.showMenuAsync(menuAtMouse(), [safe, panelIndex, displayIndex, lineIndex](int chosen)
        {
            if (safe == nullptr || chosen == 0) return;
            auto& h = safe->host();
            if (panelIndex >= (int) h.panels.size() || displayIndex >= (int) h.panels[(size_t) panelIndex].displays.size()) return;
            auto& d = h.panels[(size_t) panelIndex].displays[(size_t) displayIndex];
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
            if (chosen == 2) { h.showDisplayAddress(h.panels[(size_t) panelIndex], d); safe->told("Display " + juce::String(d.address) + " reads its number for three seconds - on its card here, and on the hardware when the device's MIDI out is open."); return; }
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
                    safe->askText("A text of my own", "The text this line shows (16 characters):", line.item == "text" ? line.text : juce::String(), [safe, panelIndex, displayIndex, lineIndex](const juce::String& text)
                    {
                        auto& hh = safe->host();
                        if (panelIndex >= (int) hh.panels.size() || displayIndex >= (int) hh.panels[(size_t) panelIndex].displays.size()) return;
                        auto& l = hh.panels[(size_t) panelIndex].displays[(size_t) displayIndex].lines[(size_t) lineIndex];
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
        menu.showMenuAsync(menuAtMouse(), [safe, c, markIndex](int chosen)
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
                told(sent > 0 ? juce::String(n == 0 ? "ON" : "OFF") + " sent (" + juce::String(sent) + " message(s))." : h.portOpen(panel) ? juce::String("Nothing was sent: no message is set - click \"sends\" on the card.")
                                                        : "Nothing was sent: the MIDI out of \"" + panel.name + "\" is not open - choose it at the left (the signal goes through its device's MIDI out).");
                return;
            }
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        if (signalRow(c, 0).contains(at) && !amplifiers)
        {
            juce::PopupMenu menu;
            menu.addSectionHeader("ON while");
            const auto& items = MidiPanelContent::markItems();
            for (int i = 1; i < (int) items.size(); ++i) menu.addItem(100 + i, items[(size_t) i].label, true, panel.signals[(size_t) c.index].when == items[(size_t) i].id);
            menu.showMenuAsync(menuAtMouse(), [safe, c](int chosen)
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
                // 0.9.194: usual messages to choose from, or one's own typed
                auto store = [safe, c, n, amplifiers](const juce::String& text)
                {
                    if (safe == nullptr) return;
                    auto& hh = safe->host();
                    if (c.panel >= (int) hh.panels.size()) return;
                    auto& p = hh.panels[(size_t) c.panel];
                    if (amplifiers) (n == 1 ? p.readyHex : p.endHex) = text;
                    else if (c.index < (int) p.signals.size()) (n == 1 ? p.signals[(size_t) c.index].on : p.signals[(size_t) c.index].off) = text;
                    hh.changed(); safe->rebuild();
                };
                static const char* const usual[] = { "note 16 127", "note 5 99", "note 1 127", "cc 16 127", "cc 1 80", "nrpn 16 127", "9F 7F 7F" };
                juce::PopupMenu menu;
                if (n == 1)
                {
                    menu.addSectionHeader("What it sends - a switch (note / cc / nrpn, channel, number) goes ON and OFF by itself");
                    for (int k = 0; k < 6; ++k) menu.addItem(100 + k, usual[k], true, now.trim() == usual[k]);
                    menu.addSectionHeader("Raw messages in hex (then \"at the end\" needs its own)");
                    menu.addItem(106, "9F 7F 7F   (note on, channel 16, note 127)", true, now.trim() == usual[6]);
                    menu.addSeparator();
                    menu.addItem(1, "Type my own ...   (now: " + (now.trim().isEmpty() ? juce::String("nothing") : now) + ")");
                    menu.addItem(2, "Nothing");
                }
                else
                {
                    menu.addSectionHeader("What it sends when the organ is unloaded or the program ends");
                    menu.addItem(2, "The same switch, off", true, now.trim().isEmpty());
                    menu.addItem(107, "8F 7F 00   (note off, channel 16, note 127)", true, now.trim() == "8F 7F 00");
                    menu.addSeparator();
                    menu.addItem(1, "Type my own (hex) ...   (now: " + (now.trim().isEmpty() ? juce::String("the same switch, off") : now) + ")");
                }
                note("menu: what a signal sends");
                menu.showMenuAsync(menuAtMouse(), [safe, store, n, now](int chosen)
                {
                    if (safe == nullptr || chosen == 0) return;
                    if (chosen == 2) { store({}); return; }
                    if (chosen >= 100 && chosen <= 106) { store(usual[chosen - 100]); return; }
                    if (chosen == 107) { store("8F 7F 00"); return; }
                    safe->askText(n == 1 ? "What it sends" : "What it sends at the end",
                        n == 1 ? "The switch the relay or lamp listens to: note <channel> <number>, cc <channel> <number>, nrpn <channel> <number> - it goes ON and OFF by itself.\nOr raw messages in hex, separated by commas."
                               : "Empty: the same switch, off. Or raw messages in hex for the unload and the end (e.g. 84 63 00).", now, store, true);
                });
                return;
            }
    }

    void keyboardMenu(const Card& c)
    {
        juce::PopupMenu menu;
        menu.addSectionHeader(host().keyboards[(size_t) c.index].name);
        menu.addItem(1, "Learn: press its LOWEST key, then its HIGHEST");
        menu.addItem(2, "Its name ...");
        menu.addItem(3, "Remove this keyboard");
        note("menu: the keyboard " + host().keyboards[(size_t) c.index].name);
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        menu.showMenuAsync(menuAtMouse(), [safe, c](int chosen)
        {
            if (safe == nullptr || c.index >= (int) safe->host().keyboards.size()) return;
            if (chosen == 1) { safe->stopLearning(); safe->host().beginKeyboardHardwareLearning(c.index); safe->told("\"" + safe->host().keyboards[(size_t) c.index].name + "\": press its LOWEST key, then its HIGHEST."); }
            else if (chosen == 2) safe->renameCard(c);
            else if (chosen == 3) safe->removeCard(c);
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
        if (continuous)   // 0.9.212: the ends of its travel, as the right-click menu on the organ's console has them
        {
            int low = 0, high = 127;
            {
                const juce::ScopedLock lock(owner.midiButtonBindingLock);
                const auto found = owner.midiButtonBindings.find(target.toStdString());
                if (found != owner.midiButtonBindings.end()) { low = found->second.low; high = found->second.high; }
            }
            menu.addItem(3, "Learn its ends (move it fully both ways, then let it rest)");
            if (low != 0 || high != 127) menu.addItem(4, "Its whole range again (now it travels " + juce::String(low) + "-" + juce::String(high) + " of 0-127)");
        }
        menu.addItem(2, "Clear this MIDI assignment");
        juce::Component::SafePointer<ConsoleCanvasContent> safe(this);
        menu.showMenuAsync(menuAtMouse(), [safe, target, inverse](int chosen)
        {
            if (safe == nullptr || chosen == 0) return;
            if (chosen == 1) safe->owner.setMidiBindingInverse(target, !inverse);
            else if (chosen == 3) { safe->owner.beginMidiBindingEnds(target); safe->told("Move it fully both ways, then let it rest for two seconds."); }
            else if (chosen == 4) safe->owner.setMidiBindingEnds(target, 0, 127);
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
            text = "Switch " + juce::String(chosenCell.second + 1) + " of \"" + p.name + "\": " + holdsLong(MidiPanel::zoneOfRole(q.role))
                 + (q.own ? " (this organ's own mark; the hardware's: " + holdsLong(MidiPanel::zoneOfRole(q.hardwareRole)) + ")" : juce::String())
                 + "\nnow: " + (shown.caption.isEmpty() ? (shown.line1.isEmpty() ? juce::String("nothing") : shown.line1 + " " + shown.line2) : shown.caption)
                 + "\nsends " + q.in.text() + ", LED " + q.out.text() + (q.address > 0 ? ", display " + juce::String(q.address) : juce::String()) + (q.momentary ? "; each press flips" : "");
            if (!q.also.isEmpty())   // 0.9.212
            {
                juce::StringArray names;
                for (auto& thing : q.also) names.add(h.captionOfTarget(thing));
                text << "\nit operates as well: " << names.joinIntoString(", ");
            }
        }
        else text = "Click a switch: what it is.\nDrag a card by its heading to where it stands.";
        if (chosenLabel.getText() != text) chosenLabel.setText(text, juce::dontSendNotification);
    }

    void timerCallback() override
    {
        if (!isShowing()) return;
        auto& h = host();
        const double now = juce::Time::getMillisecondCounterHiRes();
        if ((h.version != shownVersion || signature() != shownSignature) && dragKind == 0 && !drawing && !marking) rebuild();
        ++slow;
        if (slow % 6 == 0)
        {
            if (undoButton.isEnabled() != h.undoText.isNotEmpty()) undoButton.setEnabled(h.undoText.isNotEmpty());
            if (h.lastLearned.isNotEmpty() && h.lastLearned != lastLearnedShown) { lastLearnedShown = h.lastLearned; told(h.lastLearned); }
            if (toldText.isNotEmpty() && now > toldUntilMs) { toldText.clear(); stateLabel.setText({}, juce::dontSendNotification); }
        }
        // a 2 s press enters a mode, as on the stop grid: on a card's heading "Build the console", on a switch "Place the stops"
        if (pressMs > 0.0 && !moved && now - pressMs >= 2000.0 && mode == 0 && pressHit.card >= 0)
        {
            pressMs = 0.0;
            setMode(pressHit.part == 2 && cards[(size_t) pressHit.card].kind == switches ? 2 : 1);
        }
        // the running frames at the timer's rate; else the lamps, the knobs and the displays as they are now, twelve times a second
        if (mode == 1 || mode == 2 || draft.active || dragKind != 0 || drawing || slow % 2 == 0) canvas.repaint();
    }

    MainComponent& owner;
    Canvas canvas;
    juce::Viewport canvasView;
    juce::TextButton scopeAllButton, scopeOrganButton;
    juce::TextButton addTabulaButton, addLaunchXButton, addLaunchMk2Button, addLaunchFirstButton, undoButton;   // 0.9.213
    juce::Label readyTitle;
    bool swallowUp = false;   // the press was on the unfolded ports of a card: its release does nothing more
    bool markForOrgan = false;   // "Mark what the switches hold": the mark is the loaded organ's own (else the hardware's, for every organ)
    juce::TextButton buildButton, markButton, placeButton, addSwitchesButton, addValuesButton, addDisplayButton, addSignalButton, addKeyboardButton,
                     automaticButton, numbersButton, refreshButton, monitorButton, listButton, sizeButton, saveFileButton, loadFileButton;
    std::unique_ptr<juce::FileChooser> fileChooser;
    juce::Label devicesTitle, stateLabel, chosenLabel;
    std::vector<MidiPanelHost::LearnedView> learnedSwitches;
    int mode = 0;            // 0 nothing moves, 1 Build the console, 2 Place the stops, 3 Mark what the switches hold
    int armed = 0;           // 1: the next drag on the free console draws a card of switches
    int chosenDevice = -1, chosenCard = -1, shownVersion = -1, shownSignature = -1, slow = 0;
    std::pair<int, int> chosenCell{ -1, -1 }, learningCard{ -1, -1 };
    std::map<std::pair<int, int>, int> hintRows;   // a card that is being learned: the rows it was drawn with
    struct LearningValues { int panel = -1, group = -1, total = 0; } learningValues;   // a card of continuous controllers that is being learned
    struct Draft { bool active = false, value = false; juce::Rectangle<int> area; int cols = 1, rows = 1, count = 1; } draft;
    std::vector<std::pair<int, int>> marked;       // "Mark what the switches hold": the switches taken (device, switch)
    bool marking = false;
    juce::Point<int> markLast;
    juce::String testHolds;
    Hit pressHit;
    juce::Point<int> pressPoint, pressOffset, dragPoint;
    double pressMs = 0.0, toldUntilMs = 0.0;
    bool moved = false, drawing = false, drawingValues = false, dragAlso = false;
    int dragKind = 0;        // 1 a card, 2 a switch, 3 a stop, 4 a card's corner
    juce::Image dragGhost;
    juce::Rectangle<int> drawRect;
    int drawCols = 1, drawRows = 1;
    juce::String toldText, lastLearnedShown;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ConsoleCanvasContent)
};
