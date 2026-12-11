#pragma once
// The two windows of the two-way MIDI (MidiPanel.h): "MIDI panels" - the hardware of this computer described once
// (ports, positions, displays, values, colours) - and "MIDI monitor" - every message in and out with what the
// program did with it, in hex or decimal. Both are modeless and read the one model in MidiPanelHost; a change
// is applied and saved at once.

#include "MidiPanel.h"
#include "UIControls.h"

//==============================================================================
class MidiMonitorContent final : public juce::Component, private juce::Timer
{
public:
    explicit MidiMonitorContent(MainComponent& ownerToUse) : owner(ownerToUse)
    {
        for (auto* toggle : { &showIn, &showOut, &showNotes, &showStatus })
        {
            addAndMakeVisible(*toggle);
            toggle->setToggleState(true, juce::dontSendNotification);
            toggle->onClick = [this] { rebuild(); };
        }
        showIn.setButtonText("In");
        showOut.setButtonText("Out");
        showNotes.setButtonText("Keys");
        showStatus.setButtonText("Displays and status");
        showIn.setTooltip("Messages that came from the MIDI devices.");
        showOut.setTooltip("Messages the program sent to the MIDI panels.");
        showNotes.setTooltip("The notes of the keyboards. Untick to see the switches alone while somebody plays.");
        showStatus.setTooltip("The names, display texts and status variables sent to the panels (system exclusive).");
        for (auto* button : { &hexButton, &pauseButton, &clearButton, &copyButton }) addAndMakeVisible(*button);
        hexButton.setButtonText("Hex");
        hexButton.setTooltip("The bytes in hexadecimal or in decimal numbers.");
        pauseButton.setButtonText("Pause");
        pauseButton.setTooltip("Stops the list where it is; the messages are still taken in.");
        clearButton.setButtonText("Clear");
        copyButton.setButtonText("Copy");
        copyButton.setTooltip("The list as it stands, to the clipboard.");
        hexButton.onClick = [this] { hex = !hex; hexButton.setButtonText(hex ? "Hex" : "Dec"); rebuild(); };
        pauseButton.onClick = [this]
        {
            paused = !paused;
            pauseButton.setColour(juce::TextButton::buttonColourId, paused ? onColour() : getLookAndFeel().findColour(juce::TextButton::buttonColourId));
            pauseButton.setColour(juce::TextButton::textColourOffId, paused ? juce::Colours::black : juce::Colours::white);
            rebuild();
        };
        clearButton.onClick = [this] { clearedAt = MidiPanel::monitor().count(); rebuild(); };
        copyButton.onClick = [this] { juce::SystemClipboard::copyTextToClipboard(list.getText()); };
        addAndMakeVisible(list);
        list.setMultiLine(true, false);
        list.setReadOnly(true);
        list.setScrollbarsShown(true);
        list.setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 13.0f, juce::Font::plain)));
        list.setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff181a1d));
        getProperties().set("manualChapter", "The MIDI monitor");
        startTimerHz(10);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(10);
        auto top = area.removeFromTop(28);
        showIn.setBounds(top.removeFromLeft(54));
        showOut.setBounds(top.removeFromLeft(62));
        showNotes.setBounds(top.removeFromLeft(70));
        showStatus.setBounds(top.removeFromLeft(180));
        copyButton.setBounds(top.removeFromRight(70));
        top.removeFromRight(6);
        clearButton.setBounds(top.removeFromRight(70));
        top.removeFromRight(6);
        pauseButton.setBounds(top.removeFromRight(70));
        top.removeFromRight(6);
        hexButton.setBounds(top.removeFromRight(60));
        area.removeFromTop(8);
        list.setBounds(area);
    }

private:
    void timerCallback() override
    {
        if (!isShowing() || paused) return;
        const auto count = MidiPanel::monitor().count();
        if (count != shownCount) rebuild();
    }

    juce::String bytesOf(const MidiPanel::MonitorEntry& e) const
    {
        juce::String text;
        const int shown = juce::jmin(e.size, 8);
        for (int i = 0; i < shown; ++i)
            text << (hex ? juce::String::toHexString((int) e.bytes[i]).paddedLeft('0', 2).toUpperCase() : juce::String((int) e.bytes[i]).paddedLeft(' ', 3)) << " ";
        if (e.size > shown) text << ".. (" << e.size << ")";
        return text;
    }

    void rebuild()
    {
        shownCount = MidiPanel::monitor().count();
        const auto first = shownCount > 400 ? shownCount - 400 : 0;
        juce::String text;
        for (auto& e : MidiPanel::monitor().since(juce::jmax(first, clearedAt)))
        {
            const bool note = e.size >= 1 && ((e.bytes[0] & 0xf0) == 0x90 || (e.bytes[0] & 0xf0) == 0x80) && juce::String(e.effect).startsWith("key ");
            const bool status = e.size >= 1 && e.bytes[0] == 0xf0;
            if ((e.out && !showOut.getToggleState()) || (!e.out && !showIn.getToggleState())) continue;
            if (note && !showNotes.getToggleState()) continue;
            if (status && !showStatus.getToggleState()) continue;
            const double seconds = e.ms / 1000.0;
            const auto effect = juce::String(juce::CharPointer_UTF8(e.effect));
            text << juce::String(std::fmod(seconds, 1000.0), 3).paddedLeft(' ', 8) << (e.out ? "  out  " : "  in   ")
                 << juce::String(juce::CharPointer_UTF8(e.port)).paddedRight(' ', 20).substring(0, 20) << "  "
                 << bytesOf(e).paddedRight(' ', hex ? 34 : 42) << " " << MidiPanel::describe(e)
                 << (effect.isNotEmpty() ? "   ->  " + effect : juce::String()) << "\n";
        }
        list.setText(text, false);
        list.moveCaretToEnd();
    }

    MainComponent& owner;
    juce::ToggleButton showIn, showOut, showNotes, showStatus;
    juce::TextButton hexButton, pauseButton, clearButton, copyButton;
    juce::TextEditor list;
    bool hex = true, paused = false;
    juce::uint64 shownCount = 0, clearedAt = 0;
};

//==============================================================================
class MidiPanelContent final : public juce::Component, private juce::Timer
{
    struct Choice { const char* id; const char* label; };

    static const std::vector<Choice>& lineItems()
    {
        static const std::vector<Choice> list{
            { "blank", "Nothing" }, { "text", "Fixed text" }, { "organStatus", "Organ name, or \"Loading: 57%\"" }, { "organ", "Organ name" },
            { "loadingPercent", "Loading, percent" }, { "loadingBar", "Loading, bar" }, { "combinationsFile", "Combinations file" },
            { "bank", "Bank and its note" }, { "bankNumber", "Bank: the number alone" },
            { "combinationNumber", "Combination: the number alone (31- while open)" }, { "combinationState", "Combination and Set" },
            { "temperament", "Temperament" }, { "pitch", "Pitch in cents" }, { "master", "Master volume" },
            { "crescendoPercent", "Crescendo, percent" }, { "crescendoStep", "Crescendo, step" }, { "crescendoBar", "Crescendo, bar" },
            { "swellPercent", "Swell, percent" }, { "swellValue", "Swell, 0-127" }, { "swellBar", "Swell, bar" },
            { "polyphony", "Polyphony" }, { "dsp", "DSP load" }, { "ram", "RAM" }, { "level", "Output level, bar" },
            { "recording", "Recording" }, { "messages", "Messages" }, { "lastChanged", "What changed last" }, { "page", "Page of the panel" } };
        return list;
    }

    static const std::vector<Choice>& valueItems()
    {
        static const std::vector<Choice> list{ { "crescendo", "Crescendo" }, { "swell", "Swell" }, { "master", "Master volume" },
                                               { "combination", "Combination number" }, { "bank", "Bank number" }, { "loading", "Loading" } };
        return list;
    }

    static juce::StringArray roleIds()
    {
        juce::StringArray ids{ "free:all" };
        for (int d = 0; d < 8; ++d) ids.add("free:division:" + juce::String(d));
        ids.addArray({ "free:couplers", "free:tremulants", "free:noises" });
        for (int p = 0; p < 10; ++p) ids.add("piston:" + juce::String(p));      // the console's own buttons 0-9
        ids.addArray({ "set", "previous", "next", "bankDown", "bankUp", "tutti", "generalCancel", "crescendo", "pageDown", "pageUp" });
        return ids;
    }

    static juce::String roleLabel(const juce::String& id)
    {
        if (id == "free:all") return "Free: anything, in the grid's order";
        if (id.startsWith("free:division:")) return "Free: stops of " + MidiPanel::divisionNumeral(id.getTrailingIntValue());
        if (id == "free:couplers") return "Free: couplers";
        if (id == "free:tremulants") return "Free: tremulants";
        if (id == "free:noises") return "Free: noises";
        if (id.startsWith("piston:")) return "Combination " + id.fromFirstOccurrenceOf(":", false, false);
        if (id == "set") return "Set";
        if (id == "previous") return "<< (previous combination)";
        if (id == "next") return ">> (next combination)";
        if (id == "bankDown") return "Bank -";
        if (id == "bankUp") return "Bank +";
        if (id == "tutti") return "Tutti";
        if (id == "generalCancel") return "Cancel (X)";
        if (id == "crescendo") return "Crescendo on / off";
        if (id == "pageDown") return "Page - of this panel";
        if (id == "pageUp") return "Page + of this panel";
        return id;
    }

    static juce::String roleTag(const juce::String& id)
    {
        if (id == "free:all") return {};
        if (id.startsWith("free:division:")) return MidiPanel::divisionNumeral(id.getTrailingIntValue());
        if (id.startsWith("free:")) return id.fromFirstOccurrenceOf(":", false, false);
        return "fixed";
    }

    //==========================================================================
    // the picture of the panel's positions
    class Grid final : public juce::Component
    {
    public:
        explicit Grid(MidiPanelContent& contentToUse) : content(contentToUse) {}

        static constexpr int cellW = 148, cellH = 62, gap = 6;

        // a panel may say how many positions stand in a row (a Launchpad: eight, as on the device) - the cells narrow to fit
        int forcedColumns() const { auto* p = content.panel(); return p != nullptr ? p->columns : 0; }
        int columnsFor(int width) const { const int forced = forcedColumns(); return forced > 0 ? forced : juce::jmax(1, (width + gap) / (cellW + gap)); }
        int cellWidthFor(int width) const { const int forced = forcedColumns(); return forced > 0 ? juce::jmax(60, (width - (forced - 1) * gap) / forced) : cellW; }
        int columns() const { return columnsFor(getWidth()); }
        juce::Rectangle<int> cell(int index) const { const int c = columns(), w = cellWidthFor(getWidth()); return { (index % c) * (w + gap), (index / c) * (cellH + gap), w, cellH }; }
        int heightFor(int count, int width) const { const int c = columnsFor(width); return juce::jmax(cellH, ((count + c - 1) / c) * (cellH + gap)); }

        int indexAt(juce::Point<int> p) const
        {
            auto* panel = content.panel();
            if (panel == nullptr) return -1;
            for (int i = 0; i < (int) panel->positions.size(); ++i) if (cell(i).contains(p)) return i;
            return -1;
        }

        void paint(juce::Graphics& g) override
        {
            auto* panel = content.panel();
            if (panel == nullptr) return;
            int learning = -1;
            const bool isLearning = content.host().isLearning(learning) && content.learningHere;
            for (int i = 0; i < (int) panel->positions.size(); ++i)
            {
                const auto& position = panel->positions[(size_t) i];
                const auto r = cell(i);
                const bool lit = i < (int) panel->lit.size() && panel->lit[(size_t) i];
                const auto caption = i < (int) panel->captions.size() ? panel->captions[(size_t) i] : juce::String();
                g.setColour(lit ? onColour().withMultipliedBrightness(0.55f) : juce::Colour(position.isFree() ? 0xff2b2f33 : 0xff343030));
                g.fillRoundedRectangle(r.toFloat(), 6.0f);
                g.setColour(i == content.selected ? juce::Colours::white : (lit ? onColour() : juce::Colour(0xff5f6469)));
                g.drawRoundedRectangle(r.toFloat().reduced(0.75f), 6.0f, i == content.selected ? 2.0f : 1.0f);
                if (isLearning && i == learning) ArrangeFrame::takeable(g, r.toFloat().reduced(2.0f), ArrangeFrame::phase());
                juce::String line1, line2;
                MidiPanel::labelLines(caption, line1, line2);
                g.setColour(caption.isEmpty() ? juce::Colour(0xff707070) : juce::Colours::white);
                g.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
                // a fixed position shows what it is ("Bank -"), a free one what it holds now; a long text is narrowed, never cut
                const bool fixedRole = !position.isFree();
                const auto roleName = roleLabel(position.role).upToFirstOccurrenceOf(" (", false, false).replace(" of this panel", "").replace(" on / off", "");
                g.drawFittedText(fixedRole ? roleName : (caption.isEmpty() ? juce::String("(empty)") : line1),
                                 r.reduced(4, 0).withHeight(18).withY(r.getY() + (fixedRole ? 21 : 13)), juce::Justification::centred, 1, 0.7f);
                if (!fixedRole) g.drawFittedText(line2, r.reduced(4, 0).withHeight(18).withY(r.getY() + 30), juce::Justification::centred, 1, 0.7f);
                g.setFont(juce::Font(juce::FontOptions(11.0f)));
                g.setColour(juce::Colour(0xffa0a0a0));
                g.drawText(juce::String(i + 1) + (position.address > 0 ? "  display " + juce::String(position.address) : juce::String()), r.reduced(5, 1), juce::Justification::topLeft, false);
                g.drawText(roleTag(position.role), r.reduced(5, 1), juce::Justification::topRight, false);
                g.drawText(position.in.text(), r.reduced(5, 1), juce::Justification::bottomLeft, false);
                if (!(position.out == position.in)) g.drawText("lamp " + position.out.text(), r.reduced(5, 1), juce::Justification::bottomRight, false);
            }
            if (dragFrom >= 0 && dragOver >= 0 && dragOver != dragFrom)
                ArrangeFrame::landingLine(g, cell(dragOver).withWidth(3).translated(-4, 0));
        }

        void mouseDown(const juce::MouseEvent& event) override
        {
            const int index = indexAt(event.getPosition());
            content.select(index);
            dragFrom = -1;
            if (index < 0) return;
            if (event.mods.isPopupMenu()) { content.contentMenu(index); return; }
            dragFrom = index;
        }

        void mouseDrag(const juce::MouseEvent& event) override
        {
            if (dragFrom < 0 || event.getDistanceFromDragStart() < 6) return;
            const int over = indexAt(event.getPosition());
            if (over != dragOver) { dragOver = over; repaint(); }
        }

        void mouseUp(const juce::MouseEvent&) override
        {
            const int from = dragFrom, to = dragOver;
            dragFrom = dragOver = -1;
            repaint();
            if (from >= 0 && to >= 0 && from != to) content.swap(from, to);
        }

    private:
        MidiPanelContent& content;
        int dragFrom = -1, dragOver = -1;
    };

    //==========================================================================
    // one row of the displays' list / the values' list
    // one thing of a line: what, the text before it, the division, and the button at its end ("+" / "x")
    static void placeLineThing(juce::Rectangle<int> a, juce::ComboBox& item, juce::TextEditor& text, juce::ComboBox& division, juce::Button& last)
    {
        last.setBounds(a.removeFromRight(26)); a.removeFromRight(4);
        division.setBounds(a.removeFromRight(64)); a.removeFromRight(4);
        text.setBounds(a.removeFromRight(juce::jmin(120, a.getWidth() / 3))); a.removeFromRight(4);
        item.setBounds(a);
    }

    struct DisplayRow final : juce::Component
    {
        // a further thing of a line (under the line's first): the line shows the one of its things that changed last
        struct More final : juce::Component
        {
            juce::ComboBox item, division;
            juce::TextEditor text;
            juce::TextButton remove{ "x" };
            More() { for (auto* c : std::initializer_list<juce::Component*>{ &item, &text, &division, &remove }) addAndMakeVisible(*c); }
            void resized() override { placeLineThing(getLocalBounds(), item, text, division, remove); }
        };
        static constexpr int rowHeight = 28, moreStep = 32;
        juce::TextEditor address, text1, text2;
        juce::ComboBox colour, item1, item2, division1, division2;
        juce::TextButton more1{ "+" }, more2{ "+" };
        juce::TextButton remove{ "x" };
        juce::OwnedArray<More> mores1, mores2;
        int wantedHeight() const { return rowHeight + moreStep * juce::jmax(mores1.size(), mores2.size()); }
        void resized() override
        {
            auto r = getLocalBounds().removeFromTop(rowHeight);
            address.setBounds(r.removeFromLeft(54)); r.removeFromLeft(6);
            colour.setBounds(r.removeFromLeft(96)); r.removeFromLeft(12);
            remove.setBounds(r.removeFromRight(28)); r.removeFromRight(8);
            const int half = (r.getWidth() - 12) / 2;
            auto left = r.removeFromLeft(half); r.removeFromLeft(12);
            placeLineThing(left, item1, text1, division1, more1);
            placeLineThing(r, item2, text2, division2, more2);
            for (int i = 0; i < mores1.size(); ++i) mores1[i]->setBounds(left.getX() + 18, rowHeight + 4 + i * moreStep, left.getWidth() - 18, rowHeight);
            for (int i = 0; i < mores2.size(); ++i) mores2[i]->setBounds(r.getX() + 18, rowHeight + 4 + i * moreStep, r.getWidth() - 18, rowHeight);
        }
        void paint(juce::Graphics& g) override
        {
            // the further things hang on their line's first one
            g.setColour(juce::Colours::grey.withAlpha(0.65f));
            auto bracket = [&g](const juce::OwnedArray<More>& list, int x)
            {
                if (list.isEmpty()) return;
                const float left = (float) x + 5.0f;
                g.drawLine(left, (float) rowHeight, left, (float) (list.getLast()->getBounds().getCentreY()), 1.5f);
                for (auto* m : list) g.drawLine(left, (float) m->getBounds().getCentreY(), left + 9.0f, (float) m->getBounds().getCentreY(), 1.5f);
            };
            bracket(mores1, item1.getX());
            bracket(mores2, item2.getX());
        }
    };

    // the words over a list's columns, laid out by the same sums as the rows under them
    struct Titles final : juce::Component
    {
        bool forValues = false;
        void paint(juce::Graphics& g) override
        {
            g.setColour(juce::Colours::lightgrey);
            g.setFont(juce::Font(juce::FontOptions(13.0f)));
            auto r = getLocalBounds();
            auto word = [&g](juce::Rectangle<int> a, const char* text) { g.drawText(text, a.withTrimmedLeft(2), juce::Justification::centredLeft, false); };
            if (forValues)
            {
                word(r.removeFromLeft(200), "Value"); r.removeFromLeft(6);
                word(r.removeFromLeft(70), "Division"); r.removeFromLeft(12);
                word(r.removeFromLeft(130), "It is sent as"); r.removeFromLeft(12);
                word(r.removeFromLeft(130), "The panel sets it by");
                return;
            }
            word(r.removeFromLeft(54), "Address"); r.removeFromLeft(6);
            word(r.removeFromLeft(96), "Colour"); r.removeFromLeft(12);
            r.removeFromRight(36);
            const int half = (r.getWidth() - 12) / 2;
            auto left = r.removeFromLeft(half); r.removeFromLeft(12);
            auto line = [&word](juce::Rectangle<int> a, const char* title)
            {
                a.removeFromRight(30);   // the "+" of the line
                word(a.removeFromRight(64), "Division"); a.removeFromRight(4);
                word(a.removeFromRight(juce::jmin(120, a.getWidth() / 3)), "Text"); a.removeFromRight(4);
                word(a, title);
            };
            line(left, "First line shows");
            line(r, "Second line shows");
        }
    };

    struct ValueRow final : juce::Component
    {
        juce::ComboBox item, division;
        juce::TextEditor out, in;
        juce::TextButton remove{ "x" };
        void resized() override
        {
            auto r = getLocalBounds();
            item.setBounds(r.removeFromLeft(200)); r.removeFromLeft(6);
            division.setBounds(r.removeFromLeft(70)); r.removeFromLeft(12);
            out.setBounds(r.removeFromLeft(130)); r.removeFromLeft(12);
            in.setBounds(r.removeFromLeft(130)); r.removeFromLeft(12);
            remove.setBounds(r.removeFromLeft(28));
        }
    };

public:
    explicit MidiPanelContent(MainComponent& ownerToUse) : owner(ownerToUse), grid(*this)
    {
        auto label = [this](juce::Label& l, const juce::String& text)
        {
            addAndMakeVisible(l);
            l.setText(text, juce::dontSendNotification);
            l.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
        };
        label(panelLabel, "Panel");
        label(nameLabel, "Name");
        label(inLabel, "MIDI in");
        label(outLabel, "MIDI out");
        label(stateLabel, {});
        for (auto* c : std::initializer_list<juce::Component*>{ &panelBox, &addPanel, &removePanel, &nameEditor, &inBox, &outBox, &labelsToggle, &statusToggle, &dinToggle,
                                                              &clearToggle, &sendAll, &monitorButton, &tabPositions, &tabDisplays, &tabColours })
            addAndMakeVisible(*c);
        addPanel.setButtonText("Add panel");
        removePanel.setButtonText("Remove");
        addPanel.setTooltip("A new panel: a piece of MIDI hardware of this computer, with its ports and positions.");
        removePanel.setTooltip("Removes this panel with everything set for it.");
        labelsToggle.setButtonText("Names and texts to its displays");
        labelsToggle.setTooltip("Sends the names of the stops and the texts of the displays (display messages of two lines of 16 characters). Untick for hardware that must not get system exclusive messages.");
        statusToggle.setButtonText("Status messages");
        statusToggle.setTooltip("Sends the organ's state as status messages: organ name, loading, \"everything ready\" (status 38 - hardware switches amplifiers by it), combination number, Set, crescendo, clipping.");
        dinToggle.setButtonText("DIN cable speed");
        dinToggle.setTooltip("For hardware on a five-pin MIDI cable: no more is sent than the cable carries; lamps go first, names after them.");
        clearToggle.setButtonText("Clear its displays first");
        clearToggle.setTooltip("Before everything is sent anew (an organ loaded, the port came back), the \"clear every display\" message goes first.");
        sendAll.setButtonText("Send everything again");
        sendAll.setTooltip("Every lamp, name, value and display text once more - for hardware that was switched on late.");
        monitorButton.setButtonText("MIDI monitor");
        monitorButton.setTooltip("Every MIDI message in and out, with what the program did with it.");
        tabPositions.setButtonText("Positions");
        tabDisplays.setButtonText("Displays and values");
        tabColours.setButtonText("Colours and messages");

        panelBox.onChange = [this] { current = panelBox.getSelectedItemIndex(); selected = -1; host().endLearning(); rebuildRows(); refresh(); resized(); };
        addPanel.onClick = [this]
        {
            MidiPanel::Panel p;
            p.name = "Panel " + juce::String((int) host().panels.size() + 1);
            host().panels.push_back(std::move(p));
            current = (int) host().panels.size() - 1;
            selected = -1;
            host().changed();
            rebuildRows(); refresh(); resized();
        };
        removePanel.onClick = [this]
        {
            if (panel() == nullptr) return;
            host().endLearning();
            host().panels.erase(host().panels.begin() + current);
            current = juce::jmin(current, (int) host().panels.size() - 1);
            selected = -1;
            host().changed();
            rebuildRows(); refresh(); resized();
        };
        commit(nameEditor, [this](const juce::String& text) { if (auto* p = panel()) p->name = text.trim().isEmpty() ? juce::String("Panel") : text.trim(); });
        inBox.onChange = [this] { if (auto* p = panel()) { p->inName = inBox.getSelectedId() <= 1 ? juce::String() : inBox.getText(); host().changed(); } };
        outBox.onChange = [this] { if (auto* p = panel()) { p->outName = outBox.getSelectedId() <= 1 ? juce::String() : outBox.getText(); host().changed(); } };
        labelsToggle.onClick = [this] { if (auto* p = panel()) { p->labels = labelsToggle.getToggleState(); host().changed(); } };
        statusToggle.onClick = [this] { if (auto* p = panel()) { p->status = statusToggle.getToggleState(); host().changed(); } };
        dinToggle.onClick = [this] { if (auto* p = panel()) { p->dinSpeed = dinToggle.getToggleState(); host().changed(); } };
        clearToggle.onClick = [this] { if (auto* p = panel()) { p->clearFirst = clearToggle.getToggleState(); host().changed(); } };
        sendAll.onClick = [this] { host().sendEverythingAgain(); };
        monitorButton.onClick = [this] { owner.showMidiMonitor(); };
        tabPositions.onClick = [this] { tab = 0; resized(); };
        tabDisplays.onClick = [this] { tab = 1; resized(); };
        tabColours.onClick = [this] { tab = 2; resized(); };

        // --- positions
        for (auto* c : std::initializer_list<juce::Component*>{ &presetBox, &countEditor, &firstNumberEditor, &firstAddressEditor, &channelEditor, &makeButton, &removeAllButton,
                                                              &learnRowButton, &automaticButton, &pageDown, &pageUp, &gridView, &roleBox, &inEditor, &outEditor,
                                                              &addressEditor, &momentaryToggle, &learnButton, &removePosition })
            addAndMakeVisible(*c);
        label(makeLabel, "New positions");
        label(countLabel, "Count");
        label(firstNumberLabel, "First number");
        label(firstAddressLabel, "First display");
        label(channelLabel, "Channel");
        label(pageLabel, {});
        label(positionTitle, {});
        label(roleLabel_, "Holds");
        label(inLabel2, "It sends");
        label(outLabel2, "Its lamp follows");
        label(addressLabel, "Its display");
        label(hintLabel, "A message: note <channel> <number>, cc <channel> <number>, nrpn <channel> <number>, pc <channel> <number>, or - for none. "
                         "Drag a position onto another to change their places; right-click to choose what it holds.");
        hintLabel.setFont(juce::Font(juce::FontOptions(12.5f)));
        hintLabel.setJustificationType(juce::Justification::topLeft);
        pageLabel.setJustificationType(juce::Justification::centred);
        presetBox.addItem("Tabula Magna (NRPN; the unit sends on the next channel)", 1);
        presetBox.addItem("One NRPN both ways", 2);
        presetBox.addItem("Notes both ways (key scanners with lamps)", 3);
        presetBox.addItem("Novation Launchpad X, Mini Mk3, Pro (all of it)", 4);
        presetBox.addItem("Novation Launchpad Mk2 (all of it)", 5);
        presetBox.addItem("Novation Launchpad, Launchpad S, Mini (all of it)", 6);
        presetBox.setSelectedId(1, juce::dontSendNotification);
        presetBox.setTooltip("A Novation Launchpad is made whole: its 64 pads for the organ, the top row for <<, >>, the bank, Set, cancel and the pages, "
                             "the right column for combinations 0 to 7 - and its lamps become colours.");
        presetBox.onChange = [this]
        {
            const bool counted = presetBox.getSelectedId() < 4;   // a Launchpad has its own numbers
            for (auto* e : { &countEditor, &firstNumberEditor, &firstAddressEditor, &channelEditor }) e->setEnabled(counted);
        };
        addAndMakeVisible(lampsBox);
        label(lampsLabel, "Lamps");
        lampsBox.addItem("On / off", 1);
        lampsBox.addItem("Colours of a Novation Launchpad (Mk2, X, Mini Mk3, Pro)", 2);
        lampsBox.addItem("Colours of the first Launchpads (Launchpad, S, Mini)", 3);
        lampsBox.setTooltip("A lamp is switched on and off - or, on a Novation Launchpad, a pad shows the colour of what it holds: bright when it is on, dim when it is off, "
                            "dark when it holds nothing. The colours are those of \"Colours and messages\"; the first Launchpads have red, green and amber alone.");
        lampsBox.onChange = [this]
        {
            if (auto* p = panel()) { p->lamps = juce::jlimit(0, 2, lampsBox.getSelectedId() - 1); host().changed(); host().sendEverythingAgain(); }
        };
        for (auto* e : { &countEditor, &firstNumberEditor, &firstAddressEditor, &channelEditor }) e->setJustification(juce::Justification::centredLeft);
        countEditor.setText("40", false);
        firstNumberEditor.setText("0", false);
        firstAddressEditor.setText("1", false);
        channelEditor.setText("1", false);
        firstAddressEditor.setTooltip("The display address of the first new position (1 = the first display); 0 = the positions have no displays.");
        makeButton.setButtonText("Add them");
        makeButton.setTooltip("Adds that many positions with numbers and display addresses rising by one.");
        removeAllButton.setButtonText("Remove all");
        removeAllButton.setTooltip("Removes every position of this panel.");
        learnRowButton.setButtonText("Learn in a row");
        learnRowButton.setTooltip("Press the panel's switches one after another: each press becomes the next position's message, from the chosen position on. Click again to end.");
        automaticButton.setButtonText("Automatic order");
        automaticButton.setTooltip("Drops your own order of this organ on this panel: the positions fill themselves from the grid again.");
        pageDown.setButtonText("<");
        pageUp.setButtonText(">");
        pageDown.setTooltip("The previous page of this panel (an organ with more than the panel holds is shown in pages).");
        pageUp.setTooltip("The next page of this panel.");
        momentaryToggle.setButtonText("Sends presses only (each press flips)");
        momentaryToggle.setTooltip("For a push button that sends the same message at every press: a press switches on, the next one off.");
        learnButton.setButtonText("Learn");
        learnButton.setTooltip("Press the switch on the panel: its message becomes this position's.");
        removePosition.setButtonText("Remove position");
        gridView.setViewedComponent(&grid, false);
        gridView.setScrollBarsShown(true, false);
        for (auto& id : roleIds()) roleBox.addItem(roleLabel(id), roleBox.getNumItems() + 1);
        makeButton.onClick = [this]
        {
            if (auto* p = panel())
            {
                MidiPanelHost::makePositions(*p, presetBox.getSelectedId() - 1, juce::jlimit(1, 512, countEditor.getText().getIntValue()),
                    juce::jmax(0, firstNumberEditor.getText().getIntValue()), juce::jmax(0, firstAddressEditor.getText().getIntValue()),
                    juce::jlimit(1, 16, channelEditor.getText().getIntValue()));
                p->organs.clear();   // the places changed: an own order of before no longer fits
                host().changed();
                refresh(); resized();
            }
        };
        removeAllButton.onClick = [this] { if (auto* p = panel()) { host().endLearning(); p->positions.clear(); p->organs.clear(); selected = -1; host().changed(); refresh(); resized(); } };
        learnRowButton.onClick = [this] { toggleLearning(true); };
        learnButton.onClick = [this] { toggleLearning(false); };
        automaticButton.onClick = [this] { if (auto* p = panel()) host().automaticOrder(*p); };
        pageDown.onClick = [this] { if (auto* p = panel()) host().turnPage(*p, -1); };
        pageUp.onClick = [this] { if (auto* p = panel()) host().turnPage(*p, 1); };
        roleBox.onChange = [this] { if (auto* q = position()) { q->role = roleIds()[roleBox.getSelectedItemIndex()]; panel()->organs.clear(); host().changed(); } };
        commit(inEditor, [this](const juce::String& text)
        {
            if (auto* q = position())
            {
                const bool same = q->out == q->in || q->out.kind == MidiPanel::Msg::none;
                q->in = MidiPanel::Msg::parse(text);
                if (same) q->out = q->in;
            }
        });
        commit(outEditor, [this](const juce::String& text) { if (auto* q = position()) q->out = MidiPanel::Msg::parse(text); });
        commit(addressEditor, [this](const juce::String& text) { if (auto* q = position()) q->address = juce::jlimit(0, 16384, text.getIntValue()); });
        momentaryToggle.onClick = [this] { if (auto* q = position()) { q->momentary = momentaryToggle.getToggleState(); host().changed(); } };
        removePosition.onClick = [this]
        {
            if (auto* p = panel())
                if (selected >= 0 && selected < (int) p->positions.size())
                {
                    host().endLearning();
                    p->positions.erase(p->positions.begin() + selected);
                    p->organs.clear();
                    selected = juce::jmin(selected, (int) p->positions.size() - 1);
                    host().changed();
                    refresh(); resized();
                }
        };

        // --- displays and values
        for (auto* c : std::initializer_list<juce::Component*>{ &rowsView, &addDisplay, &addValue }) addAndMakeVisible(*c);
        label(displaysTitle, "Displays: an address and two lines of sixteen characters. A line shows one thing - or, with more added by its \"+\", the one of them that changed last "
                             "(Swell I and Swell II on one line). \"Text\" stands before the value, or is the fixed text.");
        label(valuesTitle, "Numbers instead of text, for hardware without a text display - a row of lamps, a motor fader, a number display: the value goes out as a MIDI number "
                           "(\"It is sent as\": cc 16 1), and a pedal or a fader of the panel may set it (\"The panel sets it by\").");
        displaysTitle.setJustificationType(juce::Justification::topLeft);
        valuesTitle.setJustificationType(juce::Justification::topLeft);
        rowsView.setViewedComponent(&rowsHolder, false);
        rowsView.setScrollBarsShown(true, false);
        addDisplay.setButtonText("Add display");
        addValue.setButtonText("Add value");
        addDisplay.onClick = [this]
        {
            if (auto* p = panel())
            {
                MidiPanel::Display d;
                int address = 0;
                for (auto& q : p->positions) address = juce::jmax(address, q.address);
                for (auto& e : p->displays) address = juce::jmax(address, e.address);
                d.address = address + 1;
                d.line1.item = "organStatus";
                p->displays.push_back(d);
                host().changed();
                rebuildRows(); resized();
            }
        };
        addValue.onClick = [this] { if (auto* p = panel()) { p->values.push_back({}); host().changed(); rebuildRows(); resized(); } };

        // --- colours and messages
        for (int i = 0; i < 13; ++i)
        {
            auto* box = colourBoxes.add(new juce::ComboBox());
            auto* l = colourLabels.add(new juce::Label());
            addAndMakeVisible(*box);
            label(*l, i < 8 ? "Stops of " + MidiPanel::divisionNumeral(i) : i == 8 ? juce::String("Couplers") : i == 9 ? juce::String("Tremulants")
                    : i == 10 ? juce::String("Noises") : i == 11 ? juce::String("Combinations and other buttons") : juce::String("A thing that is on"));
            for (int c = 0; c < 8; ++c) box->addItem(i == 12 && c == 0 ? juce::String("its own colour") : MidiPanel::colourNames()[c], c + 1);
            box->onChange = [this, i, box]
            {
                auto& colours = host().colours;
                const int code = box->getSelectedId() - 1;
                if (i < 8) colours.divisions[i] = code;
                else if (i == 8) colours.couplers = code;
                else if (i == 9) colours.tremulants = code;
                else if (i == 10) colours.noises = code;
                else if (i == 11) colours.buttons = code;
                else colours.on = code;
                host().changed();
            };
        }
        label(coloursTitle, "The colour sent with a name (the eight colours of the display messages). They hold for every panel.");
        label(readyLabel, "When everything is ready (the organ loaded, the audio running), send");
        label(endLabel, "Before the organ or the program goes, send - as the very first thing");
        label(messagesHint, "Raw messages in hex, separated by commas - for hardware that switches amplifiers and does not know the status "
                            "message \"everything ready\" (F0 7D 1B 26 01 F7 ready, F0 7D 1B 26 00 F7 not ready; sent with \"Status messages\"). Example: 90 7F 7F");
        messagesHint.setFont(juce::Font(juce::FontOptions(12.5f)));
        messagesHint.setJustificationType(juce::Justification::topLeft);
        addAndMakeVisible(readyEditor);
        addAndMakeVisible(endEditor);
        commit(readyEditor, [this](const juce::String& text) { if (auto* p = panel()) p->readyHex = text.trim(); });
        commit(endEditor, [this](const juce::String& text) { if (auto* p = panel()) p->endHex = text.trim(); });

        getProperties().set("manualChapter", "MIDI panels");
        current = host().panels.empty() ? -1 : 0;
        rebuildRows();
        refresh();
        setSize(1180, 760);
        startTimerHz(8);
    }

    ~MidiPanelContent() override { host().endLearning(); }

    //==========================================================================
    MidiPanelHost& host() const { return *owner.midiPanel; }
    MidiPanel::Panel* panel() const { return current >= 0 && current < (int) host().panels.size() ? &host().panels[(size_t) current] : nullptr; }
    MidiPanel::Position* position() const
    {
        auto* p = panel();
        return p != nullptr && selected >= 0 && selected < (int) p->positions.size() ? &p->positions[(size_t) selected] : nullptr;
    }

    void select(int index) { if (index != selected) { selected = index; refresh(); grid.repaint(); } }
    void swap(int from, int to) { if (auto* p = panel()) host().swapContents(*p, from, to); }

    void contentMenu(int index)
    {
        auto* p = panel();
        if (p == nullptr || index < 0 || index >= (int) p->positions.size() || !p->positions[(size_t) index].isFree()) return;
        juce::PopupMenu menu, byDivision[8], couplers, tremulants, noises;
        const auto& items = host().currentItems();
        for (int i = 0; i < (int) items.size(); ++i)
        {
            const auto& item = items[(size_t) i];
            auto& target = item.kind == 1 ? couplers : item.kind == 2 ? tremulants : item.kind == 3 ? noises : byDivision[juce::jlimit(0, 7, item.division)];
            target.addItem(100 + i, item.caption);
        }
        menu.addItem(1, "Empty this position");
        menu.addSeparator();
        for (int d = 0; d < 8; ++d) if (byDivision[d].getNumItems() > 0) menu.addSubMenu("Stops of " + MidiPanel::divisionNumeral(d), byDivision[d]);
        if (couplers.getNumItems() > 0) menu.addSubMenu("Couplers", couplers);
        if (tremulants.getNumItems() > 0) menu.addSubMenu("Tremulants", tremulants);
        if (noises.getNumItems() > 0) menu.addSubMenu("Noises", noises);
        juce::Component::SafePointer<MidiPanelContent> safe(this);
        const int panelIndex = current;
        menu.showMenuAsync(juce::PopupMenu::Options(), [safe, index, panelIndex](int chosen)
        {
            if (safe == nullptr || chosen == 0 || safe->current != panelIndex) return;
            auto* p = safe->panel();
            if (p == nullptr) return;
            const auto& items = safe->host().currentItems();
            if (chosen == 1) safe->host().setContent(*p, index, {});
            else if (chosen - 100 < (int) items.size()) safe->host().setContent(*p, index, items[(size_t) (chosen - 100)].key);
        });
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(12);
        auto row = area.removeFromTop(28);
        panelLabel.setBounds(row.removeFromLeft(46));
        panelBox.setBounds(row.removeFromLeft(190)); row.removeFromLeft(6);
        addPanel.setBounds(row.removeFromLeft(90)); row.removeFromLeft(6);
        removePanel.setBounds(row.removeFromLeft(76)); row.removeFromLeft(16);
        nameLabel.setBounds(row.removeFromLeft(44));
        nameEditor.setBounds(row.removeFromLeft(150)); row.removeFromLeft(16);
        inLabel.setBounds(row.removeFromLeft(54));
        inBox.setBounds(row.removeFromLeft(190)); row.removeFromLeft(16);
        outLabel.setBounds(row.removeFromLeft(62));
        outBox.setBounds(row.removeFromLeft(190));
        area.removeFromTop(8);
        row = area.removeFromTop(26);
        labelsToggle.setBounds(row.removeFromLeft(250));
        statusToggle.setBounds(row.removeFromLeft(220));
        dinToggle.setBounds(row.removeFromLeft(150));
        clearToggle.setBounds(row.removeFromLeft(190));
        monitorButton.setBounds(row.removeFromRight(110)); row.removeFromRight(6);
        sendAll.setBounds(row.removeFromRight(170));
        area.removeFromTop(4);
        stateLabel.setBounds(area.removeFromTop(22));
        area.removeFromTop(6);
        row = area.removeFromTop(30);
        tabPositions.setBounds(row.removeFromLeft(110)); row.removeFromLeft(4);
        tabDisplays.setBounds(row.removeFromLeft(170)); row.removeFromLeft(4);
        tabColours.setBounds(row.removeFromLeft(180));
        int n = 0;
        for (auto* t : { &tabPositions, &tabDisplays, &tabColours })
        {
            const bool on = tab == n++;
            t->setColour(juce::TextButton::buttonColourId, on ? onColour() : getLookAndFeel().findColour(juce::TextButton::buttonColourId));
            t->setColour(juce::TextButton::textColourOffId, on ? juce::Colours::black : juce::Colours::white);
        }
        area.removeFromTop(10);

        const bool has = panel() != nullptr;
        const bool positionsTab = has && tab == 0, displaysTab = has && tab == 1, coloursTab = tab == 2;
        for (auto* c : std::initializer_list<juce::Component*>{ &makeLabel, &presetBox, &countLabel, &countEditor, &firstNumberLabel, &firstNumberEditor, &firstAddressLabel,
                &firstAddressEditor, &channelLabel, &channelEditor, &makeButton, &removeAllButton, &learnRowButton, &automaticButton, &pageDown, &pageLabel, &pageUp,
                &gridView, &positionTitle, &roleLabel_, &roleBox, &inLabel2, &inEditor, &outLabel2, &outEditor, &addressLabel, &addressEditor, &momentaryToggle,
                &learnButton, &removePosition, &hintLabel, &lampsLabel, &lampsBox })
            c->setVisible(positionsTab);
        for (auto* c : std::initializer_list<juce::Component*>{ &rowsView, &addDisplay, &addValue, &displaysTitle, &valuesTitle }) c->setVisible(displaysTab);
        for (auto* c : colourBoxes) c->setVisible(coloursTab);
        for (auto* c : colourLabels) c->setVisible(coloursTab);
        for (auto* c : std::initializer_list<juce::Component*>{ &coloursTitle, &readyLabel, &readyEditor, &endLabel, &endEditor, &messagesHint }) c->setVisible(coloursTab);
        readyLabel.setVisible(coloursTab && has); readyEditor.setVisible(coloursTab && has);
        endLabel.setVisible(coloursTab && has); endEditor.setVisible(coloursTab && has); messagesHint.setVisible(coloursTab && has);

        if (positionsTab)
        {
            row = area.removeFromTop(28);
            makeLabel.setBounds(row.removeFromLeft(96));
            presetBox.setBounds(row.removeFromLeft(330)); row.removeFromLeft(10);
            countLabel.setBounds(row.removeFromLeft(46)); countEditor.setBounds(row.removeFromLeft(48)); row.removeFromLeft(10);
            firstNumberLabel.setBounds(row.removeFromLeft(88)); firstNumberEditor.setBounds(row.removeFromLeft(56)); row.removeFromLeft(10);
            firstAddressLabel.setBounds(row.removeFromLeft(86)); firstAddressEditor.setBounds(row.removeFromLeft(56)); row.removeFromLeft(10);
            channelLabel.setBounds(row.removeFromLeft(60)); channelEditor.setBounds(row.removeFromLeft(40)); row.removeFromLeft(10);
            makeButton.setBounds(row.removeFromLeft(90)); row.removeFromLeft(6);
            removeAllButton.setBounds(row.removeFromLeft(90));
            area.removeFromTop(8);
            row = area.removeFromTop(28);
            learnRowButton.setBounds(row.removeFromLeft(120)); row.removeFromLeft(6);
            automaticButton.setBounds(row.removeFromLeft(130)); row.removeFromLeft(20);
            pageDown.setBounds(row.removeFromLeft(34));
            pageLabel.setBounds(row.removeFromLeft(110));
            pageUp.setBounds(row.removeFromLeft(34));
            lampsBox.setBounds(row.removeFromRight(400));
            lampsLabel.setBounds(row.removeFromRight(56));
            area.removeFromTop(8);
            auto side = area.removeFromRight(300);
            area.removeFromRight(12);
            gridView.setBounds(area);
            const int inner = area.getWidth() - gridView.getScrollBarThickness() - 2;
            grid.setSize(inner, grid.heightFor(panel() != nullptr ? (int) panel()->positions.size() : 0, inner));
            positionTitle.setBounds(side.removeFromTop(24));
            side.removeFromTop(4);
            auto field = [&side](juce::Label& l, juce::Component& c)
            {
                l.setBounds(side.removeFromTop(20));
                c.setBounds(side.removeFromTop(28));
                side.removeFromTop(6);
            };
            field(roleLabel_, roleBox);
            field(inLabel2, inEditor);
            field(outLabel2, outEditor);
            field(addressLabel, addressEditor);
            momentaryToggle.setBounds(side.removeFromTop(26));
            side.removeFromTop(8);
            auto buttons = side.removeFromTop(30);
            learnButton.setBounds(buttons.removeFromLeft(100)); buttons.removeFromLeft(8);
            removePosition.setBounds(buttons.removeFromLeft(150));
            side.removeFromTop(12);
            hintLabel.setBounds(side);
        }
        else if (displaysTab)
        {
            auto bottom = area.removeFromBottom(30);
            addDisplay.setBounds(bottom.removeFromLeft(120)); bottom.removeFromLeft(8);
            addValue.setBounds(bottom.removeFromLeft(110));
            area.removeFromBottom(8);
            rowsView.setBounds(area);
            const int inner = area.getWidth() - rowsView.getScrollBarThickness() - 2;
            int y = 0;
            displaysTitle.setBounds(0, 0, 0, 0);
            rowsHolder.addAndMakeVisible(displaysTitle);
            displaysTitle.setBounds(0, y, inner, 40); y += 44;
            rowsHolder.addAndMakeVisible(displayTitles);
            displayTitles.setVisible(!displayRows.isEmpty());
            if (!displayRows.isEmpty()) { displayTitles.setBounds(0, y, inner, 20); y += 22; }
            for (auto* r : displayRows) { r->setBounds(0, y, inner, r->wantedHeight()); y += r->wantedHeight() + 6; }
            y += 18;
            rowsHolder.addAndMakeVisible(valuesTitle);
            valuesTitle.setBounds(0, y, inner, 40); y += 44;
            valueTitles.forValues = true;
            rowsHolder.addAndMakeVisible(valueTitles);
            valueTitles.setVisible(!valueRows.isEmpty());
            if (!valueRows.isEmpty()) { valueTitles.setBounds(0, y, inner, 20); y += 22; }
            for (auto* r : valueRows) { r->setBounds(0, y, inner, 28); y += 34; }
            rowsHolder.setSize(inner, y + 8);
        }
        else if (coloursTab)
        {
            coloursTitle.setBounds(area.removeFromTop(24));
            area.removeFromTop(6);
            auto left = area.removeFromLeft(430);
            for (int i = 0; i < colourBoxes.size(); ++i)
            {
                auto r = left.removeFromTop(28);
                colourLabels[i]->setBounds(r.removeFromLeft(240));
                colourBoxes[i]->setBounds(r.removeFromLeft(150));
                left.removeFromTop(i == 7 || i == 11 ? 12 : 4);
            }
            area.removeFromLeft(30);
            readyLabel.setBounds(area.removeFromTop(22));
            readyEditor.setBounds(area.removeFromTop(28).withTrimmedRight(40));
            area.removeFromTop(12);
            endLabel.setBounds(area.removeFromTop(22));
            endEditor.setBounds(area.removeFromTop(28).withTrimmedRight(40));
            area.removeFromTop(12);
            messagesHint.setBounds(area.removeFromTop(70).withTrimmedRight(40));
        }
    }

private:
    // an editor whose text is taken at Enter and when it loses the focus
    void commit(juce::TextEditor& editor, std::function<void(const juce::String&)> apply)
    {
        auto take = [this, &editor, apply]
        {
            const auto text = editor.getText();
            if (editor.getProperties()["taken"].toString() == text) return;
            editor.getProperties().set("taken", text);
            apply(text);
            host().changed();
        };
        editor.onReturnKey = take;
        editor.onFocusLost = take;
        editor.setJustification(juce::Justification::centredLeft);
    }

    static void setEditor(juce::TextEditor& editor, const juce::String& text)
    {
        if (editor.hasKeyboardFocus(true)) return;   // never under the user's hands
        editor.getProperties().set("taken", text);
        if (editor.getText() != text) editor.setText(text, false);
    }

    void toggleLearning(bool inARow)
    {
        int at = 0;
        if (host().isLearning(at) && learningHere) { host().endLearning(); learningHere = false; refresh(); return; }
        auto* p = panel();
        if (p == nullptr || p->positions.empty()) return;
        if (p->inName.isEmpty()) { stateLabel.setText("Choose the panel's MIDI in first: the learning listens to it.", juce::dontSendNotification); return; }
        host().beginLearning(current, juce::jmax(0, selected), inARow);
        learningHere = true;
        refresh();
    }

    void rebuildRows()
    {
        displayRows.clear();
        valueRows.clear();
        auto* p = panel();
        if (p == nullptr) return;
        auto divisions = [](juce::ComboBox& box) { for (int d = 0; d < 8; ++d) box.addItem(MidiPanel::divisionNumeral(d), d + 1); };
        for (int i = 0; i < (int) p->displays.size(); ++i)
        {
            auto* row = displayRows.add(new DisplayRow());
            rowsHolder.addAndMakeVisible(row);
            for (auto* c : std::initializer_list<juce::Component*>{ &row->address, &row->colour, &row->item1, &row->text1, &row->division1, &row->item2, &row->text2, &row->division2, &row->remove })
                row->addAndMakeVisible(*c);
            row->address.setTooltip("The display's address (1 = the first display).");
            row->text1.setTooltip("The text before the value, or the fixed text.");
            row->text2.setTooltip("The text before the value, or the fixed text.");
            row->division1.setTooltip("The division of a swell.");
            row->division2.setTooltip("The division of a swell.");
            for (int c = 0; c < 8; ++c) row->colour.addItem(MidiPanel::colourNames()[c], c + 1);
            for (auto& item : lineItems()) { row->item1.addItem(item.label, row->item1.getNumItems() + 1); row->item2.addItem(item.label, row->item2.getNumItems() + 1); }
            divisions(row->division1);
            divisions(row->division2);
            auto display = [this, i]() -> MidiPanel::Display* { auto* q = panel(); return q != nullptr && i < (int) q->displays.size() ? &q->displays[(size_t) i] : nullptr; };
            commit(row->address, [display](const juce::String& text) { if (auto* d = display()) d->address = juce::jlimit(0, 16384, text.getIntValue()); });
            commit(row->text1, [display](const juce::String& text) { if (auto* d = display()) d->line1.text = text; });
            commit(row->text2, [display](const juce::String& text) { if (auto* d = display()) d->line2.text = text; });
            row->colour.onChange = [this, display, row] { if (auto* d = display()) { d->colour = row->colour.getSelectedId() - 1; host().changed(); } };
            row->item1.onChange = [this, display, row] { if (auto* d = display()) { d->line1.item = lineItems()[(size_t) juce::jmax(0, row->item1.getSelectedItemIndex())].id; host().changed(); } };
            row->item2.onChange = [this, display, row] { if (auto* d = display()) { d->line2.item = lineItems()[(size_t) juce::jmax(0, row->item2.getSelectedItemIndex())].id; host().changed(); } };
            row->division1.onChange = [this, display, row] { if (auto* d = display()) { d->line1.division = row->division1.getSelectedId() - 1; host().changed(); } };
            row->division2.onChange = [this, display, row] { if (auto* d = display()) { d->line2.division = row->division2.getSelectedId() - 1; host().changed(); } };
            // A line with several things shows the one that changed last: "+" adds one under the line's first.
            for (int second = 0; second < 2; ++second)
            {
                auto lineOf = [this, i, second]() -> MidiPanel::Line*
                {
                    auto* q = panel();
                    if (q == nullptr || i >= (int) q->displays.size()) return nullptr;
                    return second != 0 ? &q->displays[(size_t) i].line2 : &q->displays[(size_t) i].line1;
                };
                auto& plus = second != 0 ? row->more2 : row->more1;
                row->addAndMakeVisible(plus);
                plus.getProperties().set("testName", "more " + juce::String(i + 1) + " " + juce::String(second + 1));   // ORGAN_TEST_MOUSE
                plus.setTooltip("Another thing for this line. A line with several shows the one that changed last - Swell I and Swell II on one line, the crescendo and the combination on another.");
                plus.onClick = [this, lineOf]
                {
                    juce::Component::SafePointer<MidiPanelContent> safe(this);
                    juce::MessageManager::callAsync([safe, lineOf]
                    {
                        if (safe == nullptr) return;
                        auto* line = lineOf();
                        if (line == nullptr || line->more.size() >= 8) return;
                        MidiPanel::LineItem part;
                        const auto& last = line->more.empty() ? static_cast<const MidiPanel::LineItem&>(*line) : line->more.back();
                        if (last.item.startsWith("swell")) { part.item = last.item; part.division = juce::jmin(7, last.division + 1); }   // Swell I -> Swell II
                        else part.item = last.item == "crescendoPercent" ? "combinationNumber" : "crescendoPercent";
                        line->more.push_back(part);
                        safe->host().changed(); safe->rebuildRows(); safe->refresh(); safe->resized();
                    });
                };
                auto* line = lineOf();
                auto& list = second != 0 ? row->mores2 : row->mores1;
                for (int k = 0; line != nullptr && k < (int) line->more.size(); ++k)
                {
                    auto* m = list.add(new DisplayRow::More());
                    row->addAndMakeVisible(m);
                    for (auto& item : lineItems()) m->item.addItem(item.label, m->item.getNumItems() + 1);
                    divisions(m->division);
                    m->item.setTooltip("Also shown on this line: the line shows the one of its things that changed last.");
                    m->text.setTooltip("The text before the value, or the fixed text.");
                    m->division.setTooltip("The division of a swell.");
                    m->remove.setTooltip("Takes this one out of the line.");
                    auto part = [lineOf, k]() -> MidiPanel::LineItem* { auto* l = lineOf(); return l != nullptr && k < (int) l->more.size() ? &l->more[(size_t) k] : nullptr; };
                    commit(m->text, [part](const juce::String& text) { if (auto* x = part()) x->text = text; });
                    m->item.onChange = [this, part, m] { if (auto* x = part()) { x->item = lineItems()[(size_t) juce::jmax(0, m->item.getSelectedItemIndex())].id; host().changed(); } };
                    m->division.onChange = [this, part, m] { if (auto* x = part()) { x->division = m->division.getSelectedId() - 1; host().changed(); } };
                    m->remove.onClick = [this, lineOf, k]
                    {
                        juce::Component::SafePointer<MidiPanelContent> safe(this);
                        juce::MessageManager::callAsync([safe, lineOf, k]
                        {
                            if (safe == nullptr) return;
                            auto* l = lineOf();
                            if (l == nullptr || k >= (int) l->more.size()) return;
                            l->more.erase(l->more.begin() + k);
                            safe->host().changed(); safe->rebuildRows(); safe->refresh(); safe->resized();
                        });
                    };
                }
            }
            row->remove.onClick = [this, i]
            {
                juce::Component::SafePointer<MidiPanelContent> safe(this);
                juce::MessageManager::callAsync([safe, i]
                {
                    if (safe == nullptr) return;
                    if (auto* q = safe->panel()) if (i < (int) q->displays.size()) { q->displays.erase(q->displays.begin() + i); safe->host().changed(); safe->rebuildRows(); safe->refresh(); safe->resized(); }
                });
            };
        }
        for (int i = 0; i < (int) p->values.size(); ++i)
        {
            auto* row = valueRows.add(new ValueRow());
            rowsHolder.addAndMakeVisible(row);
            for (auto* c : std::initializer_list<juce::Component*>{ &row->item, &row->division, &row->out, &row->in, &row->remove }) row->addAndMakeVisible(*c);
            for (auto& item : valueItems()) row->item.addItem(item.label, row->item.getNumItems() + 1);
            divisions(row->division);
            row->out.setTooltip("What is sent when the value changes: cc <channel> <number>, nrpn <channel> <number> (fourteen bits), or pc <channel> 0 for a number as a program change.");
            row->in.setTooltip("What the panel sends to set the value (a pedal, a fader): cc or nrpn; - for none.");
            row->out.setTextToShowWhenEmpty("sends: cc 16 1", juce::Colours::grey);
            row->in.setTextToShowWhenEmpty("follows: cc 16 1", juce::Colours::grey);
            auto value = [this, i]() -> MidiPanel::Value* { auto* q = panel(); return q != nullptr && i < (int) q->values.size() ? &q->values[(size_t) i] : nullptr; };
            commit(row->out, [value](const juce::String& text) { if (auto* v = value()) v->out = MidiPanel::Msg::parse(text); });
            commit(row->in, [value](const juce::String& text) { if (auto* v = value()) v->in = MidiPanel::Msg::parse(text); });
            row->item.onChange = [this, value, row] { if (auto* v = value()) { v->item = valueItems()[(size_t) juce::jmax(0, row->item.getSelectedItemIndex())].id; host().changed(); } };
            row->division.onChange = [this, value, row] { if (auto* v = value()) { v->division = row->division.getSelectedId() - 1; host().changed(); } };
            row->remove.onClick = [this, i]
            {
                juce::Component::SafePointer<MidiPanelContent> safe(this);
                juce::MessageManager::callAsync([safe, i]
                {
                    if (safe == nullptr) return;
                    if (auto* q = safe->panel()) if (i < (int) q->values.size()) { q->values.erase(q->values.begin() + i); safe->host().changed(); safe->rebuildRows(); safe->refresh(); safe->resized(); }
                });
            };
        }
    }

    static int indexOfChoice(const std::vector<Choice>& list, const juce::String& id)
    {
        for (int i = 0; i < (int) list.size(); ++i) if (id == list[(size_t) i].id) return i;
        return 0;
    }

    // every control from the model (never an editor that has the focus)
    void refresh()
    {
        auto& h = host();
        shownVersion = h.version;
        juce::StringArray names;
        for (auto& p : h.panels) names.add(p.name);
        if (names != shownPanelNames)
        {
            shownPanelNames = names;
            panelBox.clear(juce::dontSendNotification);
            for (int i = 0; i < names.size(); ++i) panelBox.addItem(names[i], i + 1);
        }
        if (current >= (int) h.panels.size()) current = (int) h.panels.size() - 1;
        if (current < 0 && !h.panels.empty()) current = 0;
        panelBox.setSelectedItemIndex(current, juce::dontSendNotification);
        auto* p = panel();
        const bool has = p != nullptr;
        for (auto* c : std::initializer_list<juce::Component*>{ &removePanel, &nameEditor, &inBox, &outBox, &labelsToggle, &statusToggle, &dinToggle, &clearToggle })
            c->setEnabled(has);
        auto fillPorts = [](juce::ComboBox& box, const juce::StringArray& ports, const juce::String& wanted)
        {
            juce::StringArray items{ "(none)" };
            items.addArray(ports);
            if (wanted.isNotEmpty() && !ports.contains(wanted)) items.add(wanted);   // a port that is not there now keeps its name
            juce::StringArray now;
            for (int i = 0; i < box.getNumItems(); ++i) now.add(box.getItemText(i));
            if (now != items) { box.clear(juce::dontSendNotification); for (int i = 0; i < items.size(); ++i) box.addItem(items[i], i + 1); }
            box.setSelectedItemIndex(wanted.isEmpty() ? 0 : items.indexOf(wanted), juce::dontSendNotification);
        };
        fillPorts(inBox, h.inputNames, has ? p->inName : juce::String());
        fillPorts(outBox, h.outputNames, has ? p->outName : juce::String());
        setEditor(nameEditor, has ? p->name : juce::String());
        labelsToggle.setToggleState(has && p->labels, juce::dontSendNotification);
        statusToggle.setToggleState(has && p->status, juce::dontSendNotification);
        dinToggle.setToggleState(has && p->dinSpeed, juce::dontSendNotification);
        clearToggle.setToggleState(has && p->clearFirst, juce::dontSendNotification);
        lampsBox.setSelectedId(has ? p->lamps + 1 : 1, juce::dontSendNotification);
        int learningAt = 0;
        const bool learning = h.isLearning(learningAt) && learningHere;
        if (!h.isLearning(learningAt)) learningHere = false;
        juce::String state;
        if (!has) state = "No panel yet. \"Add panel\" describes a piece of MIDI hardware once; every organ then fills it by itself.";
        else if (learning) state = "Learning: press the switch of position " + juce::String(learningAt + 1) + " on the panel." + (h.lastLearned.isNotEmpty() ? "   Last: " + h.lastLearned : juce::String());
        else state = (p->outName.isEmpty() ? juce::String("No MIDI out chosen: nothing is sent to this panel.")
                        : h.portOpen(*p) ? "MIDI out open." : "MIDI out \"" + p->outName + "\" is NOT there now - it is opened and everything sent when it comes.")
                   + (p->inName.isNotEmpty() && !h.inputNames.contains(p->inName) ? "   MIDI in \"" + p->inName + "\" is NOT there now." : juce::String())
                   + (h.organKey().isEmpty() ? juce::String() : "   Organ: " + owner.currentConfigurationName + (h.hasOwnOrder(*p) ? " (your own order)" : " (automatic order)"));
        stateLabel.setText(state, juce::dontSendNotification);
        stateLabel.setColour(juce::Label::textColourId, learning || (has && p->outName.isNotEmpty() && !h.portOpen(*p)) ? onColour() : juce::Colours::lightgrey);
        learnRowButton.setColour(juce::TextButton::buttonColourId, learning ? onColour() : getLookAndFeel().findColour(juce::TextButton::buttonColourId));
        learnRowButton.setColour(juce::TextButton::textColourOffId, learning ? juce::Colours::black : juce::Colours::white);

        auto* q = position();
        const bool hasPosition = q != nullptr;
        for (auto* c : std::initializer_list<juce::Component*>{ &roleBox, &inEditor, &outEditor, &addressEditor, &momentaryToggle, &learnButton, &removePosition })
            c->setEnabled(hasPosition);
        positionTitle.setText(hasPosition ? "Position " + juce::String(selected + 1) : juce::String("Click a position to set it"), juce::dontSendNotification);
        roleBox.setSelectedItemIndex(hasPosition ? juce::jmax(0, roleIds().indexOf(q->role)) : -1, juce::dontSendNotification);
        setEditor(inEditor, hasPosition ? q->in.text() : juce::String());
        setEditor(outEditor, hasPosition ? q->out.text() : juce::String());
        setEditor(addressEditor, hasPosition ? juce::String(q->address) : juce::String());
        momentaryToggle.setToggleState(hasPosition && q->momentary, juce::dontSendNotification);
        automaticButton.setEnabled(has && h.hasOwnOrder(*p));
        pageLabel.setText(has ? "Page " + juce::String(p->page + 1) + " of " + juce::String(p->pages) : juce::String(), juce::dontSendNotification);
        pageDown.setEnabled(has && p->page > 0);
        pageUp.setEnabled(has && p->page + 1 < p->pages);

        if (has)
        {
            for (int i = 0; i < displayRows.size() && i < (int) p->displays.size(); ++i)
            {
                auto* row = displayRows[i];
                const auto& d = p->displays[(size_t) i];
                setEditor(row->address, juce::String(d.address));
                setEditor(row->text1, d.line1.text);
                setEditor(row->text2, d.line2.text);
                row->colour.setSelectedId(d.colour + 1, juce::dontSendNotification);
                row->item1.setSelectedItemIndex(indexOfChoice(lineItems(), d.line1.item), juce::dontSendNotification);
                row->item2.setSelectedItemIndex(indexOfChoice(lineItems(), d.line2.item), juce::dontSendNotification);
                row->division1.setSelectedId(juce::jlimit(0, 7, d.line1.division) + 1, juce::dontSendNotification);
                row->division2.setSelectedId(juce::jlimit(0, 7, d.line2.division) + 1, juce::dontSendNotification);
                row->division1.setEnabled(d.line1.item.startsWith("swell"));
                row->division2.setEnabled(d.line2.item.startsWith("swell"));
                for (int second = 0; second < 2; ++second)
                {
                    const auto& line = second != 0 ? d.line2 : d.line1;
                    auto& list = second != 0 ? row->mores2 : row->mores1;
                    for (int k = 0; k < list.size() && k < (int) line.more.size(); ++k)
                    {
                        const auto& part = line.more[(size_t) k];
                        setEditor(list[k]->text, part.text);
                        list[k]->item.setSelectedItemIndex(indexOfChoice(lineItems(), part.item), juce::dontSendNotification);
                        list[k]->division.setSelectedId(juce::jlimit(0, 7, part.division) + 1, juce::dontSendNotification);
                        list[k]->division.setEnabled(part.item.startsWith("swell"));
                    }
                }
            }
            for (int i = 0; i < valueRows.size() && i < (int) p->values.size(); ++i)
            {
                auto* row = valueRows[i];
                const auto& v = p->values[(size_t) i];
                row->item.setSelectedItemIndex(indexOfChoice(valueItems(), v.item), juce::dontSendNotification);
                row->division.setSelectedId(juce::jlimit(0, 7, v.division) + 1, juce::dontSendNotification);
                row->division.setEnabled(v.item == "swell");
                setEditor(row->out, v.out.kind == MidiPanel::Msg::none ? juce::String() : v.out.text());
                setEditor(row->in, v.in.kind == MidiPanel::Msg::none ? juce::String() : v.in.text());
            }
            setEditor(readyEditor, p->readyHex);
            setEditor(endEditor, p->endHex);
        }
        const auto& colours = h.colours;
        for (int i = 0; i < colourBoxes.size(); ++i)
        {
            const int code = i < 8 ? colours.divisions[i] : i == 8 ? colours.couplers : i == 9 ? colours.tremulants : i == 10 ? colours.noises : i == 11 ? colours.buttons : colours.on;
            colourBoxes[i]->setSelectedId(code + 1, juce::dontSendNotification);
        }
        grid.repaint();
    }

    void timerCallback() override
    {
        if (!isShowing()) return;
        auto* p = panel();
        const bool rowsChanged = p != nullptr && (displayRows.size() != (int) p->displays.size() || valueRows.size() != (int) p->values.size());
        if (rowsChanged) { rebuildRows(); resized(); }
        int at = 0;
        const bool learning = host().isLearning(at) && learningHere;
        // the lamps and captions move with the organ: the grid is painted anew when they changed
        juce::String picture;
        if (p != nullptr)
        {
            picture << p->page << "/" << p->pages << "/" << (int) p->positions.size() << "/" << (host().portOpen(*p) ? 1 : 0);
            for (size_t i = 0; i < p->lit.size(); ++i) picture << (p->lit[i] ? '1' : '0');
            for (auto& c : p->captions) picture << c << "|";
        }
        if (host().version != shownVersion || picture != shownPicture || rowsChanged)
        {
            const bool sizeChanged = picture.upToFirstOccurrenceOf("/", false, false) != shownPicture.upToFirstOccurrenceOf("/", false, false);
            shownPicture = picture;
            refresh();
            if (sizeChanged || p == nullptr || grid.getHeight() != grid.heightFor((int) p->positions.size(), grid.getWidth())) resized();
        }
        else if (learning) grid.repaint();   // the dashes of the position being learned travel
    }

    MainComponent& owner;
    int current = -1, selected = -1, tab = 0, shownVersion = -1;
    bool learningHere = false;
    juce::String shownPicture;
    juce::StringArray shownPanelNames;

    juce::Label panelLabel, nameLabel, inLabel, outLabel, stateLabel;
    juce::ComboBox panelBox, inBox, outBox;
    juce::TextButton addPanel, removePanel, sendAll, monitorButton, tabPositions, tabDisplays, tabColours;
    juce::TextEditor nameEditor;
    juce::ToggleButton labelsToggle, statusToggle, dinToggle, clearToggle;

    juce::Label makeLabel, countLabel, firstNumberLabel, firstAddressLabel, channelLabel, pageLabel, positionTitle, roleLabel_, inLabel2, outLabel2, addressLabel, hintLabel;
    juce::ComboBox presetBox, roleBox, lampsBox;
    juce::Label lampsLabel;
    juce::TextEditor countEditor, firstNumberEditor, firstAddressEditor, channelEditor, inEditor, outEditor, addressEditor;
    juce::TextButton makeButton, removeAllButton, learnRowButton, automaticButton, pageDown, pageUp, learnButton, removePosition;
    juce::ToggleButton momentaryToggle;
    juce::Viewport gridView;
    Grid grid;

    juce::Label displaysTitle, valuesTitle;
    Titles displayTitles, valueTitles;
    juce::Viewport rowsView;
    juce::Component rowsHolder;
    juce::OwnedArray<DisplayRow> displayRows;
    juce::OwnedArray<ValueRow> valueRows;
    juce::TextButton addDisplay, addValue;

    juce::Label coloursTitle, readyLabel, endLabel, messagesHint;
    juce::OwnedArray<juce::ComboBox> colourBoxes;
    juce::OwnedArray<juce::Label> colourLabels;
    juce::TextEditor readyEditor, endEditor;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MidiPanelContent)
};
