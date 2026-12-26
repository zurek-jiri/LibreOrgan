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
public:   // 0.9.192: the lists and the colours serve the console canvas too (ConsoleCanvas.h)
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
            { "swellMoved", "Swell pedal moved last (any division)" },
            { "polyphony", "Polyphony" }, { "dsp", "DSP load" }, { "ram", "RAM" }, { "level", "Output level, bar" },
            { "recording", "Recording" }, { "messages", "Messages" }, { "lastChanged", "What changed last" }, { "page", "Page of the panel" } };
        return list;
    }

    static const std::vector<Choice>& markItems()
    {
        static const std::vector<Choice> list{ { "none", "No mark" }, { "ready", "Everything ready" }, { "recording", "Recording" }, { "set", "Set" },
                                               { "clipping", "Clipping" }, { "crescendo", "Crescendo on" }, { "loading", "Loading" }, { "messages", "Messages" },
                                               // 0.9.212: the program runs (a display's backlight), an organ is there, something needs a look
                                               { "running", "The program runs" }, { "loaded", "An organ is loaded" }, { "error", "An error waits" } };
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
        ids.add("free:couplers");
        for (int d = 0; d < 8; ++d) ids.add("free:couplers:" + juce::String(d));
        ids.addArray({ "free:tremulants", "free:noises" });
        for (int p = 0; p < 20; ++p) ids.add("piston:" + juce::String(p));      // the console's own buttons, counted from 0
        ids.addArray({ "set", "previous", "next", "bankDown", "bankUp", "tutti", "generalCancel", "handRegistration", "crescendo", "pageDown", "pageUp" });
        return ids;
    }

    // "0,1" -> "P. + I."
    static juce::String divisionsText(const juce::String& list)
    {
        juce::StringArray names;
        for (auto& d : juce::StringArray::fromTokens(list, ",", "")) names.add(MidiPanel::divisionNumeral(d.getIntValue()));
        return names.joinIntoString(" + ");
    }

    static juce::String roleLabel(const juce::String& id)
    {
        if (id == "free:all") return "Free: anything, in the grid's order";
        if (id.startsWith("free:division:")) return "Free: stops and tremulant of " + MidiPanel::divisionNumeral(id.getTrailingIntValue());
        if (id.startsWith("free:divisions:")) return "Free: stops and tremulants of " + divisionsText(id.fromLastOccurrenceOf(":", false, false));
        if (id.startsWith("free:couplers:")) return "Free: couplers of the keyboard " + MidiPanel::divisionNumeral(id.getTrailingIntValue());
        if (id == "pistons") return "Combinations 0, 1, 2 ... in their order";
        if (id.startsWith("dpistons:")) return "Divisional combinations 1, 2, 3 ... of " + MidiPanel::divisionNumeral(id.getTrailingIntValue());
        if (id.startsWith("dpiston:")) { const auto f = juce::StringArray::fromTokens(id, ":", ""); return "Combination " + juce::String(f[2].getIntValue() + 1) + " of " + MidiPanel::divisionNumeral(f[1].getIntValue()); }
        if (id == "handRegistration") return "HR (back to the hand registration)";
        if (id == "functions") return "Functions: Set, Cancel, <<, >> ... one each";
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
        if (id.startsWith("free:divisions:")) return divisionsText(id.fromLastOccurrenceOf(":", false, false));
        if (id.startsWith("free:couplers:")) return "couplers " + MidiPanel::divisionNumeral(id.getTrailingIntValue());
        if (id.startsWith("free:")) return id.fromFirstOccurrenceOf(":", false, false);
        return "fixed";
    }

    //==========================================================================
    // the picture of the panel's positions
    class Grid final : public juce::Component
    {
    public:
        explicit Grid(MidiPanelContent& contentToUse) : content(contentToUse) {}

        static constexpr int cellW = 138, cellH = 62, gap = 6, headH = 32, groupGap = 12;

        // 0.9.189 THE SWITCHES STAND IN GROUPS, as on the console: every group a heading line (its name and count, what
        // it holds, "each press flips", "Learn in a row", Rename, x) and its switches under it. Last comes what was
        // learned by a right click on the console and stands on no switch of a device (MainComponent's own bindings).
        struct Head { juce::Rectangle<int> all, holds, flips, learn, rename, remove; int count = 0; };
        std::vector<juce::Rectangle<int>> cells;        // per position
        std::vector<Head> heads;                        // per group
        juce::Rectangle<int> learnedHead;
        std::vector<juce::Rectangle<int>> learnedCells;
        std::vector<MidiPanelHost::LearnedView> learned;

        // a panel may say how many positions stand in a row (a Launchpad: eight, as on the device) - the cells narrow to fit
        int forcedColumns() const { auto* p = content.panel(); return p != nullptr ? p->columns : 0; }

        // everything laid out for a width; returns the height
        int arrange(int width)
        {
            auto* panel = content.panel();
            cells.clear(); heads.clear(); learnedCells.clear(); learned.clear(); learnedHead = {};
            if (panel == nullptr) return cellH;
            const int forced = forcedColumns();
            const int columns = forced > 0 ? forced : juce::jmax(1, (width + gap) / (cellW + gap));
            const int w = forced > 0 ? juce::jmax(60, (width - (forced - 1) * gap) / forced) : cellW;
            cells.assign(panel->positions.size(), {});
            int y = 0;
            for (int group = 0; group < (int) panel->groups.size(); ++group)
            {
                Head head;
                head.all = { 0, y, width, headH - 6 };
                auto row = head.all;
                head.remove = row.removeFromRight(26); row.removeFromRight(6);
                head.rename = row.removeFromRight(70); row.removeFromRight(6);
                head.learn = row.removeFromRight(150); row.removeFromRight(10);
                head.flips = row.removeFromRight(130); row.removeFromRight(10);
                head.holds = row.removeFromRight(juce::jlimit(120, 340, row.getWidth() - 190));
                y += headH;
                int k = 0;
                for (int i = 0; i < (int) panel->positions.size(); ++i)
                    if (panel->positions[(size_t) i].group == group)
                    {
                        cells[(size_t) i] = { (k % columns) * (w + gap), y + (k / columns) * (cellH + gap), w, cellH };
                        ++k;
                    }
                head.count = k;
                heads.push_back(head);
                y += ((k + columns - 1) / columns) * (cellH + gap) + (k == 0 ? 24 : 0) + groupGap;
            }
            for (auto& view : content.host().learnedViews()) if (!view.continuous) learned.push_back(view);
            if (!learned.empty())
            {
                learnedHead = { 0, y, width, headH - 6 };
                y += headH;
                for (int k = 0; k < (int) learned.size(); ++k)
                    learnedCells.push_back({ (k % columns) * (w + gap), y + (k / columns) * (cellH + gap), w, cellH });
                y += (((int) learned.size() + columns - 1) / columns) * (cellH + gap) + groupGap;
            }
            return juce::jmax(cellH, y);
        }

        juce::Rectangle<int> cell(int index) const { return index >= 0 && index < (int) cells.size() ? cells[(size_t) index] : juce::Rectangle<int>(); }
        int heightFor(int, int width) { return arrange(width); }

        int indexAt(juce::Point<int> p) const
        {
            for (int i = 0; i < (int) cells.size(); ++i) if (cells[(size_t) i].contains(p)) return i;
            return -1;
        }
        int headAt(juce::Point<int> p) const
        {
            for (int g = 0; g < (int) heads.size(); ++g) if (heads[(size_t) g].all.contains(p)) return g;
            return -1;
        }
        // the group a point lies in (its heading or the room under it, down to the next heading)
        int groupAt(juce::Point<int> p) const
        {
            int found = -1;
            for (int g = 0; g < (int) heads.size(); ++g) if (p.y >= heads[(size_t) g].all.getY()) found = g;
            if (!learnedHead.isEmpty() && p.y >= learnedHead.getY()) return -1;
            return found;
        }

        static juce::String holdsText(const juce::String& role) { return roleLabel(role).replace("Free: ", ""); }

        void paint(juce::Graphics& g) override
        {
            auto* panel = content.panel();
            if (panel == nullptr) return;
            arrange(getWidth());
            int learning = -1;
            const bool isLearning = content.host().isLearning(learning) && content.learningHere;
            const int learningGroup = isLearning && learning >= MidiPanelHost::learnAddBase ? learning - MidiPanelHost::learnAddBase : -1;
            auto box = [&g](juce::Rectangle<int> r, const juce::String& text, bool lit)
            {
                g.setColour(lit ? onColour() : juce::Colour(0xff263238));
                g.fillRoundedRectangle(r.toFloat(), 5.0f);
                g.setColour(lit ? juce::Colours::black : juce::Colours::white);
                g.setFont(juce::Font(juce::FontOptions(13.5f)));
                g.drawFittedText(text, r.reduced(6, 0), juce::Justification::centred, 1, 0.75f);
            };
            for (int group = 0; group < (int) heads.size() && group < (int) panel->groups.size(); ++group)
            {
                const auto& head = heads[(size_t) group];
                const auto& info = panel->groups[(size_t) group];
                g.setColour(onColour());
                g.setFont(juce::Font(juce::FontOptions(15.5f, juce::Font::bold)));
                g.drawFittedText(info.name + "   " + juce::String(head.count), head.all.withRight(head.holds.getX() - 10), juce::Justification::centredLeft, 1, 0.75f);
                box(head.holds, "holds: " + holdsText(info.role) + "   v", false);
                const auto tick = head.flips.withWidth(16).withSizeKeepingCentre(16, 16);
                g.setColour(juce::Colours::white);
                g.drawRoundedRectangle(tick.toFloat(), 3.0f, 1.2f);
                if (info.momentary)
                {
                    juce::Path check;
                    check.startNewSubPath((float) tick.getX() + 3.0f, (float) tick.getCentreY());
                    check.lineTo((float) tick.getX() + 7.0f, (float) tick.getBottom() - 4.0f);
                    check.lineTo((float) tick.getRight() - 3.0f, (float) tick.getY() + 3.0f);
                    g.strokePath(check, juce::PathStrokeType(2.0f));
                }
                g.setFont(juce::Font(juce::FontOptions(13.5f)));
                g.drawText("each press flips", head.flips.withTrimmedLeft(22), juce::Justification::centredLeft, false);
                box(head.learn, learningGroup == group ? "Press them ... (click to end)" : "Learn in a row", learningGroup == group);
                box(head.rename, "Rename", false);
                box(head.remove, "x", false);
                if (head.count == 0)
                {
                    g.setColour(juce::Colour(0xffa0a0a0));
                    g.setFont(juce::Font(juce::FontOptions(12.5f)));
                    g.drawText("No switch yet: \"Learn in a row\", then press the switches of this group one after another.", head.all.translated(0, headH - 2).withHeight(20), juce::Justification::centredLeft, true);
                }
            }
            if (!learnedHead.isEmpty())
            {
                g.setColour(onColour());
                g.setFont(juce::Font(juce::FontOptions(15.5f, juce::Font::bold)));
                g.drawText("Learned by a right click on the console   " + juce::String((int) learned.size()), learnedHead.withWidth(420), juce::Justification::centredLeft, false);
                g.setColour(juce::Colour(0xffa0a0a0));
                g.setFont(juce::Font(juce::FontOptions(12.5f)));
                g.drawText("from any device, on no switch described here - their LEDs follow too; right-click one to clear it", learnedHead.withTrimmedLeft(430), juce::Justification::centredLeft, true);
                for (int k = 0; k < (int) learned.size() && k < (int) learnedCells.size(); ++k)
                {
                    const auto& view = learned[(size_t) k];
                    const auto r = learnedCells[(size_t) k];
                    g.setColour(view.on ? onColour().withMultipliedBrightness(0.55f) : juce::Colour(0xff2b2f33));
                    g.fillRoundedRectangle(r.toFloat(), 6.0f);
                    g.setColour(view.on ? onColour() : juce::Colour(0xff5f6469));
                    g.drawRoundedRectangle(r.toFloat().reduced(0.75f), 6.0f, 1.0f);
                    g.setColour(view.there ? juce::Colours::white : juce::Colour(0xff909090));
                    g.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
                    g.drawFittedText(view.caption, r.reduced(4, 0).withHeight(20).withY(r.getY() + 19), juce::Justification::centred, 1, 0.7f);
                    g.setFont(juce::Font(juce::FontOptions(11.0f)));
                    g.setColour(juce::Colour(0xffa0a0a0));
                    g.drawText(view.device, r.reduced(5, 1), juce::Justification::topLeft, true);
                    g.drawText(view.message + (view.flips ? "  flips" : ""), r.reduced(5, 1), juce::Justification::bottomLeft, false);
                }
            }
            for (int i = 0; i < (int) panel->positions.size() && i < (int) cells.size(); ++i)
            {
                const auto& position = panel->positions[(size_t) i];
                const auto r = cell(i);
                const int clash = i < (int) panel->clash.size() ? panel->clash[(size_t) i] : 0;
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
                // a switch whose note a keyboard plays: the key plays, the switch is ignored - said in red
                if (clash > 0)
                {
                    g.setColour(juce::Colour(0xffff6464));
                    g.drawRoundedRectangle(r.toFloat().reduced(0.75f), 6.0f, 2.0f);
                    g.drawText(position.in.text() + " = key of " + MidiPanel::divisionNumeral(clash - 1), r.reduced(5, 1), juce::Justification::bottomLeft, false);
                }
                else
                {
                    g.drawText(position.in.kind == MidiPanel::Msg::none ? juce::String("not learned") : position.in.text(), r.reduced(5, 1), juce::Justification::bottomLeft, false);
                    if (!(position.out == position.in)) g.drawText("LED " + position.out.text(), r.reduced(5, 1), juce::Justification::bottomRight, false);
                }
            }
            if (dragFrom >= 0 && dragOver >= 0 && dragOver != dragFrom)
                ArrangeFrame::landingLine(g, cell(dragOver).withWidth(3).translated(-4, 0));
            else if (dragFrom >= 0 && dragOverGroup >= 0 && dragOverGroup < (int) heads.size())
                ArrangeFrame::landingLine(g, heads[(size_t) dragOverGroup].all.withHeight(3).translated(0, headH - 6));
        }

        void mouseDown(const juce::MouseEvent& event) override
        {
            dragFrom = -1;
            const auto at = event.getPosition();
            const int head = headAt(at);
            auto* panel = content.panel();
            if (head >= 0 && panel != nullptr && head < (int) panel->groups.size())
            {
                const auto& h = heads[(size_t) head];
                // every act through the message loop: it may rebuild what was clicked
                juce::Component::SafePointer<MidiPanelContent> safe(&content);
                const int act = h.holds.contains(at) ? 1 : h.flips.contains(at) ? 2 : h.learn.contains(at) ? 3 : h.rename.contains(at) ? 4 : h.remove.contains(at) ? 5 : 0;
                if (act != 0)
                    juce::MessageManager::callAsync([safe, head, act]
                    {
                        if (safe == nullptr) return;
                        if (act == 1) safe->groupRoleMenu(head);
                        else if (act == 2) safe->flipGroupMomentary(head);
                        else if (act == 3) safe->toggleGroupLearning(head);
                        else if (act == 4) safe->renameGroup(head);
                        else safe->removeGroup(head);
                    });
                return;
            }
            for (int k = 0; k < (int) learnedCells.size() && k < (int) learned.size(); ++k)
                if (learnedCells[(size_t) k].contains(at)) { content.learnedMenu(learned[(size_t) k].target, learned[(size_t) k].caption); return; }
            const int index = indexAt(at);
            content.select(index);
            if (index < 0) return;
            if (event.mods.isPopupMenu()) { content.contentMenu(index); return; }
            dragFrom = index;
        }

        void mouseDrag(const juce::MouseEvent& event) override
        {
            if (dragFrom < 0 || event.getDistanceFromDragStart() < 6) return;
            const int over = indexAt(event.getPosition());
            const int overGroup = over >= 0 ? -1 : groupAt(event.getPosition());
            if (over != dragOver || overGroup != dragOverGroup) { dragOver = over; dragOverGroup = overGroup; repaint(); }
        }

        void mouseUp(const juce::MouseEvent&) override
        {
            const int from = dragFrom, to = dragOver, toGroup = dragOverGroup;
            dragFrom = dragOver = dragOverGroup = -1;
            repaint();
            if (from >= 0 && to >= 0 && from != to) content.swap(from, to);
            else if (from >= 0 && toGroup >= 0) content.moveToGroup(from, toGroup);   // a switch dragged into another group
        }

    private:
        MidiPanelContent& content;
        int dragFrom = -1, dragOver = -1, dragOverGroup = -1;
    };

    //==========================================================================
    // one row of the displays' list / the values' list
    // The eight colours of a display message as they look on a screen
    static juce::Colour colourOfCode(int code)
    {
        static const juce::uint32 list[8] = { 0xff505050, 0xffffffff, 0xffff4a4a, 0xff00e000, 0xffffe600, 0xff5a8cff, 0xffff50ff, 0xff00e6e6 };
        return juce::Colour(list[juce::jlimit(0, 7, code)]);
    }

    // which colour setting is meant: 0-7 a division, 8 crescendo, 9 combination, 10 organ, 11 other (MidiPanel::Colours)
    static juce::String functionName(int function)
    {
        if (function < 8) return "Division " + MidiPanel::divisionNumeral(function) + " (its stops and its swell)";
        return function == 8 ? "Crescendo" : function == 9 ? "Combination and bank" : function == 10 ? "Organ name, loading, temperament, master" : "Other texts";
    }

    // The colour of a function as a dot: a click (either button) chooses it - the same setting as on "Colours and messages".
    struct ColourDot final : juce::Component, juce::SettableTooltipClient
    {
        int code = 1;
        std::function<void()> onClick;
        ColourDot() { setTooltip("The colour of this function on the displays - click to choose it (the same setting as on \"Colours and messages\")."); }
        void paint(juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat().withSizeKeepingCentre(15.0f, 15.0f);
            g.setColour(colourOfCode(code)); g.fillEllipse(r);
            g.setColour(juce::Colours::black.withAlpha(0.7f)); g.drawEllipse(r, 1.0f);
        }
        void mouseDown(const juce::MouseEvent&) override { if (onClick) onClick(); }
        void setCode(int c) { if (c != code) { code = c; repaint(); } }
    };

    // One thing a line may show: its function's colour, what, the division of a swell, the text before it, "x".
    struct ThingRow final : juce::Component
    {
        ColourDot dot;
        juce::ComboBox item, division;
        juce::TextEditor text;
        juce::TextButton remove{ "x" };
        int line = 0, index = -1;   // index -1: the line's first thing, else its place among the further ones
        ThingRow() { for (auto* c : std::initializer_list<juce::Component*>{ &dot, &item, &division, &text, &remove }) addAndMakeVisible(*c); }
        void resized() override
        {
            auto a = getLocalBounds();
            dot.setBounds(a.removeFromLeft(22)); a.removeFromLeft(2);
            remove.setBounds(a.removeFromRight(26)); a.removeFromRight(4);
            text.setBounds(a.removeFromRight(130)); a.removeFromRight(4);
            division.setBounds(a.removeFromRight(64)); a.removeFromRight(4);
            item.setBounds(a);
        }
    };

    // A display as a card: its address and kind; under "Line 1", "Line 2" ... the things each may show (a line with
    // several shows the one that changed last); at the right what the display shows now.
    struct DisplayCard final : juce::Component
    {
        static constexpr int headerHeight = 44, titleHeight = 26, thingStep = 32, previewWidth = 262;
        juce::TextEditor address;
        juce::ComboBox kind;
        juce::TextButton identify{ "Show its address" }, remove{ "x" };
        juce::OwnedArray<ThingRow> things;
        juce::OwnedArray<juce::TextButton> adds;        // one per line: "+"
        juce::OwnedArray<juce::ComboBox> markItems;     // the eight marks of a KWIKAMO
        juce::OwnedArray<juce::TextEditor> markOuts;
        int lineCount = 2;
        juce::StringArray shown;                        // what the display shows now, line by line
        int shownColour = 0;
        bool blackAndWhite = false;
        // 0.9.170 a Sowa display of the new protocol: how many lines, the size of its bars, a font size per line
        bool sowa = false;
        juce::ComboBox rows;
        juce::TextEditor barSize;
        juce::OwnedArray<juce::ComboBox> fonts;
        juce::Array<int> lineColours;                   // the colour of every line as sent (such a display only)

        int thingsOfLine(int line) const { int n = 0; for (auto* t : things) if (t->line == line) ++n; return n; }
        int linesHeight() const { int h = 0; for (int l = 0; l < lineCount; ++l) h += titleHeight + thingStep * thingsOfLine(l) + 4; return h; }
        int previewHeight() const { return lineCount > 2 ? 12 + 16 * lineCount : 70; }
        int bodyHeight() const { return juce::jmax(linesHeight(), previewHeight() + 26); }
        int marksHeight() const { return markItems.isEmpty() ? 0 : 28 + 2 * 32; }
        int wantedHeight() const { return headerHeight + bodyHeight() + marksHeight() + 10; }
        juce::Rectangle<int> previewBounds() const { return { getWidth() - 12 - previewWidth, headerHeight, previewWidth, previewHeight() }; }

        void resized() override
        {
            auto r = getLocalBounds().reduced(12, 0);
            auto head = r.removeFromTop(headerHeight).withTrimmedTop(8).withTrimmedBottom(8);
            head.removeFromLeft(66);                                             // "Display"
            address.setBounds(head.removeFromLeft(64)); head.removeFromLeft(74);   // "address"
            kind.setBounds(head.removeFromLeft(310)); head.removeFromLeft(10);
            identify.setBounds(head.removeFromLeft(150));
            remove.setBounds(head.removeFromRight(28));
            if (sowa)
            {
                head.removeFromLeft(10);
                rows.setBounds(head.removeFromLeft(90));
                head.removeFromLeft(66);                                         // "bar size"
                barSize.setBounds(head.removeFromLeft(46));
            }
            const int thingsWidth = juce::jmin(660, r.getWidth() - previewWidth - 24);
            int y = headerHeight;
            for (int l = 0; l < lineCount; ++l)
            {
                if (l < adds.size()) adds[l]->setBounds(r.getX() + 62, y + 1, 26, 24);
                if (l < fonts.size()) fonts[l]->setBounds(r.getX() + thingsWidth - 96, y + 1, 96, 24);
                y += titleHeight;
                for (auto* t : things) if (t->line == l) { t->setBounds(r.getX() + 34, y, thingsWidth - 34, 28); y += thingStep; }
                y += 4;
            }
            y = headerHeight + bodyHeight() + 28;
            for (int m = 0; m < markItems.size(); ++m)
            {
                const int x = r.getX() + (m % 4) * 276, top = y + (m / 4) * 32;
                markItems[m]->setBounds(x, top, 164, 28);
                markOuts[m]->setBounds(x + 168, top, 98, 28);
            }
        }

        void paint(juce::Graphics& g) override
        {
            g.setColour(juce::Colour(0xff343434)); g.fillRoundedRectangle(getLocalBounds().toFloat(), 8.0f);
            g.setColour(juce::Colour(0xff6e6e6e)); g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), 8.0f, 1.0f);
            const juce::Font boldFont(juce::FontOptions(16.0f, juce::Font::bold)), smallFont(juce::FontOptions(13.0f));
            g.setColour(juce::Colours::white); g.setFont(boldFont);
            g.drawText("Display", 14, 8, 64, 28, juce::Justification::centredLeft, false);
            g.setColour(juce::Colours::lightgrey); g.setFont(smallFont);
            g.drawText(lineCount > 2 && !sowa ? "first of 4" : "address", 12 + 66 + 64 + 6, 8, 68, 28, juce::Justification::centredLeft, false);
            if (sowa) g.drawText("bar size", barSize.getX() - 62, 8, 58, 28, juce::Justification::centredRight, false);
            int y = headerHeight;
            for (int l = 0; l < lineCount; ++l)
            {
                const int count = thingsOfLine(l);
                g.setColour(juce::Colours::white); g.setFont(boldFont);
                g.drawText("Line " + juce::String(l + 1), 14, y, 58, titleHeight, juce::Justification::centredLeft, false);
                if (count > 1)
                {
                    g.setColour(onColour()); g.setFont(smallFont);
                    g.drawText("shows the one that changed last", 12 + 96, y, 300, titleHeight, juce::Justification::centredLeft, false);
                }
                // the things hang on their line
                g.setColour(juce::Colours::grey.withAlpha(0.65f));
                const float x = 12.0f + 22.0f, top = (float) (y + titleHeight - 2);
                g.drawLine(x, top, x, top + (float) (thingStep * (count - 1)) + 16.0f, 1.5f);
                for (int k = 0; k < count; ++k) g.drawLine(x, top + (float) (thingStep * k) + 16.0f, x + 10.0f, top + (float) (thingStep * k) + 16.0f, 1.5f);
                y += titleHeight + thingStep * count + 4;
            }
            // what the display shows now
            const auto screen = previewBounds();
            g.setColour(juce::Colours::black); g.fillRoundedRectangle(screen.toFloat(), 6.0f);
            g.setColour(juce::Colour(0xff787878)); g.drawRoundedRectangle(screen.toFloat(), 6.0f, 1.0f);
            const bool big = lineCount <= 2;
            g.setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), big ? 22.0f : 15.0f, juce::Font::bold)));
            g.setColour(blackAndWhite ? juce::Colour(0xffebebeb) : colourOfCode(shownColour == 0 ? 1 : shownColour).withAlpha(shownColour == 0 && !blackAndWhite ? 0.35f : 1.0f));
            for (int l = 0; l < lineCount; ++l)
            {
                if (sowa) g.setColour(colourOfCode(l < lineColours.size() && lineColours[l] != 0 ? lineColours[l] : 1).withAlpha(l < lineColours.size() && lineColours[l] != 0 ? 1.0f : 0.35f));
                g.drawText(l < shown.size() ? shown[l] : juce::String(), screen.getX() + 14, screen.getY() + (big ? 8 + l * 28 : 6 + l * 16), screen.getWidth() - 20, big ? 26 : 16,
                           juce::Justification::centredLeft, false);
            }
            g.setColour(juce::Colours::lightgrey); g.setFont(smallFont);
            g.drawText("what it shows now", screen.getX(), screen.getBottom() + 2, screen.getWidth(), 20, juce::Justification::centred, false);
            if (!markItems.isEmpty())
            {
                g.setColour(juce::Colours::white); g.setFont(boldFont);
                g.drawText("Marks at its sides - each lit by a MIDI note:", 14, headerHeight + bodyHeight(), 500, 26, juce::Justification::centredLeft, false);
            }
        }
    };

    // the words over the columns of "Pedals, faders, bars", laid out by the same sums as the rows under them
    struct Titles final : juce::Component
    {
        void paint(juce::Graphics& g) override
        {
            g.setColour(juce::Colours::lightgrey);
            g.setFont(juce::Font(juce::FontOptions(13.0f)));
            auto r = getLocalBounds();
            auto word = [&g](juce::Rectangle<int> a, const char* text) { g.drawText(text, a.withTrimmedLeft(2), juce::Justification::centredLeft, false); };
            r.removeFromLeft(24);
            word(r.removeFromLeft(200), "What"); r.removeFromLeft(6);
            word(r.removeFromLeft(70), "Division"); r.removeFromLeft(12);
            word(r.removeFromLeft(150 + 200), "Shown as a number on (LED bar, digits, motor fader)");
            word(r.removeFromLeft(300), "Moved by (pedal, fader, knob)");
        }
    };

    struct ValueRow final : juce::Component
    {
        ColourDot dot;
        juce::ComboBox item, division;
        juce::TextEditor out, in;
        juce::TextButton learn{ "Learn" }, remove{ "x" };
        juce::ToggleButton inverse{ "Inverse" };   // 0.9.189: the hardware counts the other way (a pedal that sends 127 when closed)
        void resized() override
        {
            auto r = getLocalBounds();
            dot.setBounds(r.removeFromLeft(22)); r.removeFromLeft(2);
            item.setBounds(r.removeFromLeft(200)); r.removeFromLeft(6);
            division.setBounds(r.removeFromLeft(70)); r.removeFromLeft(12);
            out.setBounds(r.removeFromLeft(150)); r.removeFromLeft(200);
            in.setBounds(r.removeFromLeft(150)); r.removeFromLeft(6);
            learn.setBounds(r.removeFromLeft(84)); r.removeFromLeft(12);
            inverse.setBounds(r.removeFromLeft(90)); r.removeFromLeft(8);
            remove.setBounds(r.removeFromLeft(28));
        }
    };

    // 0.9.189: a row that only SHOWS something learned elsewhere (a swell or a slider learned by a right click on
    // the console; a division's keyboard) with what can be done about it here
    struct InfoRow final : juce::Component
    {
        juce::Label text;
        juce::ToggleButton inverse{ "Inverse" };
        juce::TextButton action;
        void resized() override
        {
            auto r = getLocalBounds();
            action.setBounds(r.removeFromRight(action.isVisible() ? 150 : 0)); r.removeFromRight(8);
            inverse.setBounds(r.removeFromRight(inverse.isVisible() ? 90 : 0)); r.removeFromRight(8);
            text.setBounds(r);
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
        // 0.9.189 (the user's console in Lomnice, and his list): the window is "MIDI hardware"; a console is made of
        // DEVICES (a MIDI in and out each: the keyboards' scanner, a Tabula Magna left and right, displays ...). The four
        // ticks (names, status messages, DIN speed, clear first) are gone: all of it is always on.
        label(panelLabel, "Device");
        label(nameLabel, "Name");
        label(inLabel, "MIDI in");
        label(outLabel, "MIDI out");
        label(stateLabel, {});
        for (auto* c : std::initializer_list<juce::Component*>{ &panelBox, &addPanel, &removePanel, &nameEditor, &inBox, &outBox,
                                                              &sendAll, &monitorButton, &tabKeyboards, &tabPositions, &tabDisplays, &tabValues, &tabColours })
            addAndMakeVisible(*c);
        addPanel.setButtonText("Add device");
        removePanel.setButtonText("Remove");
        addPanel.setTooltip("A new device: one piece of MIDI hardware of this console with its MIDI in and out - the scanner of the keyboards and switches, "
                            "a panel of tabs, a box of displays. A console may be made of several.");
        removePanel.setTooltip("Removes this device with everything set for it.");
        sendAll.setButtonText("Refresh LEDs and displays");
        sendAll.setTooltip("Every LED, name, value and display text is sent once more - for hardware that was switched on after the program. "
                           "Nothing changes on hardware that shows the right state already.");
        monitorButton.setButtonText("MIDI monitor");
        monitorButton.setTooltip("Every MIDI message in and out, with what the program did with it.");
        tabKeyboards.setButtonText("Keyboards");
        tabPositions.setButtonText("Switches");
        tabDisplays.setButtonText("Text displays");
        tabValues.setButtonText("Pedals and rollers");
        tabColours.setButtonText("Signals and colours");
        tabKeyboards.setTooltip("The manuals and the pedal: which device and channel each plays from, and its lowest and highest key.");
        tabPositions.setTooltip("Everything that is on or off: stop tabs, coupler buttons, tremulants, combination buttons, Set, Cancel ... in groups, as they stand on the console.");
        tabValues.setTooltip("Everything that is moved: swell pedals, the crescendo roller, faders and knobs - and what shows such a value as a number.");
        tabDisplays.setTooltip("Displays that show text: the organ's name, the combination, a swell's position ...");
        tabColours.setTooltip("The signal that switches the amplifiers on when everything is ready and off when the organ is unloaded or the program ends, and the colours of names and texts.");

        panelBox.onChange = [this] { current = panelBox.getSelectedItemIndex(); selected = -1; host().endLearning(); rebuildRows(); refresh(); resized(); };
        addPanel.onClick = [this]
        {
            MidiPanel::Panel p;
            p.name = "Device " + juce::String((int) host().panels.size() + 1);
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
        // a changed port is written into the log (Lomnice: whether the device was moved to another port could not be read from it)
        inBox.onChange = [this] { if (auto* p = panel()) { p->inName = inBox.getSelectedId() <= 1 ? juce::String() : inBox.getText(); CrashHandler::note("MIDI hardware \"" + p->name + "\": MIDI in set to " + (p->inName.isEmpty() ? juce::String("(none)") : p->inName)); host().changed(); } };
        outBox.onChange = [this] { if (auto* p = panel()) { p->outName = outBox.getSelectedId() <= 1 ? juce::String() : outBox.getText(); CrashHandler::note("MIDI hardware \"" + p->name + "\": MIDI out set to " + (p->outName.isEmpty() ? juce::String("(none)") : p->outName)); host().changed(); } };
        sendAll.onClick = [this]
        {
            const int open = host().sendEverythingAgain();
            told = open > 0 ? "Sent again: every LED, name and text of " + juce::String(open) + " device(s). Hardware that showed the right state already does not change."
                            : juce::String("Nothing could be sent: no device has an open MIDI out.");
            toldUntilMs = juce::Time::getMillisecondCounterHiRes() + 6000.0;
            refresh();
        };
        monitorButton.onClick = [this] { owner.showMidiMonitor(); };
        tabPositions.onClick = [this] { tab = 0; resized(); };
        tabDisplays.onClick = [this] { tab = 1; resized(); };
        tabValues.onClick = [this] { tab = 2; resized(); };
        tabColours.onClick = [this] { tab = 3; resized(); };
        tabKeyboards.onClick = [this] { tab = 4; rebuildRows(); refresh(); resized(); };

        // --- positions
        for (auto* c : std::initializer_list<juce::Component*>{ &presetBox, &countEditor, &firstNumberEditor, &firstAddressEditor, &channelEditor, &makeButton, &removeAllButton,
                                                              &newGroupButton, &blinkButton, &automaticButton, &pageDown, &pageUp, &gridView, &roleBox, &inEditor, &outEditor,
                                                              &addressEditor, &momentaryToggle, &learnButton, &removePosition })
            addAndMakeVisible(*c);
        newGroupButton.setButtonText("New group...");
        newGroupButton.setTooltip("A group = the switches that stand together on the console: the left jamb, the buttons under a manual, the general pistons. "
                                  "You name it and say what it holds; then \"Learn in a row\" and press its switches one after another.");
        newGroupButton.onClick = [this] { newGroup(); };
        blinkButton.setButtonText("Blink it");
        blinkButton.setTooltip("Lights this switch's LED for a second - which one on the console is it, and does its LED answer?");
        blinkButton.onClick = [this] { if (auto* p = panel()) host().blinkLed(*p, selected); };
        label(makeLabel, "Hardware with known numbers");
        label(countLabel, "Count");
        label(firstNumberLabel, "First number");
        label(firstAddressLabel, "First display");
        label(channelLabel, "Channel");
        label(pageLabel, {});
        label(positionTitle, {});
        label(roleLabel_, "Holds");
        label(inLabel2, "It sends");
        label(outLabel2, "Its LED follows");
        label(addressLabel, "Its display");
        label(hintLabel, {});
        hintLabel.setFont(juce::Font(juce::FontOptions(12.5f)));
        hintLabel.setJustificationType(juce::Justification::topLeft);
        pageLabel.setJustificationType(juce::Justification::centred);
        presetBox.addItem("Tabula Magna (NRPN; the unit sends on the next channel)", 1);
        presetBox.addItem("One NRPN both ways", 2);
        // 0.9.189: "Notes both ways" is gone - it gave forty switches made-up notes, and the ones never learned ate the
        // keys of a pedal on the same channel (Lomnice). A console of its own kind is LEARNED: New group, Learn in a row.
        presetBox.addItem("Novation Launchpad X, Mini Mk3, Pro (all of it)", 4);
        presetBox.addItem("Novation Launchpad Mk2 (all of it)", 5);
        presetBox.addItem("Novation Launchpad, Launchpad S, Mini (all of it)", 6);
        presetBox.setSelectedId(1, juce::dontSendNotification);
        presetBox.setTooltip("A Novation Launchpad is made whole: its 64 pads for the organ, the top row for <<, >>, the bank, Set, cancel and the pages, "
                             "the right column for combinations 0 to 7 - and its LEDs become colours.");
        presetBox.onChange = [this]
        {
            const bool counted = presetBox.getSelectedId() < 4;   // a Launchpad has its own numbers
            for (auto* e : { &countEditor, &firstNumberEditor, &firstAddressEditor, &channelEditor }) e->setEnabled(counted);
        };
        addAndMakeVisible(lampsBox);
        label(lampsLabel, "LEDs");
        lampsBox.addItem("On / off", 1);
        lampsBox.addItem("Colours of a Novation Launchpad (Mk2, X, Mini Mk3, Pro)", 2);
        lampsBox.addItem("Colours of the first Launchpads (Launchpad, S, Mini)", 3);
        lampsBox.setTooltip("An LED is switched on and off - or, on a Novation Launchpad, a pad shows the colour of what it holds: bright when it is on, dim when it is off, "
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
        makeButton.setTooltip("For hardware whose numbers are known (a Tabula Magna, a Launchpad): adds its switches as a group of its own, with numbers and display addresses rising by one. "
                              "Any other console is learned: \"New group...\", then \"Learn in a row\".");
        removeAllButton.setButtonText("Remove all");
        removeAllButton.setTooltip("Removes every switch of this device (the groups stay).");
        automaticButton.setButtonText("Automatic order");
        automaticButton.setTooltip("Drops your own order of this organ on this panel: the positions fill themselves from the grid again.");
        pageDown.setButtonText("<");
        pageUp.setButtonText(">");
        pageDown.setTooltip("The previous page of this panel (an organ with more than the panel holds is shown in pages).");
        pageUp.setTooltip("The next page of this panel.");
        momentaryToggle.setButtonText("Each press flips (it sends presses only)");
        momentaryToggle.setTooltip("For a push button that sends the same message at every press: a press switches on, the next one off. "
                                   "The tick in a group's heading sets it for the whole group - a console has one kind of switch.");
        learnButton.setButtonText("Learn");
        learnButton.setTooltip("Press the switch on the console: its message becomes this switch's.");
        removePosition.setButtonText("Remove switch");
        gridView.setViewedComponent(&grid, false);
        gridView.setScrollBarsShown(true, false);
        for (auto& id : roleIds()) roleBox.addItem(roleLabel(id), roleBox.getNumItems() + 1);
        makeButton.onClick = [this]
        {
            if (auto* p = panel())
            {
                // the hardware's switches come as a group of their own (the first, still empty group is taken)
                int group = 0;
                bool empty = true;
                for (auto& q : p->positions) if (q.group == 0) empty = false;
                if (!empty || p->groups.empty()) { p->groups.push_back({}); group = (int) p->groups.size() - 1; }
                p->groups[(size_t) group].name = presetBox.getText().upToFirstOccurrenceOf(" (", false, false);
                {
                    MidiPanelHost::OrderKeeper keep(host());   // 0.9.213: every organ's own places stay with their switches
                    MidiPanelHost::makePositions(*p, presetBox.getSelectedId() - 1, juce::jlimit(1, 512, countEditor.getText().getIntValue()),
                        juce::jmax(0, firstNumberEditor.getText().getIntValue()), juce::jmax(0, firstAddressEditor.getText().getIntValue()),
                        juce::jlimit(1, 16, channelEditor.getText().getIntValue()), group);
                }
                host().changed();
                refresh(); resized();
            }
        };
        removeAllButton.onClick = [this] { if (auto* p = panel()) { host().endLearning(); p->positions.clear(); p->organs.clear(); selected = -1; host().changed(); refresh(); resized(); } };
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
                    host().erasePosition(*p, selected);   // every organ's own order of the other switches stays
                    selected = juce::jmin(selected, (int) p->positions.size() - 1);
                    host().changed();
                    refresh(); resized();
                }
        };

        // --- displays and values
        for (auto* c : std::initializer_list<juce::Component*>{ &rowsView, &addDisplay, &addValue, &numbersButton, &readyNow, &endNow }) addAndMakeVisible(*c);
        numbersButton.setButtonText("Show the numbers on every display");
        numbersButton.setTooltip("A display sends nothing, so it cannot be learned: this makes every display of the device read its own number (\"Display 7\") for six seconds - "
                                 "add the displays you see by those numbers. A Sowa display with the ID 00 is display 1.");
        numbersButton.onClick = [this] { if (auto* p = panel()) host().showDisplayNumbers(*p); };
        readyNow.setButtonText("Send ON now");
        endNow.setButtonText("Send OFF now");
        readyNow.setTooltip("Sends the \"everything is ready\" signal at once - do the amplifiers switch on?");
        endNow.setTooltip("Sends the signal of the unload / the end at once - do the amplifiers switch off?");
        auto sendSignal = [this](bool on)
        {
            if (auto* p = panel())
            {
                const int count = host().sendSignalNow(*p, on);
                told = count > 0 ? juce::String(count) + " message(s) sent." : juce::String("Nothing was sent: the field holds no message, or the device's MIDI out is not open.");
                toldUntilMs = juce::Time::getMillisecondCounterHiRes() + 6000.0;
                refresh();
            }
        };
        readyNow.onClick = [sendSignal] { sendSignal(true); };
        endNow.onClick = [sendSignal] { sendSignal(false); };
        label(displaysTitle, "A display shows lines of text. Under each line stands what it may show; with several things (\"+\") the line shows the one that changed last - "
                             "and the display takes that thing's colour. Click a colour dot to choose the colour of its function.");
        label(valuesTitle, "What is MOVED: swell pedals, the crescendo roller, faders, knobs. \"Learn\", then move it; tick \"Inverse\" for a pedal that sends its highest value when closed. "
                           "\"Shown as a number on\" is for an LED bar, a number display or a motor fader. Under the rows: what was learned by a right click on the console.");
        displaysTitle.setJustificationType(juce::Justification::topLeft);
        valuesTitle.setJustificationType(juce::Justification::topLeft);
        displaysTitle.setMinimumHorizontalScale(1.0f);   // two lines of the usual letters, never one squeezed line
        valuesTitle.setMinimumHorizontalScale(1.0f);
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
                d.lines[0].item = "organStatus";
                p->displays.push_back(d);
                host().changed();
                rebuildRows(); resized();
            }
        };
        addValue.onClick = [this] { if (auto* p = panel()) { p->values.push_back({}); host().changed(); rebuildRows(); resized(); } };

        // --- colours and messages
        for (int i = 0; i < 17; ++i)
        {
            auto* box = colourBoxes.add(new juce::ComboBox());
            auto* l = colourLabels.add(new juce::Label());
            addAndMakeVisible(*box);
            label(*l, i < 8 ? "Stops and swell of " + MidiPanel::divisionNumeral(i) : i == 8 ? juce::String("Couplers") : i == 9 ? juce::String("Tremulants")
                    : i == 10 ? juce::String("Noises") : i == 11 ? juce::String("Combinations and other buttons") : i == 12 ? juce::String("A thing that is on")
                    : i == 13 ? juce::String("On a display: crescendo") : i == 14 ? juce::String("On a display: combination and bank")
                    : i == 15 ? juce::String("On a display: organ, loading, master") : juce::String("On a display: other texts"));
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
                else if (i == 12) colours.on = code;
                else colours.ofFunction(8 + (i - 13)) = code;   // crescendo, combination, organ, other
                host().changed();
            };
        }
        label(coloursTitle, "The colour sent with a name or a text (the eight colours of the display messages), by function. They hold for every device; a colour dot on \"Text displays\" sets the same.");
        label(readyLabel, "Signal for the amplifiers: when everything is ready (the organ loaded, the audio running), send");
        label(endLabel, "When the organ is unloaded or the program ends, send - as the very first thing (empty: the same switch, off)");
        // 0.9.191 (the user: the message of the unload was gone from this text since 0.9.189 - needed by whoever fills the fields by hand)
        label(messagesHint, "The switch the console's relay listens to, as another organ program on this console sends it: note <channel> <number>, cc <channel> <number> "
                            "or nrpn <channel> <number> - written in the first field alone, it goes ON when everything is ready and OFF when the organ is unloaded "
                            "or the program ends. Example: note 5 99.\n"
                            "Or raw messages in hex, separated by commas, one field for each moment. Example: 94 63 7F when ready, 84 63 00 at the unload.\n"
                            "Hardware that reads status messages needs nothing here, it always gets them: F0 7D 1B 26 01 F7 when everything is ready, "
                            "F0 7D 1B 26 00 F7 (not ready) first of all when the organ is unloaded or the program ends.");
        messagesHint.setFont(juce::Font(juce::FontOptions(12.5f)));
        messagesHint.setJustificationType(juce::Justification::topLeft);
        addAndMakeVisible(readyEditor);
        addAndMakeVisible(endEditor);
        commit(readyEditor, [this](const juce::String& text) { if (auto* p = panel()) p->readyHex = text.trim(); });
        commit(endEditor, [this](const juce::String& text) { if (auto* p = panel()) p->endHex = text.trim(); });

        label(keyboardsTitle, "The manuals and the pedal. \"Learn\": press the LOWEST key of that keyboard, then its HIGHEST - the program takes the device, the channel and the compass. "
                              "The same is set in Divisions and by a right click on a division's keyboard symbol. Notes outside a keyboard's compass stay free for switches on the same channel.");
        keyboardsTitle.setJustificationType(juce::Justification::topLeft);
        keyboardsTitle.setMinimumHorizontalScale(1.0f);
        getProperties().set("manualChapter", "MIDI hardware");
        current = host().panels.empty() ? -1 : 0;
        rebuildRows();
        refresh();
        setSize(1240, 800);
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

    //==========================================================================
    // 0.9.189: the groups of switches
    void moveToGroup(int from, int group)
    {
        auto* p = panel();
        if (p != nullptr && from >= 0 && from < (int) p->positions.size() && p->positions[(size_t) from].group != group) { host().moveToGroup(*p, from, group); refresh(); resized(); }
    }

    void askText(const juce::String& title, const juce::String& message, const juce::String& initial, std::function<void(const juce::String&)> then)
    {
        auto* window = new juce::AlertWindow(title, message, juce::MessageBoxIconType::NoIcon, this);
        window->addTextEditor("text", initial);
        window->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
        window->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        juce::Component::SafePointer<MidiPanelContent> safe(this);
        window->enterModalState(true, juce::ModalCallbackFunction::create([safe, window, then](int result)
        {
            const auto text = window->getTextEditorContents("text").trim();
            if (safe != nullptr && result == 1 && text.isNotEmpty()) then(text);
        }), true);
    }

    void newGroup()
    {
        auto* p = panel();
        if (p == nullptr) return;
        askText("New group", "The switches that stand together on the console - its name (\"Left jamb\", \"Under manual II\", \"General pistons\"):",
                "Group " + juce::String((int) p->groups.size() + 1), [this](const juce::String& name)
        {
            auto* q = panel();
            if (q == nullptr) return;
            const int group = host().addGroup(*q, name, "free:all");
            refresh(); resized();
            groupRoleMenu(group);   // and what it holds, at once
        });
    }

    void groupRoleMenu(int group)
    {
        auto* p = panel();
        if (p == nullptr || group < 0 || group >= (int) p->groups.size()) return;
        const auto role = p->groups[(size_t) group].role;
        juce::StringArray divisionsNow;   // the divisions a stops group holds now
        if (role.startsWith("free:division:")) divisionsNow.add(juce::String(role.getTrailingIntValue()));
        else if (role.startsWith("free:divisions:")) divisionsNow = juce::StringArray::fromTokens(role.fromLastOccurrenceOf(":", false, false), ",", "");
        juce::PopupMenu menu, stops, couplers, divisional;
        menu.addSectionHeader("\"" + p->groups[(size_t) group].name + "\" holds");
        menu.addItem(1, "Anything, in the grid's order", true, role == "free:all");
        for (int d = 0; d < 8; ++d) stops.addItem(100 + d, MidiPanel::divisionNumeral(d), true, divisionsNow.contains(juce::String(d)));
        menu.addSubMenu("Stops and tremulants of (tick one division or several)", stops);
        couplers.addItem(200, "every keyboard", true, role == "free:couplers");
        for (int d = 0; d < 8; ++d) couplers.addItem(201 + d, "the keyboard " + MidiPanel::divisionNumeral(d) + " (the buttons under that manual)", true, role == "free:couplers:" + juce::String(d));
        menu.addSubMenu("Couplers of", couplers);
        menu.addItem(3, "Tremulants alone", true, role == "free:tremulants");
        menu.addItem(4, "Noises (blower, Zimbelstern ...)", true, role == "free:noises");
        menu.addSeparator();
        menu.addItem(5, "Combinations 0, 1, 2 ... in the switches' order", true, role == "pistons");
        for (int d = 0; d < 8; ++d) divisional.addItem(300 + d, MidiPanel::divisionNumeral(d) + " (the buttons under that manual)", true, role == "dpistons:" + juce::String(d));
        menu.addSubMenu("Divisional combinations 1, 2, 3 ... of", divisional);
        menu.addItem(6, "Functions: Set, Cancel, <<, >>, bank, HR ... (each switch its own - choose it at the right)", true, role == "functions");
        juce::Component::SafePointer<MidiPanelContent> safe(this);
        const int panelIndex = current;
        menu.showMenuAsync(juce::PopupMenu::Options(), [safe, group, panelIndex, divisionsNow](int chosen)
        {
            if (safe == nullptr || chosen == 0 || safe->current != panelIndex) return;
            auto* q = safe->panel();
            if (q == nullptr) return;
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
            else if (chosen == 3) fresh = "free:tremulants";
            else if (chosen == 4) fresh = "free:noises";
            else if (chosen == 5) fresh = "pistons";
            else if (chosen >= 300 && chosen < 308) fresh = "dpistons:" + juce::String(chosen - 300);
            else if (chosen == 6) fresh = "functions";
            if (fresh.isEmpty()) return;
            safe->host().setGroupRole(*q, group, fresh);
            safe->refresh(); safe->resized();
        });
    }

    void flipGroupMomentary(int group)
    {
        auto* p = panel();
        if (p == nullptr || group < 0 || group >= (int) p->groups.size()) return;
        host().setGroupMomentary(*p, group, !p->groups[(size_t) group].momentary);
        refresh();
    }

    void toggleGroupLearning(int group)
    {
        int at = 0;
        const bool learningThis = host().isLearning(at) && learningHere && at == MidiPanelHost::learnAddBase + group;
        host().endLearning();
        learningHere = false;
        auto* p = panel();
        if (!learningThis && p != nullptr)
        {
            if (p->inName.isEmpty()) { told = "Choose the device's MIDI in first: the learning listens to it."; toldUntilMs = juce::Time::getMillisecondCounterHiRes() + 6000.0; }
            else { host().lastLearned.clear(); host().beginLearningGroup(current, group); learningHere = true; }
        }
        refresh();
    }

    void renameGroup(int group)
    {
        auto* p = panel();
        if (p == nullptr || group < 0 || group >= (int) p->groups.size()) return;
        askText("Rename the group", "The group's name:", p->groups[(size_t) group].name, [this, group](const juce::String& name)
        {
            auto* q = panel();
            if (q == nullptr || group >= (int) q->groups.size()) return;
            q->groups[(size_t) group].name = name;
            host().changed();
            refresh();
        });
    }

    void removeGroup(int group)
    {
        auto* p = panel();
        if (p == nullptr || group < 0 || group >= (int) p->groups.size()) return;
        int count = 0;
        for (auto& q : p->positions) if (q.group == group) ++count;
        if (p->groups.size() <= 1)
        {
            told = "The last group stays (\"Remove all\" takes its switches).";
            toldUntilMs = juce::Time::getMillisecondCounterHiRes() + 6000.0;
            refresh();
            return;
        }
        juce::Component::SafePointer<MidiPanelContent> safe(this);
        const int panelIndex = current;
        auto remove = [safe, group, panelIndex]
        {
            if (safe == nullptr || safe->current != panelIndex) return;
            if (auto* q = safe->panel()) { safe->selected = -1; safe->host().removeGroup(*q, group); safe->refresh(); safe->resized(); }
        };
        if (count == 0) { remove(); return; }
        juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::QuestionIcon, "Remove the group",
            "\"" + p->groups[(size_t) group].name + "\" and its " + juce::String(count) + " switch(es) are removed from this device.", "Remove", "Cancel", this,
            juce::ModalCallbackFunction::create([remove](int result) { if (result == 1) remove(); }));
    }

    // something learned by a right click on the console (it stands on no switch of a device)
    void learnedMenu(const juce::String& target, const juce::String& caption)
    {
        juce::PopupMenu menu;
        menu.addSectionHeader(caption + " - learned by a right click on the console");
        menu.addItem(1, "Clear this assignment");
        juce::Component::SafePointer<MidiPanelContent> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options(), [safe, target](int chosen)
        {
            if (safe == nullptr || chosen != 1) return;
            safe->owner.clearMidiBinding(target);
            safe->host().sendEverythingAgain();
            safe->rebuildRows(); safe->refresh(); safe->resized();
        });
    }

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
        row = area.removeFromTop(34);   // two lines of the state's text fit
        monitorButton.setBounds(row.removeFromRight(110).withSizeKeepingCentre(110, 28)); row.removeFromRight(6);
        sendAll.setBounds(row.removeFromRight(200).withSizeKeepingCentre(200, 28)); row.removeFromRight(10);
        stateLabel.setBounds(row);
        area.removeFromTop(8);
        row = area.removeFromTop(30);
        // the tabs in the order of a console: what is played, what is switched, what is moved, what is read, the rest
        tabKeyboards.setBounds(row.removeFromLeft(110)); row.removeFromLeft(4);
        tabPositions.setBounds(row.removeFromLeft(110)); row.removeFromLeft(4);
        tabValues.setBounds(row.removeFromLeft(170)); row.removeFromLeft(4);
        tabDisplays.setBounds(row.removeFromLeft(130)); row.removeFromLeft(4);
        tabColours.setBounds(row.removeFromLeft(180));
        int n = 0;
        for (auto* t : { &tabPositions, &tabDisplays, &tabValues, &tabColours, &tabKeyboards })
        {
            const bool on = tab == n++;
            t->setColour(juce::TextButton::buttonColourId, on ? onColour() : getLookAndFeel().findColour(juce::TextButton::buttonColourId));
            t->setColour(juce::TextButton::textColourOffId, on ? juce::Colours::black : juce::Colours::white);
        }
        area.removeFromTop(10);

        const bool has = panel() != nullptr;
        const bool positionsTab = has && tab == 0, displaysTab = has && tab == 1, valuesTab = has && tab == 2, coloursTab = tab == 3, keyboardsTab = tab == 4;
        for (auto* c : std::initializer_list<juce::Component*>{ &makeLabel, &presetBox, &countLabel, &countEditor, &firstNumberLabel, &firstNumberEditor, &firstAddressLabel,
                &firstAddressEditor, &channelLabel, &channelEditor, &makeButton, &removeAllButton, &newGroupButton, &blinkButton, &automaticButton, &pageDown, &pageLabel, &pageUp,
                &gridView, &positionTitle, &roleLabel_, &roleBox, &inLabel2, &inEditor, &outLabel2, &outEditor, &addressLabel, &addressEditor, &momentaryToggle,
                &learnButton, &removePosition, &hintLabel, &lampsLabel, &lampsBox })
            c->setVisible(positionsTab);
        rowsView.setVisible(displaysTab || valuesTab || keyboardsTab);
        addDisplay.setVisible(displaysTab);
        numbersButton.setVisible(displaysTab);
        addValue.setVisible(valuesTab);
        readyNow.setVisible(coloursTab && has);
        endNow.setVisible(coloursTab && has);
        for (auto* c : colourBoxes) c->setVisible(coloursTab);
        for (auto* c : colourLabels) c->setVisible(coloursTab);
        for (auto* c : std::initializer_list<juce::Component*>{ &coloursTitle, &readyLabel, &readyEditor, &endLabel, &endEditor, &messagesHint }) c->setVisible(coloursTab);
        readyLabel.setVisible(coloursTab && has); readyEditor.setVisible(coloursTab && has);
        endLabel.setVisible(coloursTab && has); endEditor.setVisible(coloursTab && has); messagesHint.setVisible(coloursTab && has);

        if (positionsTab)
        {
            row = area.removeFromTop(28);
            newGroupButton.setBounds(row.removeFromLeft(110)); row.removeFromLeft(16);
            makeLabel.setBounds(row.removeFromLeft(186));
            presetBox.setBounds(row.removeFromLeft(250)); row.removeFromLeft(8);
            countLabel.setBounds(row.removeFromLeft(44)); countEditor.setBounds(row.removeFromLeft(40)); row.removeFromLeft(8);
            firstNumberLabel.setBounds(row.removeFromLeft(84)); firstNumberEditor.setBounds(row.removeFromLeft(46)); row.removeFromLeft(8);
            firstAddressLabel.setBounds(row.removeFromLeft(82)); firstAddressEditor.setBounds(row.removeFromLeft(46)); row.removeFromLeft(8);
            channelLabel.setBounds(row.removeFromLeft(56)); channelEditor.setBounds(row.removeFromLeft(34)); row.removeFromLeft(8);
            makeButton.setBounds(row.removeFromLeft(84)); row.removeFromLeft(6);
            removeAllButton.setBounds(row.removeFromLeft(84));
            area.removeFromTop(8);
            row = area.removeFromTop(28);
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
            learnButton.setBounds(buttons.removeFromLeft(78)); buttons.removeFromLeft(6);
            blinkButton.setBounds(buttons.removeFromLeft(78)); buttons.removeFromLeft(6);
            removePosition.setBounds(buttons.removeFromLeft(126));
            side.removeFromTop(12);
            hintLabel.setBounds(side);
        }
        else if (displaysTab || valuesTab || keyboardsTab)
        {
            auto bottom = area.removeFromBottom(keyboardsTab ? 0 : 30);
            addDisplay.setBounds(bottom.removeFromLeft(120)); bottom.removeFromLeft(10);
            addValue.setBounds(addDisplay.getBounds());
            numbersButton.setBounds(bottom.removeFromLeft(270));
            area.removeFromBottom(8);
            rowsView.setBounds(area);
            const int inner = area.getWidth() - rowsView.getScrollBarThickness() - 2;
            int y = 0;
            rowsHolder.addAndMakeVisible(displaysTitle);
            rowsHolder.addAndMakeVisible(valuesTitle);
            rowsHolder.addAndMakeVisible(valueTitles);
            rowsHolder.addAndMakeVisible(keyboardsTitle);
            rowsHolder.addAndMakeVisible(learnedTitle);
            displaysTitle.setVisible(displaysTab);
            valuesTitle.setVisible(valuesTab);
            keyboardsTitle.setVisible(keyboardsTab);
            learnedTitle.setVisible(valuesTab && !learnedRows.isEmpty());
            valueTitles.setVisible(valuesTab && !valueRows.isEmpty());
            for (auto* r : displayRows) r->setVisible(displaysTab);
            for (auto* r : valueRows) r->setVisible(valuesTab);
            for (auto* r : learnedRows) r->setVisible(valuesTab);
            for (auto* r : keyboardRows) r->setVisible(keyboardsTab);
            if (displaysTab)
            {
                displaysTitle.setBounds(0, y, inner, 40); y += 46;
                for (auto* r : displayRows) { r->setBounds(0, y, inner, r->wantedHeight()); y += r->wantedHeight() + 10; }
            }
            else if (keyboardsTab)
            {
                keyboardsTitle.setBounds(0, y, inner, 58); y += 66;
                for (auto* r : keyboardRows) { r->setBounds(0, y, inner, 30); y += 38; }
            }
            else
            {
                valuesTitle.setBounds(0, y, inner, 58); y += 64;
                if (!valueRows.isEmpty()) { valueTitles.setBounds(0, y, inner, 20); y += 22; }
                for (auto* r : valueRows) { r->setBounds(0, y, inner, 28); y += 34; }
                if (!learnedRows.isEmpty()) { y += 14; learnedTitle.setBounds(0, y, inner, 22); y += 28; }
                for (auto* r : learnedRows) { r->setBounds(0, y, inner, 28); y += 34; }
            }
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
                left.removeFromTop(i == 7 || i == 11 || i == 12 ? 10 : 3);
            }
            area.removeFromLeft(30);
            readyLabel.setBounds(area.removeFromTop(22));
            auto signal = area.removeFromTop(28).withTrimmedRight(40);
            readyNow.setBounds(signal.removeFromRight(130)); signal.removeFromRight(8);
            readyEditor.setBounds(signal);
            area.removeFromTop(12);
            endLabel.setBounds(area.removeFromTop(22));
            signal = area.removeFromTop(28).withTrimmedRight(40);
            endNow.setBounds(signal.removeFromRight(130)); signal.removeFromRight(8);
            endEditor.setBounds(signal);
            area.removeFromTop(12);
            messagesHint.setBounds(area.removeFromTop(150).withTrimmedRight(40));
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

    // A click on a colour dot: the colour of the FUNCTION, on every display (the setting of "Colours and messages").
    void chooseColour(juce::Component& dot, int function)
    {
        juce::PopupMenu menu;
        const int now = host().colours.ofFunction(function);
        menu.addSectionHeader("Colour of: " + functionName(function) + " - on every display");
        for (int c = 1; c < 8; ++c) menu.addItem(c + 1, MidiPanel::colourNames()[c], true, now == c);
        menu.addItem(1, "off (dark)", true, now == 0);
        juce::Component::SafePointer<MidiPanelContent> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&dot), [safe, function](int chosen)
        {
            if (safe == nullptr || chosen <= 0) return;
            safe->host().colours.ofFunction(function) = chosen - 1;
            safe->host().changed();
            safe->refresh();
        });
    }

    void rebuildLater()
    {
        juce::Component::SafePointer<MidiPanelContent> safe(this);
        juce::MessageManager::callAsync([safe] { if (safe != nullptr) { safe->rebuildRows(); safe->refresh(); safe->resized(); } });
    }

    void rebuildRows()
    {
        displayRows.clear();
        valueRows.clear();
        learnedRows.clear();
        keyboardRows.clear();
        // 0.9.189 Keyboards: a row per division - where it plays from, and "Learn" (its lowest key, then its highest)
        for (int division = 0; division <= owner.manualCount && division < SamplerEngine::maxManuals; ++division)
        {
            auto* row = keyboardRows.add(new InfoRow());
            rowsHolder.addAndMakeVisible(row);
            row->addAndMakeVisible(row->text);
            row->addAndMakeVisible(row->action);
            row->inverse.setVisible(false);
            row->text.setColour(juce::Label::textColourId, juce::Colours::white);
            row->action.setButtonText("Learn");
            row->action.setTooltip("Press the lowest key of this keyboard, then its highest: the device, the channel and the compass are taken from them.");
            row->action.getProperties().set("testName", "learn keyboard " + juce::String(division));
            row->action.onClick = [this, division]
            {
                int stage = 0;
                if (host().keyboardLearningNow(stage) == division) host().endKeyboardLearning();
                else { host().endLearning(); learningHere = false; host().beginKeyboardLearning(division); }
                refresh();
            };
        }
        // Pedals and rollers: what was learned by a right click on the console - a division's swell pedal, a slider,
        // the crescendo - shown here with its "Inverse" tick (the same setting as in the right-click menu)
        for (int division = 0; division <= owner.manualCount && division < SamplerEngine::maxManuals; ++division)
        {
            const auto& config = owner.manualConfigs[(size_t) division];
            if (config.expressionController < 0) continue;
            auto* row = learnedRows.add(new InfoRow());
            rowsHolder.addAndMakeVisible(row);
            for (auto* c : std::initializer_list<juce::Component*>{ &row->text, &row->inverse, &row->action }) row->addAndMakeVisible(*c);
            row->text.setColour(juce::Label::textColourId, juce::Colours::white);
            row->text.setText("Swell pedal of " + MidiPanel::divisionNumeral(division) + ":   cc " + juce::String(config.expressionChannel) + " " + juce::String(config.expressionController)
                              + "   (values " + juce::String(config.expressionMinimum) + " to " + juce::String(config.expressionMaximum) + ")", juce::dontSendNotification);
            row->inverse.setToggleState(config.expressionInverted, juce::dontSendNotification);
            row->inverse.setTooltip("The pedal sends its highest value when CLOSED.");
            row->inverse.onClick = [this, division, row] { owner.manualConfigs[(size_t) division].expressionInverted = row->inverse.getToggleState(); owner.saveSettings(); };
            row->action.setButtonText("Learn it again ...");
            row->action.setTooltip("Opens the swell's own learning (the same as a right click on the swell bar): move the pedal through its whole range.");
            row->action.onClick = [this, division] { owner.showSwellLearnMenu(division); };
        }
        for (auto& view : host().learnedViews())
        {
            if (!view.continuous) continue;
            auto* row = learnedRows.add(new InfoRow());
            rowsHolder.addAndMakeVisible(row);
            for (auto* c : std::initializer_list<juce::Component*>{ &row->text, &row->inverse, &row->action }) row->addAndMakeVisible(*c);
            row->text.setColour(juce::Label::textColourId, juce::Colours::white);
            row->text.setText(view.caption + ":   " + view.message + "   from " + view.device, juce::dontSendNotification);
            row->inverse.setToggleState(view.inverse, juce::dontSendNotification);
            row->inverse.setTooltip("The controller counts the other way: its highest value is the control's lowest.");
            const auto target = view.target;
            row->inverse.onClick = [this, target, row] { owner.setMidiBindingInverse(target, row->inverse.getToggleState()); };
            row->action.setButtonText("Clear");
            row->action.setTooltip("Takes this assignment away.");
            row->action.onClick = [this, target]
            {
                juce::Component::SafePointer<MidiPanelContent> safe(this);
                juce::MessageManager::callAsync([safe, target] { if (safe != nullptr) { safe->owner.clearMidiBinding(target); safe->rebuildRows(); safe->refresh(); safe->resized(); } });
            };
        }
        learnedSignature = learnedSignatureNow();
        auto* p = panel();
        if (p == nullptr) return;
        auto divisions = [](juce::ComboBox& box) { for (int d = 0; d < 8; ++d) box.addItem(MidiPanel::divisionNumeral(d), d + 1); };
        for (int i = 0; i < (int) p->displays.size(); ++i)
        {
            p->displays[(size_t) i].fit();
            const auto& shape = p->displays[(size_t) i];
            auto* card = displayRows.add(new DisplayCard());
            rowsHolder.addAndMakeVisible(card);
            card->lineCount = shape.lineCount();
            for (auto* c : std::initializer_list<juce::Component*>{ &card->address, &card->kind, &card->identify, &card->remove }) card->addAndMakeVisible(*c);
            card->address.setTooltip("The display's address (1 = the first display; a Sowa display with the ID 00 has the address 1).");
            card->kind.setTooltip("What the display is. A KWIKAMO takes four addresses in a row and has eight lines and eight marks.");
            card->identify.setTooltip("The display itself reads \"Display N\" for three seconds - which box on the console is it?");
            card->remove.setTooltip("Takes this display out of the list.");
            card->identify.getProperties().set("testName", "identify " + juce::String(i + 1));
            for (auto& name : MidiPanel::displayKindNames()) card->kind.addItem(name, card->kind.getNumItems() + 1);
            auto display = [this, i]() -> MidiPanel::Display* { auto* q = panel(); return q != nullptr && i < (int) q->displays.size() ? &q->displays[(size_t) i] : nullptr; };
            commit(card->address, [display](const juce::String& text) { if (auto* d = display()) d->address = juce::jlimit(0, 16384, text.getIntValue()); });
            card->kind.onChange = [this, display, card]
            {
                if (auto* d = display()) { d->kind = juce::jlimit(0, 4, card->kind.getSelectedItemIndex()); d->fit(); host().changed(); rebuildLater(); }
            };
            card->sowa = shape.kind == 4;
            if (card->sowa)
            {
                card->addAndMakeVisible(card->rows);
                card->addAndMakeVisible(card->barSize);
                for (int n = 1; n <= 8; ++n) card->rows.addItem(n == 1 ? juce::String("1 line") : juce::String(n) + " lines", n);
                card->rows.setTooltip("How many lines of text the display shows at the font sizes chosen below.");
                card->barSize.setTooltip("The size of a drawn bar (1 to 127), as the display counts it. Bars are drawn for the bar items - swell, crescendo, loading, level - and, so far, by the large display only.");
                card->rows.onChange = [this, display, card]
                {
                    if (auto* d = display()) { d->rows = juce::jlimit(1, 8, card->rows.getSelectedItemIndex() + 1); d->fit(); host().changed(); rebuildLater(); }
                };
                commit(card->barSize, [display](const juce::String& text) { if (auto* d = display()) d->barSize = juce::jlimit(1, 127, text.getIntValue()); });
            }
            card->identify.onClick = [this, display] { auto* q = panel(); if (auto* d = display()) if (q != nullptr) host().showDisplayAddress(*q, *d); };
            card->remove.onClick = [this, i]
            {
                juce::Component::SafePointer<MidiPanelContent> safe(this);
                juce::MessageManager::callAsync([safe, i]
                {
                    if (safe == nullptr) return;
                    if (auto* q = safe->panel()) if (i < (int) q->displays.size()) { q->displays.erase(q->displays.begin() + i); safe->host().changed(); safe->rebuildRows(); safe->refresh(); safe->resized(); }
                });
            };
            for (int l = 0; l < shape.lineCount(); ++l)
            {
                auto lineOf = [display, l]() -> MidiPanel::Line* { auto* d = display(); return d != nullptr && l < (int) d->lines.size() ? &d->lines[(size_t) l] : nullptr; };
                if (card->sowa)
                {
                    auto* font = card->fonts.add(new juce::ComboBox());
                    card->addAndMakeVisible(font);
                    for (int n = 1; n <= 5; ++n) font->addItem("Font " + juce::String(n), n);
                    font->setTooltip("The font size of this line, 1 (the smallest) to 5.");
                    font->onChange = [this, lineOf, font] { if (auto* line = lineOf()) { line->font = juce::jlimit(1, 5, font->getSelectedItemIndex() + 1); host().changed(); } };
                }
                auto* plus = card->adds.add(new juce::TextButton("+"));
                card->addAndMakeVisible(plus);
                plus->getProperties().set("testName", "more " + juce::String(i + 1) + " " + juce::String(l + 1));   // ORGAN_TEST_MOUSE
                plus->setTooltip("Another thing for this line. A line with several shows the one that changed last - Swell I and Swell II on one line, the crescendo and the combination on another.");
                plus->onClick = [this, lineOf]
                {
                    juce::Component::SafePointer<MidiPanelContent> safe(this);
                    juce::MessageManager::callAsync([safe, lineOf]
                    {
                        if (safe == nullptr) return;
                        auto* line = lineOf();
                        if (line == nullptr || line->more.size() >= 8) return;
                        MidiPanel::LineItem part;
                        const auto& last = line->more.empty() ? static_cast<const MidiPanel::LineItem&>(*line) : line->more.back();
                        if (last.item == "blank") { line->item = "crescendoPercent"; }                                                   // an empty line: its first thing
                        else
                        {
                            if (last.item.startsWith("swell")) { part.item = last.item; part.division = juce::jmin(7, last.division + 1); }   // Swell I -> Swell II
                            else part.item = last.item == "crescendoPercent" ? "combinationNumber" : "crescendoPercent";
                            line->more.push_back(part);
                        }
                        safe->host().changed(); safe->rebuildRows(); safe->refresh(); safe->resized();
                    });
                };
                const int count = 1 + (int) shape.lines[(size_t) l].more.size();
                for (int k = -1; k < count - 1; ++k)
                {
                    auto* row = card->things.add(new ThingRow());
                    card->addAndMakeVisible(row);
                    row->line = l; row->index = k;
                    for (auto& item : lineItems()) row->item.addItem(item.label, row->item.getNumItems() + 1);
                    divisions(row->division);
                    row->text.setTooltip("The text before the value, or the fixed text.");
                    row->division.setTooltip("The division of a swell.");
                    row->remove.setTooltip("Takes this one out of the line.");
                    auto thing = [lineOf, k]() -> MidiPanel::LineItem*
                    {
                        auto* line = lineOf();
                        if (line == nullptr) return nullptr;
                        if (k < 0) return line;
                        return k < (int) line->more.size() ? &line->more[(size_t) k] : nullptr;
                    };
                    commit(row->text, [thing](const juce::String& text) { if (auto* x = thing()) x->text = text; });
                    row->item.onChange = [this, thing, row] { if (auto* x = thing()) { x->item = lineItems()[(size_t) juce::jmax(0, row->item.getSelectedItemIndex())].id; host().changed(); refresh(); } };
                    row->division.onChange = [this, thing, row] { if (auto* x = thing()) { x->division = row->division.getSelectedId() - 1; host().changed(); refresh(); } };
                    row->dot.onClick = [this, thing, row] { if (auto* x = thing()) chooseColour(row->dot, MidiPanel::Colours::functionOf(*x)); };
                    row->remove.onClick = [this, lineOf, k]
                    {
                        juce::Component::SafePointer<MidiPanelContent> safe(this);
                        juce::MessageManager::callAsync([safe, lineOf, k]
                        {
                            if (safe == nullptr) return;
                            auto* line = lineOf();
                            if (line == nullptr) return;
                            if (k >= 0) { if (k < (int) line->more.size()) line->more.erase(line->more.begin() + k); }
                            else if (line->more.empty()) static_cast<MidiPanel::LineItem&>(*line) = MidiPanel::LineItem();     // the only thing: the line shows nothing
                            else { static_cast<MidiPanel::LineItem&>(*line) = line->more.front(); line->more.erase(line->more.begin()); }
                            safe->host().changed(); safe->rebuildRows(); safe->refresh(); safe->resized();
                        });
                    };
                }
            }
            for (int m = 0; m < (int) shape.marks.size(); ++m)
            {
                auto* box = card->markItems.add(new juce::ComboBox());
                auto* out = card->markOuts.add(new juce::TextEditor());
                card->addAndMakeVisible(box); card->addAndMakeVisible(out);
                for (auto& item : markItems()) box->addItem(item.label, box->getNumItems() + 1);
                box->setTooltip("What mark " + juce::String(m + 1) + " at the display's side tells.");
                out->setTooltip("The MIDI note that lights the mark, as the display's scanner is set: note <channel> <number>.");
                out->setTextToShowWhenEmpty("note 16 " + juce::String(40 + m), juce::Colours::grey);
                auto mark = [display, m]() -> MidiPanel::Mark* { auto* d = display(); return d != nullptr && m < (int) d->marks.size() ? &d->marks[(size_t) m] : nullptr; };
                box->onChange = [this, mark, box] { if (auto* x = mark()) { x->item = markItems()[(size_t) juce::jmax(0, box->getSelectedItemIndex())].id; host().changed(); } };
                commit(*out, [mark](const juce::String& text) { if (auto* x = mark()) x->out = MidiPanel::Msg::parse(text); });
            }
        }
        for (int i = 0; i < (int) p->values.size(); ++i)
        {
            auto* row = valueRows.add(new ValueRow());
            rowsHolder.addAndMakeVisible(row);
            for (auto* c : std::initializer_list<juce::Component*>{ &row->dot, &row->item, &row->division, &row->out, &row->in, &row->learn, &row->inverse, &row->remove }) row->addAndMakeVisible(*c);
            row->inverse.setTooltip("The hardware counts the other way: a swell pedal that sends 127 when CLOSED and 0 when open.");
            row->inverse.onClick = [this, i, row] { if (auto* q = panel()) if (i < (int) q->values.size()) { q->values[(size_t) i].inverse = row->inverse.getToggleState(); host().changed(); } };
            for (auto& item : valueItems()) row->item.addItem(item.label, row->item.getNumItems() + 1);
            divisions(row->division);
            row->out.setTooltip("For an LED bar, a number display or a motor fader: what is sent when the value changes - cc <channel> <number>, nrpn <channel> <number> (fourteen bits), "
                                "or pc <channel> 0 for a number as a program change. Empty: it is shown nowhere as a number.");
            row->in.setTooltip("For a pedal, a fader or a knob: what it sends to move the value - cc or nrpn. \"Learn\" fills it in; empty: nothing moves it.");
            row->learn.setTooltip("Click, then move the pedal, the fader or the knob: what it sends is written here by itself.");
            row->learn.getProperties().set("testName", "learn value " + juce::String(i + 1));
            row->out.setTextToShowWhenEmpty("cc 16 1", juce::Colours::grey);
            row->in.setTextToShowWhenEmpty("cc 16 1, or Learn", juce::Colours::grey);
            auto value = [this, i]() -> MidiPanel::Value* { auto* q = panel(); return q != nullptr && i < (int) q->values.size() ? &q->values[(size_t) i] : nullptr; };
            commit(row->out, [value](const juce::String& text) { if (auto* v = value()) v->out = MidiPanel::Msg::parse(text); });
            commit(row->in, [value](const juce::String& text) { if (auto* v = value()) v->in = MidiPanel::Msg::parse(text); });
            row->item.onChange = [this, value, row] { if (auto* v = value()) { v->item = valueItems()[(size_t) juce::jmax(0, row->item.getSelectedItemIndex())].id; host().changed(); refresh(); } };
            row->division.onChange = [this, value, row] { if (auto* v = value()) { v->division = row->division.getSelectedId() - 1; host().changed(); refresh(); } };
            row->dot.onClick = [this, value, row] { if (auto* v = value()) { MidiPanel::LineItem as; as.item = v->item; as.division = v->division; chooseColour(row->dot, MidiPanel::Colours::functionOf(as)); } };
            row->learn.onClick = [this, i]
            {
                int at = 0;
                if (host().isLearning(at) && learningHere && at == -1 - i) { host().endLearning(); learningHere = false; refresh(); return; }
                auto* q = panel();
                if (q == nullptr) return;
                if (q->inName.isEmpty()) { stateLabel.setText("Choose the panel's MIDI in first: the learning listens to it.", juce::dontSendNotification); return; }
                host().beginLearning(current, -1 - i, false);
                learningHere = true;
                refresh();
            };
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
        for (auto* c : std::initializer_list<juce::Component*>{ &removePanel, &nameEditor, &inBox, &outBox })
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
        lampsBox.setSelectedId(has ? p->lamps + 1 : 1, juce::dontSendNotification);
        int learningAt = 0, keyboardStage = 0;
        const bool learning = h.isLearning(learningAt) && learningHere;
        if (!h.isLearning(learningAt)) learningHere = false;
        const int keyboardLearning = h.keyboardLearningNow(keyboardStage);
        // a refused learn is said for twelve seconds, then the line is the state's again
        if (h.lastLearned.startsWith("NOT learned")) { told = h.lastLearned; toldUntilMs = juce::Time::getMillisecondCounterHiRes() + 12000.0; h.lastLearned.clear(); }
        const bool toldNow = told.isNotEmpty() && juce::Time::getMillisecondCounterHiRes() < toldUntilMs;
        juce::String state;
        if (keyboardLearning >= 0) state = "Learning the keyboard of " + MidiPanel::divisionNumeral(keyboardLearning) + ": press its " + (keyboardStage == 0 ? "LOWEST" : "HIGHEST") + " key.";
        else if (toldNow) state = told;
        else if (!has) state = "No device yet. \"Add device\" describes a piece of MIDI hardware once (its MIDI in and out); its switches, pedals and displays are then learned.";
        else if (learning && learningAt < 0) state = "Learning: move the pedal, the roller or the knob.";
        else if (learning && learningAt >= MidiPanelHost::learnAddBase)
            state = "Learning \"" + p->groups[(size_t) juce::jlimit(0, (int) p->groups.size() - 1, learningAt - MidiPanelHost::learnAddBase)].name
                  + "\": press its switches one after another; click \"Press them ...\" to end." + (h.lastLearned.isNotEmpty() ? "   Last: " + h.lastLearned : juce::String());
        else if (learning) state = "Learning: press switch " + juce::String(learningAt + 1) + " on the console." + (h.lastLearned.isNotEmpty() ? "   Last: " + h.lastLearned : juce::String());
        else state = (p->outName.isEmpty() ? juce::String("No MIDI out chosen: nothing is sent to this device.")
                        : h.portOpen(*p) ? "MIDI out open." : "MIDI out \"" + p->outName + "\" is NOT there now - it is opened and everything sent when it comes.")
                   + (p->inName.isNotEmpty() && !h.inputNames.contains(p->inName) ? "   MIDI in \"" + p->inName + "\" is NOT there now." : juce::String())
                   + (h.organKey().isEmpty() ? juce::String() : "   Organ: " + owner.currentConfigurationName + (h.hasOwnOrder(*p) ? " (your own order)" : " (automatic order)"));
        stateLabel.setText(state, juce::dontSendNotification);
        stateLabel.setTooltip(state);
        stateLabel.setMinimumHorizontalScale(0.9f);
        stateLabel.setFont(juce::Font(juce::FontOptions(13.5f)));
        stateLabel.setJustificationType(juce::Justification::centredLeft);
        stateLabel.setColour(juce::Label::textColourId, state.startsWith("NOT learned") ? juce::Colour(0xffff6464)
                             : learning || toldNow || keyboardLearning >= 0 || (has && p->outName.isNotEmpty() && !h.portOpen(*p)) ? onColour() : juce::Colours::lightgrey);

        // Keyboards: where each division plays from
        for (int division = 0; division < keyboardRows.size(); ++division)
        {
            const auto& config = owner.manualConfigs[(size_t) division];
            juce::String device = "no keyboard learned";
            if (config.deviceIdentifier.isNotEmpty())
            {
                device = h.inputNameOf(config.deviceIdentifier);
                if (device.isEmpty()) device = "a device that is not there now";
                device << ", channel " << config.midiChannel;
            }
            const bool learningThis = keyboardLearning == division;
            keyboardRows[division]->text.setText(MidiPanel::divisionNumeral(division) + (config.alias.isNotEmpty() ? " " + config.alias : juce::String()) + ":   " + device
                                                 + "   -   keys " + juce::String(config.compassLow) + " to " + juce::String(config.compassHigh), juce::dontSendNotification);
            keyboardRows[division]->action.setButtonText(learningThis ? (keyboardStage == 0 ? "Lowest key ..." : "Highest key ...") : "Learn");
            keyboardRows[division]->action.setColour(juce::TextButton::buttonColourId, learningThis ? onColour() : getLookAndFeel().findColour(juce::TextButton::buttonColourId));
            keyboardRows[division]->action.setColour(juce::TextButton::textColourOffId, learningThis ? juce::Colours::black : juce::Colours::white);
        }

        auto* q = position();
        const bool hasPosition = q != nullptr;
        for (auto* c : std::initializer_list<juce::Component*>{ &roleBox, &inEditor, &outEditor, &addressEditor, &momentaryToggle, &learnButton, &blinkButton, &removePosition })
            c->setEnabled(hasPosition);
        positionTitle.setText(hasPosition ? "Switch " + juce::String(selected + 1) + " - " + p->groups[(size_t) juce::jlimit(0, (int) p->groups.size() - 1, q->group)].name
                                          : juce::String("Click a switch to set it"), juce::dontSendNotification);
        roleBox.setSelectedItemIndex(hasPosition ? roleIds().indexOf(q->role) : -1, juce::dontSendNotification);
        if (hasPosition && roleIds().indexOf(q->role) < 0) roleBox.setText(roleLabel(q->role), juce::dontSendNotification);   // a role only a group gives (several divisions)
        // under the fields: what is wrong with this switch and what to do about it - else how the fields are written
        const int clash = hasPosition && selected < (int) p->clash.size() ? p->clash[(size_t) selected] : 0;
        hintLabel.setText(clash > 0 ? MidiPanelHost::clashAdvice(clash - 1, q->in.number)
                                    : juce::String("A message: note <channel> <number>, cc <channel> <number>, nrpn <channel> <number>, pc <channel> <number>, or - for none. "
                                                   "Drag a switch onto another to change what they hold, or into another group; right-click to choose what it holds. "
                                                   "A switch that holds nothing takes no message: a key on the same note plays."), juce::dontSendNotification);
        hintLabel.setColour(juce::Label::textColourId, clash > 0 ? juce::Colour(0xffff6464) : juce::Colours::lightgrey);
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
                auto* card = displayRows[i];
                const auto& d = p->displays[(size_t) i];
                setEditor(card->address, juce::String(d.address));
                card->kind.setSelectedItemIndex(juce::jlimit(0, 4, d.kind), juce::dontSendNotification);
                if (card->sowa)
                {
                    card->rows.setSelectedItemIndex(juce::jlimit(1, 8, d.rows) - 1, juce::dontSendNotification);
                    setEditor(card->barSize, juce::String(d.barSize));
                    for (int l = 0; l < card->fonts.size() && l < (int) d.lines.size(); ++l)
                        card->fonts[l]->setSelectedItemIndex(juce::jlimit(1, 5, d.lines[(size_t) l].font) - 1, juce::dontSendNotification);
                }
                for (auto* row : card->things)
                {
                    if (row->line >= (int) d.lines.size()) continue;
                    const auto& line = d.lines[(size_t) row->line];
                    if (row->index >= (int) line.more.size()) continue;
                    const MidiPanel::LineItem& part = row->index < 0 ? static_cast<const MidiPanel::LineItem&>(line) : line.more[(size_t) row->index];
                    setEditor(row->text, part.text);
                    row->item.setSelectedItemIndex(indexOfChoice(lineItems(), part.item), juce::dontSendNotification);
                    row->division.setSelectedId(juce::jlimit(0, 7, part.division) + 1, juce::dontSendNotification);
                    row->division.setEnabled(part.item.startsWith("swell"));
                    row->dot.setCode(h.colours.ofItem(part));
                    row->dot.setVisible(d.kind != 3);   // a KWIKAMO is black and white
                }
                for (int m = 0; m < card->markItems.size() && m < (int) d.marks.size(); ++m)
                {
                    card->markItems[m]->setSelectedItemIndex(indexOfChoice(markItems(), d.marks[(size_t) m].item), juce::dontSendNotification);
                    setEditor(*card->markOuts[m], d.marks[(size_t) m].out.kind == MidiPanel::Msg::none ? juce::String() : d.marks[(size_t) m].out.text());
                }
            }
            refreshPreviews();
            for (int i = 0; i < valueRows.size() && i < (int) p->values.size(); ++i)
            {
                auto* row = valueRows[i];
                const auto& v = p->values[(size_t) i];
                row->item.setSelectedItemIndex(indexOfChoice(valueItems(), v.item), juce::dontSendNotification);
                row->division.setSelectedId(juce::jlimit(0, 7, v.division) + 1, juce::dontSendNotification);
                row->division.setEnabled(v.item == "swell");
                row->inverse.setToggleState(v.inverse, juce::dontSendNotification);
                setEditor(row->out, v.out.kind == MidiPanel::Msg::none ? juce::String() : v.out.text());
                setEditor(row->in, v.in.kind == MidiPanel::Msg::none ? juce::String() : v.in.text());
                MidiPanel::LineItem as; as.item = v.item; as.division = v.division;
                row->dot.setCode(h.colours.ofItem(as));
                const bool learningThis = learning && learningAt == -1 - i;
                row->learn.setButtonText(learningThis ? "Move it ..." : "Learn");
                row->learn.setColour(juce::TextButton::buttonColourId, learningThis ? onColour() : getLookAndFeel().findColour(juce::TextButton::buttonColourId));
                row->learn.setColour(juce::TextButton::textColourOffId, learningThis ? juce::Colours::black : juce::Colours::white);
            }
            setEditor(readyEditor, p->readyHex);
            setEditor(endEditor, p->endHex);
        }
        const auto& colours = h.colours;
        for (int i = 0; i < colourBoxes.size(); ++i)
        {
            const int code = i < 8 ? colours.divisions[i] : i == 8 ? colours.couplers : i == 9 ? colours.tremulants : i == 10 ? colours.noises : i == 11 ? colours.buttons
                           : i == 12 ? colours.on : i == 13 ? colours.crescendo : i == 14 ? colours.combination : i == 15 ? colours.organ : colours.other;
            colourBoxes[i]->setSelectedId(code + 1, juce::dontSendNotification);
        }
        grid.repaint();
    }

    // what every display shows now, read from what was sent to it last ("colour|line 1|line 2" per address)
    void refreshPreviews()
    {
        auto* p = panel();
        if (p == nullptr) return;
        for (int i = 0; i < displayRows.size() && i < (int) p->displays.size(); ++i)
        {
            auto* card = displayRows[i];
            const auto& d = p->displays[(size_t) i];
            juce::StringArray lines;
            int colour = 0;
            if (d.kind == 4)
            {
                // a Sowa display of the new protocol: every line as sent, "colour|font|text" (a bar: \x01 and its per cent)
                juce::Array<int> lineColours;
                for (int l = 0; l < d.lineCount(); ++l)
                {
                    const auto sent = p->sowaSent.find(d.address * 16 + l);
                    const auto state = sent != p->sowaSent.end() ? sent->second : juce::String();
                    auto text = state.fromFirstOccurrenceOf("|", false, false).fromFirstOccurrenceOf("|", false, false);
                    if (text.startsWithChar((juce::juce_wchar) 1)) text = MidiPanel::barText(text.substring(1).getIntValue() / 100.0, 16);
                    lines.add(text);
                    lineColours.add(state.getIntValue());
                }
                if (lines != card->shown || lineColours != card->lineColours)
                {
                    card->shown = lines; card->lineColours = lineColours;
                    card->repaint(card->previewBounds());
                }
                continue;
            }
            for (int a = 0; a < d.addressCount(); ++a)
            {
                const auto sent = p->displaySent.find(d.address + a);
                const auto fields = sent != p->displaySent.end() ? juce::StringArray::fromTokens(sent->second, "|", "") : juce::StringArray();
                if (a == 0 && fields.size() > 0) colour = fields[0].getIntValue();
                lines.add(fields.size() > 1 ? fields[1] : juce::String());
                lines.add(fields.size() > 2 ? fields[2] : juce::String());
            }
            if (lines != card->shown || colour != card->shownColour || card->blackAndWhite != (d.kind == 3))
            {
                card->shown = lines; card->shownColour = colour; card->blackAndWhite = d.kind == 3;
                card->repaint(card->previewBounds());
            }
        }
    }

    void timerCallback() override
    {
        if (!isShowing()) return;
        auto* p = panel();
        bool rowsChanged = p != nullptr && (displayRows.size() != (int) p->displays.size() || valueRows.size() != (int) p->values.size());
        if (learnedSignature != learnedSignatureNow() || keyboardRows.size() != juce::jmin(owner.manualCount + 1, (int) SamplerEngine::maxManuals)) rowsChanged = true;
        for (int i = 0; p != nullptr && !rowsChanged && i < displayRows.size(); ++i)   // a card of another shape than its display (the kind changed elsewhere)
        {
            int things = 0;
            for (auto& line : p->displays[(size_t) i].lines) things += 1 + (int) line.more.size();
            rowsChanged = displayRows[i]->things.size() != things || displayRows[i]->lineCount != p->displays[(size_t) i].lineCount()
                          || displayRows[i]->sowa != (p->displays[(size_t) i].kind == 4);
        }
        if (rowsChanged) { rebuildRows(); resized(); }
        if (tab == 1) refreshPreviews();
        int at = 0;
        const bool learning = host().isLearning(at) && learningHere;
        // the lamps and captions move with the organ: the grid is painted anew when they changed
        juce::String picture;
        if (p != nullptr)
        {
            picture << p->page << "/" << p->pages << "/" << (int) p->positions.size() << "/" << (host().portOpen(*p) ? 1 : 0);
            for (size_t i = 0; i < p->lit.size(); ++i) picture << (p->lit[i] ? '1' : '0');
            for (size_t i = 0; i < p->clash.size(); ++i) picture << (char) ('a' + juce::jlimit(0, 9, p->clash[i]));
            for (auto& c : p->captions) picture << c << "|";
            for (auto& g : p->groups) picture << g.name << "~" << g.role << (g.momentary ? "!" : "") << "|";
            for (auto& q : p->positions) picture << q.group;
            if (tab == 0) for (auto& view : host().learnedViews()) if (!view.continuous) picture << view.target << (view.on ? "*" : "") << "|";
        }
        int keyboardStage = 0;
        picture << "/k" << host().keyboardLearningNow(keyboardStage) << keyboardStage << (told.isNotEmpty() && juce::Time::getMillisecondCounterHiRes() < toldUntilMs ? "t" : "");
        if (host().version != shownVersion || picture != shownPicture || rowsChanged)
        {
            const bool sizeChanged = picture.upToFirstOccurrenceOf("/", false, false) != shownPicture.upToFirstOccurrenceOf("/", false, false);
            shownPicture = picture;
            refresh();
            if (sizeChanged || p == nullptr || grid.getHeight() != grid.heightFor((int) p->positions.size(), grid.getWidth())) resized();
        }
        else if (learning) grid.repaint();   // the dashes of the position being learned travel
    }

    // what the "learned by a right click" rows of "Pedals and rollers" show - they are built anew when it changes
    juce::String learnedSignatureNow() const
    {
        juce::String s(owner.manualCount);
        for (int d = 0; d <= owner.manualCount && d < SamplerEngine::maxManuals; ++d)
        {
            const auto& c = owner.manualConfigs[(size_t) d];
            s << "|" << c.expressionController << "," << c.expressionChannel << "," << c.expressionMinimum << "," << c.expressionMaximum << (c.expressionInverted ? "i" : "");
        }
        const juce::ScopedLock lock(owner.midiButtonBindingLock);
        for (auto& e : owner.midiButtonBindings) if (e.second.continuous) s << "|" << juce::String(e.first) << e.second.number << (e.second.inverse ? "i" : "");
        return s;
    }

    MainComponent& owner;
    int current = -1, selected = -1, tab = 0, shownVersion = -1;
    bool learningHere = false;
    juce::String shownPicture;
    juce::StringArray shownPanelNames;

    juce::Label panelLabel, nameLabel, inLabel, outLabel, stateLabel;
    juce::ComboBox panelBox, inBox, outBox;
    juce::TextButton addPanel, removePanel, sendAll, monitorButton, tabPositions, tabDisplays, tabValues, tabColours, tabKeyboards;
    juce::TextEditor nameEditor;
    juce::String told, learnedSignature;      // 0.9.189: what an act of the window just did (shown in the state line for six seconds)
    double toldUntilMs = 0.0;
    juce::TextButton newGroupButton, blinkButton, numbersButton, readyNow, endNow;
    juce::Label keyboardsTitle, learnedTitle{ {}, "Learned by a right click on the console (a swell bar, the crescendo, a slider):" };
    juce::OwnedArray<InfoRow> keyboardRows, learnedRows;

    juce::Label makeLabel, countLabel, firstNumberLabel, firstAddressLabel, channelLabel, pageLabel, positionTitle, roleLabel_, inLabel2, outLabel2, addressLabel, hintLabel;
    juce::ComboBox presetBox, roleBox, lampsBox;
    juce::Label lampsLabel;
    juce::TextEditor countEditor, firstNumberEditor, firstAddressEditor, channelEditor, inEditor, outEditor, addressEditor;
    juce::TextButton makeButton, removeAllButton, automaticButton, pageDown, pageUp, learnButton, removePosition;
    juce::ToggleButton momentaryToggle;
    juce::Viewport gridView;
    Grid grid;

    juce::Label displaysTitle, valuesTitle;
    Titles valueTitles;
    juce::Viewport rowsView;
    juce::Component rowsHolder;
    juce::OwnedArray<DisplayCard> displayRows;
    juce::OwnedArray<ValueRow> valueRows;
    juce::TextButton addDisplay, addValue;

    juce::Label coloursTitle, readyLabel, endLabel, messagesHint;
    juce::OwnedArray<juce::ComboBox> colourBoxes;
    juce::OwnedArray<juce::Label> colourLabels;
    juce::TextEditor readyEditor, endEditor;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MidiPanelContent)
};
