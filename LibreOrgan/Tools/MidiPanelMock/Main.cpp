// The MIDI panel mock - a stand-in for a hardware stop panel, for our own tests only (never released).
//
// It speaks what Hauptwerk-compatible hardware speaks:
//   - a switch sends a message when pressed and its lamp follows the SAME kind of message coming in
//     (note on/off, control change, NRPN on = 127 / off = 0, program change);
//   - labels: the Hauptwerk LCD frame  F0 7D 01 <id low> <id high> <colour> <32 ASCII> F7  (address = id + 1);
//   - Hauptwerk's status variables  F0 7D 1B <id> <v> F7,  F0 7D 1A <id> <4 x 7 bits> F7,  F0 7D 19 <id> <16 ASCII> F7;
//   - Tabula Magna's restore frame  F0 7D 02 F7  and its settings commands on address 128.
//
// A message is written as text:  "note <channel> <number>", "cc <channel> <number>", "nrpn <channel> <number>",
// "pc <channel> <number>", "var <Hauptwerk variable id>", "lcd <address>", "-" (nothing).
//
// Test switches (environment):
//   MIDIPANEL_LOOPBACK=1     what the panel sends is taken as received (no MIDI port needed)
//   MIDIPANEL_LAYOUT=<file>  the layout file (default: %APPDATA%/LibreOrganPanelMock/layout.json)
//   MIDIPANEL_LOG=<file>     every message and every change of state, one line each
//   MIDIPANEL_TEST="<seconds>|<act>|...^..."   acts: press|tab|<n>   press|button|<caption>   bar|<caption>|<0..1>
//                            inject|<hex bytes> (as if received)   send|<hex bytes>   reboot   snapshot|<png>   quit
//                            press|pad|<note or controller number>   layout|launchpadx|launchpadmk2|launchpadclassic|panel

#include <JuceHeader.h>
#include <deque>
#include <map>
#include <vector>

namespace
{
const char* const kVariableNames[] = {
    "CurrOrganShortName", "CuedFavOrganNum", "CuedFavOrganShortName", "LastOrganShortName", "CurrCombSetShortName",
    "CuedFavCombSetNum", "CuedFavCombSetShortName", "CurrTemperShortName", "CuedFavTemperNum", "CuedFavTemperShortName",
    "FloatingDiv1RouteNum", "FloatingDiv1KbdShortNameList", "FloatingDiv2RouteNum", "FloatingDiv2KbdShortNameList",
    "FloatingDiv3RouteNum", "FloatingDiv3KbdShortNameList", "FloatingDiv4RouteNum", "FloatingDiv4KbdShortNameList",
    "FloatingDiv5RouteNum", "FloatingDiv5KbdShortNameList", "CurrCombStepperFrameNum", "CuedCombStepperFrameBankNum",
    "LastTriggeredMasterGeneralCombNum", "LastTriggeredMasterRegObjType", "CurrMasterCrescNum", "CuedMasterCrescStage",
    "TransposerIncSemitones", "OrganBasePitchHz", "MasterTuningIncCents", "OrganAudioLevelTrimDecibels",
    "PolyphonyLimitSetting", "SampleRateHz", "LatencyMs", "IsSetterModeOn", "IsScopeModeOn", "IsRecordingAudio",
    "IsRecordingMIDI", "IsPlayingMIDI", "IsOrganAndAudioAndMIDIReady", "IsInErrorState", "OrganLoadingProgressIndicatorPct",
    "MasterOutputLevelCCPct", "FloatingDiv1ExprPedCCPct", "FloatingDiv2ExprPedCCPct", "FloatingDiv3ExprPedCCPct",
    "FloatingDiv4ExprPedCCPct", "FloatingDiv5ExprPedCCPct", "MasterCrescPedCC", "AudioLevelClipping", "PolyphonyClipping",
    "CPUClipping", "RAMClipping", "CurrObjShortNameAllTypes", "CuedFavNumAllTypes", "CuedFavShortNameAllTypes",
    "AllTypesObjType", "LastTriggeredMasterScopedCombNum", "LastTriggeredMasterReversibleCombNum", "IsMasterCrescendoActive",
    "IsHandRegCurrent", "IsCurrCombStepperFrameRegCurrent", "IsLastTriggeredMasterGeneralCombRegCurrent",
    "IsLastTriggeredMasterScopedCombRegCurrent", "IsLastTriggeredMasterReversibleCombRegCurrent", "MasterCrescPedalRawCCVal",
    "MasterOutputLevelRawCCVal", "FloatingDiv1ExprPedRaw", "FloatingDiv2ExprPedRaw", "FloatingDiv3ExprPedRaw",
    "FloatingDiv4ExprPedRaw", "FloatingDiv5ExprPedRaw", "MasterTuningRawCCVal", "IsAudioRecordingArmed", "IsMIDIRecordingArmed",
    "StopAllRecAndPlaybackOnMIDIFilePlayEnd", "IsMIDIPlaybackPaused", "IsMIDIPlaybackRewindingAtSpeed2",
    "IsMIDIPlaybackRewindingAtSpeed1", "IsMIDIPlaybackFastForwardingAtSpeed1", "IsMIDIPlaybackFastForwardingAtSpeed2",
    "MIDIPlayerPlayPosOffsetFromStartSeconds", "MIDIPlayerFileLengthSeconds", "MIDIPlaybackSpeedAdjustmentPct",
    "IsReadyForUserInput", "IsOrganLoaded", "IsOrganLoading", "IsMIDIReady", "MasterReverbWetnessScalerRawCCVal",
    "IsAllPistonsStepperPlus1ModeOn", "CombStepperEditorBlockSize", "UtilityFunctionsMenuCuedFunctionCode",
    "UtilityFunctionsMenuCuedFunctionName", "AudioMixerBusesAndGroupsPresetCode", "AudioMixerBusesAndGroupsPresetName",
    "RankRoutingAndVoicingPresetCode", "RankRoutingAndVoicingPresetName" };
const int kVariableCount = (int) (sizeof(kVariableNames) / sizeof(kVariableNames[0]));

juce::String variableName(int id)
{
    return id >= 0 && id < kVariableCount ? juce::String(kVariableNames[id]) : "(not in Hauptwerk's list)";
}

const juce::Colour kOrange(0xffffa500);

juce::Colour colourOfCode(int code)
{
    switch (code)
    {
        case 1: return juce::Colour(0xffcdcdcd);
        case 2: return juce::Colour(0xffbe3c37);
        case 3: return juce::Colour(0xff3c9650);
        case 4: return juce::Colour(0xffc8a532);
        case 5: return juce::Colour(0xff3c69be);
        case 6: return juce::Colour(0xffa546a0);
        case 7: return juce::Colour(0xff3ca0aa);
        default: return juce::Colour(0xff3a3e42);
    }
}

juce::String colourName(int code)
{
    static const char* const names[] = { "off", "white", "red", "green", "yellow", "blue", "magenta", "cyan" };
    return code >= 0 && code < 8 ? juce::String(names[code]) : "colour " + juce::String(code);
}

juce::String asciiOf(const juce::uint8* data, int count)
{
    juce::String text;
    for (int i = 0; i < count; ++i)
        text << (juce::juce_wchar) (data[i] >= 32 && data[i] < 127 ? data[i] : '?');
    return text;
}

struct Msg
{
    enum Kind { none, note, cc, nrpn, pc, var, lcd };
    int kind = none, channel = 1, number = 0;

    static Msg parse(const juce::String& text)
    {
        Msg m;
        auto t = juce::StringArray::fromTokens(text.trim().toLowerCase(), " ", "");
        t.removeEmptyStrings();
        if (t.isEmpty()) return m;
        const auto k = t[0];
        m.kind = k == "note" ? note : k == "cc" ? cc : k == "nrpn" ? nrpn : k == "pc" ? pc : k == "var" ? var : k == "lcd" ? lcd : none;
        if (m.kind == var || m.kind == lcd) m.number = t[1].getIntValue();
        else if (m.kind != none) { m.channel = juce::jlimit(1, 16, t[1].getIntValue()); m.number = juce::jmax(0, t[2].getIntValue()); }
        return m;
    }

    juce::String text() const
    {
        static const char* const names[] = { "-", "note", "cc", "nrpn", "pc", "var", "lcd" };
        if (kind == none) return "-";
        if (kind == var || kind == lcd) return juce::String(names[kind]) + " " + juce::String(number);
        return juce::String(names[kind]) + " " + juce::String(channel) + " " + juce::String(number);
    }

    bool is(int k, int ch, int n) const { return kind == k && number == n && (k == var || k == lcd || channel == ch); }
};

struct Element
{
    // pad: a Novation Launchpad's pad or round button. Roman Sowa's displays (midi-hardware.com), all fed by the same
    // display message through his master controller: midisp = MiDisp (2 x 16, the backlight takes the message's
    // colour), midisp3 = MiDisp3 / MiDisp3C (a small colour label), kwikamo = KWIKAMO (8 x 16: four addresses in a
    // row, two lines each, black and white; eight marks at its sides lit by the notes in.number .. in.number + 7).
    enum Type { tab, button, textDisplay, numberDisplay, bar, pad, midisp, midisp3, kwikamo };
    int type = tab;
    juce::String texts[4];       // a KWIKAMO's four displays of two lines
    bool marks[8] = {};          // and its eight marks
    // Sowa's new display message (F0 00 20 7A 7C id text F7): eight lines, each with its colour byte (0RRGGGBB),
    // font size and - instead of text - a bar (per cent, -1 = none); shown by a KWIKAMO element once such a message came
    bool gen2 = false;
    juce::String lines2[8];
    int colours2[8] = { 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f }, fonts2[8] = { 2, 2, 2, 2, 2, 2, 2, 2 }, bars2[8] = { -1, -1, -1, -1, -1, -1, -1, -1 };
    bool isLabel() const { return type == tab || type == textDisplay || type == midisp || type == midisp3; }
    bool hasAddress() const { return isLabel() || type == kwikamo; }
    int velocity = 0;            // pads: the colour last sent to it (the note's velocity / the controller's value)
    juce::String caption;        // buttons, number displays, bars
    int address = 0;             // tabs and text displays: the LCD address as Hauptwerk shows it (1 = id 0 on the wire)
    Msg in, out;                 // in: what lights or moves it (a number display's source); out: what it sends
    int mode = 0;                // tabs: 0 on/off, 1 momentary, 2 disabled
    int maximum = 127;           // bars: the value that is 100 %
    // what it shows now
    juce::String text;
    int colour = 0;
    bool lit = false, held = false;
    double value = 0.0;
    juce::Rectangle<int> bounds;

    juce::String typeName() const
    {
        static const char* const names[] = { "tab", "button", "text", "number", "bar", "pad", "midisp", "midisp3", "kwikamo" };
        return names[type];
    }
};

// A Novation Launchpad's colour for a velocity. model 3 = the first Launchpads (Launchpad, S, Mini): red and green LEDs,
// velocity = 16 x green + red + flags. Else the palette of Mk2 / X / Mini Mk3 / Pro, drawn roughly: 0 off, 1-3 greys
// and white, then fourteen hues of four entries each (light, full, half, dim).
inline juce::Colour launchpadColour(int model, int velocity)
{
    if (model == 3)
    {
        const int red = velocity & 3, green = (velocity >> 4) & 3;
        return juce::Colour((juce::uint8) (30 + red * 75), (juce::uint8) (30 + green * 75), (juce::uint8) 30);
    }
    if (velocity <= 0) return juce::Colour(0xff1e2124);
    if (velocity == 1) return juce::Colour(0xff4a4a4a);
    if (velocity == 2) return juce::Colour(0xff8c8c8c);
    if (velocity == 3) return juce::Colour(0xfff2f2f2);
    if (velocity >= 60) return juce::Colour(0xff6a6258);
    static const float hues[14] = { 0.0f, 30.0f, 58.0f, 85.0f, 120.0f, 140.0f, 155.0f, 170.0f, 185.0f, 205.0f, 235.0f, 265.0f, 300.0f, 330.0f };
    const int group = (velocity - 4) / 4, kind = (velocity - 4) % 4;
    return juce::Colour::fromHSV(hues[group] / 360.0f, kind == 0 ? 0.45f : 1.0f, kind == 2 ? 0.62f : kind == 3 ? 0.32f : 1.0f, 1.0f);
}

struct MonitorLine
{
    bool out = false;
    juce::MemoryBlock bytes;
    juce::String meaning;
};
}

//==============================================================================
class PanelComponent final : public juce::Component, private juce::Timer, private juce::MidiInputCallback
{
public:
    PanelComponent()
    {
        loopback = juce::SystemStats::getEnvironmentVariable("MIDIPANEL_LOOPBACK", {}).getIntValue() != 0;
        const auto logPath = juce::SystemStats::getEnvironmentVariable("MIDIPANEL_LOG", {});
        if (logPath.isNotEmpty()) { logFile = juce::File(logPath); logFile.deleteFile(); }
        const auto layoutPath = juce::SystemStats::getEnvironmentVariable("MIDIPANEL_LAYOUT", {});
        layoutFile = layoutPath.isNotEmpty() ? juce::File(layoutPath)
            : juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("LibreOrganPanelMock/layout.json");

        for (auto* box : { &inBox, &outBox, &presetBox }) addAndMakeVisible(*box);
        for (auto* b : { &rescanButton, &layoutButton, &rebootButton, &hexButton, &clearButton }) addAndMakeVisible(*b);
        for (auto* l : { &inLabel, &outLabel, &statsLabel, &monitorTitle, &variablesTitle })
        {
            addAndMakeVisible(*l);
            l->setColour(juce::Label::textColourId, juce::Colours::lightgrey);
        }
        inLabel.setText("MIDI in", juce::dontSendNotification);
        outLabel.setText("MIDI out", juce::dontSendNotification);
        monitorTitle.setText("MIDI monitor", juce::dontSendNotification);
        variablesTitle.setText("Hauptwerk status variables (F0 7D 19 / 1A / 1B)", juce::dontSendNotification);
        rescanButton.setButtonText("Rescan");
        layoutButton.setButtonText("Layout...");
        rebootButton.setButtonText("Reboot panel");
        rebootButton.setTooltip("Forget every label, colour, lamp and value - as a unit switched on late. What comes back was sent again.");
        clearButton.setButtonText("Clear monitor");
        hexButton.setButtonText("Hex");
        presetBox.addItem("Preset: Tabula Magna (NRPN, listens ch 1, sends ch 2)", 1);
        presetBox.addItem("Preset: one message both ways, NRPN ch 1", 2);
        presetBox.addItem("Preset: notes from 36, ch 1 both ways", 3);
        presetBox.addSeparator();
        presetBox.addItem("Layout: Launchpad X / Mini Mk3 / Pro (programmer mode)", 4);
        presetBox.addItem("Layout: Launchpad Mk2", 5);
        presetBox.addItem("Layout: the first Launchpads (Launchpad, S, Mini)", 6);
        presetBox.addItem("Layout: the stop panel (tabs, buttons, displays)", 7);
        presetBox.addItem("Layout: Roman Sowa's displays (MiDisp, MiDisp3, KWIKAMO)", 8);
        presetBox.setTextWhenNothingSelected("Preset / layout...");

        for (auto* editor : { &monitorView, &variablesView })
        {
            addAndMakeVisible(*editor);
            editor->setMultiLine(true, false);   // no wrapping: one message, one line
            editor->setReadOnly(true);
            editor->setScrollbarsShown(true);
            editor->setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 13.0f, juce::Font::plain)));
            editor->setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff181a1d));
            editor->setColour(juce::TextEditor::textColourId, juce::Colours::lightgrey);
        }

        rescanButton.onClick = [this] { fillPorts(); };
        layoutButton.onClick = [this] { editLayout(); };
        rebootButton.onClick = [this] { reboot(); };
        clearButton.onClick = [this] { monitor.clear(); monitorDirty = true; };
        hexButton.onClick = [this] { hex = !hex; hexButton.setButtonText(hex ? "Hex" : "Dec"); monitorDirty = variablesDirty = true; };
        presetBox.onChange = [this] { if (presetBox.getSelectedId() > 0) { applyPreset(presetBox.getSelectedId()); presetBox.setSelectedId(0, juce::dontSendNotification); } };
        inBox.onChange = [this] { openInput(inBox.getText()); saveLayout(); };
        outBox.onChange = [this] { openOutput(outBox.getText()); saveLayout(); };

        if (!loadLayout()) { makeDefaultLayout(); }
        fillPorts();
        openInput(wantedIn);
        openOutput(wantedOut);
        readTestScript();
        setSize(1720, 1010);
        startTimerHz(30);
    }

    ~PanelComponent() override
    {
        stopTimer();
        if (midiIn != nullptr) midiIn->stop();
        midiIn.reset();
        midiOut.reset();
    }

    std::function<void()> quitRequest;

    //==========================================================================
    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff262a2e));
        const auto mono = juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 15.0f, juce::Font::bold));
        const auto small = juce::Font(juce::FontOptions(12.0f));
        const auto ui = juce::Font(juce::FontOptions(14.0f));
        int index = 0;
        for (auto& e : elements)
        {
            ++index;
            const auto r = e.bounds.toFloat();
            if (r.isEmpty()) continue;
            if (e.type == Element::midisp3)
            {
                // a small colour label: black, the text in the colour sent
                g.setColour(juce::Colours::black); g.fillRoundedRectangle(r, 4.0f);
                g.setColour(juce::Colour(0xff5f6469)); g.drawRoundedRectangle(r.reduced(0.5f), 4.0f, 1.0f);
                const auto text = e.text.paddedRight(' ', 32);
                g.setColour(e.colour == 0 ? juce::Colour(0xff3c3c3c) : colourOfCode(e.colour));
                g.setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 13.0f, juce::Font::bold)));
                g.drawText(text.substring(0, 16).trim(), e.bounds.withHeight(16).withY(e.bounds.getCentreY() - 12), juce::Justification::centred, false);
                g.drawText(text.substring(16, 32).trim(), e.bounds.withHeight(16).withY(e.bounds.getCentreY() + 4), juce::Justification::centred, false);
                g.setFont(small); g.setColour(juce::Colour(0xff969696));
                g.drawText("MiDisp3  ID " + juce::String(e.address - 1).paddedLeft('0', 2), e.bounds.reduced(5, 1), juce::Justification::topLeft, false);
            }
            else if (e.type == Element::kwikamo)
            {
                // eight lines of sixteen, black and white; four marks at each side
                g.setColour(juce::Colours::black); g.fillRoundedRectangle(r, 6.0f);
                g.setColour(juce::Colour(0xff5f6469)); g.drawRoundedRectangle(r.reduced(0.5f), 6.0f, 1.0f);
                g.setFont(small); g.setColour(juce::Colour(0xff969696));
                g.drawText("KWIKAMO  ID " + juce::String(e.address - 1).paddedLeft('0', 2) + "-" + juce::String(e.address + 2).paddedLeft('0', 2) + "   marks " + e.in.text() + " ...",
                           e.bounds.reduced(6, 1), juce::Justification::topLeft, false);
                g.setFont(mono); g.setColour(juce::Colour(0xffebebeb));
                for (int l = 0; e.gen2 && l < 8; ++l)
                {
                    const int c = e.colours2[l];
                    g.setColour(juce::Colour((juce::uint8) (((c >> 5) & 3) * 85), (juce::uint8) (((c >> 2) & 7) * 255 / 7), (juce::uint8) ((c & 3) * 85)));
                    const juce::Rectangle<int> row(e.bounds.getX() + 30, e.bounds.getY() + 18 + l * 18, e.bounds.getWidth() - 60, 18);
                    if (e.bars2[l] >= 0)
                    {
                        g.drawRect(row.reduced(0, 4));
                        g.fillRect(row.reduced(0, 4).withWidth(row.getWidth() * e.bars2[l] / 100));
                    }
                    else
                    {
                        g.setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 9.0f + 2.0f * (float) e.fonts2[l], juce::Font::bold)));
                        g.drawText(e.lines2[l], row, juce::Justification::centredLeft, false);
                    }
                }
                for (int k = 0; !e.gen2 && k < 4; ++k)
                {
                    const auto text = e.texts[k].paddedRight(' ', 32);
                    g.drawText(text.substring(0, 16), e.bounds.getX() + 30, e.bounds.getY() + 18 + k * 36, e.bounds.getWidth() - 60, 18, juce::Justification::centredLeft, false);
                    g.drawText(text.substring(16, 32), e.bounds.getX() + 30, e.bounds.getY() + 36 + k * 36, e.bounds.getWidth() - 60, 18, juce::Justification::centredLeft, false);
                }
                for (int m = 0; m < 8; ++m)
                {
                    g.setColour(e.marks[m] ? juce::Colour(0xffebebeb) : juce::Colour(0xff3c3c3c));
                    g.fillRect(m < 4 ? e.bounds.getX() + 8 : e.bounds.getRight() - 22, e.bounds.getY() + 22 + (m % 4) * 36, 14, 28);
                }
            }
            else if (e.isLabel())
            {
                const auto base = colourOfCode(e.colour);
                const bool lit = e.type == Element::tab && e.lit;
                g.setColour(e.colour == 0 ? juce::Colour(0xff1e2124) : base.withMultipliedBrightness(lit ? 1.0f : 0.42f));
                g.fillRoundedRectangle(r, 6.0f);
                g.setColour(lit ? kOrange : juce::Colour(0xff5f6469));
                g.drawRoundedRectangle(r.reduced(lit ? 1.5f : 0.5f), 6.0f, lit ? 3.0f : 1.0f);
                const bool darkText = lit && (e.colour == 1 || e.colour == 4);
                g.setColour(darkText ? juce::Colours::black : juce::Colours::white);
                g.setFont(mono);
                // A tab shows its label as Tabula Magna's "Smart" mode does (each line trimmed and centred);
                // a text display is a plain 2 x 16 LCD: every character in its place.
                const auto text = e.text.paddedRight(' ', 32);
                const bool smart = e.type == Element::tab;
                const auto line1 = smart ? text.substring(0, 16).trim() : text.substring(0, 16);
                const auto line2 = smart ? text.substring(16, 32).trim() : text.substring(16, 32);
                g.drawText(line1, e.bounds.withHeight(20).withY(e.bounds.getCentreY() - 20), juce::Justification::centred, false);
                g.drawText(line2, e.bounds.withHeight(20).withY(e.bounds.getCentreY()), juce::Justification::centred, false);
                g.setFont(small);
                g.setColour(darkText ? juce::Colour(0xff303030) : juce::Colour(0xff969696));
                g.drawText(e.type == Element::midisp ? "MiDisp  ID " + juce::String(e.address - 1).paddedLeft('0', 2) : juce::String(e.address), e.bounds.reduced(5, 2), juce::Justification::topLeft, false);
                if (e.type == Element::tab)
                {
                    g.drawText(e.mode == 2 ? "disabled" : e.in.text() + (e.mode == 1 ? "  mom." : ""), e.bounds.reduced(5, 2), juce::Justification::bottomRight, false);
                    g.setColour(lit ? kOrange : juce::Colour(0xff3c3c3c));
                    g.fillEllipse(r.getRight() - 16.0f, r.getY() + 5.0f, 10.0f, 10.0f);
                }
            }
            else if (e.type == Element::pad)
            {
                const bool round = e.caption.isNotEmpty();   // the round buttons of the top row and the right column
                const auto shown = launchpadListens() ? launchpadColour(launchpad, e.velocity) : juce::Colour(0xff1e2124);
                g.setColour(shown);
                if (round) g.fillEllipse(r.reduced(r.getWidth() * 0.14f)); else g.fillRoundedRectangle(r, 5.0f);
                g.setColour(e.held ? juce::Colours::white : juce::Colour(0xff5f6469));
                if (round) g.drawEllipse(r.reduced(r.getWidth() * 0.14f), e.held ? 2.5f : 1.0f); else g.drawRoundedRectangle(r.reduced(0.5f), 5.0f, e.held ? 2.5f : 1.0f);
                g.setFont(small);
                g.setColour(shown.getBrightness() > 0.7f ? juce::Colours::black : juce::Colour(0xffb4b4b4));
                g.drawText((e.in.kind == Msg::cc ? "cc " : "") + juce::String(e.in.number), e.bounds, juce::Justification::centred, false);
            }
            else if (e.type == Element::button)
            {
                g.setColour(e.lit ? kOrange : (e.held ? juce::Colour(0xff6a7880) : juce::Colour(0xff464e54)));
                g.fillRoundedRectangle(r, 6.0f);
                g.setColour(e.lit ? juce::Colours::black : juce::Colours::white);
                g.setFont(ui);
                g.drawText(e.caption, e.bounds, juce::Justification::centred, false);
            }
            else if (e.type == Element::numberDisplay)
            {
                g.setColour(juce::Colours::black);
                g.fillRoundedRectangle(r, 6.0f);
                g.setColour(juce::Colour(0xff5f6469));
                g.drawRoundedRectangle(r.reduced(0.5f), 6.0f, 1.0f);
                g.setColour(juce::Colours::lime);
                g.setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 40.0f, juce::Font::bold)));
                g.drawText(e.text, e.bounds.withTrimmedTop(14), juce::Justification::centred, false);
                g.setFont(small);
                g.setColour(juce::Colour(0xff969696));
                g.drawText(e.caption + "  (" + e.in.text() + ")", e.bounds.reduced(6, 2), juce::Justification::topLeft, false);
            }
            else if (e.type == Element::bar)
            {
                g.setColour(juce::Colour(0xff1c1f22));
                g.fillRoundedRectangle(r, 6.0f);
                const float w = (float) juce::jlimit(0.0, 1.0, e.value) * (r.getWidth() - 2.0f);
                g.setColour(juce::Colour(0xff24466e));
                g.fillRoundedRectangle(r.getX() + 1.0f, r.getY() + 1.0f, w, r.getHeight() - 2.0f, 6.0f);
                g.setColour(juce::Colour(0xff5aa0eb));
                g.fillRect(r.getX() + w, r.getY() + 2.0f, 3.0f, r.getHeight() - 4.0f);
                g.setColour(juce::Colour(0xff6e6e6e));
                g.drawRoundedRectangle(r.reduced(0.5f), 6.0f, 1.0f);
                g.setColour(juce::Colours::white);
                g.setFont(ui);
                g.drawText(e.caption + "  (" + e.in.text() + ")   " + juce::String(juce::roundToInt(e.value * 100.0)) + " %",
                    e.bounds.reduced(8, 0), juce::Justification::centredLeft, false);
            }
        }
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(10);
        auto top = area.removeFromTop(30);
        inLabel.setBounds(top.removeFromLeft(54));
        inBox.setBounds(top.removeFromLeft(210));
        top.removeFromLeft(10);
        outLabel.setBounds(top.removeFromLeft(62));
        outBox.setBounds(top.removeFromLeft(210));
        top.removeFromLeft(8);
        rescanButton.setBounds(top.removeFromLeft(70));
        top.removeFromLeft(8);
        presetBox.setBounds(top.removeFromLeft(250));
        top.removeFromLeft(8);
        layoutButton.setBounds(top.removeFromLeft(84));
        top.removeFromLeft(8);
        rebootButton.setBounds(top.removeFromLeft(110));
        top.removeFromLeft(8);
        hexButton.setBounds(top.removeFromLeft(54));
        top.removeFromLeft(8);
        clearButton.setBounds(top.removeFromLeft(110));
        top.removeFromLeft(10);
        statsLabel.setBounds(top);
        area.removeFromTop(10);

        auto right = area.removeFromRight(juce::jmin(560, area.getWidth() / 3));
        area.removeFromRight(10);
        monitorTitle.setBounds(right.removeFromTop(22));
        auto lower = right.removeFromBottom(right.getHeight() * 2 / 5);
        monitorView.setBounds(right.withTrimmedBottom(6));
        variablesTitle.setBounds(lower.removeFromTop(22));
        variablesView.setBounds(lower);
        panelArea = area;
        layoutElements();
    }

    void mouseDown(const juce::MouseEvent& event) override
    {
        const int index = elementAt(event.getPosition());
        if (index < 0) return;
        if (event.mods.isPopupMenu()) { editElement(index); return; }
        auto& e = elements[(size_t) index];
        if (e.type == Element::tab) pressTab(index);
        else if (e.type == Element::pad) pressPad(index, true);
        else if (e.type == Element::button) pressButton(index, true);
        else if (e.type == Element::bar) { dragged = index; dragBar(event.x); }
    }

    void mouseDrag(const juce::MouseEvent& event) override
    {
        if (dragged >= 0) dragBar(event.x);
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        dragged = -1;
        for (int i = 0; i < (int) elements.size(); ++i)
        {
            if (elements[(size_t) i].type == Element::button && elements[(size_t) i].held) pressButton(i, false);
            if (elements[(size_t) i].type == Element::pad && elements[(size_t) i].held) pressPad(i, false);
        }
    }

private:
    //==========================================================================
    // layout
    // A Novation Launchpad: eight round buttons on top, eight rows of eight pads with a round button at their right.
    // model 1: X / Mini Mk3 / Pro in programmer mode (pads notes 11-88 from the bottom left, the round buttons control
    // changes 91-98 and 19-89; nothing lights before the programmer mode message); 2: Mk2 (the same pads, top control
    // changes 104-111, right notes 19-89); 3: the first Launchpads (note = 16 x row + column from the top left, column 8
    // the right buttons, top control changes 104-111).
    void makeLaunchpadLayout(int model)
    {
        launchpad = model;
        launchpadProgrammer = false;
        launchpadLighting = false;
        elements.clear();
        auto add = [this](const juce::String& message, const juce::String& caption)
        {
            Element e; e.type = Element::pad; e.caption = caption; e.in = e.out = Msg::parse(message);
            elements.push_back(e);
        };
        for (int i = 0; i < 8; ++i) add("cc 1 " + juce::String((model == 1 ? 91 : 104) + i), "top");
        for (int row = 0; row < 8; ++row)
        {
            for (int column = 0; column < 8; ++column)
                add("note 1 " + juce::String(model == 3 ? 16 * row + column : (8 - row) * 10 + column + 1), {});
            if (model == 3) add("note 1 " + juce::String(16 * row + 8), "right");
            else add(juce::String(model == 1 ? "cc 1 " : "note 1 ") + juce::String((8 - row) * 10 + 9), "right");
        }
        saveLayout();
        layoutElements();
    }

    // An X / Mini Mk3 / Pro takes colours in programmer mode and in a "lighting custom mode" its user chose on the
    // device itself (factory: Custom 3 and 4) - there without any message of the program.
    bool launchpadListens() const { return launchpad != 1 || launchpadProgrammer || launchpadLighting; }

    // Roman Sowa's displays behind his master controller: two MiDisp (IDs 40, 41 = addresses 41, 42), four MiDisp3
    // (addresses 43-46), one KWIKAMO (addresses 47-50, its marks on the notes 40-47 of channel 16), and the buttons and
    // bars of the stop panel to move things with.
    void makeSowaLayout()
    {
        rows = 1; cols = 8;
        launchpad = 0;
        elements.clear();
        int n = 0;
        for (auto* caption : { "Set", "<<", ">>", "Bank -", "Bank +", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10",
                               "Tutti", "X", "Cresc.", "Page -", "Page +" })
        {
            Element e; e.type = Element::button; e.caption = caption;
            e.in = e.out = Msg::parse("note 16 " + juce::String(n++));
            elements.push_back(e);
        }
        int address = 41;
        for (int i = 0; i < 2; ++i) { Element e; e.type = Element::midisp; e.address = address++; elements.push_back(e); }
        for (int i = 0; i < 4; ++i) { Element e; e.type = Element::midisp3; e.address = address++; elements.push_back(e); }
        { Element e; e.type = Element::kwikamo; e.address = address; e.in = Msg::parse("note 16 40"); elements.push_back(e); }
        int controller = 1;
        for (auto* caption : { "Crescendo", "Swell P.", "Swell I.", "Swell II.", "Swell III.", "Master" })
        {
            Element e; e.type = Element::bar; e.caption = caption;
            e.in = e.out = Msg::parse("cc 16 " + juce::String(controller++));
            elements.push_back(e);
        }
        saveLayout();
        layoutElements();
    }

    void makeDefaultLayout()
    {
        rows = 5; cols = 8;
        launchpad = 0;
        elements.clear();
        for (int i = 0; i < rows * cols; ++i) { Element e; e.type = Element::tab; elements.push_back(e); }
        int n = 0;
        for (auto* caption : { "Set", "<<", ">>", "Bank -", "Bank +", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10",
                               "Tutti", "X", "Cresc.", "Page -", "Page +" })
        {
            Element e; e.type = Element::button; e.caption = caption;
            e.in = e.out = Msg::parse("note 16 " + juce::String(n++));
            elements.push_back(e);
        }
        for (int i = 0; i < 5; ++i) { Element e; e.type = Element::textDisplay; elements.push_back(e); }
        {
            Element e; e.type = Element::numberDisplay; e.caption = "Combination"; e.in = Msg::parse("var 20"); elements.push_back(e);
            e.caption = "Loading %"; e.in = Msg::parse("var 40"); elements.push_back(e);
        }
        int controller = 1;
        for (auto* caption : { "Crescendo", "Swell P.", "Swell I.", "Swell II.", "Swell III.", "Master" })
        {
            Element e; e.type = Element::bar; e.caption = caption;
            e.in = e.out = Msg::parse("cc 16 " + juce::String(controller++));
            elements.push_back(e);
        }
        applyPreset(1);
    }

    void applyPreset(int preset)
    {
        if (preset >= 4 && preset <= 6) { makeLaunchpadLayout(preset - 3); return; }
        if (preset == 7) { makeDefaultLayout(); layoutElements(); return; }
        if (preset == 8) { makeSowaLayout(); return; }
        int tabIndex = 0, displayIndex = 0;
        for (auto& e : elements)
        {
            if (e.type == Element::tab)
            {
                e.address = tabIndex + 1;
                e.mode = 0;
                if (preset == 1) { e.in = Msg::parse("nrpn 1 " + juce::String(tabIndex)); e.out = Msg::parse("nrpn 2 " + juce::String(tabIndex)); }
                else if (preset == 2) e.in = e.out = Msg::parse("nrpn 1 " + juce::String(tabIndex));
                else e.in = e.out = Msg::parse("note 1 " + juce::String(36 + tabIndex));
                ++tabIndex;
            }
        }
        for (auto& e : elements)
            if (e.type == Element::textDisplay) e.address = tabIndex + 1 + displayIndex++;
        saveLayout();
        repaint();
    }

    int countOf(int type) const
    {
        int n = 0;
        for (auto& e : elements) if (e.type == type) ++n;
        return n;
    }

    void layoutElements()
    {
        auto area = panelArea;
        if (area.isEmpty()) return;
        const int gap = 6;
        if (countOf(Element::pad) > 0)   // a Launchpad: a square of nine by nine, the top row first
        {
            const int cell = juce::jmax(20, (juce::jmin(area.getWidth(), area.getHeight()) - 8 * gap) / 9);
            int n = 0;
            for (auto& e : elements)
            {
                if (e.type != Element::pad) { e.bounds = {}; continue; }
                const int row = n < 8 ? 0 : 1 + (n - 8) / 9, column = n < 8 ? n : (n - 8) % 9;
                e.bounds = { area.getX() + column * (cell + gap), area.getY() + row * (cell + gap), cell, cell };
                ++n;
            }
            repaint();
            return;
        }
        const int tabs = countOf(Element::tab);
        const int usedRows = cols > 0 ? (tabs + cols - 1) / cols : 0;
        const int tabW = cols > 0 ? (area.getWidth() - gap * (cols - 1)) / cols : 0;
        const int tabH = juce::jlimit(54, 84, usedRows > 0 ? (area.getHeight() - 330) / usedRows - gap : 84);
        int n = 0;
        for (auto& e : elements)
            if (e.type == Element::tab)
            {
                e.bounds = { area.getX() + (n % cols) * (tabW + gap), area.getY() + (n / cols) * (tabH + gap), tabW, tabH };
                ++n;
            }
        int y = area.getY() + usedRows * (tabH + gap) + 8;
        auto flow = [&](int type, int height, std::function<int(const Element&)> widthOf)
        {
            int x = area.getX();
            bool any = false;
            for (auto& e : elements)
                if (e.type == type)
                {
                    const int w = widthOf(e);
                    if (x + w > area.getRight() && x > area.getX()) { x = area.getX(); y += height + gap; }
                    e.bounds = { x, y, w, height };
                    x += w + gap;
                    any = true;
                }
            if (any) y += height + 12;
        };
        flow(Element::button, 30, [](const Element& e) { return e.caption.length() < 3 ? 52 : 12 + e.caption.length() * 9; });
        flow(Element::textDisplay, 72, [](const Element&) { return 216; });
        flow(Element::midisp, 72, [](const Element&) { return 216; });
        flow(Element::midisp3, 54, [](const Element&) { return 170; });
        flow(Element::kwikamo, 170, [](const Element&) { return 250; });
        flow(Element::numberDisplay, 72, [](const Element&) { return 216; });
        flow(Element::bar, 30, [](const Element&) { return 300; });
        repaint();
    }

    int elementAt(juce::Point<int> p) const
    {
        for (int i = 0; i < (int) elements.size(); ++i)
            if (elements[(size_t) i].bounds.contains(p)) return i;
        return -1;
    }

    //==========================================================================
    // the layout file
    void saveLayout()
    {
        if (loading) return;
        auto* root = new juce::DynamicObject();
        root->setProperty("rows", rows);
        root->setProperty("cols", cols);
        root->setProperty("launchpad", launchpad);
        root->setProperty("midiIn", wantedIn);
        root->setProperty("midiOut", wantedOut);
        juce::Array<juce::var> list;
        for (auto& e : elements)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty("type", e.typeName());
            if (e.caption.isNotEmpty()) o->setProperty("caption", e.caption);
            if (e.hasAddress()) o->setProperty("address", e.address);
            if (e.type != Element::textDisplay) o->setProperty("in", e.in.text());
            if (e.type == Element::tab || e.type == Element::button || e.type == Element::bar || e.type == Element::pad) o->setProperty("out", e.out.text());
            if (e.type == Element::tab) o->setProperty("mode", e.mode == 1 ? "momentary" : e.mode == 2 ? "disabled" : "onoff");
            if (e.type == Element::bar) o->setProperty("max", e.maximum);
            list.add(juce::var(o));
        }
        root->setProperty("elements", list);
        layoutFile.getParentDirectory().createDirectory();
        layoutFile.replaceWithText(juce::JSON::toString(juce::var(root)));
    }

    bool loadLayout()
    {
        if (!layoutFile.existsAsFile()) return false;
        const auto root = juce::JSON::parse(layoutFile);
        const auto* list = root.getProperty("elements", {}).getArray();
        if (list == nullptr || list->isEmpty()) return false;
        loading = true;
        rows = juce::jlimit(1, 16, (int) root.getProperty("rows", 5));
        cols = juce::jlimit(1, 16, (int) root.getProperty("cols", 8));
        launchpad = juce::jlimit(0, 3, (int) root.getProperty("launchpad", 0));
        wantedIn = root.getProperty("midiIn", {}).toString();
        wantedOut = root.getProperty("midiOut", {}).toString();
        elements.clear();
        for (auto& item : *list)
        {
            Element e;
            const auto type = item.getProperty("type", "tab").toString();
            e.type = type == "button" ? Element::button : type == "text" ? Element::textDisplay : type == "number" ? Element::numberDisplay
                : type == "bar" ? Element::bar : type == "pad" ? Element::pad : type == "midisp" ? Element::midisp : type == "midisp3" ? Element::midisp3
                : type == "kwikamo" ? Element::kwikamo : Element::tab;
            e.caption = item.getProperty("caption", {}).toString();
            e.address = (int) item.getProperty("address", 0);
            e.in = Msg::parse(item.getProperty("in", "-").toString());
            e.out = Msg::parse(item.getProperty("out", "-").toString());
            const auto mode = item.getProperty("mode", "onoff").toString();
            e.mode = mode == "momentary" ? 1 : mode == "disabled" ? 2 : 0;
            e.maximum = juce::jmax(1, (int) item.getProperty("max", 127));
            elements.push_back(e);
        }
        loading = false;
        return true;
    }

    //==========================================================================
    // editing
    void editElement(int index)
    {
        auto& e = elements[(size_t) index];
        auto* box = new juce::AlertWindow("The " + e.typeName() + " " + (e.caption.isNotEmpty() ? e.caption : juce::String(e.address)),
            "A message: note <channel> <number> | cc <channel> <number> | nrpn <channel> <number> | pc <channel> <number> | var <id> | lcd <address> | -",
            juce::MessageBoxIconType::NoIcon, this);
        const int type = e.type;
        const bool addressed = e.hasAddress(), sowa = type == Element::midisp || type == Element::midisp3 || type == Element::kwikamo;
        if (!addressed) box->addTextEditor("caption", e.caption, "Caption");
        if (addressed) box->addTextEditor("address", juce::String(e.address), sowa ? "Display address (= its ID + 1; a KWIKAMO takes four in a row)" : "Display address (as Hauptwerk shows it, 1 = LCD 001)");
        if (type == Element::kwikamo) box->addTextEditor("in", e.in.text(), "The note of its first mark (eight notes in a row)");
        else if (type != Element::textDisplay && !sowa) box->addTextEditor("in", e.in.text(), type == Element::numberDisplay ? "Shows the value of" : "Follows (LED / value)");
        if (type == Element::tab || type == Element::button || type == Element::bar) box->addTextEditor("out", e.out.text(), "Sends");
        if (type == Element::tab) box->addComboBox("mode", { "ON/OFF", "Momentary", "Disabled" }, "Mode");
        if (type == Element::tab) box->getComboBoxComponent("mode")->setSelectedItemIndex(e.mode);
        if (type == Element::bar) box->addTextEditor("max", juce::String(e.maximum), "The value that is 100 % (127, 100, 16383 ...)");
        box->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
        box->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        box->enterModalState(true, juce::ModalCallbackFunction::create([this, box, index, type, addressed, sowa](int result)
        {
            if (result != 1 || index >= (int) elements.size()) return;
            auto& el = elements[(size_t) index];
            if (!addressed) el.caption = box->getTextEditorContents("caption");
            if (addressed) el.address = box->getTextEditorContents("address").getIntValue();
            if (type == Element::kwikamo || (type != Element::textDisplay && !sowa)) el.in = Msg::parse(box->getTextEditorContents("in"));
            if (type == Element::tab || type == Element::button || type == Element::bar) el.out = Msg::parse(box->getTextEditorContents("out"));
            if (type == Element::tab) el.mode = box->getComboBoxComponent("mode")->getSelectedItemIndex();
            if (type == Element::bar) el.maximum = juce::jmax(1, box->getTextEditorContents("max").getIntValue());
            saveLayout();
            layoutElements();
        }), true);
    }

    void editLayout()
    {
        juce::StringArray captions;
        for (auto& e : elements) if (e.type == Element::button) captions.add(e.caption);
        auto* box = new juce::AlertWindow("Layout of the panel", "How many of everything. What is there keeps its settings.",
            juce::MessageBoxIconType::NoIcon, this);
        box->addTextEditor("rows", juce::String(rows), "Rows of tabs");
        box->addTextEditor("cols", juce::String(cols), "Tabs in a row");
        box->addTextEditor("buttons", captions.joinIntoString(", "), "Momentary buttons (captions, separated by commas)");
        box->addTextEditor("texts", juce::String(countOf(Element::textDisplay)), "Text displays (2 x 16)");
        box->addTextEditor("numbers", juce::String(countOf(Element::numberDisplay)), "Number displays");
        box->addTextEditor("bars", juce::String(countOf(Element::bar)), "Value bars");
        box->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
        box->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        box->enterModalState(true, juce::ModalCallbackFunction::create([this, box](int result)
        {
            if (result != 1) return;
            rows = juce::jlimit(1, 16, box->getTextEditorContents("rows").getIntValue());
            cols = juce::jlimit(1, 16, box->getTextEditorContents("cols").getIntValue());
            auto wantedButtons = juce::StringArray::fromTokens(box->getTextEditorContents("buttons"), ",", "");
            wantedButtons.trim();
            wantedButtons.removeEmptyStrings();
            std::vector<Element> old = std::move(elements);
            elements.clear();
            auto take = [&](int type, int count, std::function<void(Element&, int)> fresh)
            {
                int n = 0;
                for (auto& e : old) if (e.type == type && n < count) { elements.push_back(e); ++n; }
                for (; n < count; ++n) { Element e; e.type = type; fresh(e, n); elements.push_back(e); }
            };
            take(Element::tab, rows * cols, [](Element& e, int n) { e.address = n + 1; e.in = Msg::parse("nrpn 1 " + juce::String(n)); e.out = Msg::parse("nrpn 2 " + juce::String(n)); });
            take(Element::button, wantedButtons.size(), [](Element& e, int n) { e.in = e.out = Msg::parse("note 16 " + juce::String(n)); });
            int b = 0;
            for (auto& e : elements) if (e.type == Element::button) e.caption = wantedButtons[b++];
            const int tabs = rows * cols;
            take(Element::textDisplay, juce::jlimit(0, 64, box->getTextEditorContents("texts").getIntValue()), [tabs](Element& e, int n) { e.address = tabs + n + 1; });
            take(Element::numberDisplay, juce::jlimit(0, 32, box->getTextEditorContents("numbers").getIntValue()), [](Element& e, int n) { e.caption = "Number " + juce::String(n + 1); });
            take(Element::bar, juce::jlimit(0, 32, box->getTextEditorContents("bars").getIntValue()), [](Element& e, int n) { e.caption = "Bar " + juce::String(n + 1); e.in = e.out = Msg::parse("cc 16 " + juce::String(n + 1)); });
            saveLayout();
            layoutElements();
        }), true);
    }

    //==========================================================================
    // MIDI ports
    void fillPorts()
    {
        inBox.clear(juce::dontSendNotification);
        outBox.clear(juce::dontSendNotification);
        inBox.addItem("(none)", 1);
        outBox.addItem("(none)", 1);
        int id = 2;
        for (auto& d : juce::MidiInput::getAvailableDevices()) inBox.addItem(d.name, id++);
        id = 2;
        for (auto& d : juce::MidiOutput::getAvailableDevices()) outBox.addItem(d.name, id++);
        inBox.setText(wantedIn.isNotEmpty() ? wantedIn : "(none)", juce::dontSendNotification);
        outBox.setText(wantedOut.isNotEmpty() ? wantedOut : "(none)", juce::dontSendNotification);
    }

    void openInput(const juce::String& name)
    {
        if (midiIn != nullptr) { midiIn->stop(); midiIn.reset(); }
        wantedIn = name == "(none)" ? juce::String() : name;
        if (wantedIn.isEmpty()) return;
        for (auto& d : juce::MidiInput::getAvailableDevices())
            if (d.name == wantedIn)
            {
                midiIn = juce::MidiInput::openDevice(d.identifier, this);
                if (midiIn != nullptr) midiIn->start();
                note(midiIn != nullptr ? "MIDI in opened: " + wantedIn : "MIDI in NOT opened: " + wantedIn);
                return;
            }
        note("MIDI in not found: " + wantedIn);
    }

    void openOutput(const juce::String& name)
    {
        midiOut.reset();
        wantedOut = name == "(none)" ? juce::String() : name;
        if (wantedOut.isEmpty()) return;
        for (auto& d : juce::MidiOutput::getAvailableDevices())
            if (d.name == wantedOut)
            {
                midiOut = juce::MidiOutput::openDevice(d.identifier);
                note(midiOut != nullptr ? "MIDI out opened: " + wantedOut : "MIDI out NOT opened: " + wantedOut);
                return;
            }
        note("MIDI out not found: " + wantedOut);
    }

    void handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& message) override
    {
        const juce::ScopedLock lock(pendingLock);   // the MIDI thread: only the queue is touched
        pending.push_back(message);
    }

    //==========================================================================
    // what goes out
    void transmit(const juce::MidiMessage& message, const juce::String& meaning)
    {
        addMonitorLine(true, message, meaning);
        bytesOutThisSecond += message.getRawDataSize();
        if (loopback) { const juce::ScopedLock lock(pendingLock); pending.push_back(message); }
        else if (midiOut != nullptr) midiOut->sendMessageNow(message);
    }

    void sendSwitch(const Msg& m, bool on, const juce::String& who)
    {
        const auto meaning = who + (on ? " on" : " off");
        switch (m.kind)
        {
            case Msg::note: transmit(on ? juce::MidiMessage::noteOn(m.channel, m.number, (juce::uint8) 127) : juce::MidiMessage::noteOff(m.channel, m.number), meaning); break;
            case Msg::cc: transmit(juce::MidiMessage::controllerEvent(m.channel, m.number, on ? 127 : 0), meaning); break;
            case Msg::nrpn: sendNrpn(m, on ? 127 : 0, false, meaning); break;
            case Msg::pc: if (on) transmit(juce::MidiMessage::programChange(m.channel, m.number), meaning); break;
            default: break;
        }
    }

    void sendNrpn(const Msg& m, int value, bool fourteenBits, const juce::String& meaning)
    {
        transmit(juce::MidiMessage::controllerEvent(m.channel, 99, (m.number >> 7) & 127), "NRPN number, high part");
        transmit(juce::MidiMessage::controllerEvent(m.channel, 98, m.number & 127), "NRPN number, low part");
        if (fourteenBits)
        {
            transmit(juce::MidiMessage::controllerEvent(m.channel, 6, (value >> 7) & 127), "NRPN value, high part");
            transmit(juce::MidiMessage::controllerEvent(m.channel, 38, value & 127), meaning);
        }
        else transmit(juce::MidiMessage::controllerEvent(m.channel, 6, value & 127), meaning);
    }

    void pressTab(int index)
    {
        auto& e = elements[(size_t) index];
        const auto who = "tab " + juce::String(index + 1) + " pressed:";
        if (e.mode == 2) return;
        if (e.mode == 1) { sendSwitch(e.out, true, who); return; }
        e.lit = !e.lit;                       // as Tabula Magna: the tab keeps its own state and reports it
        logState(e, index);
        sendSwitch(e.out, e.lit, who);
        repaint(e.bounds);
    }

    // A Launchpad's pad: note on with a velocity when pressed, note on with velocity 0 when let go (never a note off);
    // a round button of the newer ones: control change 127 / 0.
    void pressPad(int index, bool down)
    {
        auto& e = elements[(size_t) index];
        e.held = down;
        const auto who = "pad " + e.out.text() + (down ? " pressed" : " released");
        const int channel = juce::jlimit(1, 16, e.out.channel);
        if (e.out.kind == Msg::note) transmit(juce::MidiMessage(0x90 | (channel - 1), e.out.number & 127, down ? 127 : 0), who);
        else if (e.out.kind == Msg::cc) transmit(juce::MidiMessage::controllerEvent(channel, e.out.number, down ? 127 : 0), who);
        repaint(e.bounds);
    }

    void pressButton(int index, bool down)
    {
        auto& e = elements[(size_t) index];
        e.held = down;
        const auto who = "button " + e.caption + (down ? " pressed:" : " released:");
        if (down) sendSwitch(e.out, true, who);
        else if (e.out.kind == Msg::note || e.out.kind == Msg::cc) sendSwitch(e.out, false, who);
        repaint(e.bounds);
    }

    void dragBar(int x)
    {
        if (dragged < 0) return;
        auto& e = elements[(size_t) dragged];
        setBar(dragged, juce::jlimit(0.0, 1.0, (double) (x - e.bounds.getX()) / (double) juce::jmax(1, e.bounds.getWidth())));
    }

    void setBar(int index, double value)
    {
        auto& e = elements[(size_t) index];
        const int raw = juce::roundToInt(value * e.maximum);
        if (juce::roundToInt(e.value * e.maximum) == raw) return;
        e.value = (double) raw / (double) e.maximum;
        const auto who = "bar " + e.caption + " = " + juce::String(raw);
        if (e.out.kind == Msg::cc) transmit(juce::MidiMessage::controllerEvent(e.out.channel, e.out.number, juce::jlimit(0, 127, raw)), who);
        else if (e.out.kind == Msg::nrpn) sendNrpn(e.out, raw, e.maximum > 127, who);
        logState(e, index);
        repaint(e.bounds);
    }

    //==========================================================================
    // what comes in
    juce::String process(const juce::MidiMessage& m)
    {
        if (m.isSysEx()) return processSysEx(m.getSysExData(), m.getSysExDataSize());
        const int ch = m.getChannel();
        if (m.isNoteOn()) return dispatch(Msg::note, ch, m.getNoteNumber(), m.getVelocity(), "note " + juce::String(m.getNoteNumber()) + " on, velocity " + juce::String((int) m.getVelocity()) + ", ch " + juce::String(ch));
        if (m.isNoteOff()) return dispatch(Msg::note, ch, m.getNoteNumber(), 0, "note " + juce::String(m.getNoteNumber()) + " off, ch " + juce::String(ch));
        if (m.isProgramChange()) return dispatch(Msg::pc, ch, m.getProgramChangeNumber(), 127, "program " + juce::String(m.getProgramChangeNumber()) + ", ch " + juce::String(ch));
        if (m.isController() && ch >= 1 && ch <= 16)
        {
            const int n = m.getControllerNumber(), v = m.getControllerValue();
            auto& s = nrpnState[ch - 1];
            if (n == 99) { s.high = v; s.selected = true; return "NRPN number, high part " + juce::String(v); }
            if (n == 98) { s.low = v; s.selected = true; return "NRPN number, low part " + juce::String(v); }
            if (n == 101 || n == 100) { s.selected = false; return "RPN number"; }
            const int number = (s.high << 7) | s.low;
            if (n == 6 && s.selected) { s.value = v; return dispatch(Msg::nrpn, ch, number, v, "NRPN " + juce::String(number) + " = " + juce::String(v) + ", ch " + juce::String(ch)); }
            if (n == 38 && s.selected)
            {
                const int wide = (s.value << 7) | v;
                juce::String targets;
                for (int i = 0; i < (int) elements.size(); ++i)
                {
                    auto& e = elements[(size_t) i];
                    if (e.type == Element::bar && e.maximum > 127 && e.in.is(Msg::nrpn, ch, number))
                    { e.value = juce::jlimit(0.0, 1.0, (double) wide / e.maximum); targets << " bar " << e.caption; logState(e, i); repaint(e.bounds); }
                }
                return "NRPN " + juce::String(number) + " value, low part: " + juce::String(wide) + (targets.isEmpty() ? juce::String() : " ->" + targets);
            }
            return dispatch(Msg::cc, ch, n, v, "CC " + juce::String(n) + " = " + juce::String(v) + ", ch " + juce::String(ch));
        }
        return "(not understood)";
    }

    juce::String dispatch(int kind, int channel, int number, int value, const juce::String& head)
    {
        juce::String targets;
        // The first Launchpads (Launchpad, S, Mini): B0 00 00 = reset, every LED off; B0 00 7D-7F = every LED on
        // (the test at low, medium, full brightness).
        if (launchpad == 3 && kind == Msg::cc && channel == 1 && number == 0 && (value == 0 || value >= 125))
        {
            const int level = value == 0 ? 0 : value - 124;
            for (auto& e : elements) if (e.type == Element::pad) e.velocity = 12 + level * 17;
            logLine(value == 0 ? "STATE launchpad reset: every LED off" : "STATE launchpad test: every LED on, brightness " + juce::String(level));
            repaint();
            return head + (value == 0 ? " -> Launchpad reset: every LED off" : " -> every LED on");
        }
        for (int i = 0; i < (int) elements.size(); ++i)
        {
            auto& e = elements[(size_t) i];
            if (e.type == Element::pad)
            {
                // channel 1 = a steady colour; the newer Launchpads take a note or a control change for any pad
                const bool mine = channel == 1 && number == e.in.number
                    && (launchpad == 3 ? kind == e.in.kind : (kind == Msg::note || kind == Msg::cc));
                if (!mine) continue;
                if (!launchpadListens()) { targets << " (the Launchpad is neither in programmer mode nor in a lighting custom mode: nothing lights)"; continue; }
                e.velocity = value;
                targets << " pad " << e.in.number << " colour " << value;
                logLine("STATE pad " + e.in.text() + " colour=" + juce::String(value));
                repaint(e.bounds);
                continue;
            }
            if (e.type == Element::kwikamo)
            {
                // its eight marks: the notes in.number .. in.number + 7 on its channel
                if (kind != Msg::note || e.in.kind != Msg::note || channel != e.in.channel || number < e.in.number || number > e.in.number + 7) continue;
                const int mark = number - e.in.number;
                e.marks[mark] = value >= 64;
                targets << " KWIKAMO mark " << (mark + 1) << (e.marks[mark] ? " lit" : " dark");
                logLine("STATE kwikamo " + juce::String(e.address) + " mark " + juce::String(mark + 1) + (e.marks[mark] ? " lit" : " dark"));
                repaint(e.bounds);
                continue;
            }
            if (!e.in.is(kind, channel, number)) continue;
            if (e.type == Element::tab)
            {
                if (e.mode == 2) { targets << " (tab " << (i + 1) << " is disabled)"; continue; }
                e.lit = value >= 64;
                targets << " tab " << (i + 1) << (e.lit ? " lit" : " dark");
            }
            else if (e.type == Element::button) { e.lit = value >= 64; targets << " button " << e.caption << (e.lit ? " lit" : " dark"); }
            else if (e.type == Element::numberDisplay) { e.text = juce::String(kind == Msg::pc ? number : value); targets << " number " << e.caption; }
            else if (e.type == Element::bar) { e.value = juce::jlimit(0.0, 1.0, (double) value / e.maximum); targets << " bar " << e.caption; }
            else continue;
            logState(e, i);
            repaint(e.bounds);
        }
        return head + (targets.isEmpty() ? "   (nothing here follows it)" : "  ->" + targets);
    }

    juce::String processSysEx(const juce::uint8* d, int n)
    {
        if (n == 7 && d[0] == 0x00 && d[1] == 0x20 && d[2] == 0x29 && d[3] == 0x02 && d[5] == 0x0e)   // Novation: programmer / live mode
        {
            const juce::String model = d[4] == 0x0c ? "Launchpad X" : d[4] == 0x0d ? "Launchpad Mini Mk3" : d[4] == 0x0e ? "Launchpad Pro Mk3" : "another Novation device";
            if (launchpad == 1 && d[4] == 0x0c)
            {
                launchpadProgrammer = d[6] == 1;
                if (!launchpadProgrammer) for (auto& e : elements) e.velocity = 0;
                logLine(juce::String("STATE launchpad programmer=") + (launchpadProgrammer ? "1" : "0"));
                repaint();
            }
            return model + ": " + (d[6] == 1 ? "programmer mode" : "live mode") + (launchpad == 1 && d[4] != 0x0c ? "   (not for this one)" : "");
        }
        if (n >= 5 && d[0] == 0x00 && d[1] == 0x20 && d[2] == 0x7a && d[3] == 0x7c)   // Roman Sowa's new display message
        {
            const int address = d[4] + 1;
            int line = 1, font = -1, colour = -1, bar = -1;
            bool cleared = false;
            juce::String text, summary;
            std::vector<std::tuple<int, int, int, int, juce::String, bool>> rows;   // line, font, colour, bar, text, filled to its end
            auto commit = [&](bool filled)
            {
                if (text.isNotEmpty() || bar >= 0 || filled) rows.emplace_back(line, font, colour, bar, text, filled);
                text.clear(); bar = -1;
            };
            for (int i = 5; i < n; ++i)
            {
                const int b = d[i];
                if (b == 1 && i + 1 < n) { commit(false); line = d[++i]; }
                else if (b == 2 && i + 1 < n) colour = d[++i];
                else if (b == 3) { commit(false); cleared = true; rows.clear(); }
                else if (b == 4 && i + 1 < n) font = d[++i];
                else if ((b == 5 || b == 6) && i + 2 < n) i += 2;
                else if (b == 7 && i + 1 < n) ++i;
                else if (b == 10) { commit(false); ++line; }
                else if (b == 11) { commit(true); ++line; }
                else if (b == 31 && i + 2 < n) { bar = d[i + 2]; i += 2; }
                else if (b >= 32) text << juce::String::charToString((juce::juce_wchar) b);
                else summary << " [unknown command " << b << "]";
            }
            commit(false);
            for (auto& e : elements)
            {
                if (!e.hasAddress() || e.address != address) continue;
                e.gen2 = true;
                if (cleared) for (int l = 0; l < 8; ++l) { e.lines2[l].clear(); e.bars2[l] = -1; }
                for (auto& [rowLine, rowFont, rowColour, rowBar, rowText, filled] : rows)
                {
                    if (rowLine < 1 || rowLine > 8) continue;
                    const int l = rowLine - 1;
                    if (rowFont >= 1) e.fonts2[l] = rowFont;
                    if (rowColour >= 0) e.colours2[l] = rowColour;
                    e.bars2[l] = rowBar;
                    e.lines2[l] = filled || rowText.length() >= e.lines2[l].length() ? rowText : rowText + e.lines2[l].substring(rowText.length());
                }
                if (e.type != Element::kwikamo) e.text = e.lines2[0].paddedRight(' ', 16).substring(0, 16) + e.lines2[1];
                repaint(e.bounds);
            }
            if (cleared) logLine("STATE sowa2 " + juce::String(address) + " cleared");
            for (auto& [rowLine, rowFont, rowColour, rowBar, rowText, filled] : rows)
                logLine("STATE sowa2 " + juce::String(address) + " line " + juce::String(rowLine) + " font " + juce::String(rowFont) + " colour "
                        + juce::String::toHexString(juce::jmax(0, rowColour)).paddedLeft('0', 2) + (rowBar >= 0 ? " bar " + juce::String(rowBar) + " %" : " '" + rowText + "'") + (filled ? " fill" : ""));
            return "Sowa display " + juce::String(address) + " (new protocol): " + juce::String((int) rows.size()) + " line(s)" + (cleared ? ", screen cleared" : "") + summary;
        }
        if (n < 2 || d[0] != 0x7d) return "SysEx of another maker (" + juce::String(n) + " bytes)";
        if (d[1] == 0x02 && n == 2)
        {
            for (auto& e : elements) { e.text.clear(); e.colour = 0; e.lit = false; if (e.type == Element::tab) e.mode = 0; for (auto& t : e.texts) t.clear(); }
            repaint();
            logLine("STATE restore: every label, colour and lamp cleared, every tab ON/OFF");
            return "Tabula restore: every label, colour and lamp cleared";
        }
        if (d[1] == 0x01 && n >= 37)
        {
            const int address = (d[2] | (d[3] << 7)) + 1;
            const int colour = d[4];
            const auto text = asciiOf(d + 5, 32);
            juce::String targets;
            if (address == 128)
            {
                const auto command = text.substring(0, 16).trim(), argument = text.substring(16).trim();
                if (command == "ButtonMode")
                {
                    const int tab = argument.upToFirstOccurrenceOf(" ", false, false).getIntValue();
                    const auto mode = argument.fromFirstOccurrenceOf(" ", false, false).trim();
                    int count = 0;
                    for (auto& e : elements)
                        if (e.type == Element::tab && ++count == tab) e.mode = mode == "Momentary" ? 1 : mode == "Disabled" ? 2 : 0;
                    repaint();
                }
                return "Tabula settings command (address 128): " + command + " = " + argument;
            }
            for (int i = 0; i < (int) elements.size(); ++i)
            {
                auto& e = elements[(size_t) i];
                if (e.type == Element::kwikamo && address >= e.address && address < e.address + 4)
                {
                    e.texts[address - e.address] = text;
                    targets << " KWIKAMO lines " << ((address - e.address) * 2 + 1) << "-" << ((address - e.address) * 2 + 2);
                    logLine("STATE kwikamo " + juce::String(e.address) + " lines " + juce::String((address - e.address) * 2 + 1) + "-" + juce::String((address - e.address) * 2 + 2)
                            + " '" + text.substring(0, 16) + "|" + text.substring(16) + "'");
                    repaint(e.bounds);
                    continue;
                }
                const bool label = e.isLabel() && e.address == address;
                const bool number = e.type == Element::numberDisplay && e.in.is(Msg::lcd, 0, address);
                if (!label && !number) continue;
                e.text = number ? text.trim() : text;
                if (label) e.colour = colour;
                targets << " " << e.typeName() << " " << (label && e.type == Element::tab ? juce::String(i + 1) : e.caption);
                logState(e, i);
                repaint(e.bounds);
            }
            return "label " + juce::String(address) + " " + colourName(colour) + " '" + text.substring(0, 16) + "|" + text.substring(16) + "'"
                + (targets.isEmpty() ? "   (no display has this address)" : "  ->" + targets);
        }
        int id = -1, whole = 0;
        juce::String shown;
        if (d[1] == 0x1b && n >= 4) { id = d[2]; whole = d[3]; shown = juce::String(whole); }
        else if (d[1] == 0x1a && n >= 7)
        {
            id = d[2];
            whole = (d[3] << 21) | (d[4] << 14) | (d[5] << 7) | d[6];
            if ((whole & 0x08000000) != 0) whole -= 0x10000000;
            shown = juce::String(whole);
        }
        else if (d[1] == 0x19 && n >= 18) { id = d[2]; shown = asciiOf(d + 3, 16); }
        if (id < 0) return "Hauptwerk SysEx of type " + juce::String::toHexString((int) d[1]) + " (" + juce::String(n) + " bytes) - not understood";
        variables[id] = shown;
        variablesDirty = true;
        juce::String targets;
        for (int i = 0; i < (int) elements.size(); ++i)
        {
            auto& e = elements[(size_t) i];
            if (!e.in.is(Msg::var, 0, id)) continue;
            if (e.type == Element::numberDisplay) e.text = shown.trim();
            else if (e.type == Element::bar) e.value = juce::jlimit(0.0, 1.0, (double) whole / e.maximum);
            else if (e.type == Element::tab || e.type == Element::button) e.lit = whole != 0;
            targets << " " << e.typeName() << " " << (e.caption.isNotEmpty() ? e.caption : juce::String(i + 1));
            logState(e, i);
            repaint(e.bounds);
        }
        return "var " + juce::String(id) + " " + variableName(id) + " = " + shown.trimEnd() + (targets.isEmpty() ? juce::String() : "  ->" + targets);
    }

    void reboot()
    {
        for (auto& e : elements) { e.text.clear(); e.colour = 0; e.lit = false; e.held = false; e.value = 0.0; e.velocity = 0; for (auto& t : e.texts) t.clear(); for (auto& m : e.marks) m = false; }
        launchpadProgrammer = false;
        variables.clear();
        variablesDirty = true;
        note("The panel was switched off and on: it knows nothing now. What appears was sent again.");
        logLine("STATE reboot");
        repaint();
    }

    //==========================================================================
    // the monitor and the log
    void note(const juce::String& text)
    {
        MonitorLine line;
        line.meaning = "--- " + text;
        monitor.push_back(line);
        monitorDirty = true;
        logLine("NOTE " + text);
    }

    juce::String bytesText(const juce::MemoryBlock& block) const
    {
        const auto* d = static_cast<const juce::uint8*>(block.getData());
        const int n = (int) block.getSize();
        juce::String text;
        for (int i = 0; i < n; ++i)
        {
            if (i == 7 && n > 9) { text << ".. "; i = n - 2; continue; }   // a long SysEx: its head and its last byte (the log has it whole)
            text << (hex ? juce::String::toHexString((int) d[i]).paddedLeft('0', 2).toUpperCase() : juce::String((int) d[i])) << " ";
        }
        return text;
    }

    void addMonitorLine(bool out, const juce::MidiMessage& message, const juce::String& meaning)
    {
        MonitorLine line;
        line.out = out;
        line.bytes.append(message.getRawData(), (size_t) message.getRawDataSize());
        line.meaning = meaning;
        monitor.push_back(line);
        while (monitor.size() > 400) monitor.pop_front();
        monitorDirty = true;
        if (logFile != juce::File())
        {
            juce::String all;
            const auto* d = message.getRawData();
            for (int i = 0; i < message.getRawDataSize(); ++i) all << juce::String::toHexString((int) d[i]).paddedLeft('0', 2).toUpperCase() << " ";
            logLine(juce::String(out ? "OUT " : "IN  ") + all + "| " + meaning);
        }
    }

    void logState(const Element& e, int index)
    {
        if (logFile == juce::File()) return;
        logLine("STATE " + e.typeName() + " " + juce::String(index + 1) + (e.caption.isNotEmpty() ? " \"" + e.caption + "\"" : juce::String())
            + " lit=" + juce::String(e.lit ? 1 : 0) + " colour=" + juce::String(e.colour) + " value=" + juce::String(e.value, 3) + " text='" + e.text + "'");
    }

    void logLine(const juce::String& text)
    {
        if (logFile == juce::File()) return;
        logFile.appendText(juce::String(juce::Time::getMillisecondCounterHiRes() / 1000.0 - startSeconds, 3) + " " + text + "\r\n");
    }

    void refreshViews()
    {
        if (monitorDirty)
        {
            monitorDirty = false;
            juce::String text;
            const int first = juce::jmax(0, (int) monitor.size() - 200);
            for (int i = first; i < (int) monitor.size(); ++i)
            {
                const auto& line = monitor[(size_t) i];
                if (line.bytes.getSize() == 0) { text << line.meaning << "\n"; continue; }
                text << (line.out ? "out  " : "in   ") << bytesText(line.bytes).paddedRight(' ', hex ? 27 : 35) << " " << line.meaning << "\n";
            }
            monitorView.setText(text, false);
            monitorView.moveCaretToEnd();
        }
        if (variablesDirty)
        {
            variablesDirty = false;
            juce::String text;
            for (auto& v : variables)
                text << juce::String(v.first).paddedLeft(' ', 3)   // decimal always, as Hauptwerk's own list
                     << "  " << variableName(v.first).paddedRight(' ', 44) << " " << v.second << "\n";
            variablesView.setText(text, false);
        }
    }

    //==========================================================================
    // the test script
    struct TestAct { double at = 0.0; juce::StringArray fields; bool done = false; };

    void readTestScript()
    {
        for (auto& part : juce::StringArray::fromTokens(juce::SystemStats::getEnvironmentVariable("MIDIPANEL_TEST", {}), "^", ""))
        {
            auto fields = juce::StringArray::fromTokens(part, "|", "");
            if (fields.size() < 2) continue;
            TestAct act;
            act.at = fields[0].getDoubleValue();
            fields.remove(0);
            act.fields = fields;
            script.push_back(act);
        }
    }

    static juce::MidiMessage messageFromHex(const juce::String& text)
    {
        juce::MemoryBlock block;
        block.loadFromHexString(text);
        return juce::MidiMessage(block.getData(), (int) block.getSize());
    }

    void runAct(const juce::StringArray& f)
    {
        const auto act = f[0];
        logLine("TEST " + f.joinIntoString("|"));
        if (act == "press" && f[1] == "tab") { const int n = f[2].getIntValue(), tabs = countOf(Element::tab); if (n >= 1 && n <= tabs) pressTab(n - 1); }
        else if (act == "press" && f[1] == "button")
        {
            for (int i = 0; i < (int) elements.size(); ++i)
                if (elements[(size_t) i].type == Element::button && elements[(size_t) i].caption == f[2]) { pressButton(i, true); pressButton(i, false); }
        }
        else if (act == "press" && f[1] == "pad")   // "press|pad|<note or cc number>"
        {
            for (int i = 0; i < (int) elements.size(); ++i)
                if (elements[(size_t) i].type == Element::pad && elements[(size_t) i].out.number == f[2].getIntValue()) { pressPad(i, true); pressPad(i, false); break; }
        }
        else if (act == "lighting")   // "lighting|<0 or 1>": the user put the X / Mini Mk3 / Pro into a lighting custom mode on the device
        {
            launchpadLighting = f[1].getIntValue() != 0;
            if (!launchpadListens()) for (auto& e : elements) e.velocity = 0;
            logLine(juce::String("STATE launchpad lighting custom mode=") + (launchpadLighting ? "1" : "0"));
            repaint();
        }
        else if (act == "layout") applyPreset(f[1] == "launchpadx" ? 4 : f[1] == "launchpadmk2" ? 5 : f[1] == "launchpadclassic" ? 6 : f[1] == "sowa" ? 8 : 7);
        else if (act == "bar")
        {
            for (int i = 0; i < (int) elements.size(); ++i)
                if (elements[(size_t) i].type == Element::bar && elements[(size_t) i].caption == f[1]) setBar(i, f[2].getDoubleValue());
        }
        else if (act == "inject") { const juce::ScopedLock lock(pendingLock); pending.push_back(messageFromHex(f[1])); }
        else if (act == "send") transmit(messageFromHex(f[1]), "sent by the test");
        else if (act == "reboot") reboot();
        else if (act == "snapshot")
        {
            refreshViews();
            const auto image = createComponentSnapshot(getLocalBounds());
            juce::File file(f[1]);
            file.deleteFile();
            juce::FileOutputStream stream(file);
            if (stream.openedOk()) juce::PNGImageFormat().writeImageToStream(image, stream);
        }
        else if (act == "quit") { if (quitRequest) quitRequest(); }
    }

    //==========================================================================
    void timerCallback() override
    {
        std::vector<juce::MidiMessage> taken;
        {
            const juce::ScopedLock lock(pendingLock);
            taken.swap(pending);
        }
        for (auto& message : taken)
        {
            bytesInThisSecond += message.getRawDataSize();
            // the same message again and again within a second = something echoes
            if (lastBytes.getSize() == (size_t) message.getRawDataSize() && std::memcmp(lastBytes.getData(), message.getRawData(), lastBytes.getSize()) == 0) ++repeats;
            else { lastBytes.replaceAll(message.getRawData(), (size_t) message.getRawDataSize()); repeats = 0; }
            addMonitorLine(false, message, process(message));
        }
        const double now = juce::Time::getMillisecondCounterHiRes() / 1000.0;
        if (now - secondStart >= 1.0)
        {
            if (repeats >= 30) ++loops;
            repeats = 0;
            peakIn = juce::jmax(peakIn, bytesInThisSecond);
            statsLabel.setText("in " + juce::String(bytesInThisSecond) + " B/s (most " + juce::String(peakIn) + (peakIn > 3125 ? " - MORE than a DIN cable carries" : "")
                + ")   out " + juce::String(bytesOutThisSecond) + " B/s   loops " + juce::String(loops) + (loopback ? "   LOOPBACK" : ""), juce::dontSendNotification);
            statsLabel.setColour(juce::Label::textColourId, peakIn > 3125 || loops > 0 ? kOrange : juce::Colours::lightgrey);
            bytesInThisSecond = bytesOutThisSecond = 0;
            secondStart = now;
        }
        for (auto& act : script)
            if (!act.done && now - startSeconds >= act.at) { act.done = true; runAct(act.fields); }
        refreshViews();
    }

    //==========================================================================
    std::vector<Element> elements;
    int rows = 5, cols = 8;
    int launchpad = 0;                  // 0 the stop panel; 1 Launchpad X / Mini Mk3 / Pro, 2 Mk2, 3 the first Launchpads
    bool launchpadProgrammer = false;   // model 1 lights nothing before the programmer mode message
    bool launchpadLighting = false;     // ... or before its user chose a lighting custom mode on the device (act "lighting|1")
    juce::Rectangle<int> panelArea;
    int dragged = -1;
    bool loading = false, loopback = false, hex = true;

    juce::ComboBox inBox, outBox, presetBox;
    juce::TextButton rescanButton, layoutButton, rebootButton, hexButton, clearButton;
    juce::Label inLabel, outLabel, statsLabel, monitorTitle, variablesTitle;
    juce::TextEditor monitorView, variablesView;

    std::unique_ptr<juce::MidiInput> midiIn;
    std::unique_ptr<juce::MidiOutput> midiOut;
    juce::String wantedIn, wantedOut;
    juce::CriticalSection pendingLock;
    std::vector<juce::MidiMessage> pending;
    struct NrpnState { int high = 0, low = 0, value = 0; bool selected = false; };
    NrpnState nrpnState[16];

    std::deque<MonitorLine> monitor;
    std::map<int, juce::String> variables;
    bool monitorDirty = true, variablesDirty = true;
    int bytesInThisSecond = 0, bytesOutThisSecond = 0, peakIn = 0, repeats = 0, loops = 0;
    juce::MemoryBlock lastBytes;
    double startSeconds = juce::Time::getMillisecondCounterHiRes() / 1000.0, secondStart = startSeconds;

    juce::File layoutFile, logFile;
    std::vector<TestAct> script;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PanelComponent)
};

//==============================================================================
class MockApplication final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "LibreOrgan MIDI panel mock"; }
    const juce::String getApplicationVersion() override { return "0.1"; }
    bool moreThanOneInstanceAllowed() override { return true; }

    void initialise(const juce::String&) override
    {
        window = std::make_unique<Window>();
    }

    void shutdown() override { window.reset(); }
    void systemRequestedQuit() override { quit(); }

private:
    struct Window final : juce::DocumentWindow
    {
        Window() : juce::DocumentWindow("LibreOrgan MIDI panel mock (for tests only)", juce::Colour(0xff262a2e), juce::DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar(true);
            auto* panel = new PanelComponent();
            panel->quitRequest = [] { juce::JUCEApplication::getInstance()->systemRequestedQuit(); };
            setContentOwned(panel, true);
            setResizable(true, false);
            const auto area = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea;
            setBounds(area.withSizeKeepingCentre(juce::jmin(1720, area.getWidth() - 40), juce::jmin(1010, area.getHeight() - 60)));
            setVisible(true);
        }

        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };

    std::unique_ptr<Window> window;
};

START_JUCE_APPLICATION(MockApplication)
