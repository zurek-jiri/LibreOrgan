#pragma once
// TWO-WAY MIDI: THE MIDI PANELS (the user's design of 6 Dec 2026, after Hauptwerk's and Tabula Magna's manuals and
// Hauptwerk 9's real bytes read off a mock panel).
//
// A PANEL is a piece of hardware of THIS computer, described once (MidiPanels.json beside settings.json): its MIDI in
// and out ports and its POSITIONS - a switch with a lamp and, when it has one, a display. A position has a message it
// SENDS when operated, a message its lamp FOLLOWS (Hauptwerk's rule: the same message both ways; Tabula Magna listens
// on one channel and sends on another) and the address of its display. An organ is never assigned by hand: the free
// positions FILL THEMSELVES from the grid (row by row, division by division; then couplers, tremulants, noises),
// in PAGES when the organ has more than the panel holds; what the user moves by hand is kept for that organ on this
// computer. Fixed positions (combination n, Set, <<, >>, bank, Tutti, cancel, Crescendo, page) are the same for
// every organ.
//
// ON THE WIRE - nothing of our own, only what Hauptwerk-compatible hardware already understands:
//   - a switch's state: note on / off, control change 127 / 0, program change, or NRPN as Hauptwerk sends it
//     (CC 99 number high, CC 98 number low, CC 6 value, CC 38 the value again);
//   - a name:  F0 7D 01 <address - 1, low 7 bits> <high> <colour 0-7> <32 ASCII = two lines of 16> F7;
//   - "clear every display":  F0 7D 02 F7  (Hauptwerk sends it at every MIDI start, before the names);
//   - Hauptwerk's status variables:  F0 7D 1B <id> <0-127> F7,  F0 7D 1A <id> <4 x 7 bits, high first> F7,
//     F0 7D 19 <id> <16 ASCII> F7 - only the ids that mean the same thing here. Variable 38 ("everything ready",
//     F0 7D 1B 26 01 F7) goes out once the organ is loaded and the audio runs, and its 00 is the FIRST thing sent
//     when the organ or the program goes - hardware switches the amplifiers by it.
//
// The state is not hooked into the places that change it: twenty times a second the panel's picture is worked out
// from the program's own state and what differs from what was sent goes out (lamps first, then values, names,
// meters) - so nothing can be forgotten (Tutti, a combination, the crescendo, a load), a message that comes back from
// the hardware changes nothing and makes no loop, and everything can be sent again at any time (a port that
// appears, an organ loaded, the button). One thread sends; per port a queue with priorities, the newest value of a
// thing replacing an older one still waiting, and a byte rate limit for a DIN cable (3125 bytes a second).
//
// THE MONITOR: every message in and out, with what the program did with it, kept in a fixed ring written without
// allocation; the window reads it.

#include <JuceHeader.h>
#include "MainComponent.h"
#include <deque>

namespace MidiPanel
{
inline std::atomic<float>& loadProgress() { static std::atomic<float> progress{ -1.0f }; return progress; }   // the loader's 0..1, -1 = nothing loads

//==============================================================================
struct Msg
{
    // 0.9.193: bend = the pitch wheel of a channel, pressure = its aftertouch - continuous controllers only (no number)
    enum Kind { none, note, cc, nrpn, pc, bend, pressure };
    int kind = none, channel = 1, number = 0;
    // 0.9.223 A SWITCH TOLD BY THE VALUE (consoles whose every tab sends the same two controllers: one says "on",
    // the other "off", and the VALUE says which tab it is - "cc 7 73=4/74"): `value` >= 0 = the controller `number`
    // with exactly that value is this switch going ON; `off` >= 0 = the controller that says OFF with the same value.
    // Without `off` every arrival is a press (a switch that sends presses only).
    int value = -1, off = -1;

    static Msg parse(const juce::String& text)
    {
        Msg m;
        auto t = juce::StringArray::fromTokens(text.trim().toLowerCase(), " ", "");
        t.removeEmptyStrings();
        if (t.size() == 2 && (t[0] == "bend" || t[0] == "pressure")) { m.kind = t[0] == "bend" ? bend : pressure; m.channel = juce::jlimit(1, 16, t[1].getIntValue()); return m; }
        if (t.size() < 3) return m;
        m.kind = t[0] == "note" ? note : t[0] == "cc" ? cc : t[0] == "nrpn" ? nrpn : t[0] == "pc" ? pc : none;
        m.channel = juce::jlimit(1, 16, t[1].getIntValue());
        m.number = juce::jlimit(0, m.kind == nrpn ? 16383 : 127, t[2].getIntValue());
        if (m.kind == cc && t[2].containsChar('='))   // "73=4" or "73=4/74"
        {
            const auto told = t[2].fromFirstOccurrenceOf("=", false, false);
            if (told.upToFirstOccurrenceOf("/", false, false).containsOnly("0123456789") && told.isNotEmpty())
            {
                m.value = juce::jlimit(0, 127, told.getIntValue());
                const auto offText = told.fromFirstOccurrenceOf("/", false, false);
                if (offText.isNotEmpty() && offText.containsOnly("0123456789"))
                {
                    m.off = juce::jlimit(0, 127, offText.getIntValue());
                    if (m.off == m.number) m.off = -1;
                }
            }
        }
        return m;
    }

    juce::String text() const
    {
        static const char* const names[] = { "-", "note", "cc", "nrpn", "pc", "bend", "pressure" };
        if (kind == bend || kind == pressure) return juce::String(names[kind]) + " " + juce::String(channel);
        return kind == none ? juce::String("-") : juce::String(names[juce::jlimit(0, 6, kind)]) + " " + juce::String(channel) + " " + juce::String(number)
            + (kind == cc && value >= 0 ? "=" + juce::String(value) + (off >= 0 ? "/" + juce::String(off) : juce::String()) : juce::String());
    }

    bool toldByValue() const { return kind == cc && value >= 0; }
    bool operator== (const Msg& o) const
    {
        return kind == o.kind && (kind == none || (channel == o.channel && number == o.number && (toldByValue() ? value : -1) == (o.toldByValue() ? o.value : -1)));
    }
    // the key the MIDI thread looks a message up by: a switch told by its value has the value in it
    juce::int64 key() const
    {
        return ((juce::int64) kind << 24) | ((juce::int64) channel << 16) | number | (toldByValue() ? ((juce::int64) (value + 1) << 32) : (juce::int64) 0);
    }
    juce::int64 offKey() const   // the message that says "off" (only with toldByValue() and off >= 0)
    {
        return ((juce::int64) kind << 24) | ((juce::int64) channel << 16) | off | ((juce::int64) (value + 1) << 32);
    }
};

// what came in; wide = a 14-bit NRPN value; told / off = a press that teaches a switch told by its value (Msg::value, Msg::off)
struct Event
{
    int kind = Msg::none, channel = 1, number = 0, value = 0, wide = -1, told = -1, off = -1;
    Msg message() const
    {
        Msg m;
        m.kind = kind; m.channel = channel; m.number = number;
        if (kind == Msg::cc && told >= 0) { m.value = told; m.off = off; }
        return m;
    }
};

//==============================================================================
// Text for a display: 7-bit ASCII only (the frames carry nothing else) - letters with marks lose their marks.
inline juce::String asciiOf(const juce::String& text)
{
    static const juce::String from = juce::CharPointer_UTF8(
        "\xc3\xa1\xc3\xa0\xc3\xa2\xc3\xa4\xc3\xa3\xc3\xa5\xc4\x83\xc4\x85\xc4\x81"   // a
        "\xc3\x81\xc3\x80\xc3\x82\xc3\x84\xc3\x83\xc3\x85\xc4\x82\xc4\x84\xc4\x80"   // A
        "\xc3\xa9\xc3\xa8\xc3\xaa\xc3\xab\xc4\x9b\xc4\x99\xc4\x93\xc4\x97"           // e
        "\xc3\x89\xc3\x88\xc3\x8a\xc3\x8b\xc4\x9a\xc4\x98\xc4\x92\xc4\x96"           // E
        "\xc3\xad\xc3\xac\xc3\xae\xc3\xaf\xc4\xab"                                   // i
        "\xc3\x8d\xc3\x8c\xc3\x8e\xc3\x8f\xc4\xaa"                                   // I
        "\xc3\xb3\xc3\xb2\xc3\xb4\xc3\xb6\xc3\xb5\xc5\x91\xc3\xb8"                   // o
        "\xc3\x93\xc3\x92\xc3\x94\xc3\x96\xc3\x95\xc5\x90\xc3\x98"                   // O
        "\xc3\xba\xc3\xb9\xc3\xbb\xc3\xbc\xc5\xaf\xc5\xb1\xc5\xab"                   // u
        "\xc3\x9a\xc3\x99\xc3\x9b\xc3\x9c\xc5\xae\xc5\xb0\xc5\xaa"                   // U
        "\xc3\xbd\xc3\xbf\xc3\x9d"                                                   // y y Y
        "\xc4\x8d\xc3\xa7\xc4\x87\xc4\x8c\xc3\x87\xc4\x86"                           // c c c C C C
        "\xc4\x8f\xc4\x91\xc4\x8e\xc4\x90"                                           // d d D D
        "\xc5\x88\xc3\xb1\xc5\x84\xc5\x87\xc3\x91\xc5\x83"                           // n n n N N N
        "\xc5\x99\xc5\x95\xc5\x98\xc5\x94"                                           // r r R R
        "\xc5\xa1\xc5\x9b\xc5\x9f\xc5\xa0\xc5\x9a\xc5\x9e"                           // s s s S S S
        "\xc5\xa5\xc5\xa3\xc5\xa4\xc5\xa2"                                           // t t T T
        "\xc5\xbe\xc5\xba\xc5\xbc\xc5\xbd\xc5\xb9\xc5\xbb"                           // z z z Z Z Z
        "\xc4\xbe\xc4\xba\xc5\x82\xc4\xbd\xc4\xb9\xc5\x81"                           // l l l L L L
        "\xe2\x80\x99\xe2\x80\x98\xe2\x80\xb2\xe2\x80\x93\xe2\x80\x94");            // quotes, prime, dashes
    static const char* const to =
        "aaaaaaaaa" "AAAAAAAAA" "eeeeeeee" "EEEEEEEE" "iiiii" "IIIII" "ooooooo" "OOOOOOO" "uuuuuuu" "UUUUUUU"
        "yyY" "cccCCC" "ddDD" "nnnNNN" "rrRR" "sssSSS" "ttTT" "zzzZZZ" "lllLLL" "'''--";
    juce::String out;
    for (auto p = text.getCharPointer(); !p.isEmpty(); ++p)
    {
        const juce::juce_wchar c = *p;
        if (c >= 32 && c < 127) { out << c; continue; }
        const int at = from.indexOfChar(c);
        if (at >= 0) out << (juce::juce_wchar) to[at];
        else if (c == 0x00df) out << "ss";
        else if (c == 0x00e6) out << "ae";
        else if (c == 0x00c6) out << "AE";
        else if (c == 0x0153) out << "oe";
        else if (c == 0x0152) out << "OE";
        else if (c == 0x00bd) out << "1/2";
        // anything else is left out: a display never shows a question mark for a letter it cannot draw
    }
    return out;
}

// A caption on two lines of 16: the name above, the footage (or what follows the name) below when both fit,
// else the words wrapped; what does not fit is cut.
inline void labelLines(const juce::String& caption, juce::String& line1, juce::String& line2)
{
    const auto text = asciiOf(caption).trim();
    auto words = juce::StringArray::fromTokens(text, " ", "");
    words.removeEmptyStrings();
    line1.clear();
    line2.clear();
    for (int i = 1; i < words.size(); ++i)
    {
        const auto w = words[i];
        const bool tail = (juce::CharacterFunctions::isDigit(w[0]) && words.joinIntoString(" ", i).containsChar('\''))
                       || w.startsWithChar('(') || w.startsWithChar('[');
        if (!tail) continue;
        const auto name = words.joinIntoString(" ", 0, i), rest = words.joinIntoString(" ", i);
        if (name.length() <= 16 && rest.length() <= 16) { line1 = name; line2 = rest; return; }
        break;
    }
    if (text.length() <= 16) { line1 = text; return; }
    int used = 0;
    for (; used < words.size(); ++used)
    {
        const auto next = line1.isEmpty() ? words[used] : line1 + " " + words[used];
        if (next.length() > 16) break;
        line1 = next;
    }
    if (line1.isEmpty()) { line1 = text.substring(0, 16); line2 = text.substring(16, 32).trim(); return; }
    line2 = words.joinIntoString(" ", used).substring(0, 16);
}

inline juce::MidiMessage lcdFrame(int address, int colour, const juce::String& line1, const juce::String& line2)
{
    juce::uint8 data[39];
    const int id = juce::jlimit(0, 16383, address - 1);
    data[0] = 0xf0; data[1] = 0x7d; data[2] = 0x01;
    data[3] = (juce::uint8) (id & 127); data[4] = (juce::uint8) ((id >> 7) & 127); data[5] = (juce::uint8) juce::jlimit(0, 127, colour);
    const auto text = asciiOf(line1).paddedRight(' ', 16).substring(0, 16) + asciiOf(line2).paddedRight(' ', 16).substring(0, 16);
    for (int i = 0; i < 32; ++i) data[6 + i] = (juce::uint8) (text[i] & 127);
    data[38] = 0xf7;
    return juce::MidiMessage(data, 39);
}

inline juce::MidiMessage clearFrame() { const juce::uint8 data[] = { 0xf0, 0x7d, 0x02, 0xf7 }; return juce::MidiMessage(data, 4); }

// 0.9.170 ROMAN SOWA'S DISPLAY MESSAGE OF HIS "GEN. 2" (the name he gives it; never call it "new" in a text the
// user sees - 0.9.171: another protocol will come one day): F0 00 20 7A 7C <display id 0-127> <text> F7, the text
// interlaced with control bytes: 1 n = go to text line n (from 1), 2 c = text colour (0RRGGGBB), 3 = clear the
// screen, 4 n = font size 1-5, 11 = next line and the rest of this one filled with the background, 31 s p = a
// horizontal bar of size s (1-127) filled p per cent (the large display only). Not used: 5 / 6 (pixel positions,
// unused by the displays yet), 7 (background colour), 10. The codes of his first generation are never sent.
// One message per line: font, line, colour, the text or the bar, fill to the end. Our display address = id + 1.
inline int sowaColour(int code)
{
    static const int rgb[] = { 0x29, 0x7f, 0x60, 0x1c, 0x7c, 0x03, 0x63, 0x1f };   // dim grey, white, red, green, yellow, blue, magenta, cyan
    return rgb[juce::jlimit(0, 7, code)];
}

inline juce::MidiMessage sowaLine(int address, int lineNumber, int font, int colour, const juce::String& text, int barPercent, int barSize, bool clearFirst)
{
    std::vector<juce::uint8> d{ 0xf0, 0x00, 0x20, 0x7a, 0x7c, (juce::uint8) juce::jlimit(0, 127, address - 1) };
    if (clearFirst) d.push_back(3);
    d.push_back(4); d.push_back((juce::uint8) juce::jlimit(1, 5, font));
    d.push_back(1); d.push_back((juce::uint8) juce::jlimit(1, 127, lineNumber));
    d.push_back(2); d.push_back((juce::uint8) sowaColour(colour));
    if (barPercent >= 0)
    {
        d.push_back(31); d.push_back((juce::uint8) juce::jlimit(1, 127, barSize)); d.push_back((juce::uint8) juce::jlimit(0, 100, barPercent));
    }
    else
    {
        const auto plain = asciiOf(text);
        for (int i = 0; i < plain.length() && i < 120; ++i)
        {
            const int c = (int) plain[i];
            if (c >= 32 && c < 127) d.push_back((juce::uint8) c);   // everything under 32 is a command of the display
        }
    }
    d.push_back(11);
    d.push_back(0xf7);
    return juce::MidiMessage(d.data(), (int) d.size());
}

inline juce::MidiMessage variable7(int id, int value)
{
    const juce::uint8 data[] = { 0xf0, 0x7d, 0x1b, (juce::uint8) (id & 127), (juce::uint8) juce::jlimit(0, 127, value), 0xf7 };
    return juce::MidiMessage(data, 6);
}

inline juce::MidiMessage variable28(int id, int value)
{
    const juce::uint32 v = (juce::uint32) value & 0x0fffffffu;   // two's complement in 28 bits, as Hauptwerk
    const juce::uint8 data[] = { 0xf0, 0x7d, 0x1a, (juce::uint8) (id & 127), (juce::uint8) ((v >> 21) & 127), (juce::uint8) ((v >> 14) & 127),
                                 (juce::uint8) ((v >> 7) & 127), (juce::uint8) (v & 127), 0xf7 };
    return juce::MidiMessage(data, 9);
}

inline juce::MidiMessage variableText(int id, const juce::String& text)
{
    juce::uint8 data[21];
    data[0] = 0xf0; data[1] = 0x7d; data[2] = 0x19; data[3] = (juce::uint8) (id & 127);
    const auto padded = asciiOf(text).paddedRight(' ', 16).substring(0, 16);
    for (int i = 0; i < 16; ++i) data[4 + i] = (juce::uint8) (padded[i] & 127);
    data[20] = 0xf7;
    return juce::MidiMessage(data, 21);
}

inline std::vector<juce::MidiMessage> rawMessages(const juce::String& hex)
{
    // "F0 7D 1B 26 01 F7, 90 3C 7F": messages separated by commas (or new lines), bytes in hex
    std::vector<juce::MidiMessage> list;
    for (auto& part : juce::StringArray::fromTokens(hex, ",;\n", ""))
    {
        juce::MemoryBlock block;
        block.loadFromHexString(part);
        if (block.getSize() >= 1 && block.getSize() <= 64 && (static_cast<const juce::uint8*>(block.getData())[0] & 0x80) != 0)
            list.emplace_back(block.getData(), (int) block.getSize());
    }
    return list;
}

inline juce::String barText(double value, int cells)
{
    const int full = juce::jlimit(0, cells, juce::roundToInt(value * cells));
    return juce::String::repeatedString("#", full) + juce::String::repeatedString(".", cells - full);
}

inline juce::String divisionNumeral(int division)
{
    static const char* const names[] = { "P.", "I.", "II.", "III.", "IV.", "V.", "VI.", "VII." };
    return names[juce::jlimit(0, 7, division)];
}

//==============================================================================
struct Position
{
    juce::String role = "free:all";   // free:all | free:division:<n> | free:couplers | free:tremulants | free:noises
                                      // | piston:<n> | set | previous | next | bankDown | bankUp | tutti | generalCancel
                                      // | crescendo | pageDown | pageUp
    Msg in, out;                      // in: what the hardware sends when operated; out: what its lamp follows
    int address = 0;                  // of its display (as Hauptwerk shows it: 1 = LCD 001), 0 = none
    bool momentary = false;           // the hardware sends "pressed" only: every press flips the state
    int group = 0;                    // 0.9.189: the group of switches it stands in on the console (Panel::groups)
    // 0.9.212 ONE SWITCH, SEVERAL THINGS: what the switch operates BESIDES the thing it holds - MIDI targets as a
    // right-click learn names them ("stop:1:Principal 8", "coupler:2-1-8", "header:shutdown", "temperament:+next").
    // They follow the switch (on with it, off with it; a button that sends presses only flips each); the LED stays
    // the held thing's. A switch that holds nothing but has such things is theirs alone.
    juce::StringArray also;
    // 0.9.213: what the switch is while the program runs (never saved; a copy is the same switch) - an organ's own
    // order of the whole console finds its switches by it when switches come, go or change their card
    static int freshUid() { static int last = 0; return ++last; }
    int uid = freshUid();
    int lastPressed = -1;             // 0.9.221 (running): what a controller-operated switch said last (-1 nothing yet, 0 off, 1 on)
    bool sawOn = false;               // 0.9.223 (running): a plain controller switch that has said "on" (64 and more) in this session
    // 0.9.192: "gap" = a free place of a card (no switch stands there: nothing is sent or taken); "target:<MIDI target>"
    // = a switch learned by a right click on the console - it is that thing in every organ that has it
    bool isFree() const { return role.startsWith("free:"); }
    bool isGap() const { return role == "gap"; }
    // 0.9.195 TWO LAYERS OF "WHAT IT HOLDS" (the user: the hardware's mark must not depend on one organ): the mark of
    // the HARDWARE holds for every organ; an organ may have a mark OF ITS OWN on a switch (`organRoles`: organ -> role;
    // `followed`: the organs whose own mark came by itself, from a stop dragged onto the switch - "Automatic order"
    // takes those back). `role` is always what holds NOW, for the loaded organ: while that organ's own mark is in
    // force (`own`), the hardware's mark waits in `hardwareRole`.
    std::map<juce::String, juce::String> organRoles;
    std::set<juce::String> followed;
    juce::String hardwareRole;
    bool own = false;
    const juce::String& markOfHardware() const { return own ? hardwareRole : role; }
    void setMarkOfHardware(juce::String fresh, const juce::String& organ)   // the loaded organ's own mark there goes (by value: `fresh` may be hardwareRole itself)
    {
        organRoles.erase(organ); followed.erase(organ);
        own = false; hardwareRole.clear();
        role = fresh;
    }
    void setMarkOfOrgan(juce::String fresh, const juce::String& organ, bool byItself)
    {
        const auto hardware = markOfHardware();
        if (fresh == hardware) { setMarkOfHardware(hardware, organ); return; }   // the same as the hardware's: no mark of its own
        organRoles[organ] = fresh;
        if (byItself) followed.insert(organ); else followed.erase(organ);
        hardwareRole = hardware; own = true; role = fresh;
    }
    void forOrgan(const juce::String& organ)   // another organ was loaded (or none)
    {
        if (own) { role = hardwareRole; hardwareRole.clear(); own = false; }
        const auto found = organRoles.find(organ);
        if (organ.isEmpty() || found == organRoles.end()) return;
        if (found->second == role) { organRoles.erase(found); followed.erase(organ); return; }
        hardwareRole = role; role = found->second; own = true;
    }
};

// 0.9.189 A GROUP = the switches that stand together on the console ("Left jamb", "Under manual II", "General
// pistons"). The user names it and says what it holds; a switch learned into it takes that. Roles of a group:
// the free roles of a position, and besides "free:divisions:<a>,<b>" (stops, tremulants and noises of several
// divisions), "free:couplers:<n>" (the couplers of the keyboard n), "pistons" (its switches are the combinations
// 0, 1, 2 ... in their order) and "functions" (each switch its own function).
struct Group
{
    juce::String name = "Switches", role = "free:all";
    bool momentary = false;           // its switches send presses only (each press flips) - what a newly learned switch takes
    // 0.9.192 THE CONSOLE AS IT STANDS: a group is a CARD on the canvas of "MIDI hardware" - where it stands (x, y; -1 =
    // not placed yet), how many switches in a row (0 = as it comes) and whether they are counted down the columns.
    // Role "own": every switch its own thing (the card "Learned on the console").
    int x = -1, y = -1, columns = 0;
    bool byColumns = false;
    // 0.9.193: `folded` = the card shows its heading alone; `undecided` = a new card whose "holds" nobody chose yet.
    bool folded = false, undecided = false;
};

// 0.9.193 WHAT A SWITCH HOLDS is the switch's own (Position::role) and is MARKED with the mouse over any switches, in
// any shape - a card is not one thing. The kind of a role, i.e. what an outline on the canvas goes around:
// "free:..." itself, "pistons", "dpistons:<division>", "functions", "own" (learned on the organ's console), "none", "gap".
inline juce::String zoneOfRole(const juce::String& role)
{
    if (role.startsWith("free:")) return role;
    if (role.startsWith("piston:")) return "pistons";
    if (role.startsWith("dpiston:")) return "dpistons:" + role.fromFirstOccurrenceOf(":", false, false).upToFirstOccurrenceOf(":", false, false);
    if (role.startsWith("target:")) return "own";
    if (role == "gap" || role == "none") return role;
    return "functions";
}

struct LineItem { juce::String item = "blank", text; int division = 1; };
// A line of a display. With further things in "more" the line shows the one of them all that changed last
// (Swell I and Swell II on one line, crescendo and combination on another).
struct Line : LineItem { std::vector<LineItem> more; int font = 2; };   // font: the size 1-5 of a line of a Sowa display of the new protocol
// A mark at the side of a display (Sowa's KWIKAMO has eight, each lit by a MIDI note): a state of the program.
struct Mark { juce::String item = "none"; Msg out; };   // none | ready | recording | set | clipping | crescendo | loading | messages
// 0.9.166 A display has a KIND: 0 any display of two lines of 16, 1 Sowa MiDisp (2 x 16, the backlight takes the
// message's colour), 2 Sowa MiDisp3 / MiDisp3C (a small colour label), 3 Sowa KWIKAMO (8 x 16: four addresses in a
// row, two lines each, and eight marks). Its colour is no setting of its own any more: the colour of the thing
// shown that changed last (Colours::ofItem).
struct Display
{
    int address = 0, kind = 0;
    // 0.9.170 kind 4 = a Sowa display spoken to by his new message (sowaLine): `rows` lines (1-8), every line its
    // own colour (the colour of the thing it shows) and font size; a bar item is a drawn bar of `barSize`.
    int rows = 2, barSize = 100;
    int x = -1, y = -1;               // 0.9.192: its card on the canvas
    bool folded = false;              // 0.9.213: its card shows the heading alone
    std::vector<Line> lines = std::vector<Line>(2);
    std::vector<Mark> marks;
    int lineCount() const { return kind == 3 ? 8 : kind == 4 ? juce::jlimit(1, 8, rows) : 2; }
    int addressCount() const { return kind == 3 ? 4 : 1; }
    void fit() { lines.resize((size_t) lineCount()); marks.resize(kind == 3 ? 8u : 0u); }
};
inline const juce::StringArray& displayKindNames()
{
    static const juce::StringArray names{ "Display, 2 x 16", "Sowa MiDisp - 2 x 16, backlight", "Sowa MiDisp3 / MiDisp3C - colour label", "Sowa KWIKAMO - 8 x 16, 8 marks",
                                          "Sowa gen. 2 - colour and font size per line, bars" };
    return names;
}
// crescendo | swell | master | combination | bank | loading. 0.9.189: `inverse` = the hardware counts the other way
// (a swell pedal that sends 127 when closed and 0 when open).
// 0.9.193: item "target" = any slider of the program that MIDI can move (`target`, e.g. "slider:global:pitch"); `group` = the
// card of several continuous controllers it stands on (-1 = a card of its own), `look` 0 a knob / 1 a fader (-1 = as its
// card); `raw` = what the hardware said last (0..1, -1 = nothing yet) - shown by the window.
struct Value
{
    juce::String item = "crescendo", target;   // item "nothing": learned, not given a purpose yet
    int division = 1;
    Msg in, out;
    bool inverse = false;
    int x = -1, y = -1, group = -1, look = -1;
    bool folded = false;              // 0.9.213: a controller with a card of its own: the heading alone
    float raw = -1.0f;
    double movedMs = 0.0;             // 0.9.220: when the hardware moved it last (the console's menu acts on the one moved last)
    // 0.9.212 THE ENDS OF ITS TRAVEL (a pedal seldom reaches 0 and 127): what the hardware sends at its two ends, 0..1 of
    // the message's range ("low" / "high" in the file, counted 0-127). `learningEnds`: the travel is being learned - the
    // controller is moved fully both ways and what it sent at the least and at the most is taken two seconds after it rests.
    float low = 0.0f, high = 1.0f;
    bool learningEnds = false;
    float seenLow = 1.0f, seenHigh = 0.0f;
    double endsMovedMs = 0.0, endsBegunMs = 0.0;
    bool hasEnds() const { return low > 0.004f || high < 0.996f; }
    juce::String endsText() const { return juce::String(juce::roundToInt(low * 127.0f)) + "-" + juce::String(juce::roundToInt(high * 127.0f)); }
    // 0.9.212 ONE CONTROLLER, SEVERAL THINGS: what it moves besides (each as the purpose above: item, division, target)
    struct Purpose { juce::String item, target; int division = 1; };
    std::vector<Purpose> also;
};
// A card of several continuous controllers (pedals, rollers, faders, knobs) that stand together on the console.
struct ValueGroup { juce::String name = "Continuous controllers"; int x = -1, y = -1, columns = 0, look = 0; bool folded = false; };
// 0.9.193 A physical keyboard of the console (hardware): which divisions it plays is ticked per organ; a division
// listens to one keyboard (ManualConfig's device + channel), a keyboard may play as many divisions as wanted.
// 0.9.228 `learned`: low..high are the keyboard's LOWEST AND HIGHEST KEY, learned by pressing them - it has no other
// keys: what comes from its input and channel outside them is no key (it plays nothing and is free for switches).
// Not learned (a card made from what a division listened to): every note of its channel is a key, as before.
struct Keyboard { juce::String name = "Keyboard", inName, identifier; int channel = 1, low = 36, high = 96, x = -1, y = -1; bool folded = false, learned = false; };

// The name of a slider that MIDI can move ("slider:global:pitch", "slider:division:2:tremulantRate", "slider:crescendo").
inline juce::String divisionNumeral(int division);
inline juce::String sliderTargetName(const juce::String& target)
{
    if (target == "slider:crescendo") return "Crescendo";
    if (target.startsWith("slider:global:"))
    {
        static const char* const pairs[][2] = { { "master", "Master" }, { "pitch", "Pitch" }, { "sustainFade", "Sustain fade" }, { "releaseFade", "Release fade" }, { "releaseScale", "Release volume" },
                                                { "attackTime", "Attack min. time" }, { "attackDelay", "Attack min. delay" }, { "releaseCut", "Release cutting" }, { "releasePlayedFrom", "Release from" } };
        const auto name = target.fromLastOccurrenceOf(":", false, false);
        for (auto& p : pairs) if (name == p[0]) return p[1];
        return name;
    }
    if (target.startsWith("slider:division:"))
    {
        static const char* const pairs[][2] = { { "volume", "Volume" }, { "maxSwell", "Swell max." }, { "windDepth", "Wind depth" }, { "windFrequency", "Wind freq." }, { "windOscillations", "Wind osc." },
                                                { "windStrength", "Wind strength" }, { "tremulantRate", "Trem. rate" }, { "tremulantDepth", "Trem. depth" } };
        const auto fields = juce::StringArray::fromTokens(target, ":", "");
        for (auto& p : pairs) if (fields[3] == p[0]) return juce::String(p[1]) + " " + divisionNumeral(fields[2].getIntValue());
        return fields[3] + " " + divisionNumeral(fields[2].getIntValue());
    }
    return target;
}
// 0.9.192 A SIGNAL: something the console gets although no button stands for it - a lamp or a relay that is ON while
// a state of the program holds (`when`: one of the marks' states - ready | recording | set | clipping | crescendo |
// loading | messages). `on`: "note 5 99" (a switch: on / off) or raw hex; `off`: raw hex for the end, empty = the
// same switch off. (The amplifiers' relay of a device is its readyHex / endHex, as before.)
struct Signal { juce::String name = "Signal", when = "recording", on, off; int x = -1, y = -1; bool folded = false; };

struct Panel
{
    juce::String name = "Panel", inName, outName;
    bool labels = true, status = true, dinSpeed = true, clearFirst = true;   // 0.9.189: status, pacing and the clearing are always on
    int lamps = 0;      // 0: on / off; 1: colours of a Novation Launchpad (Mk2, X, Mini Mk3, Pro); 2: of the first Launchpads
    int columns = 0;    // the window shows the positions so many in a row (0 = as many as fit)
    juce::String readyHex, endHex;                 // the signal when everything is ready / before the organ or program goes: "note 5 99" or raw hex
    std::vector<Group> groups;                     // 0.9.189: never empty after load()
    std::vector<Position> positions;
    std::vector<Display> displays;
    std::vector<Value> values;
    std::vector<Signal> signals;                   // 0.9.192
    std::vector<ValueGroup> valueGroups;           // 0.9.193: the cards of several continuous controllers
    int kind = 0;                                  // 0.9.193: 0 a custom console or panel, 1 a Tabula Magna, 2 a Novation Launchpad -
                                                   // ready-made hardware is what it is: nothing is added to it or taken from it
    int readyX = -1, readyY = -1;                  // the card of the amplifiers' signal (readyHex / endHex)
    bool readyFolded = false;                      // 0.9.213
    std::vector<int> signalSent;                   // per signal: -1 unknown, 0 / 1 as sent
    std::map<juce::String, juce::StringArray> organs;   // the user's own order: organ -> the keys of pages x positions
    // --- running
    juce::String inIdentifier;
    int marker = 0;                                // 0.9.213: to find a panel again after others were removed
    int port = -1, page = 0, pages = 1;            // page / pages: the whole console's (MidiPanelHost::consolePage), kept here for the readers
    bool sendAll = true, problemNoted = false;
    std::vector<int> lampSent;
    std::vector<juce::String> labelSent, content;   // content: the key of what each position holds on this page
    std::vector<juce::String> captions;             // and its caption (for the dialog)
    std::vector<bool> lit;
    std::map<int, juce::String> displaySent, variableSent;
    std::map<int, juce::String> sowaSent;            // a display of Sowa's new protocol: address x 16 + line -> "colour|font|text" as sent last
    std::set<int> sowaCleared;                       // the addresses of such displays whose screen was cleared since everything was sent anew
    struct LineSeen { juce::String text; juce::int64 stamp = 0; bool known = false; };
    std::map<juce::int64, LineSeen> lineSeen;       // a line with several things: each thing's text as seen last and when it changed
    juce::int64 lineStamp = 0;
    std::map<int, double> identifyUntil;             // a display that shows its own address for a moment ("Show its address")
    std::map<int, int> markSent;                     // address x 16 + mark -> 0 / 1
    std::vector<int> valueSent;
    std::vector<int> flips;                          // loop guard: state changes that came from the hardware, this second
    std::vector<double> mutedUntil;
    std::vector<char> takes;                         // 0.9.189: the position takes its message (it holds something and no keyboard plays its note)
    std::vector<int> clash;                          // ... 0, or 1 + the division whose keyboard plays the position's note
};

struct Colours
{
    int divisions[8] = { 3, 1, 5, 4, 7, 6, 2, 1 };
    int couplers = 6, tremulants = 7, noises = 2, buttons = 1;
    int on = 0;   // the colour of a thing that is on (0 = its own colour: the lamp tells)
    // 0.9.166 the colour of what a display shows, by FUNCTION (the user: "crescendo mohu chtít jinou barvu než
    // swell"); a swell takes its division's colour.
    int crescendo = 4, combination = 1, organ = 7, other = 1;

    // which colour setting a display's thing follows: 0-7 a division, 8 crescendo, 9 combination, 10 organ, 11 other
    static int functionOf(const LineItem& thing)
    {
        const auto& item = thing.item;
        if (item.startsWith("swell")) return juce::jlimit(0, 7, thing.division);
        if (item.startsWith("crescendo")) return 8;
        if (item.startsWith("combination") || item.startsWith("bank")) return 9;
        if (item.startsWith("organ") || item.startsWith("loading") || item == "temperament" || item == "pitch" || item == "master") return 10;
        return 11;
    }
    int& ofFunction(int function) { return function < 8 ? divisions[juce::jlimit(0, 7, function)] : function == 8 ? crescendo : function == 9 ? combination : function == 10 ? organ : other; }
    int ofItem(const LineItem& thing) { return ofFunction(functionOf(thing)); }
};

// 0.9.163 A NOVATION LAUNCHPAD has no lamp that is on or off: a pad shows a COLOUR, chosen by the velocity of the note
// (the value of the control change) sent to it on channel 1. So a position shows the colour of what it holds - full
// when it is on, dim when it is off, dark when it holds nothing. lamps 1 = the palette of Launchpad Mk2 / X / Mini Mk3 /
// Pro (groups of four: light, full, half, dim - 5 red, 13 yellow, 21 green, 37 cyan, 45 blue, 53 magenta, 3 white);
// lamps 2 = the first Launchpads (Launchpad, S, Mini) with red and green LEDs only: velocity = 16 x green + red + 12.
// `colour` is one of our eight (off, white, red, green, yellow, blue, magenta, cyan).
inline int launchpadVelocity(int lamps, int colour, bool on, bool holdsSomething)
{
    static const int full[8] = { 0, 3, 5, 21, 13, 45, 53, 37 }, dim[8] = { 0, 1, 7, 23, 15, 47, 55, 39 };
    static const int fullFirst[8] = { 12, 63, 15, 60, 62, 60, 15, 62 }, dimFirst[8] = { 12, 29, 13, 28, 29, 28, 13, 29 };
    int c = holdsSomething ? juce::jlimit(0, 7, colour) : 0;
    if (holdsSomething && c == 0) c = 1;   // "off" chosen as the colour of a kind: white, or the pad could never show it
    if (lamps == 2) return on ? fullFirst[c] : dimFirst[c];
    return on ? full[c] : dim[c];
}

// 0.9.167 A Launchpad by the name of its MIDI port: 2 = the first ones ("Launchpad", "Launchpad S", "Launchpad Mini"),
// 1 = Mk2 / X / Mini Mk3 / Pro ("Launchpad MK2", "LPX MIDI", "LPMiniMK3 MIDI", "LPProMK3 MIDI", "Launchpad Pro",
// also as "MIDIIN2 (LPX MIDI)"), 0 = no Launchpad.
inline int launchpadKindOf(const juce::String& portName)
{
    const auto n = portName.toLowerCase();
    if (n.contains("lpx") || n.contains("lpminimk3") || n.contains("lppromk3")) return 1;
    if (!n.contains("launchpad")) return 0;
    if (n.contains("mk2") || n.contains("mk3") || n.contains("launchpad x") || n.contains("launchpad pro")) return 1;
    return 2;
}

// The newer Launchpads light nothing before they are in "programmer mode" (and should be left in "live mode"):
// F0 00 20 29 02 <0C X | 0D Mini Mk3 | 0E Pro Mk3> 0E <1 | 0> F7. A model takes its own and ignores the others.
inline void appendLaunchpadMode(std::vector<juce::MidiMessage>& list, bool programmer)
{
    for (const juce::uint8 model : { (juce::uint8) 0x0c, (juce::uint8) 0x0d, (juce::uint8) 0x0e })
    {
        const juce::uint8 data[] = { 0x00, 0x20, 0x29, 0x02, model, 0x0e, (juce::uint8) (programmer ? 1 : 0) };
        list.push_back(juce::MidiMessage::createSysExMessage(data, (int) sizeof(data)));
    }
}

inline const juce::StringArray& colourNames()
{
    static const juce::StringArray names{ "off", "white", "red", "green", "yellow", "blue", "magenta", "cyan" };
    return names;
}

//==============================================================================
// The monitor: a ring of the last messages, written from the MIDI threads and the sender without allocation.
struct MonitorEntry
{
    juce::uint64 sequence = 0;
    double ms = 0.0;
    bool out = false;
    char port[28] = {};
    juce::uint8 bytes[40] = {};
    int size = 0;          // the message's real size (bytes holds the first 40)
    char effect[72] = {};  // what the program did with it
};

class Monitor
{
public:
    juce::uint64 add(bool out, const juce::String& port, const juce::MidiMessage& message, const char* effect = nullptr)
    {
        const juce::SpinLock::ScopedLockType lock(spin);
        auto& e = ring[(size_t) (next % capacity)];
        e.sequence = ++next;
        e.ms = juce::Time::getMillisecondCounterHiRes();
        e.out = out;
        port.copyToUTF8(e.port, sizeof(e.port));
        e.size = message.getRawDataSize();
        std::memcpy(e.bytes, message.getRawData(), (size_t) juce::jmin(e.size, (int) sizeof(e.bytes)));
        e.effect[0] = 0;
        if (effect != nullptr) { std::strncpy(e.effect, effect, sizeof(e.effect) - 1); e.effect[sizeof(e.effect) - 1] = 0; }
        return e.sequence;
    }

    void setEffect(juce::uint64 sequence, const juce::String& text)
    {
        if (sequence == 0) return;
        const juce::SpinLock::ScopedLockType lock(spin);
        auto& e = ring[(size_t) ((sequence - 1) % capacity)];
        if (e.sequence == sequence) text.copyToUTF8(e.effect, sizeof(e.effect));
    }

    std::vector<MonitorEntry> since(juce::uint64 after) const
    {
        std::vector<MonitorEntry> list;
        const juce::SpinLock::ScopedLockType lock(spin);
        const juce::uint64 first = next > capacity ? next - capacity : 0;
        for (juce::uint64 s = juce::jmax(first, after); s < next; ++s) list.push_back(ring[(size_t) (s % capacity)]);
        return list;
    }

    juce::uint64 count() const { const juce::SpinLock::ScopedLockType lock(spin); return next; }

    static constexpr juce::uint64 capacity = 1024;
private:
    mutable juce::SpinLock spin;
    std::array<MonitorEntry, 1024> ring;
    juce::uint64 next = 0;
};

inline Monitor& monitor() { static Monitor m; return m; }
inline juce::uint64& currentInputSequence() { static thread_local juce::uint64 sequence = 0; return sequence; }
// Called where the program acts on the message being handled on this thread ("stop II. Principal 8 on").
inline void noteEffect(const juce::String& text) { monitor().setEffect(currentInputSequence(), text); }

inline juce::String describe(const MonitorEntry& e)
{
    const auto* d = e.bytes;
    const int n = e.size;
    if (n < 1) return {};
    if (d[0] == 0xf0)
    {
        if (n >= 4 && d[1] == 0x7d && d[2] == 0x02) return "clear every display";
        if (n >= 39 && d[1] == 0x7d && d[2] == 0x01)
        {
            juce::String text;
            for (int i = 6; i < juce::jmin(38, (int) sizeof(e.bytes)); ++i) text << (juce::juce_wchar) (d[i] >= 32 && d[i] < 127 ? d[i] : '?');
            const int colour = d[5];
            return "display " + juce::String((d[3] | (d[4] << 7)) + 1) + " " + (colour < 8 ? colourNames()[colour] : "colour " + juce::String(colour))
                + " '" + text.substring(0, 16).trimEnd() + " | " + text.substring(16).trimEnd() + "'";
        }
        if (n >= 6 && d[1] == 0x7d && d[2] == 0x1b) return "status variable " + juce::String((int) d[3]) + " = " + juce::String((int) d[4]);
        if (n >= 9 && d[1] == 0x7d && d[2] == 0x1a)
        {
            int v = (d[4] << 21) | (d[5] << 14) | (d[6] << 7) | d[7];
            if ((v & 0x08000000) != 0) v -= 0x10000000;
            return "status variable " + juce::String((int) d[3]) + " = " + juce::String(v);
        }
        if (n >= 21 && d[1] == 0x7d && d[2] == 0x19)
        {
            juce::String text;
            for (int i = 4; i < 20; ++i) text << (juce::juce_wchar) (d[i] >= 32 && d[i] < 127 ? d[i] : '?');
            return "status variable " + juce::String((int) d[3]) + " = '" + text.trimEnd() + "'";
        }
        return "system exclusive, " + juce::String(n) + " bytes";
    }
    const int channel = (d[0] & 15) + 1;
    const auto ch = ", channel " + juce::String(channel);
    switch (d[0] & 0xf0)
    {
        case 0x90: return (n > 2 && d[2] > 0 ? "note on " : "note off ") + juce::String((int) d[1]) + (n > 2 && d[2] > 0 ? " velocity " + juce::String((int) d[2]) : juce::String()) + ch;
        case 0x80: return "note off " + juce::String((int) d[1]) + ch;
        case 0xb0:
            if (d[1] == 99) return "NRPN number, high part " + juce::String((int) d[2]) + ch;
            if (d[1] == 98) return "NRPN number, low part " + juce::String((int) d[2]) + ch;
            if (d[1] == 6) return "data entry (NRPN value) " + juce::String((int) d[2]) + ch;
            if (d[1] == 38) return "data entry, low part " + juce::String((int) d[2]) + ch;
            return "controller " + juce::String((int) d[1]) + " = " + juce::String((int) d[2]) + ch;
        case 0xc0: return "program change " + juce::String((int) d[1]) + ch;
        case 0xa0: return "key pressure " + juce::String((int) d[1]) + " = " + juce::String((int) d[2]) + ch;
        case 0xd0: return "channel pressure " + juce::String((int) d[1]) + ch;
        case 0xe0: return "pitch bend" + ch;
        default: return "system message";
    }
}

//==============================================================================
// The one thread that sends. Per port: priorities, the newest message of a key replacing one still waiting, a byte rate.
class Sender final : private juce::Thread
{
public:
    Sender() : juce::Thread("MIDI panel sender") { startThread(juce::Thread::Priority::normal); }
    ~Sender() override { signalThreadShouldExit(); wake.signal(); stopThread(2000); }

    struct Port
    {
        juce::String name;
        std::unique_ptr<juce::MidiOutput> device;
        bool din = false;
        double tokens = 0.0, lastMs = 0.0;
    };

    int portCount() const { const juce::ScopedLock lock(portLock); return (int) ports.size(); }

    // message thread: the port of that name, opened when the system has it (-1: none of that name wanted)
    int portFor(const juce::String& name, const juce::Array<juce::MidiDeviceInfo>& devices, bool din, bool& openedNow, juce::String& problem)
    {
        openedNow = false;
        if (name.isEmpty()) return -1;
        int index = -1;
        {
            const juce::ScopedLock lock(portLock);
            for (int i = 0; i < (int) ports.size(); ++i) if (ports[(size_t) i]->name == name) index = i;
            if (index < 0) { ports.push_back(std::make_unique<Port>()); index = (int) ports.size() - 1; ports[(size_t) index]->name = name; }
            ports[(size_t) index]->din = din;
        }
        juce::String identifier;
        for (auto& d : devices) if (d.name == name) identifier = d.identifier;
        bool open = false;
        { const juce::ScopedLock lock(portLock); open = ports[(size_t) index]->device != nullptr; }
        if (identifier.isEmpty())
        {
            if (open) { const juce::ScopedLock lock(portLock); ports[(size_t) index]->device.reset(); }
            problem = "the system has no MIDI output of that name now";
            return index;
        }
        if (!open)
        {
            auto device = juce::MidiOutput::openDevice(identifier);
            if (device == nullptr) { problem = "the output did not open (another program may hold it)"; return index; }
            const juce::ScopedLock lock(portLock);
            ports[(size_t) index]->device = std::move(device);
            openedNow = true;
        }
        return index;
    }

    bool isOpen(int port) const
    {
        const juce::ScopedLock lock(portLock);
        return port >= 0 && port < (int) ports.size() && ports[(size_t) port]->device != nullptr;
    }

    void closeAll() { const juce::ScopedLock lock(portLock); for (auto& p : ports) p->device.reset(); }

    // priority 0 lamps and "ready", 1 values, 2 names, 3 status and meters
    void post(int port, int priority, const juce::String& key, std::vector<juce::MidiMessage> messages, bool first = false)
    {
        if (port < 0 || messages.empty()) return;
        {
            const juce::ScopedLock lock(queueLock);
            auto& queue = queues[(size_t) juce::jlimit(0, 3, priority)];
            const auto fullKey = juce::String(port) + "|" + key;
            bool replaced = false;
            if (key.isNotEmpty())
                for (auto& item : queue)
                    if (item.key == fullKey) { item.messages = std::move(messages); replaced = true; break; }
            if (!replaced)
            {
                Item item;
                item.port = port; item.key = fullKey; item.messages = std::move(messages);
                if (first) queue.push_front(std::move(item)); else queue.push_back(std::move(item));
            }
        }
        wake.signal();
    }

    int waiting() const
    {
        const juce::ScopedLock lock(queueLock);
        int n = 0;
        for (auto& q : queues) n += (int) q.size();
        return n + (sending.load() ? 1 : 0);
    }

    void flush(int milliseconds)
    {
        const double until = juce::Time::getMillisecondCounterHiRes() + milliseconds;
        while (waiting() > 0 && juce::Time::getMillisecondCounterHiRes() < until) juce::Thread::sleep(5);
    }

    std::atomic<int> bytesSentTotal{ 0 };

    // A message that comes in from a port of the same name within a moment of being sent there is our own: a virtual
    // cable (a loop port) hands back what goes into it, and hardware that answers a lamp with the same message would
    // make a loop. (MIDI thread.)
    // A port is known to hand things back once a SYSTEM EXCLUSIVE message of ours (a name, a status variable -
    // nothing hardware sends by itself) returned from it; only then its channel messages are matched too, each
    // returned message against one sent - a switch really pressed in the same moment is not mistaken for an echo.
    bool wasJustSent(const juce::String& portName, const juce::MidiMessage& message)
    {
        const juce::uint32 hash = hashOf(portName, message);
        const juce::uint32 portHash = (juce::uint32) portName.hashCode();
        const double now = juce::Time::getMillisecondCounterHiRes();
        const juce::SpinLock::ScopedLockType lock(recentLock);
        const bool known = std::find(echoPorts.begin(), echoPorts.end(), portHash) != echoPorts.end();
        // 0.9.167: a port that gets the LEDs of taught buttons is sent no system exclusive message, so nothing would
        // ever tell that it hands things back. There a channel message that returns within 40 ms is ours (a cable
        // answers in a few ms; nobody presses the same button again that soon) - and the port is known from then on.
        const bool watched = !known && std::find(watchedPorts.begin(), watchedPorts.end(), portHash) != watchedPorts.end();
        if (!message.isSysEx() && !known && !watched) return false;
        const double window = (known || message.isSysEx()) ? 250.0 : 40.0;
        for (auto& r : recent)
            if (r.hash == hash && now - r.ms < window && now >= r.ms)
            {
                r.ms = -1.0e9;   // one sent, one returned
                if (!known && echoPorts.size() < 16) echoPorts.push_back(portHash);
                return true;
            }
        return false;
    }

    // the output gets channel messages alone (the LEDs of taught buttons): what returns from it at once is ours
    void watchForAnswers(const juce::String& portName)
    {
        const juce::uint32 portHash = (juce::uint32) portName.hashCode();
        const juce::SpinLock::ScopedLockType lock(recentLock);
        if (watchedPorts.size() < 32 && std::find(watchedPorts.begin(), watchedPorts.end(), portHash) == watchedPorts.end()) watchedPorts.push_back(portHash);
    }

private:
    struct Item { int port = -1; juce::String key; std::vector<juce::MidiMessage> messages; };
    struct Recent { juce::uint32 hash = 0; double ms = -1.0e9; };

    static juce::uint32 hashOf(const juce::String& portName, const juce::MidiMessage& message)
    {
        juce::uint32 h = 2166136261u ^ (juce::uint32) portName.hashCode();
        const auto* d = message.getRawData();
        for (int i = 0; i < message.getRawDataSize(); ++i) h = (h ^ d[i]) * 16777619u;
        return h;
    }

    void noteSent(const juce::String& portName, const juce::MidiMessage& message)
    {
        const juce::SpinLock::ScopedLockType lock(recentLock);
        recent[(size_t) (recentNext++ % recent.size())] = { hashOf(portName, message), juce::Time::getMillisecondCounterHiRes() };
    }

    mutable juce::SpinLock recentLock;
    std::array<Recent, 512> recent;
    std::vector<juce::uint32> echoPorts, watchedPorts;
    size_t recentNext = 0;

    void run() override
    {
        while (!threadShouldExit())
        {
            Item item;
            bool have = false;
            double waitMs = 50.0;
            {
                const juce::ScopedLock lock(queueLock);
                const double now = juce::Time::getMillisecondCounterHiRes();
                for (auto& queue : queues)
                {
                    for (auto it = queue.begin(); it != queue.end() && !have; ++it)
                    {
                        int bytes = 0;
                        for (auto& m : it->messages) bytes += m.getRawDataSize();
                        if (!budget(it->port, bytes, now, waitMs)) continue;   // that port's cable is full: the next port's turn
                        item = std::move(*it);
                        queue.erase(it);
                        have = true;
                        sending.store(true);
                        break;
                    }
                    if (have) break;
                }
            }
            if (!have) { wake.wait((int) juce::jlimit(1.0, 50.0, waitMs)); continue; }
            {
                const juce::ScopedLock lock(portLock);
                if (item.port < (int) ports.size())
                    if (auto* device = ports[(size_t) item.port]->device.get())
                        for (auto& m : item.messages)
                        {
                            noteSent(ports[(size_t) item.port]->name, m);
                            device->sendMessageNow(m);
                            bytesSentTotal.fetch_add(m.getRawDataSize());
                            monitor().add(true, ports[(size_t) item.port]->name, m);
                        }
            }
            sending.store(false);
        }
    }

    // a DIN cable carries 3125 bytes a second; a tenth of a second may be sent in one go
    bool budget(int port, int bytes, double now, double& waitMs)
    {
        const juce::ScopedLock lock(portLock);
        if (port < 0 || port >= (int) ports.size()) return true;
        auto& p = *ports[(size_t) port];
        if (!p.din) return true;
        if (p.lastMs <= 0.0) { p.lastMs = now; p.tokens = 312.0; }
        p.tokens = juce::jmin(312.0, p.tokens + (now - p.lastMs) * 3.125);
        p.lastMs = now;
        if (p.tokens >= bytes || bytes > 312) { p.tokens -= juce::jmin((double) bytes, p.tokens); return true; }
        waitMs = juce::jmin(waitMs, (bytes - p.tokens) / 3.125);
        return false;
    }

    mutable juce::CriticalSection portLock, queueLock;
    std::vector<std::unique_ptr<Port>> ports;
    std::array<std::deque<Item>, 4> queues;
    juce::WaitableEvent wake;
    std::atomic<bool> sending{ false };
};
}   // namespace MidiPanel

//==============================================================================
class MidiPanelHost final
{
public:
    using Panel = MidiPanel::Panel;
    using Position = MidiPanel::Position;
    using Msg = MidiPanel::Msg;

    // one thing of the organ that a free position can hold
    struct Item
    {
        juce::String key, caption, target;   // key: "stop|<division>|<name>", "trans|...|id<n>", "noise|...", "coupler|<id>", "trem|<division>"
        int kind = 0, division = 0;          // kind: 0 stop, 1 coupler, 2 tremulant, 3 noise
        bool on = false;
        Voicer::GridItem grid;               // kind 0 and 3
    };

    explicit MidiPanelHost(MainComponent& ownerToUse) : owner(ownerToUse)
    {
        const auto testFile = juce::SystemStats::getEnvironmentVariable("ORGAN_MIDI_PANELS_FILE", {});   // tests never touch the user's own panels
        file = testFile.isNotEmpty() ? juce::File(testFile) : owner.settingsFile.getSiblingFile("MidiPanels.json");
        load();
        devicesChanged();
        // Dev: ORGAN_TEST_MIDI_PANEL="<seconds>|swap|<position>|<position>^<seconds>|put|<position>|<key or empty>^<seconds>|page|<+1 or -1>^
        // <seconds>|automatic^<seconds>|sendall^<seconds>|state" - the acts of the dialog on the first panel (positions 1-based)
        for (auto& part : juce::StringArray::fromTokens(juce::SystemStats::getEnvironmentVariable("ORGAN_TEST_MIDI_PANEL", {}), "^", ""))
        {
            auto fields = juce::StringArray::fromTokens(part, "|", "");
            if (fields.size() < 2) continue;
            testActs.push_back({ fields[0].getDoubleValue() * 1000.0 + juce::Time::getMillisecondCounterHiRes(), fields });
        }
    }

    ~MidiPanelHost() { sender.closeAll(); }

    //==========================================================================
    // the file
    void load()
    {
        panels.clear();
        colours = {};
        const auto root = juce::JSON::parse(file.loadFileAsString());
        if (const auto* c = root.getProperty("colours", {}).getDynamicObject())
        {
            if (const auto* d = c->getProperty("divisions").getArray())
                for (int i = 0; i < juce::jmin(8, d->size()); ++i) colours.divisions[i] = juce::jlimit(0, 7, (int) (*d)[i]);
            colours.couplers = juce::jlimit(0, 7, (int) root["colours"].getProperty("couplers", colours.couplers));
            colours.tremulants = juce::jlimit(0, 7, (int) root["colours"].getProperty("tremulants", colours.tremulants));
            colours.noises = juce::jlimit(0, 7, (int) root["colours"].getProperty("noises", colours.noises));
            colours.buttons = juce::jlimit(0, 7, (int) root["colours"].getProperty("buttons", colours.buttons));
            colours.on = juce::jlimit(0, 7, (int) root["colours"].getProperty("on", colours.on));
            colours.crescendo = juce::jlimit(0, 7, (int) root["colours"].getProperty("crescendo", colours.crescendo));
            colours.combination = juce::jlimit(0, 7, (int) root["colours"].getProperty("combination", colours.combination));
            colours.organ = juce::jlimit(0, 7, (int) root["colours"].getProperty("organ", colours.organ));
            colours.other = juce::jlimit(0, 7, (int) root["colours"].getProperty("other", colours.other));
        }
        if (const auto* list = root.getProperty("panels", {}).getArray())
            for (auto& p : *list)
            {
                Panel panel;
                panel.name = p.getProperty("name", "Panel").toString();
                panel.inName = p.getProperty("in", {}).toString();
                panel.outName = p.getProperty("out", {}).toString();
                panel.labels = (bool) p.getProperty("labels", true);
                // 0.9.189 (the user: "proč je to vůbec vypínatelné"): the status messages, the "clear the displays
                // first" message and the output paced to what a five-pin cable carries are always on - no ticks.
                panel.status = true;
                panel.dinSpeed = true;
                panel.clearFirst = true;
                if (const auto* groups = p.getProperty("groups", {}).getArray())
                    for (auto& g : *groups)
                    {
                        MidiPanel::Group group;
                        group.name = g.getProperty("name", "Switches").toString();
                        group.role = g.getProperty("role", "free:all").toString();
                        group.momentary = (bool) g.getProperty("momentary", false);
                        group.x = (int) g.getProperty("x", -1); group.y = (int) g.getProperty("y", -1);
                        group.columns = juce::jlimit(0, 64, (int) g.getProperty("columns", 0));
                        group.byColumns = (bool) g.getProperty("byColumns", false);
                        group.folded = (bool) g.getProperty("folded", false);
                        group.undecided = (bool) g.getProperty("undecided", false);
                        panel.groups.push_back(group);
                    }
                if (panel.groups.empty()) panel.groups.push_back({});
                panel.lamps = juce::jlimit(0, 2, (int) p.getProperty("lamps", 0));
                panel.columns = juce::jlimit(0, 32, (int) p.getProperty("columns", 0));
                panel.readyHex = p.getProperty("ready", {}).toString();
                panel.endHex = p.getProperty("end", {}).toString();
                panel.readyX = (int) p.getProperty("readyX", -1); panel.readyY = (int) p.getProperty("readyY", -1);
                panel.readyFolded = (bool) p.getProperty("readyFolded", false);
                if (const auto* signals = p.getProperty("signals", {}).getArray())
                    for (auto& s : *signals)
                    {
                        MidiPanel::Signal signal;
                        signal.name = s.getProperty("name", "Signal").toString();
                        signal.when = s.getProperty("when", "recording").toString();
                        signal.on = s.getProperty("on", {}).toString();
                        signal.off = s.getProperty("off", {}).toString();
                        signal.x = (int) s.getProperty("x", -1); signal.y = (int) s.getProperty("y", -1);
                        signal.folded = (bool) s.getProperty("folded", false);
                        panel.signals.push_back(signal);
                    }
                if (const auto* positions = p.getProperty("positions", {}).getArray())
                    for (auto& q : *positions)
                    {
                        Position position;
                        position.role = q.getProperty("role", "free:all").toString();
                        position.in = Msg::parse(q.getProperty("in", "-").toString());
                        position.out = Msg::parse(q.getProperty("out", "-").toString());
                        position.address = (int) q.getProperty("address", 0);
                        position.momentary = (bool) q.getProperty("momentary", false);
                        position.group = juce::jlimit(0, (int) panel.groups.size() - 1, (int) q.getProperty("group", 0));
                        if (const auto* own = q.getProperty("organRoles", {}).getDynamicObject())   // 0.9.195: the organs' own marks
                            for (auto& entry : own->getProperties()) position.organRoles[entry.name.toString()] = entry.value.toString();
                        if (const auto* followed = q.getProperty("followed", {}).getArray())
                            for (auto& organ : *followed) position.followed.insert(organ.toString());
                        if (const auto* also = q.getProperty("also", {}).getArray())   // 0.9.212
                            for (auto& thing : *also) if (thing.toString().isNotEmpty()) position.also.addIfNotAlreadyThere(thing.toString());
                        panel.positions.push_back(position);
                    }
                auto readLine = [](const juce::var& v, MidiPanel::Line& line)
                {
                    line.item = v.getProperty("item", "blank").toString();
                    line.text = v.getProperty("text", {}).toString();
                    line.division = (int) v.getProperty("division", 1);
                    line.font = juce::jlimit(1, 5, (int) v.getProperty("font", 2));
                    line.more.clear();
                    if (const auto* more = v.getProperty("more", {}).getArray())
                        for (auto& m : *more)
                        {
                            MidiPanel::LineItem part;
                            part.item = m.getProperty("item", "blank").toString();
                            part.text = m.getProperty("text", {}).toString();
                            part.division = (int) m.getProperty("division", 1);
                            if (line.more.size() < 8) line.more.push_back(part);
                        }
                };
                if (const auto* displays = p.getProperty("displays", {}).getArray())
                    for (auto& d : *displays)
                    {
                        MidiPanel::Display display;
                        display.address = (int) d.getProperty("address", 0);
                        display.kind = juce::jlimit(0, 4, (int) d.getProperty("kind", 0));
                        display.rows = juce::jlimit(1, 8, (int) d.getProperty("rows", 2));
                        display.barSize = juce::jlimit(1, 127, (int) d.getProperty("barSize", 100));
                        display.x = (int) d.getProperty("x", -1); display.y = (int) d.getProperty("y", -1);
                        display.folded = (bool) d.getProperty("folded", false);
                        display.fit();
                        for (int n = 0; n < display.lineCount(); ++n)
                            readLine(d.getProperty(juce::Identifier("line" + juce::String(n + 1)), {}), display.lines[(size_t) n]);
                        if (const auto* marks = d.getProperty("marks", {}).getArray())
                            for (int n = 0; n < juce::jmin(marks->size(), (int) display.marks.size()); ++n)
                            {
                                display.marks[(size_t) n].item = (*marks)[n].getProperty("item", "none").toString();
                                display.marks[(size_t) n].out = Msg::parse((*marks)[n].getProperty("out", "-").toString());
                            }
                        panel.displays.push_back(display);
                    }
                if (const auto* values = p.getProperty("values", {}).getArray())
                    for (auto& v : *values)
                    {
                        MidiPanel::Value value;
                        value.item = v.getProperty("item", "crescendo").toString();
                        value.division = (int) v.getProperty("division", 1);
                        value.in = Msg::parse(v.getProperty("in", "-").toString());
                        value.out = Msg::parse(v.getProperty("out", "-").toString());
                        value.inverse = (bool) v.getProperty("inverse", false);
                        value.x = (int) v.getProperty("x", -1); value.y = (int) v.getProperty("y", -1);
                        value.folded = (bool) v.getProperty("folded", false);
                        value.target = v.getProperty("target", {}).toString();
                        value.group = (int) v.getProperty("group", -1);
                        value.look = juce::jlimit(-1, 1, (int) v.getProperty("look", -1));
                        // 0.9.212: the ends of its travel (0-127 in the file) and what it moves besides
                        value.low = juce::jlimit(0.0f, 1.0f, (float) (double) v.getProperty("low", 0.0) / 127.0f);
                        value.high = juce::jlimit(0.0f, 1.0f, (float) (double) v.getProperty("high", 127.0) / 127.0f);
                        if (value.high - value.low < 0.03f) { value.low = 0.0f; value.high = 1.0f; }
                        if (const auto* also = v.getProperty("also", {}).getArray())
                            for (auto& a : *also)
                            {
                                MidiPanel::Value::Purpose purpose;
                                purpose.item = a.getProperty("item", "nothing").toString();
                                purpose.target = a.getProperty("target", {}).toString();
                                purpose.division = (int) a.getProperty("division", 1);
                                if (purpose.item != "nothing" && value.also.size() < 8) value.also.push_back(purpose);
                            }
                        panel.values.push_back(value);
                    }
                if (const auto* groups = p.getProperty("valueGroups", {}).getArray())
                    for (auto& g : *groups)
                    {
                        MidiPanel::ValueGroup group;
                        group.name = g.getProperty("name", "Continuous controllers").toString();
                        group.x = (int) g.getProperty("x", -1); group.y = (int) g.getProperty("y", -1);
                        group.columns = juce::jlimit(0, 64, (int) g.getProperty("columns", 0));
                        group.look = juce::jlimit(0, 1, (int) g.getProperty("look", 0));
                        group.folded = (bool) g.getProperty("folded", false);
                        panel.valueGroups.push_back(group);
                    }
                for (auto& value : panel.values) if (value.group >= (int) panel.valueGroups.size()) value.group = -1;
                // 0.9.193 what kind of hardware it is; a file from before says nothing: a device with the forty tabs and the
                // five panel displays of a Tabula Magna is one, a device of eighty lit pads a Launchpad
                panel.kind = juce::jlimit(0, 2, (int) p.getProperty("kind", -1) < 0 ? inferredKind(panel) : (int) p.getProperty("kind", 0));
                if (const auto* organs = p.getProperty("organs", {}).getDynamicObject())
                    for (auto& entry : organs->getProperties())
                    {
                        juce::StringArray keys;
                        if (const auto* k = entry.value.getArray()) for (auto& key : *k) keys.add(key.toString());
                        panel.organs[entry.name.toString()] = keys;
                    }
                panels.push_back(std::move(panel));
            }
        places.clear();   // 0.9.192: where the cards of the whole console stand (keyboards, colours, what was learned on the console)
        if (const auto* list = root.getProperty("places", {}).getDynamicObject())
            for (auto& entry : list->getProperties())
                places[entry.name.toString()] = { entry.value.toString().upToFirstOccurrenceOf(",", false, false).getIntValue(),
                                                  entry.value.toString().fromFirstOccurrenceOf(",", false, false).getIntValue() };
        // 0.9.193 the physical keyboards of the console, and which divisions each plays in an organ
        keyboards.clear(); plays.clear();
        sameInputNames.clear();   // 0.9.222: MIDI inputs that are one keyboard ("as" = the input it is heard as, "also" = its second input)
        if (const auto* list = root.getProperty("sameInputs", {}).getArray())
            for (auto& entry : *list)
            {
                const auto first = entry.getProperty("as", {}).toString(), second = entry.getProperty("also", {}).toString();
                if (first.isNotEmpty() && second.isNotEmpty() && first != second) sameInputNames.push_back({ first, second });
            }
        keyboardsMade = (bool) root.getProperty("keyboardsMade", false);
        compact = (bool) root.getProperty("compact", false);
        if (const auto* list = root.getProperty("keyboards", {}).getArray())
            for (auto& k : *list)
            {
                MidiPanel::Keyboard keyboard;
                keyboard.name = k.getProperty("name", "Keyboard").toString();
                keyboard.inName = k.getProperty("in", {}).toString();
                keyboard.channel = juce::jlimit(1, 16, (int) k.getProperty("channel", 1));
                keyboard.low = juce::jlimit(0, 127, (int) k.getProperty("low", 36));
                keyboard.high = juce::jlimit(0, 127, (int) k.getProperty("high", 96));
                keyboard.x = (int) k.getProperty("x", -1); keyboard.y = (int) k.getProperty("y", -1);
                keyboard.folded = (bool) k.getProperty("folded", false);
                keyboard.learned = (bool) k.getProperty("learned", false);
                keyboards.push_back(keyboard);
            }
        if (const auto* organs = root.getProperty("plays", {}).getDynamicObject())
            for (auto& organ : organs->getProperties())
                if (const auto* divisions = organ.value.getDynamicObject())
                    for (auto& entry : divisions->getProperties())
                    {
                        const int keyboard = (int) entry.value;
                        plays[organ.name.toString()][entry.name.toString().getIntValue()] = keyboard >= 0 ? std::vector<int>{ keyboard } : std::vector<int>();
                    }
        // 0.9.220: a division with several keyboards ("playsMore": organ -> division -> "0,2"; "plays" keeps its first for the versions before)
        if (const auto* organs = root.getProperty("playsMore", {}).getDynamicObject())
            for (auto& organ : organs->getProperties())
                if (const auto* divisions = organ.value.getDynamicObject())
                    for (auto& entry : divisions->getProperties())
                    {
                        std::vector<int> list;
                        for (auto& token : juce::StringArray::fromTokens(entry.value.toString(), ",", "")) if (token.trim().isNotEmpty()) list.push_back(token.getIntValue());
                        plays[organ.name.toString()][entry.name.toString().getIntValue()] = list;
                    }
        // 0.9.213 ONE CONSOLE: every organ's own order is one list over every switch of the console ("orders"); a file
        // from before had one per device ("organs" of a panel) - they are put in a row, a device without one gets free places
        consoleOrders.clear();
        consolePage = 0; consolePages = 1;
        foldedCards.clear();
        if (const auto* folds = root.getProperty("folds", {}).getArray()) for (auto& name : *folds) foldedCards.insert(name.toString());
        if (const auto* orders = root.getProperty("orders", {}).getDynamicObject())
        {
            for (auto& entry : orders->getProperties())
            {
                juce::StringArray keys;
                if (const auto* k = entry.value.getArray()) for (auto& key : *k) keys.add(key.toString());
                consoleOrders[entry.name.toString()] = keys;
            }
        }
        else
        {
            std::set<juce::String> organs;
            auto validFor = [](const Panel& panel, const juce::String& organ)
            {
                const auto found = panel.organs.find(organ);
                const int n = (int) panel.positions.size();
                return found != panel.organs.end() && n > 0 && found->second.size() >= n && found->second.size() % n == 0 ? found->second.size() / n : 0;
            };
            for (auto& panel : panels) for (auto& entry : panel.organs) if (validFor(panel, entry.first) > 0) organs.insert(entry.first);
            for (auto& organ : organs)
            {
                int pages = 1;
                for (auto& panel : panels) pages = juce::jmax(pages, validFor(panel, organ));
                juce::StringArray keys;
                for (int page = 0; page < pages; ++page)
                    for (auto& panel : panels)
                    {
                        const int n = (int) panel.positions.size();
                        const bool has = page < validFor(panel, organ);
                        for (int i = 0; i < n; ++i) keys.add(has ? panel.organs[organ][page * n + i] : juce::String());
                    }
                consoleOrders[organ] = keys;
            }
        }
        for (auto& panel : panels) panel.organs.clear();
        // a device that holds nothing (a card was never drawn for it) is nothing the window shows: it goes
        for (int i = (int) panels.size() - 1; i >= 0; --i) if (panelIsEmpty(panels[(size_t) i])) panels.erase(panels.begin() + i);
        rebuildInputMap();
    }

    // What kind of hardware a device of an older file is (it did not say): 1 a Tabula Magna - forty switches with the
    // displays 1 to 40 and the panel displays 41 to 45; 2 a Launchpad - eighty lit pads; else 0, a custom device.
    static int inferredKind(const Panel& panel)
    {
        if (panel.lamps != 0 && panel.positions.size() == 80) return 2;
        if (panel.positions.size() != 40) return 0;
        for (int i = 0; i < 40; ++i) if (panel.positions[(size_t) i].address != i + 1) return 0;
        for (int a = 41; a <= 45; ++a)
        {
            bool there = false;
            for (auto& d : panel.displays) if (d.address == a) there = true;
            if (!there) return 0;
        }
        return 1;
    }

    void save()
    {
        auto* root = new juce::DynamicObject();
        root->setProperty("libreOrganMidiPanels", 1);
        auto* c = new juce::DynamicObject();
        juce::Array<juce::var> divisions;
        for (int d : colours.divisions) divisions.add(d);
        c->setProperty("divisions", divisions);
        c->setProperty("couplers", colours.couplers);
        c->setProperty("tremulants", colours.tremulants);
        c->setProperty("noises", colours.noises);
        c->setProperty("buttons", colours.buttons);
        c->setProperty("on", colours.on);
        c->setProperty("crescendo", colours.crescendo);
        c->setProperty("combination", colours.combination);
        c->setProperty("organ", colours.organ);
        c->setProperty("other", colours.other);
        root->setProperty("colours", juce::var(c));
        juce::Array<juce::var> list;
        for (auto& panel : panels)
        {
            auto* p = new juce::DynamicObject();
            p->setProperty("name", panel.name);
            p->setProperty("in", panel.inName);
            p->setProperty("out", panel.outName);
            p->setProperty("labels", panel.labels);
            p->setProperty("status", panel.status);
            p->setProperty("dinSpeed", panel.dinSpeed);
            p->setProperty("clearFirst", panel.clearFirst);
            if (panel.lamps != 0) p->setProperty("lamps", panel.lamps);
            if (panel.columns != 0) p->setProperty("columns", panel.columns);
            p->setProperty("ready", panel.readyHex);
            p->setProperty("end", panel.endHex);
            if (panel.readyX >= 0) { p->setProperty("readyX", panel.readyX); p->setProperty("readyY", panel.readyY); }
            if (panel.readyFolded) p->setProperty("readyFolded", true);
            if (!panel.signals.empty())
            {
                juce::Array<juce::var> signals;
                for (auto& signal : panel.signals)
                {
                    auto* s = new juce::DynamicObject();
                    s->setProperty("name", signal.name); s->setProperty("when", signal.when);
                    s->setProperty("on", signal.on); s->setProperty("off", signal.off);
                    if (signal.x >= 0) { s->setProperty("x", signal.x); s->setProperty("y", signal.y); }
                    if (signal.folded) s->setProperty("folded", true);
                    signals.add(juce::var(s));
                }
                p->setProperty("signals", signals);
            }
            juce::Array<juce::var> groups;
            for (auto& group : panel.groups)
            {
                auto* g = new juce::DynamicObject();
                g->setProperty("name", group.name);
                g->setProperty("role", group.role);
                if (group.momentary) g->setProperty("momentary", true);
                if (group.x >= 0) { g->setProperty("x", group.x); g->setProperty("y", group.y); }
                if (group.columns != 0) g->setProperty("columns", group.columns);
                if (group.byColumns) g->setProperty("byColumns", true);
                if (group.folded) g->setProperty("folded", true);
                if (group.undecided) g->setProperty("undecided", true);
                groups.add(juce::var(g));
            }
            p->setProperty("groups", groups);
            juce::Array<juce::var> positions;
            for (auto& position : panel.positions)
            {
                auto* q = new juce::DynamicObject();
                q->setProperty("role", position.markOfHardware());   // 0.9.195: the hardware's mark; the organs' own beside it
                if (!position.organRoles.empty())
                {
                    auto* own = new juce::DynamicObject();
                    for (auto& entry : position.organRoles) own->setProperty(juce::Identifier(entry.first), entry.second);
                    q->setProperty("organRoles", juce::var(own));
                    juce::Array<juce::var> followed;
                    for (auto& organ : position.followed) followed.add(organ);
                    if (!followed.isEmpty()) q->setProperty("followed", followed);
                }
                if (!position.also.isEmpty())   // 0.9.212
                {
                    juce::Array<juce::var> also;
                    for (auto& thing : position.also) also.add(thing);
                    q->setProperty("also", also);
                }
                q->setProperty("in", position.in.text());
                q->setProperty("out", position.out.text());
                q->setProperty("address", position.address);
                if (position.momentary) q->setProperty("momentary", true);
                if (position.group != 0) q->setProperty("group", position.group);
                positions.add(juce::var(q));
            }
            p->setProperty("positions", positions);
            auto writeLine = [](const MidiPanel::Line& line)
            {
                auto* o = new juce::DynamicObject();
                o->setProperty("item", line.item);
                if (line.text.isNotEmpty()) o->setProperty("text", line.text);
                o->setProperty("division", line.division);
                if (line.font != 2) o->setProperty("font", line.font);
                if (!line.more.empty())
                {
                    juce::Array<juce::var> more;
                    for (auto& part : line.more)
                    {
                        auto* m = new juce::DynamicObject();
                        m->setProperty("item", part.item);
                        if (part.text.isNotEmpty()) m->setProperty("text", part.text);
                        m->setProperty("division", part.division);
                        more.add(juce::var(m));
                    }
                    o->setProperty("more", more);
                }
                return juce::var(o);
            };
            juce::Array<juce::var> displays;
            for (auto& display : panel.displays)
            {
                auto* d = new juce::DynamicObject();
                d->setProperty("address", display.address);
                if (display.kind != 0) d->setProperty("kind", display.kind);
                if (display.kind == 4) { d->setProperty("rows", display.rows); d->setProperty("barSize", display.barSize); }
                if (display.x >= 0) { d->setProperty("x", display.x); d->setProperty("y", display.y); }
                if (display.folded) d->setProperty("folded", true);
                for (int n = 0; n < (int) display.lines.size(); ++n)
                    d->setProperty(juce::Identifier("line" + juce::String(n + 1)), writeLine(display.lines[(size_t) n]));
                if (!display.marks.empty())
                {
                    juce::Array<juce::var> marks;
                    for (auto& mark : display.marks)
                    {
                        auto* m = new juce::DynamicObject();
                        m->setProperty("item", mark.item);
                        m->setProperty("out", mark.out.text());
                        marks.add(juce::var(m));
                    }
                    d->setProperty("marks", marks);
                }
                displays.add(juce::var(d));
            }
            p->setProperty("displays", displays);
            juce::Array<juce::var> values;
            for (auto& value : panel.values)
            {
                auto* v = new juce::DynamicObject();
                v->setProperty("item", value.item);
                v->setProperty("division", value.division);
                v->setProperty("in", value.in.text());
                v->setProperty("out", value.out.text());
                if (value.inverse) v->setProperty("inverse", true);
                if (value.x >= 0) { v->setProperty("x", value.x); v->setProperty("y", value.y); }
                if (value.folded) v->setProperty("folded", true);
                if (value.target.isNotEmpty()) v->setProperty("target", value.target);
                if (value.group >= 0) v->setProperty("group", value.group);
                if (value.look >= 0) v->setProperty("look", value.look);
                if (value.hasEnds()) { v->setProperty("low", juce::roundToInt(value.low * 1270.0f) / 10.0); v->setProperty("high", juce::roundToInt(value.high * 1270.0f) / 10.0); }
                if (!value.also.empty())
                {
                    juce::Array<juce::var> also;
                    for (auto& purpose : value.also)
                    {
                        auto* a = new juce::DynamicObject();
                        a->setProperty("item", purpose.item);
                        a->setProperty("division", purpose.division);
                        if (purpose.target.isNotEmpty()) a->setProperty("target", purpose.target);
                        also.add(juce::var(a));
                    }
                    v->setProperty("also", also);
                }
                values.add(juce::var(v));
            }
            p->setProperty("values", values);
            if (!panel.valueGroups.empty())
            {
                juce::Array<juce::var> valueGroups;
                for (auto& group : panel.valueGroups)
                {
                    auto* g = new juce::DynamicObject();
                    g->setProperty("name", group.name);
                    if (group.x >= 0) { g->setProperty("x", group.x); g->setProperty("y", group.y); }
                    if (group.columns != 0) g->setProperty("columns", group.columns);
                    if (group.look != 0) g->setProperty("look", group.look);
                    if (group.folded) g->setProperty("folded", true);
                    valueGroups.add(juce::var(g));
                }
                p->setProperty("valueGroups", valueGroups);
            }
            p->setProperty("kind", panel.kind);
            list.add(juce::var(p));
        }
        root->setProperty("panels", list);
        {
            // 0.9.213: every organ's own order over the whole console (pages x every switch, in the order of the panels)
            auto* orders = new juce::DynamicObject();
            for (auto& entry : consoleOrders)
            {
                juce::Array<juce::var> keys;
                for (auto& key : entry.second) keys.add(key);
                orders->setProperty(entry.first, keys);
            }
            root->setProperty("orders", juce::var(orders));
            juce::Array<juce::var> folds;
            for (auto& name : foldedCards) folds.add(name);
            if (!folds.isEmpty()) root->setProperty("folds", folds);
        }
        auto* placed = new juce::DynamicObject();
        for (auto& entry : places) placed->setProperty(entry.first, juce::String(entry.second.x) + "," + juce::String(entry.second.y));
        root->setProperty("places", juce::var(placed));
        juce::Array<juce::var> keyboardList;
        for (auto& keyboard : keyboards)
        {
            auto* k = new juce::DynamicObject();
            k->setProperty("name", keyboard.name); k->setProperty("in", keyboard.inName); k->setProperty("channel", keyboard.channel);
            k->setProperty("low", keyboard.low); k->setProperty("high", keyboard.high);
            if (keyboard.x >= 0) { k->setProperty("x", keyboard.x); k->setProperty("y", keyboard.y); }
            if (keyboard.folded) k->setProperty("folded", true);
            if (keyboard.learned) k->setProperty("learned", true);
            keyboardList.add(juce::var(k));
        }
        root->setProperty("keyboards", keyboardList);
        if (keyboardsMade) root->setProperty("keyboardsMade", true);
        if (!sameInputNames.empty())
        {
            juce::Array<juce::var> sameList;
            for (auto& pair : sameInputNames)
            {
                auto* entry = new juce::DynamicObject();
                entry->setProperty("as", pair.first); entry->setProperty("also", pair.second);
                sameList.add(juce::var(entry));
            }
            root->setProperty("sameInputs", sameList);
        }
        if (compact) root->setProperty("compact", true);
        auto* played = new juce::DynamicObject();
        auto* playedMore = new juce::DynamicObject();
        bool anyMore = false;
        for (auto& organ : plays)
        {
            auto* divisions = new juce::DynamicObject();
            auto* more = new juce::DynamicObject();
            bool has = false;
            for (auto& entry : organ.second)
            {
                divisions->setProperty(juce::String(entry.first), entry.second.empty() ? -1 : entry.second.front());
                if (entry.second.size() > 1)
                {
                    juce::StringArray list;
                    for (int k : entry.second) list.add(juce::String(k));
                    more->setProperty(juce::String(entry.first), list.joinIntoString(","));
                    has = true;
                }
            }
            played->setProperty(organ.first, juce::var(divisions));
            if (has) { playedMore->setProperty(organ.first, juce::var(more)); anyMore = true; } else delete more;
        }
        root->setProperty("plays", juce::var(played));
        if (anyMore) root->setProperty("playsMore", juce::var(playedMore)); else delete playedMore;
        file.getParentDirectory().createDirectory();
        file.replaceWithText(juce::JSON::toString(juce::var(root)));
    }

    // after any change of the panels (the dialog): saved, the ports looked at, everything sent anew
    void changed()
    {
        for (auto& panel : panels)
        {
            if (panel.groups.empty()) panel.groups.push_back({});
            for (auto& position : panel.positions) position.group = juce::jlimit(0, (int) panel.groups.size() - 1, position.group);
        }
        save();
        rebuildInputMap();
        devicesChanged();
        for (auto& panel : panels) resetSent(panel);
        ++version;
    }

    //==========================================================================
    // the ports (message thread; called when the system reports a device and after a change)
    void devicesChanged()
    {
        const auto outputs = juce::MidiOutput::getAvailableDevices();
        const auto inputs = juce::MidiInput::getAvailableDevices();
        inputNames.clear();
        outputNames.clear();
        for (auto& d : inputs) inputNames.add(d.name);
        for (auto& d : outputs) outputNames.add(d.name);
        outputDevices = outputs;
        learnedOuts.clear();   // 0.9.167: the outputs of the taught buttons' LEDs are looked up anew, their states sent again
        learnedSent.clear();
        for (auto& name : testInputs) inputNames.addIfNotAlreadyThere(name);   // 0.9.220: inputs of the tests (ORGAN_TEST_MIDI_PANEL fakeinput)
        {
            const juce::ScopedLock lock(inputLock);
            identifierNames.clear();
            for (auto& d : inputs) identifierNames[d.identifier] = d.name;
            for (auto& name : testInputs) identifierNames["test:" + name] = name;
        }
        {
            // 0.9.222: the inputs that are one keyboard (saved by their names) - which identifier is heard as which
            auto identifierOf = [&](const juce::String& name) -> juce::String
            {
                for (auto& d : inputs) if (d.name == name) return d.identifier;
                if (testInputs.contains(name)) return "test:" + name;
                return {};
            };
            const juce::ScopedLock lock(sameLock);
            sameAsIdentifier.clear();
            for (auto& pair : sameInputNames)
            {
                const auto first = identifierOf(pair.first), second = identifierOf(pair.second);
                if (first.isNotEmpty() && second.isNotEmpty() && first != second) sameAsIdentifier[second] = first;
            }
        }
        for (auto& panel : panels)
        {
            panel.inIdentifier.clear();
            for (auto& d : inputs) if (d.name == panel.inName) panel.inIdentifier = d.identifier;
            if (testInputs.contains(panel.inName)) panel.inIdentifier = "test:" + panel.inName;
            if (panel.inName == anyDeviceName()) panel.inIdentifier = "*";   // 0.9.220: its messages from every MIDI input
            bool openedNow = false;
            juce::String problem;
            const bool wasOpen = sender.isOpen(panel.port);
            panel.port = sender.portFor(panel.outName, outputs, panel.dinSpeed, openedNow, problem);
            if (openedNow)
            {
                CrashHandler::note("MIDI panel \"" + panel.name + "\": the output " + panel.outName + " opened - everything is sent to it");
                resetSent(panel);
            }
            else if (panel.outName.isNotEmpty() && !sender.isOpen(panel.port) && (wasOpen || !panel.problemNoted))
            {
                panel.problemNoted = true;
                CrashHandler::note("MIDI panel \"" + panel.name + "\": the output " + panel.outName + " is not there - " + problem);
            }
            if (sender.isOpen(panel.port)) panel.problemNoted = false;
        }
        rebuildInputMap();
        ++version;
    }

    //==========================================================================
    // 0.9.222 ONE KEYBOARD THAT THE SYSTEM LISTS AS TWO MIDI INPUTS (a report: a keyboard with a "MIDI Port" and a
    // "Plugin Port" that both deliver every key - a right-click learn took whichever came first, the learned switches
    // were spread over two devices, and what stood on both acted twice at every press: the bank went down two steps).
    // Every channel message is remembered for a moment with the input it came from. Two inputs that send EIGHT
    // messages in a row alike, each within 5 ms of its copy and with no message between them that the other one did
    // not send, are one keyboard: from then on (and at every later start - the pair is saved by the inputs' names)
    // the copy is dropped and what is left is heard as ONE input, whichever of the two delivered it first. Inputs
    // that never send the same thing at the same moment are untouched by all of this.
    // MIDI thread(s). False = the message is the copy of one that has just come from the other input of the keyboard.
    bool sameInputGate(const juce::String& arrived, const juce::MidiMessage& message, juce::String& heardAs)
    {
        heardAs = arrived;
        const int size = message.getRawDataSize();
        if (sameInputsOff || arrived.isEmpty() || size < 1 || size > 3) return true;
        const auto* raw = message.getRawData();
        if (raw[0] < 0x80 || raw[0] >= 0xf0) return true;   // channel messages alone
        HeardMessage mine;
        for (int i = 0; i < size; ++i) mine.bytes[i] = raw[i];
        mine.size = size;
        mine.ms = juce::Time::getMillisecondCounterHiRes();
        juce::String copyOf, foundWith;
        {
            const juce::ScopedLock lock(sameLock);
            auto asOf = [this](const juce::String& id) { const auto f = sameAsIdentifier.find(id); return f != sameAsIdentifier.end() ? f->second : id; };
            const juce::String mineAs = asOf(arrived);
            auto& ring = heard[arrived];
            // a message of this input that no other input repeated: it is no copy of another one
            for (auto& h : ring)
                if (!h.matched && !h.judged && mine.ms - h.ms > 5.0)
                {
                    h.judged = true;
                    for (auto& run : sameRuns) if (run.first.first == arrived || run.first.second == arrived) run.second = 0;
                }
            bool done = false;
            for (auto& other : heard)
            {
                if (done) break;
                if (other.first == arrived) continue;
                const bool known = asOf(other.first) == mineAs;
                const double window = known ? 40.0 : 5.0;
                for (int i = (int) other.second.size() - 1; i >= 0; --i)
                {
                    auto& h = other.second[(size_t) i];
                    if (mine.ms - h.ms > window) break;
                    if (h.matched || h.size != size || std::memcmp(h.bytes, mine.bytes, (size_t) size) != 0) continue;
                    h.matched = true;
                    done = true;
                    if (known) copyOf = other.first;
                    else
                    {
                        mine.matched = true;
                        const auto pair = arrived < other.first ? std::make_pair(arrived, other.first) : std::make_pair(other.first, arrived);
                        if (++sameRuns[pair] == 8) foundWith = other.first;
                    }
                    break;
                }
            }
            if (copyOf.isEmpty())
            {
                ring.push_back(mine);
                if (ring.size() > 24) ring.erase(ring.begin());
                heardAs = mineAs;
            }
        }
        if (copyOf.isNotEmpty())
        {
            juce::String portName, otherName;
            {
                const juce::ScopedLock lock(inputLock);
                auto named = identifierNames.find(arrived);
                portName = named != identifierNames.end() ? named->second : arrived;
                named = identifierNames.find(copyOf);
                otherName = named != identifierNames.end() ? named->second : copyOf;
            }
            MidiPanel::currentInputSequence() = MidiPanel::monitor().add(false, portName, message);
            MidiPanel::noteEffect("the same keyboard as " + otherName + " - heard once");
            return false;
        }
        if (foundWith.isNotEmpty())
            juce::MessageManager::callAsync([this, arrived, foundWith]
            {
                for (auto& p : samePending) if ((p.first == arrived && p.second == foundWith) || (p.first == foundWith && p.second == arrived)) return;
                samePending.push_back({ arrived, foundWith });
            });
        return true;
    }

    // Message thread, once a second: two inputs that were found to be one keyboard are joined - not while anything
    // is being learned. The input that is in use for more things is the one the keyboard is heard as; the cards of
    // the other one listen to it too, and a switch or controller that was learned from both for the same thing
    // stands once. Nothing else of the cards changes (their MIDI out, their LEDs, their places).
    void joinSameInputs()
    {
        if (samePending.empty()) return;
        if (!owner.applicationReady.load() || owner.listeningExpressionManual.load() >= 0 || owner.listeningManual.load() >= 0
            || anyLearning.load() || olderLearnsBusy) return;
        {
            const juce::ScopedLock lock(inputLock);
            if (learningPanel >= 0 || keyboardLearning >= 0) return;
        }
        {
            const juce::ScopedLock lock(owner.midiButtonBindingLock);
            if (owner.pendingButtonLearnTarget.isNotEmpty()) return;
        }
        const auto pair = samePending.front();
        samePending.erase(samePending.begin());
        const auto nameX = inputNameOf(pair.first), nameY = inputNameOf(pair.second);
        if (nameX.isEmpty() || nameY.isEmpty() || nameX == nameY) return;
        for (auto& known : sameInputNames)
            if (known.first == nameX || known.second == nameX || known.first == nameY || known.second == nameY) return;
        auto uses = [this](const juce::String& name, const juce::String& identifier)
        {
            int count = owner.midiInputUses(identifier);
            for (auto& p : panels) if (p.inName == name) count += (int) p.positions.size() + (int) p.values.size();
            for (auto& k : keyboards) if (k.inName == name) count += 4;
            return count;
        };
        const int usesX = uses(nameX, pair.first), usesY = uses(nameY, pair.second);
        const bool xStays = usesX != usesY ? usesX > usesY
                          : nameX.length() != nameY.length() ? nameX.length() < nameY.length() : nameX.compare(nameY) <= 0;
        const auto heardAsName = xStays ? nameX : nameY, twin = xStays ? nameY : nameX;
        const auto mainIdentifier = xStays ? pair.first : pair.second, twinIdentifier = xStays ? pair.second : pair.first;
        keepForUndo("the cards as they were before \"" + twin + "\" was found to be the same keyboard as \"" + heardAsName + "\"");
        auto thingOf = [](const Position& p) { return p.role.startsWith("target:") ? p.role.substring(7) : p.role; };
        auto fixedThing = [](const Position& p) { return p.role.isNotEmpty() && !p.isFree() && !p.isGap() && p.role != "none" && p.role != "own"; };
        int joined = 0;
        for (auto& b : panels)
        {
            if (b.inName != twin) continue;
            for (int i = (int) b.positions.size() - 1; i >= 0; --i)
            {
                const auto q = b.positions[(size_t) i];
                if (q.in.kind == Msg::none || !fixedThing(q)) continue;
                bool there = false;
                for (auto& a : panels)
                    if (a.inName == heardAsName)
                        for (auto& p : a.positions) there = there || (p.in.kind != Msg::none && p.in == q.in && fixedThing(p) && thingOf(p) == thingOf(q));
                if (there) { erasePosition(b, i); ++joined; }
            }
            for (int i = (int) b.values.size() - 1; i >= 0; --i)
            {
                const auto v = b.values[(size_t) i];
                if (v.in.kind == Msg::none) continue;
                bool there = false;
                for (auto& a : panels)
                    if (a.inName == heardAsName)
                        for (auto& w : a.values) there = there || (w.in.kind != Msg::none && w.in == v.in && w.item == v.item && w.target == v.target && w.division == v.division);
                if (there) { b.values.erase(b.values.begin() + i); ++joined; }
            }
            // a card the program made itself and that holds nothing now goes with its last switch
            for (int g = (int) b.groups.size() - 1; g >= 0; --g)
            {
                bool any = b.groups[(size_t) g].name != "Learned on the console";
                for (auto& q : b.positions) any = any || q.group == g;
                if (any) continue;
                if (b.groups.size() > 1)
                {
                    b.groups.erase(b.groups.begin() + g);
                    for (auto& q : b.positions) if (q.group > g) --q.group;
                }
                else b.groups[0] = MidiPanel::Group();
            }
            for (int g = (int) b.valueGroups.size() - 1; g >= 0; --g)
            {
                bool any = b.valueGroups[(size_t) g].name != "Learned on the console";
                for (auto& v : b.values) any = any || v.group == g;
                if (any) continue;
                b.valueGroups.erase(b.valueGroups.begin() + g);
                for (auto& v : b.values) if (v.group > g) --v.group;
            }
        }
        sameInputNames.push_back({ heardAsName, twin });
        {
            const juce::ScopedLock lock(sameLock);
            heard.clear();
            sameRuns.clear();
        }
        // the cards first (a keyboard's card takes its divisions along), then whatever else names the second input
        const int cards = replacePortEverywhere(true, twin, heardAsName);   // saves, and looks at the ports anew (the pair takes effect)
        owner.midiInputHeardAs(twinIdentifier, mainIdentifier);
        pruneEmptyPanels();
        changed();
        const juce::String text = "The MIDI inputs \"" + heardAsName + "\" and \"" + twin + "\" send the same messages at the same moment: one keyboard that the system lists twice. "
            "It is heard once from now on, as \"" + heardAsName + "\"."
            + (joined > 0 ? " " + juce::String(joined) + " switch(es) or controller(s) that were learned from both stand once now." : juce::String());
        CrashHandler::note("MIDI hardware: " + text + " (" + juce::String(cards) + " card(s) of the second input listen to the first)");
        owner.noteMessage("MIDI hardware", text);
    }

    //==========================================================================
    // MIDI thread. Returns 0 = not for a panel, 1 = taken, 2 = a whole NRPN came (nrpn filled; the caller's own
    // bindings may want it), 3 = a part of an NRPN (nothing to do yet).
    // `learnElsewhere`: a right-click learn on the console waits for its message - no switch or pedal of a device
    // takes it (else the press would operate what the switch holds now and the learn would wait for ever).
    int midiIn(const juce::String& identifier, const juce::MidiMessage& message, MidiPanel::Event& nrpn, bool learnElsewhere = false)
    {
        if (message.isActiveSense() || message.isMidiClock()) return 0;
        {
            // 0.9.189: a keyboard is being learned in "MIDI hardware" - its lowest key, then its highest
            const juce::ScopedLock lock(inputLock);
            if (keyboardLearning >= 0 && message.isNoteOnOrOff())
            {
                if (message.isNoteOn() && message.getVelocity() > 0)
                {
                    const int division = keyboardLearning, stage = keyboardLearnStage++, channel = message.getChannel(), note = message.getNoteNumber();
                    if (stage >= 1) keyboardLearning = -1;
                    juce::MessageManager::callAsync([this, division, stage, identifier, channel, note]
                    {
                        // 0.9.193: 100 + n = the physical keyboard n of the console (its card's Learn), else a division's keyboard
                        if (division >= 100) keyboardHardwareLearned(division - 100, stage, identifier, channel, note);
                        else owner.keyboardKeyLearned(division, stage, identifier, channel, note);
                        ++version;
                    });
                }
                return 1;
            }
        }
        juce::String portName;
        MidiPanel::Event event;
        int result = 0;
        std::vector<InputHit> hits, valueHits;   // panel, position / value (+ on / off of a switch told by its value)
        PartnerWait partner;                      // 0.9.223: this message is the "off" message of the switch learned a moment ago
        bool partnerCame = false;
        int learnPanel = -1;
        bool learnsValue = false;   // a pedal or a fader is being learned: any value teaches, not only a press
        {
            const juce::ScopedLock lock(inputLock);
            learnsValue = learningPosition < 0;
            const auto named = identifierNames.find(identifier);
            portName = named != identifierNames.end() ? named->second : identifier;
        }
        if (sender.wasJustSent(portName, message))
        {
            // our own message back (a loop port, or hardware echoing its lamp): seen once in the monitor's "out", never acted on
            const double now = juce::Time::getMillisecondCounterHiRes();
            if (now - echoNotedMs.load() > 60000.0)
            {
                echoNotedMs.store(now);
                juce::MessageManager::callAsync([portName] { CrashHandler::note("MIDI panels: what is sent to \"" + portName + "\" comes back from an input of the same name (a loop port, or hardware that echoes) - it is ignored"); });
            }
            return 1;
        }
        {
            const juce::ScopedLock lock(inputLock);
            if (!assemble(identifier, message, event, result)) { /* a part of an NRPN, or nothing a panel can use */ }
            else
            {
                // 0.9.220: the cards of this MIDI input first, then - when none of them takes the message - the cards
                // that listen to "Any device" (the particular before the general)
                const juce::int64 key = ((juce::int64) event.kind << 24) | ((juce::int64) event.channel << 16) | event.number;
                // 0.9.223: a switch told by its value (controller + value) is looked for first - its message is its own,
                // whatever plain switch or controller names the same controller number
                const bool mayBeTold = event.kind == Msg::cc;
                const juce::int64 toldKey = key | ((juce::int64) (event.value + 1) << 32);
                bool toldKnown = false;
                for (int pass = 0; pass < 2 && hits.empty() && valueHits.empty(); ++pass)
                {
                    const auto found = inputMap.find(pass == 0 ? identifier : juce::String("*"));
                    if (found == inputMap.end()) continue;
                    for (int told = mayBeTold ? 1 : 0; told >= 0 && hits.empty() && valueHits.empty(); --told)
                    {
                        const auto range = found->second.equal_range(told != 0 ? toldKey : key);
                        for (auto it = range.first; it != range.second; ++it)
                        {
                            if (told != 0) toldKnown = true;
                            if (learnElsewhere) continue;
                            // 0.9.189 (Lomnice: untaught positions ate the pedal's four lowest keys): a switch that holds
                            // nothing, or whose note a keyboard plays, takes nothing - the message goes on to the keyboards
                            if (!it->second.value)
                            {
                                const auto& flags = it->second.panel < (int) inputTakes.size() ? inputTakes[(size_t) it->second.panel] : std::vector<char>();
                                if (it->second.index >= (int) flags.size() || flags[(size_t) it->second.index] == 0) continue;
                            }
                            (it->second.value ? valueHits : hits).push_back(it->second);
                        }
                    }
                }
                // 0.9.223 THE SWITCH LEARNED A MOMENT AGO from a controller: when the very next controller message of that
                // input and channel is ANOTHER controller with the SAME value, the two are one switch told by its value
                // (on by the first, off by this one) - never for a message that is such a switch already
                if (mayBeTold && partnerWait.number >= 0)
                {
                    if (juce::Time::getMillisecondCounterHiRes() > partnerWait.untilMs) partnerWait.number = -1;
                    else if (partnerWait.identifier == identifier && partnerWait.channel == event.channel)
                    {
                        if (!toldKnown && event.number != partnerWait.number && event.value == partnerWait.value) { partner = partnerWait; partnerCame = true; }
                        partnerWait.number = -1;
                    }
                }
                if (learningPanel >= 0 && learningPanel < (int) inputPanelIdentifiers.size()
                    && (inputPanelIdentifiers[(size_t) learningPanel] == identifier || inputPanelIdentifiers[(size_t) learningPanel] == "*"))
                    learnPanel = learningPanel;
            }
        }
        MidiPanel::currentInputSequence() = MidiPanel::monitor().add(false, portName, message);
        if (result == 3) { MidiPanel::noteEffect("part of an NRPN"); return 3; }
        if (event.kind == Msg::none) return 0;
        const juce::uint64 sequence = MidiPanel::currentInputSequence();
        if (partnerCame)
        {
            MidiPanel::noteEffect("the \"off\" message of the switch learned a moment ago");
            const int offNumber = event.number;
            juce::MessageManager::callAsync([this, partner, offNumber, sequence] { partnerLearned(partner, offNumber, sequence); });
            return 1;
        }
        if (event.kind == Msg::cc)
        {
            // 0.9.223, a switch being learned in the MIDI hardware window: a press with a value under 64 teaches nothing by
            // itself (it reads as a release) - but two controllers in a row with the same value are a switch told by its
            // value (on by the first, off by the second); and a press of 64 to 126 is watched for its partner as well
            const bool switchLearn = anyLearning.load() ? !anyLearnsValue.load() : (learnPanel >= 0 && !learnsValue);
            const double nowMs = juce::Time::getMillisecondCounterHiRes();
            const juce::ScopedLock lock(inputLock);
            if (!switchLearn || event.value < 1 || event.value > 63) lowPress.number = -1;
            else if (lowPress.number >= 0 && lowPress.identifier == identifier && lowPress.channel == event.channel
                     && lowPress.number != event.number && lowPress.value == event.value && nowMs < lowPress.untilMs)
            {
                event.told = event.value; event.off = event.number; event.number = lowPress.number; event.value = 127;
                lowPress.number = -1;
            }
            else lowPress = { identifier, event.channel, event.number, event.value, nowMs + 30000.0 };
            if (switchLearn && event.told < 0 && event.value >= 64 && event.value <= 126)
                partnerWait = { identifier, event.channel, event.number, event.value, nowMs + 30000.0 };
        }
        if (anyLearning.load())
        {
            // 0.9.192: the canvas waits for the first press of a new card (or for a pedal to move) - from ANY MIDI input:
            // the device is found by where the message came from
            const bool value = anyLearnsValue.load();
            const bool moves = event.kind == Msg::bend || event.kind == Msg::pressure;   // these are never a switch
            if (value ? (event.kind == Msg::cc || event.kind == Msg::nrpn || moves) : (!moves && (event.value >= 64 || event.kind == Msg::pc)))
                juce::MessageManager::callAsync([this, identifier, event]
                {
                    if (!anyLearning.load() || !anyLearnTaker) return;
                    const auto taker = anyLearnTaker;   // the taker may end the learning (and clear the member) while it runs
                    taker(identifier, event);
                });
            return 1;
        }
        if (learnPanel >= 0)
        {
            // a release (off) teaches nothing: the press already did; a pitch wheel or aftertouch teaches a controller alone
            const bool moves = event.kind == Msg::bend || event.kind == Msg::pressure;
            if (learnsValue ? (event.kind == Msg::cc || event.kind == Msg::nrpn || moves) : (!moves && (event.value >= 64 || event.kind == Msg::pc)))
                juce::MessageManager::callAsync([this, learnPanel, event, sequence] { learned(learnPanel, event, sequence); });
            return 1;
        }
        if (!hits.empty() || !valueHits.empty())
        {
            juce::MessageManager::callAsync([this, hits, valueHits, event, sequence]
            {
                for (auto& hit : hits)
                {
                    auto said = event;
                    if (hit.state >= 0) said.value = hit.state != 0 ? 127 : 0;   // told by its value: this message is its "on" / its "off"
                    positionInput(hit.panel, hit.index, said, sequence);
                }
                for (auto& hit : valueHits) valueInput(hit.panel, hit.index, event, sequence);
            });
            return 1;
        }
        if (event.kind == Msg::nrpn) { nrpn = event; return 2; }
        return 0;
    }

    //==========================================================================
    // message thread, from MainComponent's timer (25 ms)
    void tick()
    {
        if (ended) return;
        if (++tickDivider < 2) return;   // twenty times a second
        tickDivider = 0;
        const double now = juce::Time::getMillisecondCounterHiRes();
        const bool loading = owner.activeFolderLoader != nullptr;
        if (!loading) MidiPanel::loadProgress().store(-1.0f);
        const bool meters = ++meterDivider >= 5;   // four times a second
        if (meters) meterDivider = 0;
        if (now - secondStartMs >= 1000.0)
        {
            secondStartMs = now;
            for (auto& panel : panels) std::fill(panel.flips.begin(), panel.flips.end(), 0);
            convertOlderLearns();   // 0.9.221: what earlier versions learned becomes hardware of this window
            joinSameInputs();       // 0.9.222: two MIDI inputs that were found to be one keyboard
        }
        sendLearnedLeds();   // 0.9.167: the buttons taught by MIDI learn, panels or not
        noteChanges();
        applyPlaysOfOrgan();   // 0.9.193: another organ - its divisions listen to the keyboards ticked for it
        // 0.9.228: the keys the keyboards have (learned on their cards) are part of what the MIDI thread routes by
        if (const auto keysNow = keysSignature(); keysNow != keysToldToRouting) { keysToldToRouting = keysNow; owner.refreshMidiRouting(); }
        finishEndsLearning(now);   // 0.9.212: a controller whose travel is being learned and that rests
        if (panels.empty())
        {
            for (auto& act : testActs)
                if (!act.done && now >= act.atMs) { act.done = true; runTestAct(act.fields); }
            return;
        }

        buildItems();
        // "everything ready": an organ is loaded, nothing loads, the audio is not muted - for a second and a half
        const bool readyNow = !items.empty() && !loading && !owner.audioMuted.load() && owner.applicationReady.load();
        if (!readyNow) { readySinceMs = 0.0; }
        else if (readySinceMs <= 0.0) readySinceMs = now;
        const bool readyState = readyNow && now - readySinceMs >= 1500.0;
        if (readyState != ready)
        {
            ready = readyState;
            if (!ready) tidiedFor.clear();   // 0.9.213: the organ's own places are looked through again when it stands again
            for (auto& panel : panels) announceReady(panel, ready);
            CrashHandler::note(ready ? "MIDI panels: everything ready (status variable 38 = 1)" : "MIDI panels: not ready any more (status variable 38 = 0, sent first)");
        }
        const auto organ = organKey();
        if (organ != lastOrgan)
        {
            lastOrgan = organ;
            consolePage = 0;
            for (auto& panel : panels)
            {
                panel.page = 0; resetSent(panel);
                for (auto& position : panel.positions) position.forOrgan(organ);   // 0.9.195: this organ's own marks, else the hardware's
            }
            ++version;
        }
        layoutAll();   // 0.9.213: the whole console at once - cards that hold the same thing continue one another
        for (int index = 0; index < (int) panels.size(); ++index)
        {
            auto& panel = panels[(size_t) index];
            updateTakes(index);
            if (!sender.isOpen(panel.port))
            {
                // 0.9.194: no MIDI out - nothing is sent, but the window shows what the displays would read (text and colour)
                const int port = panel.port;
                panel.port = -1;
                sendDisplays(panel, meters);
                panel.port = port;
                continue;
            }
            if (numbersUntilMs > 0.0 && now >= numbersUntilMs) resetSent(panel);   // "Show the numbers on every display" is over
            if (panel.sendAll) beginSendAll(panel);
            sendPositions(panel, index, now);
            sendValues(panel);
            sendSignals(panel, false);   // 0.9.192
            sendDisplays(panel, meters);
            if (panel.status) sendVariables(panel, meters, loading);
            panel.sendAll = false;
        }
        if (numbersUntilMs > 0.0 && now >= numbersUntilMs) numbersUntilMs = 0.0;
        for (auto& act : testActs)
            if (!act.done && now >= act.atMs) { act.done = true; runTestAct(act.fields); }
    }

    // the user's button ("Refresh LEDs and displays"), and a port that came back; returns how many devices are reached
    int sendEverythingAgain()
    {
        int open = 0;
        for (auto& panel : panels) { resetSent(panel); if (sender.isOpen(panel.port)) ++open; }
        learnedSent.clear();
        CrashHandler::note("MIDI hardware: every LED, name and text is sent again (" + juce::String(open) + " of " + juce::String((int) panels.size()) + " device(s) with an open MIDI out)");
        return open;
    }

    // The program or the organ goes: "not ready" FIRST (the amplifiers' relay), then the lamps and displays cleared.
    void shutdown()
    {
        if (ended) return;
        ended = true;
        leaveHardwareDark();
        CrashHandler::note("MIDI panels: \"not ready\" sent first, the LEDs and displays cleared");
    }

    // 0.9.224 GLOBAL RESET with "Reset MIDI hardware" (the user: "aby se prostě všecko ztratilo, když by to zákazník
    // chtěl"): the whole description goes - every device and card, the keyboards, displays and signals, every organ's
    // own order, the colours. The hardware is left dark first; Undo of the MIDI hardware window brings it all back.
    void forgetEverything()
    {
        endAnyLearning(); endLearning();
        keepForUndo("everything the global reset removed");
        const int devices = (int) panels.size(), cards = (int) keyboards.size();
        leaveHardwareDark();
        file.replaceWithText("{ \"libreOrganMidiPanels\": 1, \"panels\": [] }");
        load();
        playsAppliedFor = juce::String();
        changed();
        CrashHandler::note("MIDI hardware: everything removed by the global reset (" + juce::String(devices) + " device(s), " + juce::String(cards)
            + " keyboard(s)) - Undo in the MIDI hardware window brings it back");
    }

    // GLOBAL RESET with "Clear MIDI learn": the divisions' keyboards went - what each organ remembers of them goes
    // too (else the next load of an organ ticks its keyboards again). The keyboards' cards are hardware: they stay.
    void forgetWhatKeyboardsPlay()
    {
        if (plays.empty()) return;
        const int organs = (int) plays.size();
        plays.clear();
        save();
        ++version;
        CrashHandler::note("MIDI hardware: which divisions the keyboards play forgotten for " + juce::String(organs) + " organ(s) - the keyboards' cards stay");
    }

    // "not ready" first, every signal off, the LEDs dark, the displays blank - what the hardware is left with when
    // nothing describes it any more (the program's end, a reset of the whole MIDI hardware).
    void leaveHardwareDark()
    {
        for (auto& panel : panels)
        {
            if (!sender.isOpen(panel.port)) continue;
            announceReady(panel, false);
            sendSignals(panel, true);   // 0.9.192: every signal that is on goes off, first of all
            std::vector<juce::MidiMessage> off;
            for (auto& position : panel.positions)
                appendSwitch(off, position.out, false, panel.lamps != 0 ? MidiPanel::launchpadVelocity(panel.lamps, 0, false, false) : -1);
            if (panel.lamps == 1) MidiPanel::appendLaunchpadMode(off, false);   // a Launchpad is left as it was found: in live mode
            if (!off.empty()) sender.post(panel.port, 1, {}, std::move(off));
            if (panel.labels)
            {
                std::vector<juce::MidiMessage> blank;
                for (auto& position : panel.positions) if (position.address > 0) blank.push_back(MidiPanel::lcdFrame(position.address, 0, {}, {}));
                for (auto& display : panel.displays)
                    if (display.address > 0)
                    {
                        if (display.kind == 4) { const juce::uint8 clear[] = { 0xf0, 0x00, 0x20, 0x7a, 0x7c, (juce::uint8) juce::jlimit(0, 127, display.address - 1), 3, 0xf7 }; blank.push_back(juce::MidiMessage(clear, 8)); continue; }
                        for (int a = 0; a < display.addressCount(); ++a) blank.push_back(MidiPanel::lcdFrame(display.address + a, 0, {}, {}));
                    }
                if (!blank.empty()) sender.post(panel.port, 2, {}, std::move(blank));
            }
            std::vector<juce::MidiMessage> marksOff;
            for (auto& display : panel.displays) for (auto& mark : display.marks) appendSwitch(marksOff, mark.out, false);
            if (!marksOff.empty()) sender.post(panel.port, 1, {}, std::move(marksOff));
            if (panel.status) sender.post(panel.port, 3, {}, { MidiPanel::variable7(86, 0), MidiPanel::variable7(84, 0) });
        }
        darkenLearnedLeds();
        ready = false;
        sender.flush(1500);
    }

    //==========================================================================
    // for the dialog
    std::vector<Panel> panels;
    MidiPanel::Colours colours;
    juce::StringArray inputNames, outputNames;
    int version = 0;              // grows with every change the dialog should show
    juce::String lastLearned;     // what the learning last took

    bool portOpen(const Panel& panel) const { return sender.isOpen(panel.port); }
    int waiting() const { return sender.waiting(); }
    const std::vector<Item>& currentItems() const { return items; }

    void beginLearning(int panel, int firstPosition, bool inARow)
    {
        const juce::ScopedLock lock(inputLock);
        learningPanel = panel; learningPosition = firstPosition; learningInARow = inARow;
    }
    void endLearning() { const juce::ScopedLock lock(inputLock); learningPanel = -1; }
    void showDisplayAddress(Panel& panel, const MidiPanel::Display& display) { identifyDisplay(panel, display); }   // "Show its address"
    bool isLearning(int& position) const { position = learningPosition; return learningPanel >= 0; }

    // 0.9.213: the page is the whole console's (the cards that hold the same thing page together)
    void turnPage(Panel& panel, int direction)
    {
        const int page = juce::jlimit(0, juce::jmax(0, consolePages - 1), consolePage + direction);
        if (page == consolePage) return;
        consolePage = page;
        for (auto& each : panels) each.page = page;
        ++version;
        CrashHandler::note("MIDI hardware: page " + juce::String(page + 1) + " of " + juce::String(consolePages) + " (from \"" + panel.name + "\")");
    }

    // the user's own order: the contents of two places of this page change places (kept for this organ) - of one
    // card or of two, whatever their ports
    void swapContents(Panel& panelA, int positionA, Panel& panelB, int positionB)
    {
        if (positionA < 0 || positionB < 0 || positionA >= (int) panelA.positions.size() || positionB >= (int) panelB.positions.size()) return;
        if (&panelA == &panelB && positionA == positionB) return;
        if (!panelA.positions[(size_t) positionA].isFree() || !panelB.positions[(size_t) positionB].isFree()) return;
        auto& keys = ownOrder();
        const int n = totalPositions();
        keys.getReference(consolePage * n + slotOf(panelA, positionA)).swapWith(keys.getReference(consolePage * n + slotOf(panelB, positionB)));
        save();
        ++version;
    }
    void swapContents(Panel& panel, int positionA, int positionB) { swapContents(panel, positionA, panel, positionB); }

    // `keepOthers` (0.9.192): the thing stands on this switch AS WELL - its other places keep it
    void setContent(Panel& panel, int position, const juce::String& key, bool keepOthers = false)
    {
        if (position < 0 || position >= (int) panel.positions.size() || !panel.positions[(size_t) position].isFree()) return;
        auto& keys = ownOrder();
        if (key.isNotEmpty() && !keepOthers)
            for (auto& k : keys) if (k == key) k = "-";   // a thing stands in one place
        keys.set(consolePage * totalPositions() + slotOf(panel, position), key.isEmpty() ? juce::String("-") : key);
        save();
        ++version;
    }

    //==========================================================================
    // 0.9.213 ONE CONSOLE (the user: "zadne zarizeni" - he sees buttons, pedals and displays, not devices; cards that
    // hold the same thing continue one another across the whole console). Inside, the cards of one MIDI in + MIDI out
    // are still one Panel (a port pair with what goes through it); the window shows the ports on every card.
    // An organ's own order is ONE list over every switch of the console: pages x (the switches of every panel in a row).
    std::map<juce::String, juce::StringArray> consoleOrders;
    int consolePage = 0, consolePages = 1;
    std::set<juce::String> foldedCards;   // the cards of the whole console that show their heading alone ("colours", "bindings")

    int totalPositions() const { int n = 0; for (auto& p : panels) n += (int) p.positions.size(); return n; }
    int slotOf(const Panel& panel, int position) const
    {
        int offset = 0;
        for (auto& p : panels) { if (&p == &panel) return offset + position; offset += (int) p.positions.size(); }
        return 0;
    }
    std::vector<int> allUids() const
    {
        std::vector<int> list;
        for (auto& p : panels) for (auto& q : p.positions) list.push_back(q.uid);
        return list;
    }

    // While switches come, go or change their card: every organ's own order is kept by the switches themselves
    // (their uid), whatever happens to their places. The outermost keeper of nested ones does the work.
    struct OrderKeeper
    {
        explicit OrderKeeper(MidiPanelHost& hostToUse) : host(hostToUse)
        {
            if (host.keeping++ > 0) return;
            host.kept.clear();
            const auto uids = host.allUids();
            const int n = (int) uids.size();
            for (auto& entry : host.consoleOrders)
            {
                const auto& keys = entry.second;
                if (n == 0 || keys.size() < n || keys.size() % n != 0) continue;
                auto& pages = host.kept[entry.first];
                for (int page = 0; page < keys.size() / n; ++page)
                {
                    pages.emplace_back();
                    for (int i = 0; i < n; ++i) if (keys[page * n + i].isNotEmpty()) pages.back()[uids[(size_t) i]] = keys[page * n + i];
                }
            }
        }
        ~OrderKeeper()
        {
            if (--host.keeping > 0) return;
            const auto uids = host.allUids();
            host.consoleOrders.clear();
            for (auto& entry : host.kept)
            {
                juce::StringArray fresh;
                bool any = false;
                for (auto& page : entry.second)
                    for (int uid : uids)
                    {
                        const auto found = page.find(uid);
                        fresh.add(found != page.end() ? found->second : juce::String());
                        any = any || found != page.end();
                    }
                if (any) host.consoleOrders[entry.first] = fresh;
            }
            host.kept.clear();
        }
        MidiPanelHost& host;
    };
    int keeping = 0;
    std::map<juce::String, std::vector<std::map<int, juce::String>>> kept;
    juce::String tidiedFor;   // the organ whose own places were looked through since it stands

    // The places of some switches are free again in the organs' own orders (they were marked for something else):
    // what fits them now comes by itself. `onlyOrgan` empty = in every organ's order.
    void freePlacesOf(const Panel& panel, const std::vector<int>& list, const juce::String& onlyOrgan = {})
    {
        const int n = totalPositions();
        for (auto& entry : consoleOrders)
        {
            if (onlyOrgan.isNotEmpty() && entry.first != onlyOrgan) continue;
            auto& keys = entry.second;
            if (n == 0 || keys.size() < n || keys.size() % n != 0) continue;
            for (int page = 0; page < keys.size() / n; ++page)
                for (int i : list) if (i >= 0 && i < (int) panel.positions.size()) keys.set(page * n + slotOf(panel, i), juce::String());
        }
    }

    // --- ports belong to a card
    bool panelIsEmpty(const Panel& p) const
    {
        if (p.kind != 0 || !p.positions.empty() || !p.values.empty() || !p.displays.empty() || !p.signals.empty() || !p.valueGroups.empty()) return false;
        if (p.readyHex.trim().isNotEmpty() || p.readyX >= 0) return false;
        for (auto& g : p.groups) if (g.x >= 0) return false;   // a card that was drawn and holds no switch yet
        return true;
    }
    // how many cards the window shows of a panel
    int cardsOf(const Panel& p) const
    {
        if (p.kind != 0) return 1;
        int count = (int) p.valueGroups.size() + (int) p.displays.size() + (int) p.signals.size() + (p.readyHex.trim().isNotEmpty() || p.readyX >= 0 ? 1 : 0);
        for (auto& v : p.values) if (v.group < 0) ++count;
        for (int g = 0; g < (int) p.groups.size(); ++g)
        {
            bool any = p.groups[(size_t) g].x >= 0;
            for (auto& q : p.positions) if (q.group == g) any = true;
            if (any) ++count;
        }
        return count;
    }
    // The custom panel of a MIDI in + MIDI out (`lamps` -1 = whatever its LEDs are); made when there is none.
    // NOTE: it may add a panel - references to panels do not hold over this call.
    int panelWithPorts(const juce::String& in, const juce::String& out, int lamps)
    {
        for (int i = 0; i < (int) panels.size(); ++i)
        {
            const auto& p = panels[(size_t) i];
            if (p.kind == 0 && p.inName == in && p.outName == out && (lamps < 0 || p.lamps == lamps)) return i;
        }
        Panel panel;
        panel.name = in.isNotEmpty() ? in : out.isNotEmpty() ? out : juce::String("Console");
        panel.inName = in; panel.outName = out; panel.lamps = juce::jmax(0, lamps);
        panel.groups.push_back({});
        panels.push_back(std::move(panel));
        return (int) panels.size() - 1;
    }
    void pruneEmptyPanels()
    {
        for (int i = (int) panels.size() - 1; i >= 0; --i)
            if (panelIsEmpty(panels[(size_t) i]))
            {
                CrashHandler::note("MIDI hardware: nothing uses the ports \"" + panels[(size_t) i].inName + "\" / \"" + panels[(size_t) i].outName + "\" any more");
                panels.erase(panels.begin() + i);
            }
    }
    void removePanel(int index)
    {
        if (index < 0 || index >= (int) panels.size()) return;
        endAnyLearning(); endLearning();
        { OrderKeeper keep(*this); panels.erase(panels.begin() + index); }
        changed();
    }

    // A card goes to the panel of other ports. kind: 0 a card of switches (index = its group), 1 a card of controllers
    // (its value group), 2 one controller with a card of its own, 3 a display, 4 a signal (-1 = the amplifiers').
    // Returns its index in the panel `to`.
    int moveCardToPanel(int kind, int from, int index, int to)
    {
        if (from == to || from < 0 || to < 0 || from >= (int) panels.size() || to >= (int) panels.size()) return index;
        OrderKeeper keep(*this);
        auto& a = panels[(size_t) from];
        auto& b = panels[(size_t) to];
        int target = index;
        if (kind == 0 && index >= 0 && index < (int) a.groups.size())
        {
            if (b.groups.size() == 1 && b.groups[0].x < 0 && b.positions.empty()) target = 0;   // the panel's first card, never drawn
            else { b.groups.push_back({}); target = (int) b.groups.size() - 1; }
            b.groups[(size_t) target] = a.groups[(size_t) index];
            for (auto& q : a.positions) if (q.group == index) { auto moved = q; moved.group = target; b.positions.push_back(moved); }
            a.positions.erase(std::remove_if(a.positions.begin(), a.positions.end(), [index](const Position& q) { return q.group == index; }), a.positions.end());
            if (a.groups.size() > 1)
            {
                a.groups.erase(a.groups.begin() + index);
                for (auto& q : a.positions) if (q.group > index) --q.group;
            }
            else a.groups[0] = MidiPanel::Group();
        }
        else if (kind == 1 && index >= 0 && index < (int) a.valueGroups.size())
        {
            b.valueGroups.push_back(a.valueGroups[(size_t) index]);
            target = (int) b.valueGroups.size() - 1;
            for (auto& v : a.values) if (v.group == index) { auto moved = v; moved.group = target; b.values.push_back(moved); }
            a.values.erase(std::remove_if(a.values.begin(), a.values.end(), [index](const MidiPanel::Value& v) { return v.group == index; }), a.values.end());
            a.valueGroups.erase(a.valueGroups.begin() + index);
            for (auto& v : a.values) if (v.group > index) --v.group;
        }
        else if (kind == 2 && index >= 0 && index < (int) a.values.size())
        {
            b.values.push_back(a.values[(size_t) index]);
            b.values.back().group = -1;
            a.values.erase(a.values.begin() + index);
            target = (int) b.values.size() - 1;
        }
        else if (kind == 3 && index >= 0 && index < (int) a.displays.size())
        {
            b.displays.push_back(a.displays[(size_t) index]);
            a.displays.erase(a.displays.begin() + index);
            target = (int) b.displays.size() - 1;
        }
        else if (kind == 4 && index >= 0 && index < (int) a.signals.size())
        {
            b.signals.push_back(a.signals[(size_t) index]);
            a.signals.erase(a.signals.begin() + index);
            target = (int) b.signals.size() - 1;
        }
        else if (kind == 4 && index < 0)
        {
            if (b.readyHex.trim().isEmpty() && b.readyX < 0)
            {
                b.readyHex = a.readyHex; b.endHex = a.endHex; b.readyX = a.readyX; b.readyY = a.readyY; b.readyFolded = a.readyFolded;
                target = -1;
            }
            else
            {
                // those ports have their amplifiers' signal already: this one is a signal that is on while everything is ready
                MidiPanel::Signal s;
                s.name = "Amplifiers"; s.when = "ready"; s.on = a.readyHex; s.off = a.endHex; s.x = a.readyX; s.y = a.readyY; s.folded = a.readyFolded;
                b.signals.push_back(s);
                target = (int) b.signals.size() - 1;
            }
            a.readyHex.clear(); a.endHex.clear(); a.readyX = a.readyY = -1; a.readyFolded = false;
        }
        resetSent(a); resetSent(b);
        return target;
    }

    // What the window calls when a port of a card is chosen. which: 0 its MIDI in, 1 its MIDI out, 2 its LEDs (`lamps`).
    // A card that is alone on its ports (and ready-made hardware, which is one card) has them changed in place; else it
    // moves to the panel of the new ports. Returns where the card is now: (panel, index).
    std::pair<int, int> setCardPort(int kind, int panelIndex, int index, int which, const juce::String& port, int lamps = 0)
    {
        if (panelIndex < 0 || panelIndex >= (int) panels.size()) return { panelIndex, index };
        endAnyLearning(); endLearning();
        auto& p = panels[(size_t) panelIndex];
        juce::String in = p.inName, out = p.outName;
        int leds = p.lamps;
        if (which == 0) in = port; else if (which == 1) out = port; else leds = juce::jlimit(0, 2, lamps);
        CrashHandler::note("MIDI hardware: a card of \"" + p.name + "\" - " + (which == 0 ? "MIDI in " + (in.isEmpty() ? juce::String("(none)") : in) : which == 1 ? "MIDI out " + (out.isEmpty() ? juce::String("(none)") : out) : "LEDs " + juce::String(leds)));
        if (p.kind != 0 || cardsOf(p) <= 1)
        {
            p.inName = in; p.outName = out; p.lamps = leds;
            if (p.kind == 0 && (which == 0 || p.name.isEmpty())) p.name = in.isNotEmpty() ? in : out.isNotEmpty() ? out : p.name;
            changed();
            return { panelIndex, index };
        }
        // the panel it goes to: of exactly those ports; a display or a signal only needs the MIDI out
        int to = -1;
        if (kind >= 3)
            for (int i = 0; i < (int) panels.size() && to < 0; ++i)
                if (i != panelIndex && panels[(size_t) i].kind == 0 && panels[(size_t) i].outName == out) to = i;
        if (to < 0) to = panelWithPorts(kind >= 3 && which == 1 ? juce::String() : in, out, kind == 0 ? leds : -1);
        if (to == panelIndex) { panels[(size_t) to].lamps = leds; changed(); return { panelIndex, index }; }
        const int target = moveCardToPanel(kind, panelIndex, index, to);
        const int marker = ++panelMarker;
        panels[(size_t) to].marker = marker;
        pruneEmptyPanels();
        for (int i = 0; i < (int) panels.size(); ++i) if (panels[(size_t) i].marker == marker) to = i;
        changed();
        return { to, target };
    }

    // "... for every card that used the old port" (another MIDI interface took the place of the old one)
    int replacePortEverywhere(bool input, const juce::String& old, const juce::String& fresh)
    {
        int count = 0;
        endAnyLearning(); endLearning();
        for (auto& p : panels)
        {
            auto& name = input ? p.inName : p.outName;
            if (name == old) { name = fresh; count += cardsOf(p); }
        }
        if (input) for (int k = 0; k < (int) keyboards.size(); ++k) if (keyboards[(size_t) k].inName == old) { setKeyboardInput(k, fresh); ++count; }
        CrashHandler::note("MIDI hardware: " + juce::String(count) + " card(s) that used the MIDI " + (input ? "in " : "out ") + old + " use " + (fresh.isEmpty() ? juce::String("(none)") : fresh) + " now");
        changed();
        return count;
    }
    int panelMarker = 0;

    // --- one step back: the whole description as it was before the last removal
    juce::String undoText, undoWhat;
    void keepForUndo(const juce::String& what)
    {
        save();
        undoText = file.loadFileAsString();
        undoWhat = what;
    }
    bool undo()
    {
        if (undoText.isEmpty()) return false;
        endAnyLearning(); endLearning();
        file.replaceWithText(undoText);
        undoText.clear();
        load();
        for (auto& panel : panels) for (auto& position : panel.positions) position.forOrgan(organKey());
        playsAppliedFor = juce::String();
        changed();
        CrashHandler::note("MIDI hardware: one step back - " + undoWhat + " is there again");
        return true;
    }

    //==========================================================================
    // 0.9.192 THE CONSOLE AS IT STANDS (the window: ConsoleCanvas.h). The hardware is described by cards on a canvas;
    // these are the changes the window makes.
    std::map<juce::String, juce::Point<int>> places;   // "keyboard:<division>", "colours", "learned:<target>" -> where that card stands
    std::function<void(const juce::StringArray&)> canvasTestAct;   // the open window's own test acts (ORGAN_TEST_MIDI_PANEL "canvas|...")

    //==========================================================================
    // 0.9.193 WHAT THE SWITCHES HOLD IS MARKED, switch by switch (the user: "označit některé buttony z panelu jako pro I.
    // manuál ... jakýkoli tvar ... objet myší"). `holds`: "free:..." (stops of divisions, couplers, tremulants, noises,
    // anything), "pistons", "dpistons:<division>", "functions", "none". `continuing`: numbered buttons go on after the
    // highest number the device has elsewhere (toe pistons 5-9 beside 0-4), else they count from the first.
    // 0.9.195 `forThisOrgan`: the mark is the loaded organ's own (the hardware's mark stays for every other organ);
    // `holds` "hardware" with it = the organ's own marks of those switches are taken away again.
    void markPositions(Panel& panel, std::vector<int> list, const juce::String& holds, bool continuing, bool forThisOrgan = false)
    {
        const auto organ = organKey();
        if (organ.isEmpty()) forThisOrgan = false;
        if (holds == "hardware")
        {
            int back = 0;
            for (int i : list)
                if (i >= 0 && i < (int) panel.positions.size() && panel.positions[(size_t) i].own) { auto& q = panel.positions[(size_t) i]; q.setMarkOfHardware(q.markOfHardware(), organ); ++back; }
            freePlacesOf(panel, list, organ);   // 0.9.213: those switches fill themselves anew (the rest of the console keeps its places)
            changed();
            CrashHandler::note("MIDI hardware: " + juce::String(back) + " switch(es) of \"" + panel.name + "\" hold what the hardware's mark says again (the own marks of the organ " + organ + " taken away)");
            return;
        }
        std::sort(list.begin(), list.end());
        list.erase(std::unique(list.begin(), list.end()), list.end());
        const std::set<int> chosen(list.begin(), list.end());
        const juce::String prefix = holds == "pistons" ? juce::String("piston:") : holds.startsWith("dpistons:") ? "dpiston:" + juce::String(holds.getTrailingIntValue()) + ":" : juce::String();
        int next = 0;
        if (prefix.isNotEmpty() && continuing)
            for (int i = 0; i < (int) panel.positions.size(); ++i)
                if (chosen.count(i) == 0 && panel.positions[(size_t) i].role.startsWith(prefix)) next = juce::jmax(next, panel.positions[(size_t) i].role.getTrailingIntValue() + 1);
        static const char* const functions[] = { "set", "generalCancel", "previous", "next", "bankDown", "bankUp", "tutti", "crescendo", "pageDown", "pageUp", "handRegistration" };
        int place = 0;
        std::set<int> groups;
        for (int i : list)
        {
            if (i < 0 || i >= (int) panel.positions.size() || panel.positions[(size_t) i].isGap()) continue;
            auto& position = panel.positions[(size_t) i];
            const auto fresh = prefix.isNotEmpty() ? prefix + juce::String(next + place) : holds == "functions" ? juce::String(functions[juce::jlimit(0, 10, place)]) : holds;
            if (forThisOrgan) position.setMarkOfOrgan(fresh, organ, false);
            else position.setMarkOfHardware(fresh, organ);
            groups.insert(position.group);
            ++place;
        }
        if (forThisOrgan)
        {
            freePlacesOf(panel, list, organ);   // this organ's marked switches fill themselves anew by its own marks
            for (int g : groups) if (g >= 0 && g < (int) panel.groups.size()) panel.groups[(size_t) g].undecided = false;
            changed();
            CrashHandler::note("MIDI hardware: " + juce::String(place) + " switch(es) of \"" + panel.name + "\" marked for the organ " + organ + " alone: " + holds);
            return;
        }
        // a card whose switches all hold the same says so in its heading (and a newly learned switch of it takes that)
        for (int g : groups)
        {
            juce::String all;
            bool same = true;
            for (auto& position : panel.positions)
            {
                if (position.group != g || position.isGap()) continue;
                const auto zone = MidiPanel::zoneOfRole(position.role);
                if (all.isEmpty()) all = zone; else if (all != zone) same = false;
            }
            if (g >= 0 && g < (int) panel.groups.size())
            {
                if (same && all.isNotEmpty() && all != "none") panel.groups[(size_t) g].role = all;
                panel.groups[(size_t) g].undecided = false;
            }
        }
        freePlacesOf(panel, list);   // the marked switches fill themselves anew, in every organ
        changed();
        CrashHandler::note("MIDI hardware: " + juce::String(place) + " switch(es) of \"" + panel.name + "\" marked: " + holds + (continuing && prefix.isNotEmpty() ? " from " + juce::String(next) : juce::String()));
    }

    // One switch gets one function or one combination of its own.
    void setPositionRole(Panel& panel, int index, const juce::String& role)
    {
        if (index < 0 || index >= (int) panel.positions.size()) return;
        panel.positions[(size_t) index].setMarkOfHardware(role, organKey());
        freePlacesOf(panel, { index });
        changed();
    }

    //==========================================================================
    // 0.9.193 THE KEYBOARDS OF THE CONSOLE ARE HARDWARE (the user: "jeden manuál fyzický může hrát velké množství
    // divizí ... skoro vždycky máme míň fyzických než divisions"). A keyboard plays every division that listens to it;
    // 0.9.220: a division may listen to SEVERAL keyboards (ManualConfig: the first + moreKeyboards). Which divisions a
    // keyboard plays is ticked on its card and remembered for every organ (`plays`: organ -> division -> its keyboards).
    // A keyboard whose MIDI in is "Any device" hears its channel from every MIDI input (identifier "*").
    std::vector<MidiPanel::Keyboard> keyboards;
    std::map<juce::String, std::map<int, std::vector<int>>> plays;
    bool keyboardsMade = false, compact = false;
    juce::String playsAppliedFor;
    static const juce::String& anyDeviceName() { static const juce::String name("Any device"); return name; }

    juce::String identifierOfInput(const juce::String& inputName)
    {
        if (inputName == anyDeviceName()) return "*";
        const juce::ScopedLock lock(inputLock);
        for (auto& entry : identifierNames) if (entry.second == inputName) return entry.first;
        return {};
    }
    juce::String keyboardIdentifier(const MidiPanel::Keyboard& keyboard) { return keyboard.inName.isEmpty() ? juce::String() : identifierOfInput(keyboard.inName); }

    // The card of a keyboard (MIDI in + channel); made when there is none and `forDivision` >= 0. -1: that input is not there now.
    int keyboardCardOf(const juce::String& identifier, int channel, int forDivision)
    {
        const auto name = inputNameOf(identifier);
        if (name.isEmpty()) return -1;
        for (int k = 0; k < (int) keyboards.size(); ++k) if (keyboards[(size_t) k].inName == name && keyboards[(size_t) k].channel == channel) return k;
        if (forDivision < 0 || forDivision >= SamplerEngine::maxManuals) return -1;
        const auto& config = owner.manualConfigs[(size_t) forDivision];
        MidiPanel::Keyboard keyboard;
        keyboard.name = forDivision == 0 && keyboards.empty() ? juce::String("Pedalboard") : "Keyboard " + juce::String((int) keyboards.size() + 1);
        keyboard.inName = name; keyboard.channel = juce::jlimit(1, 16, channel);
        keyboard.low = config.compassLow; keyboard.high = config.compassHigh;
        keyboards.push_back(keyboard);
        return (int) keyboards.size() - 1;
    }

    // The first time: the keyboards are what the divisions listen to now (every device + channel once).
    void ensureKeyboards()
    {
        if (keyboardsMade) return;
        keyboardsMade = true;
        for (int d = 0; d < SamplerEngine::maxManuals; ++d)
            for (auto& source : owner.manualConfigs[(size_t) d].keyboardSources())
                keyboardCardOf(source.identifier, source.channel, d);
        save();
        CrashHandler::note("MIDI hardware: " + juce::String((int) keyboards.size()) + " keyboard(s) taken from what the divisions listen to");
    }

    bool keyboardPlays(int keyboard, int division)
    {
        if (keyboard < 0 || keyboard >= (int) keyboards.size() || division < 0 || division >= SamplerEngine::maxManuals) return false;
        const auto identifier = keyboardIdentifier(keyboards[(size_t) keyboard]);
        return owner.manualConfigs[(size_t) division].hasKeyboard(identifier, keyboards[(size_t) keyboard].channel);
    }

    // What is remembered for the loaded organ: the cards that play the division now (a card whose MIDI in is not there
    // now keeps what was remembered for it).
    void rememberPlays(int division)
    {
        const auto organ = organKey();
        if (organ.isEmpty() || division < 0 || division >= SamplerEngine::maxManuals) return;
        std::vector<int> before;
        if (plays.count(organ) != 0 && plays[organ].count(division) != 0) before = plays[organ][division];
        std::vector<int> list;
        for (int k = 0; k < (int) keyboards.size(); ++k)
        {
            const bool known = keyboardIdentifier(keyboards[(size_t) k]).isNotEmpty();
            if (known ? keyboardPlays(k, division) : std::find(before.begin(), before.end(), k) != before.end()) list.push_back(k);
        }
        plays[organ][division] = list;
    }

    // 0.9.220: the keyboards of a division changed outside the cards (a learn on the console, the Divisions dialog,
    // the Editor): every keyboard it listens to has its card, and the organ remembers them.
    void divisionKeyboardsChanged(int division)
    {
        if (division < 0 || division >= SamplerEngine::maxManuals) return;
        for (auto& source : owner.manualConfigs[(size_t) division].keyboardSources()) keyboardCardOf(source.identifier, source.channel, division);
        keyboardsMade = true;
        rememberPlays(division);
        save();
        ++version;
    }

    // A tick of "plays": the division listens to this keyboard TOO, or no longer. False: the keyboard's MIDI input is
    // not there now, or the division has five keyboards already (`why` says which).
    bool setKeyboardPlays(int keyboard, int division, bool on, juce::String* why = nullptr)
    {
        if (keyboard < 0 || keyboard >= (int) keyboards.size() || division < 0 || division >= SamplerEngine::maxManuals) return false;
        const auto identifier = keyboardIdentifier(keyboards[(size_t) keyboard]);
        if (identifier.isEmpty()) return false;
        auto& config = owner.manualConfigs[(size_t) division];
        const int channel = keyboards[(size_t) keyboard].channel;
        if (on && !config.hasKeyboard(identifier, channel) && !config.addKeyboard(identifier, channel))
        {
            if (why != nullptr) *why = MidiPanel::divisionNumeral(division) + " has five keyboards already - take one away first.";
            return false;
        }
        if (!on) config.removeKeyboard(identifier, channel);
        rememberPlays(division);
        owner.saveSettings();
        save();
        ++version;
        CrashHandler::note("MIDI hardware: the keyboard \"" + keyboards[(size_t) keyboard].name + "\" " + (on ? "plays " : "no longer plays ") + MidiPanel::divisionNumeral(division)
                           + " (" + juce::String((int) config.keyboardSources().size()) + " keyboard(s) play it now"
                           + (organKey().isNotEmpty() ? "; remembered for the organ " + organKey() + ")" : juce::String(")")));
        return true;
    }

    // An organ that was loaded: its divisions listen to the keyboards ticked for it the last time (tick; nothing remembered = as they are).
    void applyPlaysOfOrgan()
    {
        const auto organ = organKey();
        if (organ == playsAppliedFor) return;
        playsAppliedFor = organ;
        const auto found = plays.find(organ);
        if (organ.isEmpty() || found == plays.end()) return;
        int changedCount = 0;
        for (auto& entry : found->second)
        {
            if (entry.first < 0 || entry.first >= SamplerEngine::maxManuals) continue;
            auto& config = owner.manualConfigs[(size_t) entry.first];
            // only the console's keyboards (the cards) are set: one that is ticked plays, one that is not does not
            for (int k = 0; k < (int) keyboards.size(); ++k)
            {
                const auto identifier = keyboardIdentifier(keyboards[(size_t) k]);
                if (identifier.isEmpty()) continue;
                const bool wanted = std::find(entry.second.begin(), entry.second.end(), k) != entry.second.end();
                const int channel = keyboards[(size_t) k].channel;
                if (wanted == config.hasKeyboard(identifier, channel)) continue;
                if (wanted ? config.addKeyboard(identifier, channel) : config.removeKeyboard(identifier, channel)) ++changedCount;
            }
        }
        if (changedCount == 0) return;
        owner.saveSettings();
        ++version;
        CrashHandler::note("MIDI hardware: the keyboards play the divisions ticked for the organ " + organ + " (" + juce::String(changedCount) + " change(s))");
    }

    int addKeyboard()
    {
        MidiPanel::Keyboard keyboard;
        keyboard.name = "Keyboard " + juce::String((int) keyboards.size() + 1);
        keyboards.push_back(keyboard);
        keyboardsMade = true;
        save();
        ++version;
        return (int) keyboards.size() - 1;
    }

    void removeKeyboard(int keyboard)
    {
        if (keyboard < 0 || keyboard >= (int) keyboards.size()) return;
        {
            const auto identifier = keyboardIdentifier(keyboards[(size_t) keyboard]);
            for (int d = 0; d < SamplerEngine::maxManuals; ++d) owner.manualConfigs[(size_t) d].removeKeyboard(identifier, keyboards[(size_t) keyboard].channel);
        }
        CrashHandler::note("MIDI hardware: the keyboard \"" + keyboards[(size_t) keyboard].name + "\" removed");
        keyboards.erase(keyboards.begin() + keyboard);
        for (auto& organ : plays)
            for (auto& entry : organ.second)
            {
                auto& list = entry.second;
                list.erase(std::remove(list.begin(), list.end(), keyboard), list.end());
                for (auto& k : list) if (k > keyboard) --k;
            }
        owner.saveSettings();
        save();
        ++version;
    }

    // A keyboard's card gets another MIDI in or channel: the divisions it played follow it there.
    std::vector<int> divisionsLeaveKeyboard(int keyboard)
    {
        std::vector<int> played;
        const auto identifier = keyboardIdentifier(keyboards[(size_t) keyboard]);
        for (int d = 0; d < SamplerEngine::maxManuals; ++d)
            if (keyboardPlays(keyboard, d)) { played.push_back(d); owner.manualConfigs[(size_t) d].removeKeyboard(identifier, keyboards[(size_t) keyboard].channel); }
        return played;
    }
    void divisionsJoinKeyboard(int keyboard, const std::vector<int>& played)
    {
        const auto identifier = keyboardIdentifier(keyboards[(size_t) keyboard]);
        if (identifier.isEmpty()) return;
        for (int d : played) owner.manualConfigs[(size_t) d].addKeyboard(identifier, keyboards[(size_t) keyboard].channel);
    }

    // 0.9.213: a keyboard's MIDI in chosen on its card - the divisions that listened to it follow it
    void setKeyboardInput(int keyboard, const juce::String& inName)
    {
        if (keyboard < 0 || keyboard >= (int) keyboards.size()) return;
        auto& k = keyboards[(size_t) keyboard];
        const auto played = divisionsLeaveKeyboard(keyboard);
        k.inName = inName;
        divisionsJoinKeyboard(keyboard, played);
        if (!played.empty()) owner.saveSettings();
        CrashHandler::note("MIDI hardware: the keyboard \"" + k.name + "\" - MIDI in " + (inName.isEmpty() ? juce::String("(none)") : inName) + " (" + juce::String((int) played.size()) + " division(s) follow it)");
        save();
        ++version;
    }

    // "Learn" of a keyboard's card: its lowest key, then its highest (midiIn hands them over).
    void beginKeyboardHardwareLearning(int keyboard)
    {
        { const juce::ScopedLock lock(inputLock); keyboardLearning = 100 + keyboard; keyboardLearnStage = 0; learningPanel = -1; }
        ++version;
    }
    void keyboardHardwareLearned(int keyboard, int stage, const juce::String& identifier, int channel, int note)
    {
        if (keyboard < 0 || keyboard >= (int) keyboards.size()) return;
        auto& k = keyboards[(size_t) keyboard];
        if (stage == 0)
        {
            // the divisions that listened to it follow it to its new device and channel
            // (a card on "Any device" stays there: the key gives its channel and its lowest key)
            const bool any = k.inName == anyDeviceName();
            const auto played = divisionsLeaveKeyboard(keyboard);
            if (!any) k.inName = inputNameOf(identifier);
            k.channel = juce::jlimit(1, 16, channel); k.low = note; k.high = juce::jmax(k.high, note);
            divisionsJoinKeyboard(keyboard, played);
            if (!played.empty()) owner.saveSettings();
            lastLearned = "\"" + k.name + "\": " + k.inName + ", channel " + juce::String(k.channel) + ", lowest key " + juce::String(note) + " - now press its HIGHEST key.";
        }
        else
        {
            const int low = juce::jmin(k.low, note), high = juce::jmax(k.low, note);
            k.low = low; k.high = high;
            k.learned = high > low;   // 0.9.228: these are the keys it has - what lies outside them is no key
            lastLearned = "\"" + k.name + "\" learned: keys " + juce::String(low) + " to " + juce::String(high) + " - notes outside them are free for switches. Click \"plays\" on its card: the divisions it plays.";
            CrashHandler::note("MIDI hardware: keyboard \"" + k.name + "\" learned: " + k.inName + ", channel " + juce::String(k.channel) + ", keys " + juce::String(low) + "-" + juce::String(high));
        }
        save();
        ++version;
    }

    //==========================================================================
    // 0.9.193 CARDS OF SEVERAL CONTINUOUS CONTROLLERS (pedals, rollers, faders, knobs)
    int addValueGroup(Panel& panel, int x, int y, int columns)
    {
        MidiPanel::ValueGroup group;
        group.x = x; group.y = y; group.columns = columns;
        panel.valueGroups.push_back(group);
        return (int) panel.valueGroups.size() - 1;
    }
    void removeValueGroup(Panel& panel, int group)
    {
        if (group < 0 || group >= (int) panel.valueGroups.size()) return;
        for (int i = (int) panel.values.size() - 1; i >= 0; --i)
        {
            if (panel.values[(size_t) i].group == group) panel.values.erase(panel.values.begin() + i);
            else if (panel.values[(size_t) i].group > group) --panel.values[(size_t) i].group;
        }
        panel.valueGroups.erase(panel.valueGroups.begin() + group);
        changed();
    }

    // 0.9.194 THE WHOLE MIDI HARDWARE AS A FILE OF ITS OWN (the user: describing a console is a lot of work - a backup
    // to save and to load): everything of MidiPanels.json - devices, cards, marks, displays, signals, keyboards,
    // colours, every organ's own places.
    bool exportTo(const juce::File& target)
    {
        save();
        const bool done = file.copyFileTo(target);
        CrashHandler::note("MIDI hardware: " + juce::String(done ? "saved to " : "NOT saved to ") + target.getFullPathName());
        return done;
    }

    // Empty = loaded (what was there before is kept beside the settings as "... before the last load.json"); else why not.
    juce::String importFrom(const juce::File& source)
    {
        const auto root = juce::JSON::parse(source.loadFileAsString());
        if (!root.isObject() || !root.hasProperty("libreOrganMidiPanels")) return "It is no MIDI hardware file of LibreOrgan Sampler.";
        save();
        const auto before = file.getSiblingFile(file.getFileNameWithoutExtension() + " before the last load.json");
        file.copyFileTo(before);
        if (!source.copyFileTo(file)) return "The file could not be copied to " + file.getFullPathName() + ".";
        endAnyLearning();
        endLearning();
        load();
        for (auto& panel : panels) for (auto& position : panel.positions) position.forOrgan(organKey());   // the loaded organ's own marks of the file
        playsAppliedFor = juce::String();   // the keyboards of the file play what it ticked for the loaded organ
        changed();
        CrashHandler::note("MIDI hardware: loaded from " + source.getFullPathName() + " (" + juce::String((int) panels.size()) + " device(s), " + juce::String((int) keyboards.size())
                           + " keyboard(s)); what was there before: " + before.getFullPathName());
        return {};
    }

    // 0.9.194: a stop put by hand on a switch that is marked for something else (another division, couplers ...) - the
    // switch's mark follows: it holds the stops of that stop's division from now on (the hardware's mark, for every
    // organ; this organ's own places are kept). A switch that holds "anything" stays so.
    void switchFollowsContent(Panel& panel, int position)
    {
        layout(panel);
        if (position < 0 || position >= (int) panel.positions.size() || position >= (int) panel.content.size()) return;
        auto& q = panel.positions[(size_t) position];
        if (!q.isFree()) return;
        const auto* item = itemOf(panel.content[(size_t) position]);
        if (item == nullptr || fieldFor(*item, juce::StringArray(q.role)).isNotEmpty()) return;
        const auto fresh = item->kind == 1 ? juce::String("free:couplers") : item->kind == 3 ? juce::String("free:noises") : "free:division:" + juce::String(item->division);
        // 0.9.195: for THIS ORGAN alone - the hardware's mark holds for every other organ (0.9.194 re-marked the hardware)
        CrashHandler::note("MIDI hardware: switch " + juce::String(position + 1) + " of \"" + panel.name + "\" is marked " + q.markOfHardware() + " and holds \"" + item->caption + "\" for the organ "
                           + organKey() + " - its own mark there: " + fresh);
        q.setMarkOfOrgan(fresh, organKey(), true);
        save();
        ++version;
    }

    // "Arrange this organ": the thing on a switch is put on another switch, of the same device or of another one.
    // `also` (a Shift or right-button drag, as a transmission on the stop grid): it stands there AS WELL.
    void placeThing(int fromPanel, int fromPosition, int toPanel, int toPosition, bool also)
    {
        if (fromPanel < 0 || toPanel < 0 || fromPanel >= (int) panels.size() || toPanel >= (int) panels.size()) return;
        auto& a = panels[(size_t) fromPanel];
        auto& b = panels[(size_t) toPanel];
        if (fromPosition < 0 || toPosition < 0 || fromPosition >= (int) a.content.size() || toPosition >= (int) b.content.size()) return;
        if (!a.positions[(size_t) fromPosition].isFree() || !b.positions[(size_t) toPosition].isFree()) return;
        if (fromPanel == toPanel && fromPosition == toPosition) return;
        const auto key = a.content[(size_t) fromPosition];
        const auto* item = itemOf(key);
        if (item == nullptr) return;
        const auto caption = item->caption;
        if (!also) swapContents(a, fromPosition, b, toPosition);   // 0.9.213: the two change places, on one card or across the console
        else setContent(b, toPosition, key, true);
        // 0.9.194 (the user: "Holds by mělo následovat place the stops"): a switch takes over what was put on it
        switchFollowsContent(b, toPosition);
        if (!also) switchFollowsContent(a, fromPosition);
        CrashHandler::note("MIDI hardware: \"" + caption + "\" " + (also ? "stands as well on" : "put on") + " switch " + juce::String(toPosition + 1) + " of \"" + b.name
                           + "\" (from switch " + juce::String(fromPosition + 1) + " of \"" + a.name + "\") for the organ " + organKey());
    }

    // The device of a MIDI input; `create`: made when that port is no device yet (its MIDI out by the port's name).
    int deviceOfInput(const juce::String& identifier, bool create)
    {
        if (identifier.isEmpty()) return -1;
        for (int i = 0; i < (int) panels.size(); ++i) if (panels[(size_t) i].inIdentifier == identifier) return i;
        const auto name = inputNameOf(identifier);
        if (!create || name.isEmpty()) return -1;
        Panel panel;
        panel.name = name;
        panel.inName = name;
        panel.outName = outputNameFor(name);
        panel.groups.push_back({});
        panels.push_back(std::move(panel));
        changed();
        CrashHandler::note("MIDI hardware: the device \"" + name + "\" made by itself - a message came from that MIDI input (MIDI out: "
                           + (panels.back().outName.isEmpty() ? juce::String("none of that name - choose it") : panels.back().outName) + ")");
        return (int) panels.size() - 1;
    }

    // "+ Add device": 0 a custom console or panel (empty: its switches are learned), 1 a Tabula Magna, 2 a Launchpad X /
    // Mini Mk3 / Pro, 3 a Launchpad Mk2, 4 a Launchpad / S / Mini. Ready-made hardware comes with its switches and, when a
    // port of its name is there, with its MIDI in and out.
    int addDevice(int kind)
    {
        static const char* const names[] = { "Custom console", "Tabula Magna", "Launchpad X", "Launchpad Mk2", "Launchpad" };
        kind = juce::jlimit(0, 4, kind);
        Panel panel;
        panel.groups.push_back({});
        juce::String name = names[kind];
        for (int n = 2; n < 50; ++n)
        {
            bool taken = false;
            for (auto& p : panels) if (p.name == name) taken = true;
            if (!taken) break;
            name = juce::String(names[kind]) + " " + juce::String(n);
        }
        panel.name = name;
        panel.kind = kind == 0 ? 0 : kind == 1 ? 1 : 2;   // ready-made hardware is what it is
        if (kind == 1) { panel.groups[0].name = "Tabs"; panel.groups[0].columns = 8; makePositions(panel, 0, 40, 0, 1, 1, 0); }
        else if (kind >= 2) { panel.groups[0].name = "Pads"; panel.groups[0].role = "own"; panel.groups[0].columns = 8; makePositions(panel, kind + 1, 0, 0, 0, 1, 0); }
        // its port, by the name: one that no device has yet
        for (auto& input : inputNames)
        {
            bool taken = false;
            for (auto& p : panels) if (p.inName == input) taken = true;
            const int launchpad = MidiPanel::launchpadKindOf(input);
            const bool fits = kind == 1 ? input.containsIgnoreCase("tabula")
                            : kind >= 2 ? (launchpad == (kind == 4 ? 2 : 1) && !input.containsIgnoreCase("DAW")) : false;
            if (fits && !taken && panel.inName.isEmpty()) { panel.inName = input; panel.outName = outputNameFor(input); }
        }
        { OrderKeeper keep(*this); panels.push_back(std::move(panel)); }   // 0.9.213: its switches join the console - every organ's own places stay
        changed();
        CrashHandler::note("MIDI hardware: device \"" + name + "\" added (" + juce::String((int) panels.back().positions.size()) + " switch(es); MIDI in "
                           + (panels.back().inName.isEmpty() ? juce::String("not found by its name - choose it") : panels.back().inName) + ")");
        return (int) panels.size() - 1;
    }

    // What every switch of a card is, by the card's "holds" and the switch's place in it (after a switch moved).
    void fitRoles(Panel& panel)
    {
        for (int g = 0; g < (int) panel.groups.size(); ++g)
        {
            // 0.9.193: what a switch holds is the switch's own (it is marked). Only the NUMBERED buttons of a card are
            // put in the order of their places again - the same numbers, so that buttons 5 to 9 stay 5 to 9.
            for (const juce::String prefix : { juce::String("piston:"), juce::String("dpiston:") })
            {
                std::map<juce::String, std::vector<int>> numbers;   // per kind ("piston:", "dpiston:2:"): the numbers the card has
                auto kindOf = [&prefix](const juce::String& role) { return prefix == "piston:" ? prefix : role.upToLastOccurrenceOf(":", true, false); };
                for (auto& position : panel.positions)
                    if (position.group == g && position.role.startsWith(prefix)) numbers[kindOf(position.role)].push_back(position.role.getTrailingIntValue());
                for (auto& entry : numbers) std::sort(entry.second.begin(), entry.second.end());
                std::map<juce::String, size_t> next;
                for (auto& position : panel.positions)
                    if (position.group == g && position.role.startsWith(prefix))
                    {
                        const auto kind = kindOf(position.role);
                        position.role = kind + juce::String(numbers[kind][next[kind]++]);
                    }
            }
        }
    }

    // The switches of a device in another order (order[k] = the old index of the switch that is the k-th now): every
    // organ's own order follows them.
    void reorderPositions(Panel& panel, const std::vector<int>& order)
    {
        const int n = (int) panel.positions.size();
        if ((int) order.size() != n) return;
        std::vector<Position> fresh;
        for (int old : order) fresh.push_back(panel.positions[(size_t) old]);
        { OrderKeeper keep(*this); panel.positions = fresh; }   // 0.9.213: the organs' own orders follow the switches themselves
        fitRoles(panel);
        changed();
    }

    // "Build your console": a switch goes to another place - into the card `group`, before its switch `before`
    // (an index of the device's switches; -1 = at the card's end). The hardware stays what it is: only its description.
    void movePosition(Panel& panel, int from, int group, int before)
    {
        const int n = (int) panel.positions.size();
        if (from < 0 || from >= n || group < 0 || group >= (int) panel.groups.size() || before == from) return;
        auto& moved = panel.positions[(size_t) from];
        if (moved.group != group && !moved.isGap() && !moved.role.startsWith("target:"))
        {
            // into another card: a free switch holds what that card holds; a button with a function of its own (Set, a
            // combination) keeps it - unless the card counts its buttons itself (fitRoles)
            const auto r = panel.groups[(size_t) group].role;
            if (r.startsWith("free:") && moved.isFree()) moved.role = r;
            moved.momentary = panel.groups[(size_t) group].momentary || moved.momentary;
        }
        moved.group = group;
        if (before < 0 || before >= n)
        {
            before = n;   // after the last switch of that card
            for (int i = n - 1; i >= 0; --i) if (i != from && panel.positions[(size_t) i].group == group) { before = i + 1; break; }
        }
        std::vector<int> order;
        for (int i = 0; i < n; ++i)
        {
            if (i == before) order.push_back(from);
            if (i != from) order.push_back(i);
        }
        if (before >= n) order.push_back(from);
        reorderPositions(panel, order);
    }

    // A free place of a card: no switch stands there (it is skipped when the card is learned; a click learns it later).
    void addGap(Panel& panel, int group)
    {
        Position gap;
        gap.group = juce::jlimit(0, (int) panel.groups.size() - 1, group);
        gap.role = "gap";
        appendPosition(panel, gap);
        changed();
    }

    // The first press of a new card, or a press learned into a card: as "Learn in a row" of that card adds it.
    void learnInto(int panelIndex, int group, const MidiPanel::Event& event)
    {
        if (panelIndex < 0 || panelIndex >= (int) panels.size()) return;
        beginLearningGroup(panelIndex, group);
        learned(panelIndex, event, 0);
    }

    // The canvas learns from ANY MIDI input (the first press of a new card, a pedal that is moved): see midiIn.
    void beginAnyLearning(bool value, std::function<void(const juce::String&, MidiPanel::Event)> taker)
    {
        endLearning();
        anyLearnTaker = std::move(taker);
        anyLearnsValue.store(value);
        anyLearning.store(true);
        ++version;
    }
    void endAnyLearning() { anyLearning.store(false); anyLearnTaker = nullptr; ++version; }
    bool anyLearningNow() const { return anyLearning.load(); }

    // What a switch learned by a right click on the console is called ("target:<MIDI target>").
    juce::String captionOfTarget(const juce::String& t) const
    {
        const auto rest = t.fromFirstOccurrenceOf(":", false, false);
        if (t.startsWith("stop:")) return rest.contains(":") && rest.upToFirstOccurrenceOf(":", false, false).containsOnly("0123456789") ? rest.fromFirstOccurrenceOf(":", false, false) : rest;
        if (t.startsWith("transmission:")) { const auto f = juce::StringArray::fromTokens(t, ":", ""); return (f.size() > 3 ? f[3] : rest) + " (Trsm.)"; }
        if (t.startsWith("coupler:")) { const juce::ScopedLock lock(owner.couplerLock); for (auto& c : owner.couplers) if (c.id == rest) return c.label; return "Coupler " + rest; }
        if (t.startsWith("tremulant:")) return "Tremulant " + MidiPanel::divisionNumeral(rest.getIntValue());
        if (t.startsWith("dpiston:")) { const auto f = juce::StringArray::fromTokens(t, ":", ""); return "Comb. " + MidiPanel::divisionNumeral(f[1].getIntValue()) + " " + juce::String(f[2].getIntValue() + 1); }
        if (t.startsWith("piston:")) return "Combination " + rest;
        if (t.startsWith("header:")) { for (auto& item : owner.builtInHeaderButtons()) if (rest == item.key) return item.label; return rest; }
        if (t == "temperament:+next") return "Next temperament";           // 0.9.212
        if (t == "temperament:+previous") return "Previous temperament";
        if (t.startsWith("temperament:")) return rest;
        if (t == "keyboardLayout:+next") return "Next keyboard layout";    // 0.9.223
        if (t.startsWith("keyboardLayout:")) return "Keyboard layout " + rest;
        if (t == "handRegistration") return "HR";
        if (t == "generalCancel") return "Cancel";
        return t;
    }

    // 0.9.212: a thing of the organ as a right-click learn names it (what Position::also holds)
    static juce::String targetOfItem(const Item& item)
    {
        if (item.target.isNotEmpty()) return item.target;
        if (item.grid.stop == nullptr) return {};
        if (item.key.startsWith("trans|"))
            return "transmission:" + juce::String(item.grid.manual) + ":" + juce::String(item.grid.stop->primaryManual) + ":" + item.grid.stop->name + ":" + item.key.fromLastOccurrenceOf("|", false, false);
        return "stop:" + juce::String(item.grid.stop->primaryManual) + ":" + item.grid.stop->name;
    }

    // 0.9.212: a further thing on a switch (it goes with what the switch holds), or taken away again
    void toggleAlso(Panel& panel, int index, const juce::String& target)
    {
        if (index < 0 || index >= (int) panel.positions.size() || target.isEmpty()) return;
        auto& also = panel.positions[(size_t) index].also;
        const bool was = also.contains(target);
        if (was) also.removeString(target); else if (also.size() < 12) also.add(target);
        CrashHandler::note("MIDI hardware: switch " + juce::String(index + 1) + " of \"" + panel.name + "\" " + (was ? "no longer operates " : "operates as well: ") + captionOfTarget(target));
        changed();
    }

    //==========================================================================
    // 0.9.189 SWITCHES COME AND GO WITH EVERY ORGAN'S OWN ORDER KEPT (its keys are pages x positions).
    // 0.9.213: the order is the whole console's (consoleOrders) and follows the switches by themselves (OrderKeeper).
    void appendPosition(Panel& panel, const Position& position)
    {
        { OrderKeeper keep(*this); panel.positions.push_back(position); }
        resetSent(panel);
    }

    void erasePosition(Panel& panel, int index)
    {
        if (index < 0 || index >= (int) panel.positions.size()) return;
        { OrderKeeper keep(*this); panel.positions.erase(panel.positions.begin() + index); }
        resetSent(panel);
    }

    // --- groups: the switches that stand together on the console
    // what a switch of a group is: `place` = its place among the group's switches
    static juce::String roleInGroup(const Panel& panel, int group, int place)
    {
        const auto role = group >= 0 && group < (int) panel.groups.size() ? panel.groups[(size_t) group].role : juce::String("free:all");
        if (role == "pistons") return "piston:" + juce::String(place);
        // 0.9.190: "dpistons:<division>" = the divisional combinations 1, 2, 3 ... of that division (the buttons under its manual)
        if (role.startsWith("dpistons:")) return "dpiston:" + juce::String(role.getTrailingIntValue()) + ":" + juce::String(place);
        if (role == "functions")
        {
            static const char* const order[] = { "set", "generalCancel", "previous", "next", "bankDown", "bankUp", "tutti", "crescendo", "pageDown", "pageUp", "handRegistration" };
            return order[juce::jlimit(0, 10, place)];
        }
        return role;
    }

    int addGroup(Panel& panel, const juce::String& name, const juce::String& role)
    {
        MidiPanel::Group group;
        group.name = name.trim().isEmpty() ? "Group " + juce::String((int) panel.groups.size() + 1) : name.trim();
        group.role = role;
        group.momentary = !panel.groups.empty() && panel.groups.back().momentary;   // a console has one kind of switch: as the group before
        panel.groups.push_back(group);
        changed();
        return (int) panel.groups.size() - 1;
    }

    void removeGroup(Panel& panel, int group)   // with its switches; the last group stays
    {
        if (group < 0 || group >= (int) panel.groups.size() || panel.groups.size() <= 1) return;
        endLearning();
        for (int i = (int) panel.positions.size() - 1; i >= 0; --i)
            if (panel.positions[(size_t) i].group == group) erasePosition(panel, i);
        for (auto& position : panel.positions) if (position.group > group) --position.group;
        panel.groups.erase(panel.groups.begin() + group);
        changed();
    }

    // What a group holds: its free switches take the role (the combinations and functions number themselves).
    // The organs' own orders of this device are dropped: the switches fill themselves anew.
    void setGroupRole(Panel& panel, int group, const juce::String& role)
    {
        if (group < 0 || group >= (int) panel.groups.size()) return;
        panel.groups[(size_t) group].role = role;
        int place = 0;
        std::vector<int> members;
        for (int i = 0; i < (int) panel.positions.size(); ++i)
        {
            auto& position = panel.positions[(size_t) i];
            if (position.group == group)
            {
                if (role != "functions" || position.isFree()) position.role = roleInGroup(panel, group, place);
                members.push_back(i);
                ++place;
            }
        }
        freePlacesOf(panel, members);
        changed();
    }

    void setGroupMomentary(Panel& panel, int group, bool momentary)
    {
        if (group < 0 || group >= (int) panel.groups.size()) return;
        panel.groups[(size_t) group].momentary = momentary;
        for (auto& position : panel.positions) if (position.group == group) position.momentary = momentary;
        changed();
    }

    void moveToGroup(Panel& panel, int position, int group)   // a switch dragged into another group keeps what it holds
    {
        if (position < 0 || position >= (int) panel.positions.size() || group < 0 || group >= (int) panel.groups.size()) return;
        panel.positions[(size_t) position].group = group;
        changed();
    }

    // "Learn in a row" of a group: every press ADDS a switch to it, until the user ends it
    static constexpr int learnAddBase = 1000000;
    void beginLearningGroup(int panel, int group)
    {
        const juce::ScopedLock lock(inputLock);
        learningPanel = panel; learningPosition = learnAddBase + group; learningInARow = true;
    }

    // --- a keyboard learned here: the lowest key, then the highest (device, channel, compass)
    void beginKeyboardLearning(int division)
    {
        { const juce::ScopedLock lock(inputLock); keyboardLearning = division; keyboardLearnStage = 0; learningPanel = -1; }
        ++version;
    }
    void endKeyboardLearning() { { const juce::ScopedLock lock(inputLock); keyboardLearning = -1; } ++version; }
    int keyboardLearningNow(int& stage) const { stage = keyboardLearnStage; return keyboardLearning; }

    // The division whose keyboard plays this note from this input (-1: none): same device, same channel, inside the compass.
    // 0.9.220: any of the division's keyboards counts. "Any device" (identifier "*"): asked for a switch that itself
    // listens to any device, every keyboard on that channel counts; a keyboard on any device counts for a switch of a
    // particular device only with `anyCounts` (a learn) - while playing, the switch that MIDI hardware describes on
    // its own device wins over a keyboard that listens to every device (the particular before the general).
    // 0.9.228: and inside the keys the keyboard HAS when its card learned them (the user: a keyboard learned 36-86,
    // key 87 was still "a key of the manual" - the card's range was only written down, the division's compass decided).
    int keyboardPlaying(const juce::String& identifier, int channel, int note, bool anyCounts = true) const
    {
        if (identifier.isEmpty()) return -1;
        for (int manual = 0; manual <= owner.manualCount && manual < SamplerEngine::maxManuals; ++manual)
        {
            const auto& config = owner.manualConfigs[(size_t) manual];
            bool listens = false;
            for (auto& source : config.keyboardSources())
                if (source.channel == channel && (source.identifier == identifier || identifier == "*" || (anyCounts && source.identifier == "*")))
                {
                    int low = 0, high = 127;
                    keysOfKeyboard(source.identifier, channel, low, high);
                    if (note >= low && note <= high) listens = true;
                }
            if (!listens) continue;
            const int routed = MainComponent::routedNoteFor(config.bassOctaveLayout, config.midiTranspose, config.bassLayoutFollowsTranspose, note);
            if (routed >= config.compassLow && routed <= config.compassHigh) return manual;
        }
        return -1;
    }

    // The keys a keyboard has (MIDI notes as it sends them): its card's lowest and highest key when they were learned,
    // else every note (0-127). `identifier` "*" = the card on "Any device". False: no card of that input and channel.
    bool keysOfKeyboard(const juce::String& identifier, int channel, int& low, int& high) const
    {
        low = 0; high = 127;
        const auto name = identifier == "*" ? anyDeviceName() : nameOfIdentifier(identifier);
        if (name.isEmpty()) return false;
        for (auto& k : keyboards)
            if (k.channel == channel && k.inName == name)
            {
                if (k.learned && k.high > k.low) { low = k.low; high = k.high; }
                return true;
            }
        return false;
    }
    juce::String nameOfIdentifier(const juce::String& identifier) const
    {
        const juce::ScopedLock lock(inputLock);
        const auto found = identifierNames.find(identifier);
        return found != identifierNames.end() ? found->second : juce::String();
    }
    // what the MIDI thread's routing is told: the keys of the keyboards as they are now, in one number (tick)
    juce::int64 keysSignature() const
    {
        juce::int64 sum = (juce::int64) keyboards.size();
        for (auto& k : keyboards) sum = sum * 131 + k.inName.hashCode64() + k.channel * 7 + (k.learned ? k.low * 1009 + k.high * 131071 : 3);
        return sum;
    }

    // what to do about a switch whose note a keyboard plays - the same words wherever it is said
    static juce::String clashAdvice(int division, int note)
    {
        return "Note " + juce::String(note) + " is a key of the keyboard of " + MidiPanel::divisionNumeral(division) + ": the KEY plays, a switch on it is ignored. "
               "The cure, the best first: 1. if the keyboard has no such key, let its card learn its keys (MIDI hardware: click the keyboard's card > Learn, "
               "press its lowest key, then its highest) - what lies outside them is free for switches; 2. or set the scanner of the switches to a MIDI channel no keyboard uses; "
               "3. or learn the switch on another note.";
    }

    // --- the signal for the amplifiers: "note 5 99" (a switch: on when everything is ready, off before the end) or raw hex
    static std::vector<juce::MidiMessage> signalMessages(const juce::String& text, bool on)
    {
        std::vector<juce::MidiMessage> list;
        const auto m = Msg::parse(text);
        if (m.kind != Msg::none) appendSwitch(list, m, on);
        else list = MidiPanel::rawMessages(text);
        return list;
    }
    std::vector<juce::MidiMessage> readySignal(const Panel& panel, bool nowReady) const
    {
        if (nowReady) return signalMessages(panel.readyHex, true);
        if (panel.endHex.trim().isEmpty()) return Msg::parse(panel.readyHex).kind != Msg::none ? signalMessages(panel.readyHex, false) : std::vector<juce::MidiMessage>();
        return signalMessages(panel.endHex, false);
    }
    int sendSignalNow(Panel& panel, bool nowReady)   // the "Send now" buttons; returns how many messages went
    {
        auto list = readySignal(panel, nowReady);
        const int count = (int) list.size();
        if (count > 0 && sender.isOpen(panel.port)) sender.post(panel.port, 0, {}, std::move(list), true);
        CrashHandler::note("MIDI hardware \"" + panel.name + "\": the " + (nowReady ? "ready" : "end") + " signal sent by hand (" + juce::String(count) + " message(s)"
                           + (sender.isOpen(panel.port) ? ")" : ") - its MIDI out is NOT open"));
        return sender.isOpen(panel.port) ? count : 0;
    }

    void blinkLed(Panel& panel, int position)   // "Blink it": the switch's LED on for a second, then as it should be
    {
        if (position < 0 || position >= (int) panel.positions.size() || !sender.isOpen(panel.port)) return;
        std::vector<juce::MidiMessage> list;
        appendSwitch(list, panel.positions[(size_t) position].out, true, panel.lamps != 0 ? MidiPanel::launchpadVelocity(panel.lamps, 1, true, true) : -1);
        sender.post(panel.port, 0, {}, std::move(list));
        if (position < (int) panel.lampSent.size()) panel.lampSent[(size_t) position] = -2;
        if (position < (int) panel.mutedUntil.size()) panel.mutedUntil[(size_t) position] = juce::Time::getMillisecondCounterHiRes() + 1000.0;
    }

    // "Show the numbers on every display": each display reads its own address for six seconds
    void showDisplayNumbers(Panel& panel)
    {
        // 0.9.194: the cards of the window read the numbers too (a device without a MIDI out: there alone)
        const double until = juce::Time::getMillisecondCounterHiRes() + 6000.0;
        for (auto& display : panel.displays)
        {
            if (display.address <= 0) continue;
            if (display.kind == 4)
            {
                panel.identifyUntil[display.address] = until;
                for (int l = 0; l < 8; ++l) panel.sowaSent.erase(display.address * 16 + l);
                panel.sowaSent[display.address * 16] = "1|2|Display " + juce::String(display.address);
                continue;
            }
            for (int a = 0; a < display.addressCount(); ++a)
            {
                panel.identifyUntil[display.address + a] = until;
                panel.displaySent[display.address + a] = "1|Display " + juce::String(display.address + a) + "|";
            }
        }
        ++version;
        if (!sender.isOpen(panel.port)) return;
        std::vector<juce::MidiMessage> list;
        for (int address = 1; address <= 100; ++address) list.push_back(MidiPanel::lcdFrame(address, 1, "Display " + juce::String(address), {}));
        sender.post(panel.port, 2, {}, std::move(list));
        numbersUntilMs = juce::Time::getMillisecondCounterHiRes() + 6000.0;
        CrashHandler::note("MIDI hardware \"" + panel.name + "\": every display (addresses 1 to 100) shows its number for 6 s");
    }

    // 0.9.189 A RIGHT-CLICK LEARN ON THE GRID whose message is a switch of a device described here: the thing is
    // put on that switch for this organ (a stop, a coupler, a tremulant, a noise) or the switch becomes that
    // function (a combination, Set ...) - its LED follows as every switch's does. False: no such switch, the
    // caller keeps its own binding. `type`: 0x90 note, 0xb0 control change, 0x1b0 NRPN, 0xc0 program change.
    // `value`: the controller's value in the learning message (-1 = not a controller) - a switch told by its value is
    // found by it (0.9.223)
    bool learnedOnGrid(const juce::String& identifier, int type, int channel, int number, const juce::String& target, bool flips, juce::String& told, int value = -1)
    {
        Msg m;
        m.kind = type == 0x90 ? Msg::note : type == 0xb0 ? Msg::cc : type == 0x1b0 ? Msg::nrpn : type == 0xc0 ? Msg::pc : Msg::none;
        m.channel = channel; m.number = number;
        if (m.kind == Msg::none || identifier.isEmpty()) return false;
        for (int pass = 0; pass < 2; ++pass)   // 0.9.220: the cards of this MIDI input, then those on "Any device"
        for (auto& panel : panels)
        {
            if (panel.inIdentifier != (pass == 0 ? identifier : juce::String("*"))) continue;
            // a switch told by its value that this very message belongs to comes before a plain switch of the same controller
            const int toldSwitch = m.kind == Msg::cc && value >= 0 ? switchToldBy(panel, channel, number, value) : -1;
            for (int i = 0; i < (int) panel.positions.size(); ++i)
            {
                auto& position = panel.positions[(size_t) i];
                if (toldSwitch >= 0 ? i != toldSwitch : !(position.in == m)) continue;
                buildItems();
                juce::StringArray keys;   // the thing's key as the positions name it
                if (target.startsWith("stop:"))
                {
                    const auto rest = target.fromFirstOccurrenceOf(":", false, false);
                    const auto head = rest.upToFirstOccurrenceOf(":", false, false);
                    if (rest.contains(":") && head.containsOnly("0123456789"))
                    {
                        const auto name = rest.fromFirstOccurrenceOf(":", false, false);
                        keys.add("stop|" + head + "|" + name);
                        keys.add("noise|" + head + "|" + name);
                    }
                }
                else if (target.startsWith("transmission:"))
                {
                    const auto fields = juce::StringArray::fromTokens(target, ":", "");
                    if (fields.size() >= 5) keys.add("trans|" + fields[2] + "|" + fields[3] + "|" + fields[4]);
                }
                else if (target.startsWith("coupler:")) keys.add("coupler|" + target.fromFirstOccurrenceOf(":", false, false));
                else if (target.startsWith("tremulant:")) keys.add("trem|" + target.fromFirstOccurrenceOf(":", false, false));
                juce::String key;
                for (auto& k : keys) if (itemOf(k) != nullptr) { key = k; break; }
                static const juce::StringArray functions{ "set", "previous", "next", "bankDown", "bankUp", "tutti", "generalCancel", "crescendo", "handRegistration" };
                const auto where = "switch " + juce::String(i + 1) + " of \"" + panel.name + "\"";
                // 0.9.212 ONE SWITCH, SEVERAL THINGS (as two learns onto one button always did on the grid): a switch that
                // holds something already operates the newly learned thing AS WELL - except a stop learned onto a stop
                // tab (a free switch), which takes that place for this organ as before.
                const bool holdsNow = position.role != "none" && (!position.isFree() || (i < (int) panel.content.size() && itemOf(panel.content[(size_t) i]) != nullptr));
                const bool isFunction = target.startsWith("piston:") || target.startsWith("dpiston:") || functions.contains(target);
                if (key.isNotEmpty() && (position.isFree() || !holdsNow))
                {
                    if (!position.isFree()) position.role = roleInGroup(panel, position.group, 0).startsWith("free:") ? roleInGroup(panel, position.group, 0) : juce::String("free:all");
                    position.momentary = flips;
                    layout(panel);
                    setContent(panel, i, key);
                    told = "It stands on " + where + " for this organ; its LED follows it.";
                }
                else if (!holdsNow)
                {
                    position.role = isFunction ? target : "target:" + target;
                    position.momentary = flips;
                    told = "It is " + where + " now; its LED follows it.";
                }
                else if (position.role == target || position.role == "target:" + target || position.also.contains(target))
                    told = "It is " + where + " already.";
                else
                {
                    const auto beside = shownAt(panel, i).caption;
                    position.also.add(target);
                    told = where + " operates it as well" + (beside.isNotEmpty() ? " (beside " + beside + ")" : juce::String()) + ". MIDI hardware shows both and takes either away.";
                }
                save();
                rebuildInputMap();
                ++version;
                CrashHandler::note("MIDI learn on the grid: " + target + " -> " + where + " (" + position.in.text() + (flips ? ", each press flips)" : ")"));
                return true;
            }
        }
        // 0.9.192 THE HARDWARE BUILDS ITSELF: the message is no switch of a device yet - it becomes one. The device is the
        // MIDI input it came from (made when that port is no device), the switch stands in that device's card "Learned on
        // the console" and is that thing in every organ that has it ("target:<MIDI target>", as the binding it replaces).
        const int p = deviceOfInput(identifier, true);
        if (p < 0) return false;
        auto& panel = panels[(size_t) p];
        if (m.kind == Msg::note && keyboardPlaying(panel.inIdentifier, m.channel, m.number) >= 0) return false;   // a live key: the caller says so
        int group = -1;
        for (int g = 0; g < (int) panel.groups.size(); ++g) if (panel.groups[(size_t) g].role == "own" && panel.groups[(size_t) g].name == "Learned on the console") group = g;
        if (group < 0 && panel.groups.size() == 1 && panel.positions.empty() && panel.groups[0].x < 0)
        {
            // a device made a moment ago by this very message: its one, empty card is this card
            panel.groups[0].name = "Learned on the console";
            panel.groups[0].role = "own";
            group = 0;
        }
        if (group < 0)
        {
            MidiPanel::Group card;
            card.name = "Learned on the console";
            card.role = "own";
            panel.groups.push_back(card);
            group = (int) panel.groups.size() - 1;
        }
        Position position;
        position.group = group;
        position.in = position.out = m;
        if (m.kind == Msg::pc) position.out = Msg();   // 0.9.228: a program change is no lamp - nothing is sent back for it
        position.role = "target:" + target;
        position.momentary = flips;
        appendPosition(panel, position);
        changed();
        told = "It is a switch of \"" + panel.name + "\" now (MIDI hardware shows it)" + juce::String(m.kind == Msg::pc ? "." : "; its LED follows it.");
        CrashHandler::note("MIDI learn on the grid: " + target + " -> a new switch of \"" + panel.name + "\", card \"Learned on the console\" (" + m.text() + (flips ? ", each press flips)" : ")"));
        return true;
    }

    //==========================================================================
    // 0.9.220 WHAT OPERATES A THING (the user: one rule for everything MIDI can operate - a list of what was LEARNED;
    // a learn adds to it, a click on a line takes it away). The hardware's side of that list: the switches and the
    // continuous controllers that operate the thing `target` names (a MIDI target as a right-click learn names it;
    // "swell:<division>" = a division's swell). Kinds: 1 a switch that is the thing, 2 a switch that operates it
    // besides what it holds, 3 a switch on which it stands for this organ, 4 a controller that moves it, 5 a controller
    // that moves it besides.
    struct Source { int kind = 0, panel = -1, index = -1, sub = -1; juce::String text; double movedMs = 0.0; };

    juce::String switchName(const Panel& panel, int index) const
    {
        const auto& position = panel.positions[(size_t) index];
        int place = 0;
        for (int i = 0; i < index; ++i) if (panel.positions[(size_t) i].group == position.group) ++place;
        auto card = position.group >= 0 && position.group < (int) panel.groups.size() ? panel.groups[(size_t) position.group].name : panel.name;
        if (card == "Learned on the console") return (panel.inName.isNotEmpty() ? panel.inName : panel.name) + (position.in.kind != Msg::none ? "  (" + position.in.text() + ")" : juce::String());   // a card the program made: its MIDI in says more
        return card + " " + juce::String(place + 1) + (position.in.kind != Msg::none ? "  (" + position.in.text() + ")" : juce::String());
    }
    juce::String controllerName(const Panel& panel, int index) const
    {
        const auto& value = panel.values[(size_t) index];
        auto card = value.group >= 0 && value.group < (int) panel.valueGroups.size() ? panel.valueGroups[(size_t) value.group].name : panel.name;
        if (card == "Learned on the console" || card == "Continuous controllers") card = panel.inName.isNotEmpty() ? panel.inName : panel.name;
        return card + "  (" + (value.in.kind != Msg::none ? value.in.text() : juce::String("not learned")) + (value.inverse ? ", inverse" : "")
               + (value.hasEnds() ? ", " + value.endsText() : juce::String()) + ")";
    }
    static bool purposeIs(const juce::String& item, int division, const juce::String& purposeTarget, const juce::String& target)
    {
        if (item == "target") return purposeTarget == target;
        if (target == "slider:crescendo") return item == "crescendo";
        if (target == "slider:global:master") return item == "master";
        if (target.startsWith("swell:")) return item == "swell" && division == target.getTrailingIntValue();
        return false;
    }
    static MidiPanel::Value::Purpose purposeFor(const juce::String& target)
    {
        MidiPanel::Value::Purpose purpose;
        if (target == "slider:crescendo") purpose.item = "crescendo";
        else if (target == "slider:global:master") purpose.item = "master";
        else if (target.startsWith("swell:")) { purpose.item = "swell"; purpose.division = target.getTrailingIntValue(); }
        else { purpose.item = "target"; purpose.target = target; }
        return purpose;
    }
    static bool continuousTarget(const juce::String& target) { return target.startsWith("slider:") || target.startsWith("swell:"); }
    // the key of the thing as the free switches name it ("" = it is none of the organ's stops, couplers, tremulants)
    juce::String itemKeyOfTarget(const juce::String& target) const
    {
        for (auto& item : items) if (targetOfItem(item) == target) return item.key;
        return {};
    }

    // the console's menu of a slider or a swell: the ends of one of its controllers
    void learnEndsOf(int panelIndex, int valueIndex) { beginEndsLearning(panelIndex, valueIndex); }
    void wholeRangeOf(int panelIndex, int valueIndex) { setEnds(panelIndex, valueIndex, 0.0f, 1.0f); }

    std::vector<Source> sourcesOf(const juce::String& target)
    {
        std::vector<Source> list;
        if (target.isEmpty()) return list;
        if (continuousTarget(target))
        {
            for (int p = 0; p < (int) panels.size(); ++p)
                for (int i = 0; i < (int) panels[(size_t) p].values.size(); ++i)
                {
                    const auto& value = panels[(size_t) p].values[(size_t) i];
                    if (purposeIs(value.item, value.division, value.target, target)) list.push_back({ 4, p, i, -1, controllerName(panels[(size_t) p], i), value.movedMs });
                    for (int a = 0; a < (int) value.also.size(); ++a)
                        if (purposeIs(value.also[(size_t) a].item, value.also[(size_t) a].division, value.also[(size_t) a].target, target))
                            list.push_back({ 5, p, i, a, controllerName(panels[(size_t) p], i), value.movedMs });
                }
            return list;
        }
        buildItems();
        const auto key = itemKeyOfTarget(target);
        // a stop learned by a version that named no division ("stop:<name>") is that stop too
        juce::String legacy;
        if (target.startsWith("stop:"))
        {
            const auto rest = target.fromFirstOccurrenceOf(":", false, false);
            const auto head = rest.upToFirstOccurrenceOf(":", false, false);
            if (rest.contains(":") && head.isNotEmpty() && head.containsOnly("0123456789")) legacy = "stop:" + rest.fromFirstOccurrenceOf(":", false, false);
        }
        for (int p = 0; p < (int) panels.size(); ++p)
        {
            const auto& panel = panels[(size_t) p];
            for (int i = 0; i < (int) panel.positions.size(); ++i)
            {
                const auto& position = panel.positions[(size_t) i];
                if (position.isGap()) continue;
                if (position.role == target || position.role == "target:" + target || (legacy.isNotEmpty() && position.role == "target:" + legacy)) list.push_back({ 1, p, i, -1, switchName(panel, i) });
                else if (position.also.contains(target)) list.push_back({ 2, p, i, -1, switchName(panel, i) });
                else if (key.isNotEmpty() && position.isFree() && i < (int) panel.content.size() && panel.content[(size_t) i] == key) list.push_back({ 3, p, i, -1, switchName(panel, i) });
            }
        }
        return list;
    }

    // A line of that list was clicked: this switch or controller no longer operates the thing. A switch or controller
    // that the program made itself (the cards "Learned on the console") goes when nothing is left for it to operate; one
    // of a card the user built stays in its place, as any switch that holds nothing.
    bool removeSource(const juce::String& target, const Source& source)
    {
        if (source.panel < 0 || source.panel >= (int) panels.size()) return false;
        auto& panel = panels[(size_t) source.panel];
        keepForUndo("what operates " + captionOfTarget(target));
        if (source.kind == 4 || source.kind == 5)
        {
            if (source.index < 0 || source.index >= (int) panel.values.size()) return false;
            auto& value = panel.values[(size_t) source.index];
            if (source.kind == 5) { if (source.sub < 0 || source.sub >= (int) value.also.size()) return false; value.also.erase(value.also.begin() + source.sub); }
            else if (!value.also.empty()) { value.item = value.also.front().item; value.target = value.also.front().target; value.division = value.also.front().division; value.also.erase(value.also.begin()); }
            else
            {
                const bool ours = value.group >= 0 && value.group < (int) panel.valueGroups.size() && panel.valueGroups[(size_t) value.group].name == "Learned on the console";
                if (ours)
                {
                    const int group = value.group;
                    panel.values.erase(panel.values.begin() + source.index);
                    bool left = false;
                    for (auto& v : panel.values) if (v.group == group) left = true;
                    if (!left) removeValueGroup(panel, group);
                }
                else { value.item = "nothing"; value.target.clear(); }
            }
            CrashHandler::note("MIDI hardware: " + source.text + " no longer moves " + target);
            changed();
            return true;
        }
        if (source.index < 0 || source.index >= (int) panel.positions.size()) return false;
        auto& position = panel.positions[(size_t) source.index];
        const bool ours = position.group >= 0 && position.group < (int) panel.groups.size() && panel.groups[(size_t) position.group].role == "own"
                          && panel.groups[(size_t) position.group].name == "Learned on the console";
        if (source.kind == 2) position.also.removeString(target);
        else if (source.kind == 3) { setContent(panel, source.index, "-"); }
        else if (ours && !position.also.isEmpty()) { position.role = "target:" + position.also[0]; position.also.remove(0); }
        else if (ours)
        {
            const int group = position.group;
            erasePosition(panel, source.index);
            bool left = false;
            for (auto& q : panel.positions) if (q.group == group) left = true;
            if (!left && panel.groups.size() > 1) removeGroup(panel, group);
        }
        else position.setMarkOfHardware("none", organKey());
        CrashHandler::note("MIDI hardware: " + source.text + " no longer operates " + captionOfTarget(target));
        changed();
        pruneEmptyPanels();
        return true;
    }

    // A continuous controller learned by a right click on the console (a slider, the crescendo, a swell): it becomes
    // a controller of MIDI hardware that moves the thing - beside those that move it already. The device is the MIDI
    // input the message came from; a controller that is there already moves the thing as well.
    bool learnedValueOnGrid(const juce::String& identifier, const Msg& m, const juce::String& target, juce::String& told, bool learnEnds = false)
    {
        if (identifier.isEmpty() || !(m.kind == Msg::cc || m.kind == Msg::nrpn || m.kind == Msg::bend || m.kind == Msg::pressure)) return false;
        const auto purpose = purposeFor(target);
        for (int pass = 0; pass < 2; ++pass)
            for (int p = 0; p < (int) panels.size(); ++p)
            {
                auto& panel = panels[(size_t) p];
                if (panel.inIdentifier != (pass == 0 ? identifier : juce::String("*"))) continue;
                for (int i = 0; i < (int) panel.values.size(); ++i)
                {
                    auto& value = panel.values[(size_t) i];
                    if (!(value.in == m)) continue;
                    bool moves = purposeIs(value.item, value.division, value.target, target);
                    for (auto& also : value.also) moves = moves || purposeIs(also.item, also.division, also.target, target);
                    if (moves) { told = controllerName(panel, i) + " moves it already."; return true; }
                    if (value.item == "nothing") { value.item = purpose.item; value.target = purpose.target; value.division = purpose.division; }
                    else value.also.push_back(purpose);
                    told = controllerName(panel, i) + " moves it as well.";
                    CrashHandler::note("MIDI learn on the console: " + target + " -> the controller " + told);
                    changed();
                    return true;
                }
            }
        const int p = deviceOfInput(identifier, true);
        if (p < 0) return false;
        auto& panel = panels[(size_t) p];
        int group = -1;
        for (int g = 0; g < (int) panel.valueGroups.size(); ++g) if (panel.valueGroups[(size_t) g].name == "Learned on the console") group = g;
        if (group < 0) { group = addValueGroup(panel, -1, -1, 0); panel.valueGroups[(size_t) group].name = "Learned on the console"; }
        MidiPanel::Value value;
        value.item = purpose.item; value.target = purpose.target; value.division = purpose.division;
        value.in = m;               // nothing is sent back to it (as a learned controller never was): out stays none
        value.group = group;
        panel.values.push_back(value);
        const int index = (int) panel.values.size() - 1;
        changed();
        if (learnEnds) beginEndsLearning(p, index);
        told = "It is a controller of MIDI hardware now (" + m.text() + ", " + panels[(size_t) p].name + ").";
        CrashHandler::note("MIDI learn on the console: " + target + " -> a new controller of \"" + panels[(size_t) p].name + "\", card \"Learned on the console\" (" + m.text() + ")");
        return true;
    }

    // 0.9.221 ONE STORE (the user: "co nejmíň různých výjimek"): what was learned by a right click before - the
    // bindings of the settings and the divisions' own swell pedals - becomes switches and controllers of MIDI hardware
    // (the cards "Learned on the console" of the MIDI input each came from), with what it had: each press flips,
    // inverse, the ends of its travel, its LED. Once a second while something of it is left; a thing whose MIDI input
    // is not there now waits for it. Left as they are, so that nothing changes for them: a Launchpad's pads (their
    // colours go another way) and a message that a switch or controller of that input has already.
    void convertOlderLearns()
    {
        if (!owner.applicationReady.load() || owner.listeningExpressionManual.load() >= 0 || owner.listeningManual.load() >= 0
            || anyLearning.load() || olderLearnsBusy) return;
        struct Old { juce::String target; MainComponent::MidiButtonBinding binding; };
        std::vector<Old> olds;
        {
            const juce::ScopedLock lock(owner.midiButtonBindingLock);
            if (owner.pendingButtonLearnTarget.isNotEmpty()) return;
            for (auto& entry : owner.midiButtonBindings) if (!entry.second.learningEnds) olds.push_back({ juce::String(entry.first), entry.second });
        }
        bool anySwell = false;
        for (int d = 0; d < SamplerEngine::maxManuals; ++d) anySwell = anySwell || owner.manualConfigs[(size_t) d].expressionController >= 0;
        if (olds.empty() && !anySwell) return;
        olderLearnsBusy = true;
        juce::StringArray done;
        // the card "Learned on the console" of a device: of switches (made when there is none) ...
        auto switchesCard = [](Panel& panel)
        {
            for (int g = 0; g < (int) panel.groups.size(); ++g) if (panel.groups[(size_t) g].role == "own" && panel.groups[(size_t) g].name == "Learned on the console") return g;
            if (panel.groups.size() == 1 && panel.positions.empty() && panel.groups[0].x < 0) { panel.groups[0].name = "Learned on the console"; panel.groups[0].role = "own"; return 0; }
            MidiPanel::Group card;
            card.name = "Learned on the console"; card.role = "own";
            panel.groups.push_back(card);
            return (int) panel.groups.size() - 1;
        };
        // ... and of controllers
        auto valuesCard = [](Panel& panel)
        {
            for (int g = 0; g < (int) panel.valueGroups.size(); ++g) if (panel.valueGroups[(size_t) g].name == "Learned on the console") return g;
            MidiPanel::ValueGroup card;
            card.name = "Learned on the console";
            panel.valueGroups.push_back(card);
            return (int) panel.valueGroups.size() - 1;
        };
        auto taken = [](const Panel& panel, const Msg& m)
        {
            for (auto& q : panel.positions) if (q.in == m) return true;
            for (auto& v : panel.values) if (v.in == m) return true;
            return false;
        };
        // the device of a MIDI input for one more thing (-1: the message is a switch or controller of it already);
        // before the first change what is described now is kept for "Undo"
        bool kept = false, settingsChanged = false;
        auto deviceFor = [this, &taken, &kept](const juce::String& identifier, const Msg& m)
        {
            const int there = deviceOfInput(identifier, false);
            if (there >= 0 && taken(panels[(size_t) there], m)) return -1;
            if (!kept) { keepForUndo("the MIDI learns of earlier versions"); kept = true; }
            if (there >= 0) return there;
            const int made = deviceOfInput(identifier, true);
            // the LEDs of learned buttons were switched off: nothing was sent to that device, nothing is sent now
            if (made >= 0 && owner.midiLearnLeds == 2) panels[(size_t) made].outName.clear();
            return made;
        };
        // the message is a switch or controller of that input already AND it operates this very thing (a configuration
        // of this computer brought the older learn back after it was taken over): the older one is the same learn
        auto sameLearnThere = [this](const juce::String& identifier, const Msg& m, const juce::String& target)
        {
            const int there = deviceOfInput(identifier, false);
            if (there < 0) return false;
            for (auto& q : panels[(size_t) there].positions)
                if (q.in == m && (q.role == target || q.role == "target:" + target || q.also.contains(target))) return true;
            for (auto& v : panels[(size_t) there].values)
            {
                if (!(v.in == m)) continue;
                if (purposeIs(v.item, v.division, v.target, target)) return true;
                for (auto& also : v.also) if (purposeIs(also.item, also.division, also.target, target)) return true;
            }
            return false;
        };
        auto clearSwell = [](MainComponent::ManualConfig& config)
        {
            config.expressionDeviceIdentifier.clear();
            config.expressionChannel = 1; config.expressionController = -1;
            config.expressionMinimum = 127; config.expressionMaximum = 0; config.expressionInverted = false;
        };
        // the divisions' own swell pedals first (they went before the bindings)
        for (int d = 0; d < SamplerEngine::maxManuals; ++d)
        {
            auto& config = owner.manualConfigs[(size_t) d];
            if (config.expressionController < 0) continue;
            const auto name = inputNameOf(config.expressionDeviceIdentifier);
            if (name.isEmpty() || name == anyDeviceName() || MidiPanel::launchpadKindOf(name) != 0) continue;
            Msg m;
            m.kind = Msg::cc; m.channel = juce::jlimit(1, 16, config.expressionChannel); m.number = config.expressionController;
            if (sameLearnThere(config.expressionDeviceIdentifier, m, "swell:" + juce::String(d))) { clearSwell(config); settingsChanged = true; continue; }
            const int p = deviceFor(config.expressionDeviceIdentifier, m);
            if (p < 0) continue;
            auto& panel = panels[(size_t) p];
            MidiPanel::Value value;
            value.item = "swell"; value.division = d;
            value.in = m;
            value.inverse = config.expressionInverted;
            if (config.expressionMaximum - config.expressionMinimum >= 4) { value.low = (float) config.expressionMinimum / 127.0f; value.high = (float) config.expressionMaximum / 127.0f; }
            value.group = valuesCard(panel);
            panel.values.push_back(value);
            done.add("the swell pedal of " + MidiPanel::divisionNumeral(d) + " (" + m.text() + ", " + name + (value.hasEnds() ? ", " + value.endsText() : juce::String()) + ")");
            clearSwell(config);
        }
        for (auto& old : olds)
        {
            const auto& b = old.binding;
            const auto name = inputNameOf(b.deviceIdentifier);
            if (name.isEmpty() || name == anyDeviceName() || MidiPanel::launchpadKindOf(name) != 0) continue;
            Msg m;
            m.kind = b.messageType == 0x90 ? Msg::note : b.messageType == 0xb0 ? Msg::cc : b.messageType == 0x1b0 ? Msg::nrpn : b.messageType == 0xc0 ? Msg::pc : Msg::none;
            m.channel = juce::jlimit(1, 16, b.channel); m.number = b.number;
            if (m.kind == Msg::none || (b.continuous && m.kind != Msg::cc && m.kind != Msg::nrpn)) continue;
            // 0.9.228 (issue 401: fifteen combination buttons learned as program changes in an older version stayed bound
            // to one port of the system, with no card and so no "Any device"): a program change is a switch of MIDI
            // hardware too. As a switch it is a PRESS each time it comes - what the binding did for everything that is
            // pressed (a combination, next, a bank step ...) and for a thing it flipped. Left as it is only where the
            // binding could switch a thing ON and never off (a stop learned without "each press flips").
            if (m.kind == Msg::pc && !b.toggleBehaviour && !pressedThing(old.target)) continue;
            if (!b.continuous && m.kind == Msg::note && keyboardPlaying(b.deviceIdentifier, m.channel, m.number) >= 0) continue;   // a live key: it never was a switch
            if (sameLearnThere(b.deviceIdentifier, m, old.target))
            {
                const juce::ScopedLock lock(owner.midiButtonBindingLock);
                owner.midiButtonBindings.erase(old.target.toStdString());
                settingsChanged = true;
                continue;
            }
            const int p = deviceFor(b.deviceIdentifier, m);
            if (p < 0) continue;
            auto& panel = panels[(size_t) p];
            if (b.continuous)
            {
                const auto purpose = purposeFor(old.target);
                MidiPanel::Value value;
                value.item = purpose.item; value.target = purpose.target; value.division = purpose.division;
                value.in = m;
                value.inverse = b.inverse;
                if (b.high - b.low >= 4) { value.low = (float) b.low / 127.0f; value.high = (float) b.high / 127.0f; }
                value.group = valuesCard(panel);
                panel.values.push_back(value);
            }
            else
            {
                Position position;
                position.group = switchesCard(panel);
                position.in = m;
                if (owner.midiLearnLeds != 2 && m.kind != Msg::pc) position.out = m;   // its LED followed it unless that was switched off (a program change never had one)
                position.role = "target:" + old.target;           // the thing itself in every organ that has it, as the binding was
                position.momentary = b.toggleBehaviour || m.kind == Msg::pc;
                appendPosition(panel, position);
            }
            done.add((b.continuous ? MidiPanel::sliderTargetName(old.target) : captionOfTarget(old.target)) + " (" + m.text() + ", " + name + ")");
            const juce::ScopedLock lock(owner.midiButtonBindingLock);
            owner.midiButtonBindings.erase(old.target.toStdString());
        }
        olderLearnsBusy = false;
        if (settingsChanged) owner.saveSettings();
        if (done.isEmpty()) return;
        changed();
        owner.saveSettings();
        CrashHandler::note("MIDI hardware: " + juce::String(done.size()) + " older MIDI learn(s) are switches and controllers of MIDI hardware now (cards \"Learned on the console\"): " + done.joinIntoString("; ").substring(0, 1500));
        owner.noteMessage("MIDI hardware", juce::String(done.size()) + " MIDI learn(s) of earlier versions are switches and controllers of MIDI hardware now (the cards \"Learned on the console\"). They work as before.");
    }
    bool olderLearnsBusy = false;
    // a thing that is PRESSED (each message does it once), not switched on and off
    static bool pressedThing(const juce::String& target)
    {
        return target.startsWith("piston:") || target.startsWith("dpiston:") || target.startsWith("keyboardLayout:") || target.startsWith("temperament:")
            || target.startsWith("header:") || target == "previous" || target == "next" || target == "bankDown" || target == "bankUp"
            || target == "generalCancel" || target == "tutti" || target == "handRegistration";
    }

    // every switch and controller that was learned on the console goes (GLOBAL RESET with "MIDI learn")
    void forgetLearnedOnConsole()
    {
        int gone = 0;
        for (auto& panel : panels)
        {
            if (panel.kind != 0) continue;
            for (int i = (int) panel.positions.size() - 1; i >= 0; --i)
            {
                auto& q = panel.positions[(size_t) i];
                const bool ours = q.group >= 0 && q.group < (int) panel.groups.size() && panel.groups[(size_t) q.group].role == "own" && panel.groups[(size_t) q.group].name == "Learned on the console";
                if (ours) { erasePosition(panel, i); ++gone; }
            }
            for (int g = (int) panel.valueGroups.size() - 1; g >= 0; --g)
                if (panel.valueGroups[(size_t) g].name == "Learned on the console")
                {
                    for (auto& v : panel.values) if (v.group == g) ++gone;
                    removeValueGroup(panel, g);
                }
        }
        if (gone == 0) return;
        changed();
        pruneEmptyPanels();
        CrashHandler::note("MIDI hardware: " + juce::String(gone) + " switch(es) and controller(s) learned on the console removed");
    }

    juce::String inputNameOf(const juce::String& identifier)   // the name of a MIDI input as the system listed it last ("" = not there now)
    {
        if (identifier == "*") return anyDeviceName();   // 0.9.220
        const juce::ScopedLock lock(inputLock);
        const auto named = identifierNames.find(identifier);
        return named != identifierNames.end() ? named->second : juce::String();
    }

    // 0.9.189: what was learned by a right click on the console (MainComponent's own bindings) - shown in the window
    // beside the switches and the pedals, so that everything MIDI is seen in one place.
    struct LearnedView { juce::String target, caption, message, device; bool on = false, there = false, continuous = false, inverse = false, flips = false; };
    std::vector<LearnedView> learnedViews()
    {
        std::vector<LearnedView> list;
        std::vector<juce::String> identifiers;
        {
            const juce::ScopedLock lock(owner.midiButtonBindingLock);
            for (auto& entry : owner.midiButtonBindings)
            {
                const auto& binding = entry.second;
                LearnedView view;
                view.target = juce::String(entry.first);
                view.message = juce::String(binding.messageType == 0x90 ? "note " : binding.messageType == 0xb0 ? "cc " : binding.messageType == 0x1b0 ? "nrpn " : binding.messageType == 0xc0 ? "pc " : "message ")
                               + juce::String(binding.channel) + " " + juce::String(binding.number);
                view.continuous = binding.continuous; view.inverse = binding.inverse; view.flips = binding.toggleBehaviour;
                identifiers.push_back(binding.deviceIdentifier);
                list.push_back(std::move(view));
            }
        }
        for (size_t i = 0; i < list.size(); ++i)
        {
            auto& view = list[i];
            {
                const juce::ScopedLock lock(inputLock);
                const auto named = identifierNames.find(identifiers[i]);
                view.device = named != identifierNames.end() ? named->second : juce::String("(a device that is not there now)");
            }
            int colour = 0;
            if (!view.continuous) learnedState(view.target, view.on, colour, view.there);
            const auto& t = view.target;
            const auto rest = t.fromFirstOccurrenceOf(":", false, false);
            if (t.startsWith("stop:")) view.caption = rest.contains(":") && rest.upToFirstOccurrenceOf(":", false, false).containsOnly("0123456789") ? rest.fromFirstOccurrenceOf(":", false, false) : rest;
            else if (t.startsWith("transmission:")) { const auto f = juce::StringArray::fromTokens(t, ":", ""); view.caption = (f.size() > 3 ? f[3] : rest) + " (Trsm.)"; }
            else if (t.startsWith("coupler:")) { view.caption = "Coupler " + rest; const juce::ScopedLock lock(owner.couplerLock); for (auto& c : owner.couplers) if (c.id == rest) view.caption = c.label; }
            else if (t.startsWith("tremulant:")) view.caption = "Tremulant " + MidiPanel::divisionNumeral(rest.getIntValue());
            else if (t.startsWith("piston:")) view.caption = "Combination " + rest;
            else if (t.startsWith("dpiston:")) { const auto f = juce::StringArray::fromTokens(t, ":", ""); view.caption = "Combination " + juce::String(f[2].getIntValue() + 1) + " of " + MidiPanel::divisionNumeral(f[1].getIntValue()); }
            else if (t == "handRegistration") view.caption = "HR";
            else if (t == "slider:crescendo") view.caption = "Crescendo";
            else if (t.startsWith("slider:global:")) view.caption = "Slider: " + t.fromLastOccurrenceOf(":", false, false);
            else view.caption = t.startsWith("slider:") ? rest : t;
        }
        std::sort(list.begin(), list.end(), [](const LearnedView& a, const LearnedView& b) { return a.caption.compareNatural(b.caption) < 0; });
        return list;
    }

    bool hasOwnOrder(const Panel&) const { return consoleOrders.count(organKey()) != 0; }
    // 0.9.213: the whole console's (one order for an organ); `panel` only says whose marks that came by themselves go
    void automaticOrder(Panel& panel)
    {
        const auto organ = organKey();
        consoleOrders.erase(organ);
        // 0.9.195: the organ's own marks that came by themselves with a dragged stop go with the places; marks set on purpose stay
        for (auto& q : panel.positions)
            if (q.followed.count(organ) != 0) q.setMarkOfHardware(q.markOfHardware(), organ);
        save();
        ++version;
    }

    static void makePositions(Panel& panel, int preset, int count, int firstNumber, int firstAddress, int channel, int group = 0)
    {
        if (panel.groups.empty()) panel.groups.push_back({});
        // preset 0: Tabula Magna (the unit listens on a channel and sends on the next); 1: one NRPN both ways; 2: notes both ways
        if (preset >= 3)
        {
            // 0.9.163 A Novation Launchpad, whole: the eight round buttons of its top row, its 64 pads row by row from
            // the top left (free: the organ fills them), then the eight round buttons of the right column, top to bottom.
            // 3: Launchpad X / Mini Mk3 / Pro in programmer mode (pads notes 11-88 counted from the BOTTOM left, round
            // buttons control changes 91-98 and 19-89); 4: Launchpad Mk2 (the same pads, top control changes 104-111,
            // right notes 19-89); 5: the first Launchpads - Launchpad, S, Mini (note = 16 x row + column from the top
            // left, the right buttons column 8, top control changes 104-111). Channel 1 always: another channel makes
            // a pad flash. A pad sends its note when pressed and again, with velocity 0, when let go.
            auto add = [&panel, group](const juce::String& message, const juce::String& role)
            {
                Position position;
                position.in = position.out = Msg::parse(message);
                position.role = role;
                position.momentary = true;
                position.group = juce::jlimit(0, juce::jmax(0, (int) panel.groups.size() - 1), group);   // 0.9.192: they all fell into the first group (0.9.189)
                panel.positions.push_back(position);
            };
            const bool first = preset == 5;
            static const char* const top[8] = { "previous", "next", "bankDown", "bankUp", "set", "generalCancel", "pageDown", "pageUp" };
            for (int i = 0; i < 8; ++i) add("cc 1 " + juce::String((preset == 3 ? 91 : 104) + i), top[i]);
            for (int row = 0; row < 8; ++row)
                for (int column = 0; column < 8; ++column)
                    add("note 1 " + juce::String(first ? 16 * row + column : (8 - row) * 10 + column + 1), "free:all");
            for (int row = 0; row < 8; ++row)
                add(first ? "note 1 " + juce::String(16 * row + 8) : juce::String(preset == 3 ? "cc 1 " : "note 1 ") + juce::String((8 - row) * 10 + 9),
                    "piston:" + juce::String(row));
            panel.lamps = first ? 2 : 1;
            panel.columns = 8;
            panel.labels = false;   // it has no displays
            juce::ignoreUnused(count, firstNumber, firstAddress, channel);
            return;
        }
        for (int i = 0; i < count; ++i)
        {
            Position position;
            const int number = firstNumber + i;
            if (preset == 0) { position.out = Msg::parse("nrpn " + juce::String(channel) + " " + juce::String(number)); position.in = Msg::parse("nrpn " + juce::String(juce::jmin(16, channel + 1)) + " " + juce::String(number)); }
            else if (preset == 1) position.in = position.out = Msg::parse("nrpn " + juce::String(channel) + " " + juce::String(number));
            else position.in = position.out = Msg::parse("note " + juce::String(channel) + " " + juce::String(juce::jmin(127, number)));
            position.address = firstAddress > 0 ? firstAddress + i : 0;
            position.group = juce::jlimit(0, juce::jmax(0, (int) panel.groups.size() - 1), group);
            if (position.group < (int) panel.groups.size()) { position.momentary = panel.groups[(size_t) position.group].momentary; position.role = panel.groups[(size_t) position.group].role.startsWith("free:") ? panel.groups[(size_t) position.group].role : position.role; }
            panel.positions.push_back(position);
        }
        // 0.9.189: a whole Tabula Magna (40 tabs from display 1) has five more displays, its widgets 41 to 45
        if (preset == 0 && count == 40 && firstAddress == 1)
        {
            static const char* const widgets[5] = { "organStatus", "combinationState", "crescendoPercent", "swellMoved", "lastChanged" };
            for (int k = 0; k < 5; ++k)
            {
                bool there = false;
                for (auto& d : panel.displays) if (d.address == 41 + k) there = true;
                if (there) continue;
                MidiPanel::Display display;
                display.address = 41 + k;
                display.lines[0].item = widgets[k];
                panel.displays.push_back(display);
            }
        }
    }

    juce::String monitorText(int lines) const   // for the problem report
    {
        juce::String text;
        const auto count = MidiPanel::monitor().count();
        for (auto& e : MidiPanel::monitor().since(count > (juce::uint64) lines ? count - (juce::uint64) lines : 0))
        {
            text << juce::String(e.ms / 1000.0, 3) << (e.out ? "  out  " : "  in   ") << juce::String(e.port).paddedRight(' ', 26) << " ";
            for (int i = 0; i < juce::jmin(e.size, (int) sizeof(e.bytes)); ++i) text << juce::String::toHexString((int) e.bytes[i]).paddedLeft('0', 2).toUpperCase() << " ";
            text << " | " << MidiPanel::describe(e) << (e.effect[0] != 0 ? juce::String(" -> ") + juce::String(juce::CharPointer_UTF8(e.effect)) : juce::String()) << "\r\n";
        }
        return text;
    }

    juce::String organKey() const { return owner.currentConfigurationName.toLowerCase().replace(".portable", "").trim(); }

private:
    //==========================================================================
    // 0.9.167 THE LEDS OF BUTTONS TAUGHT BY MIDI LEARN (#367: a Launchpad S whose pads were taught to stops stayed
    // dark - a taught button only listened, nothing was ever sent back). The state of what a button was taught to
    // goes back to the device the message came from, through the MIDI output of the same name: a Launchpad gets
    // the pad's colour (the colour of the division or kind, full when on, dim when off, dark when the organ has no
    // such thing), another device - only with "Every device" - the taught message itself, on = 127 and off = 0.
    // Sent when it changes; everything again when a port comes.
    struct LearnedOut { int port = -1, kind = 0; juce::String inName, outName; };   // kind: 0 on / off, 1 and 2 a Launchpad's colours
    struct LearnedLed { int port = -1, kind = 0, type = 0, channel = 1, number = 0; bool on = false, there = false; int colour = 0; juce::String target; };

    // the output that belongs to an input: the same name, or Windows' "MIDIIN2 (X)" -> "MIDIOUT2 (X)"
    juce::String outputNameFor(const juce::String& inputName) const
    {
        if (outputNames.contains(inputName)) return inputName;
        const auto swapped = inputName.replace("MIDIIN", "MIDIOUT");
        if (swapped != inputName && outputNames.contains(swapped)) return swapped;
        return {};
    }

    const LearnedOut& learnedOutFor(const juce::String& identifier)
    {
        const auto found = learnedOuts.find(identifier);
        if (found != learnedOuts.end()) return found->second;
        LearnedOut out;
        {
            const juce::ScopedLock lock(inputLock);
            const auto named = identifierNames.find(identifier);
            if (named != identifierNames.end()) out.inName = named->second;
        }
        out.kind = MidiPanel::launchpadKindOf(out.inName);
        out.outName = outputNameFor(out.inName);
        // Dev: ORGAN_TEST_LEARN_LEDS="<input name>|<output name>|<kind 0-2>" - a stand-in for a Launchpad on two loop ports
        const auto test = juce::StringArray::fromTokens(juce::SystemStats::getEnvironmentVariable("ORGAN_TEST_LEARN_LEDS", {}), "|", "");
        const bool forced = test.size() >= 3 && out.inName == test[0];
        if (forced) { out.outName = test[1]; out.kind = juce::jlimit(0, 2, test[2].getIntValue()); }
        // 0.9.189 (Lomnice: a stop learned by a right click lit no LED, so it was learned a second time in the
        // window): every device gets the LEDs of what was learned from it - not Launchpads alone - and a device
        // that is described in "MIDI hardware" too: through that device's own output (its switches' own messages
        // are left to them, sendLearnedLeds).
        juce::ignoreUnused(forced);
        const bool wanted = out.inName.isNotEmpty() && out.outName.isNotEmpty();
        bool ownedByPanel = false;
        for (auto& panel : panels) if (panel.outName == out.outName) ownedByPanel = true;
        if (wanted)
        {
            bool openedNow = false;
            juce::String problem;
            out.port = sender.portFor(out.outName, outputDevices, true, openedNow, problem);
            if (sender.isOpen(out.port))
            {
                if (!ownedByPanel) sender.watchForAnswers(out.outName);
                CrashHandler::note("MIDI learn: the buttons taught from \"" + out.inName + "\" get their LEDs through the output \"" + out.outName + "\" ("
                    + (out.kind == 2 ? "a Launchpad of the first kind: red, green and amber" : out.kind == 1 ? "a Launchpad: the pad's colour" : "the taught message, on = 127 and off = 0") + ")");
            }
            else
            {
                CrashHandler::note("MIDI learn: the LEDs of the buttons taught from \"" + out.inName + "\" stay dark - the output \"" + out.outName + "\": " + problem);
                out.port = -1;
            }
        }
        return learnedOuts[identifier] = out;
    }

    // what a taught button shows; `there` = the organ has the thing now
    void learnedState(const juce::String& target, bool& on, int& colour, bool& there)
    {
        on = false; there = false; colour = colours.buttons;
        const auto rest = target.fromFirstOccurrenceOf(":", false, false);
        if (target.startsWith("keyboardLayout:"))   // 0.9.223: lit while that layout is the one that holds
        {
            const int index = rest.getIntValue() - 1;
            there = rest == "+next" ? owner.keyboardLayouts.size() > 1 : (index >= 0 && index < (int) owner.keyboardLayouts.size());
            on = rest != "+next" && owner.keyboardLayoutHoldsNow(index);
            return;
        }
        if (target.startsWith("stop:"))   // "stop:<division>:<name>", or the older "stop:<name>" - as activateMidiTarget reads it
        {
            auto name = rest;
            int manual = -1;
            const auto head = name.upToFirstOccurrenceOf(":", false, false);
            if (name.contains(":") && head.isNotEmpty() && head.containsOnly("0123456789")) { manual = head.getIntValue(); name = name.fromFirstOccurrenceOf(":", false, false); }
            for (auto* stop : owner.engine.getStops())
                if (stop->name == name && (manual < 0 || stop->primaryManual == manual))
                {
                    there = true;
                    on = stop->folderChild() ? stop->folderRowOn : stop->enabled;
                    colour = stop->noiseButton != 0 ? colours.noises : colours.divisions[juce::jlimit(0, 7, stop->primaryManual)];
                    return;
                }
        }
        else if (target.startsWith("transmission:"))   // "transmission:<into>:<home>:<name>:id<N>" (older: the ordinal)
        {
            const auto fields = juce::StringArray::fromTokens(target, ":", "");
            if (fields.size() < 4) return;
            const int into = fields[1].getIntValue(), home = fields[2].getIntValue();
            const bool byId = fields.size() >= 5 && fields[4].startsWith("id");
            const int number = fields.size() >= 5 ? (byId ? fields[4].substring(2).getIntValue() : fields[4].getIntValue()) : 0;
            for (auto* stop : owner.engine.getStops())
                if (stop->primaryManual == home && stop->name == fields[3])
                {
                    const int index = byId ? stop->transmissionIndexOfId(number) : stop->transmissionIndex(into, number);
                    if (index < 0 || index >= (int) stop->transmissions.size()) return;
                    const auto& bound = stop->transmissions[(size_t) index];
                    there = true;
                    on = bound.folderChild() ? bound.folderRowOn : bound.enabled;
                    colour = colours.divisions[juce::jlimit(0, 7, into)];
                    return;
                }
        }
        else if (target.startsWith("coupler:"))
        {
            const juce::ScopedLock lock(owner.couplerLock);
            for (auto& coupler : owner.couplers)
                if (coupler.id == rest) { there = true; on = coupler.enabled; colour = colours.couplers; return; }
        }
        else if (target.startsWith("tremulant:"))
        {
            const int manual = rest.getIntValue();
            there = manual >= 0 && manual <= owner.manualCount && manual < SamplerEngine::maxManuals;
            if (there) on = owner.manualConfigs[(size_t) manual].tremulantEnabled;
            colour = colours.tremulants;
        }
        else if (target.startsWith("piston:"))
        {
            const int piston = rest.getIntValue();
            there = piston >= 0 && piston < owner.pistonCount;
            on = there && owner.pistonLit[(size_t) piston];
        }
        else if (target.startsWith("dpiston:"))   // 0.9.190: "dpiston:<division>:<button>"
        {
            const auto fields = juce::StringArray::fromTokens(target, ":", "");
            const int division = fields[1].getIntValue(), button = fields[2].getIntValue();
            there = division >= 0 && division <= owner.manualCount && division < SamplerEngine::maxManuals
                 && button >= 0 && button < owner.manualConfigs[(size_t) division].divisionalPistons;
            on = there && owner.divisionalLit[(size_t) division][(size_t) button];
            colour = colours.divisions[juce::jlimit(0, 7, division)];
        }
        else if (target == "set") { there = true; on = owner.combinationSetButton.getToggleState(); }
        else if (target == "crescendo") { there = true; on = owner.crescendoEnabled; }
        else there = true;   // a button that only acts (previous, next, tutti, cancel, a top-bar button ...): shown as taught, never lit
        if (on && colours.on != 0) colour = colours.on;
    }

    void sendLearnedLeds()
    {
        if (owner.midiLearnLeds == 2 || !owner.applicationReady.load()) return;
        std::vector<LearnedLed> leds;
        std::vector<juce::String> devices;
        {
            const juce::ScopedLock lock(owner.midiButtonBindingLock);
            for (auto& entry : owner.midiButtonBindings)
            {
                const auto& binding = entry.second;
                if (binding.continuous || (binding.messageType != 0x90 && binding.messageType != 0xb0 && binding.messageType != 0x1b0)) continue;
                LearnedLed led;
                led.target = juce::String(entry.first);
                led.type = binding.messageType; led.channel = binding.channel; led.number = binding.number;
                leds.push_back(std::move(led));
                devices.push_back(binding.deviceIdentifier);
            }
        }
        if (leds.empty()) { learnedLast.clear(); return; }
        // one LED per message: two things taught to one pad light it when either is on
        std::map<juce::String, LearnedLed> shown;
        for (size_t i = 0; i < leds.size(); ++i)
        {
            auto& led = leds[i];
            const auto& out = learnedOutFor(devices[i]);
            if (out.port < 0 || !sender.isOpen(out.port)) continue;
            if (out.kind != 0 && led.type == 0x1b0) continue;   // a Launchpad sends no NRPN
            // a message that is the LED of a switch described in "MIDI hardware" is that switch's
            bool switchOwnsIt = false;
            const int ledKind = led.type == 0x90 ? Msg::note : led.type == 0xb0 ? Msg::cc : Msg::nrpn;
            for (auto& panel : panels)
                if (panel.port == out.port)
                    for (auto& position : panel.positions)
                        if (position.out.kind == ledKind && position.out.channel == led.channel && position.out.number == led.number) switchOwnsIt = true;
            if (switchOwnsIt) continue;
            led.port = out.port; led.kind = out.kind;
            learnedState(led.target, led.on, led.colour, led.there);
            const auto key = juce::String(led.port) + "|" + juce::String(led.type) + " " + juce::String(led.channel) + " " + juce::String(led.number);
            const auto found = shown.find(key);
            if (found == shown.end()) shown[key] = led;
            else if (led.there && (led.on || !found->second.there)) { const bool on = led.on || found->second.on; found->second = led; found->second.on = on; }
        }
        learnedLast.clear();
        for (auto& entry : shown)
        {
            const auto& led = entry.second;
            learnedLast.push_back(led);
            const int value = led.kind != 0 ? 1000 + MidiPanel::launchpadVelocity(led.kind, led.colour, led.on, led.there) : (led.on ? 1 : 0);
            const auto sent = learnedSent.find(entry.first);
            if (sent != learnedSent.end() && sent->second == value) continue;
            learnedSent[entry.first] = value;
            sender.post(led.port, 0, "B" + entry.first, learnedLedMessages(led, led.on, value >= 1000 ? value - 1000 : -1));
        }
    }

    static std::vector<juce::MidiMessage> learnedLedMessages(const LearnedLed& led, bool on, int colour)
    {
        Msg m;
        m.kind = led.type == 0x90 ? Msg::note : led.type == 0xb0 ? Msg::cc : Msg::nrpn;
        m.channel = led.channel; m.number = led.number;
        std::vector<juce::MidiMessage> list;
        appendSwitch(list, m, on, colour);
        return list;
    }

    // the program ends: the taught buttons go dark
    void darkenLearnedLeds()
    {
        for (auto& led : learnedLast)
            if (sender.isOpen(led.port))
                sender.post(led.port, 1, {}, learnedLedMessages(led, false, led.kind != 0 ? MidiPanel::launchpadVelocity(led.kind, 0, false, false) : -1));
        learnedLast.clear();
    }

    // 0.9.189: which positions take their message. One that holds nothing passes it on (a key of a keyboard on the
    // same note always plays); one whose note a keyboard plays is ignored and marked in the window (Panel::clash).
    void updateTakes(int panelIndex)
    {
        auto& panel = panels[(size_t) panelIndex];
        const size_t n = panel.positions.size();
        std::vector<char> fresh(n, 0);
        panel.clash.assign(n, 0);
        for (size_t i = 0; i < n; ++i)
        {
            const auto& position = panel.positions[i];
            const int keyboard = position.in.kind == Msg::note ? keyboardPlaying(panel.inIdentifier, position.in.channel, position.in.number, false) : -1;
            panel.clash[i] = keyboard + 1;
            const bool holds = (position.role != "none" && (!position.isFree() || (i < panel.content.size() && itemOf(panel.content[i]) != nullptr)))
                               || (!position.isGap() && !position.also.isEmpty());   // 0.9.212: a switch that operates further things takes its message for them
            fresh[i] = holds && keyboard < 0 ? 1 : 0;
        }
        if (fresh == panel.takes && panels.size() == takesGiven) return;
        panel.takes = fresh;
        const juce::ScopedLock lock(inputLock);
        if ((int) inputTakes.size() != (int) panels.size()) inputTakes.assign(panels.size(), {});
        for (size_t p = 0; p < panels.size(); ++p) inputTakes[p] = panels[p].takes;
        takesGiven = panels.size();
    }

    // 0.9.189 "What changed last" (the user: it showed every stop's on / off and never a swell pedal): what the
    // PLAYER moved last - a swell, the crescendo, the combination, the bank - read from the organ itself, whoever
    // moved it (a pedal of the console, the mouse, a MIDI controller). `lastSwell` = the swell pedal moved last.
    void noteChanges()
    {
        for (int division = 0; division <= owner.manualCount && division < SamplerEngine::maxManuals; ++division)
        {
            const int percent = juce::roundToInt(owner.expressionTargetPositions[(size_t) division].load() * 100.0f);
            if (seenSwell[(size_t) division] != percent)
            {
                if (seenSwell[(size_t) division] >= 0) lastChanged = lastSwell = "Swell " + MidiPanel::divisionNumeral(division) + " " + juce::String(percent) + " %";
                seenSwell[(size_t) division] = percent;
            }
        }
        const int crescendo = juce::roundToInt(owner.crescendoPosition * 100.0f);
        if (seenCrescendo != crescendo) { if (seenCrescendo >= 0) lastChanged = "Crescendo " + juce::String(crescendo) + " %"; seenCrescendo = crescendo; }
        const int bank = owner.currentBank;
        if (seenBank != bank) { if (seenBank >= 0) lastChanged = "Bank " + juce::String(bank); seenBank = bank; }
        const int piston = owner.activePiston;
        if (seenPiston != piston)
        {
            if (seenPiston != -2 && piston >= 0) lastChanged = "Combination " + juce::String(bank * 10 + piston);
            seenPiston = piston;
        }
    }

    //==========================================================================
    // what the organ has
    void buildItems()
    {
        items.clear();
        std::vector<Item> noises;
        for (auto& g : owner.gridStopItems())
        {
            if (g.stop == nullptr) continue;
            Item item;
            item.grid = g;
            item.division = g.manual;
            item.caption = g.caption;
            item.on = g.enabled;
            if (g.transmission >= 0 && g.transmission < (int) g.stop->transmissions.size())
                item.key = "trans|" + juce::String(g.stop->primaryManual) + "|" + g.stop->name + "|id" + juce::String(g.stop->transmissions[(size_t) g.transmission].id);
            else item.key = "stop|" + juce::String(g.stop->primaryManual) + "|" + g.stop->name;
            items.push_back(std::move(item));
        }
        for (auto* stop : owner.engine.getStops())
            if (stop != nullptr && stop->noiseButton != 0)
            {
                Item item;
                item.kind = 3;
                item.division = stop->primaryManual;
                item.caption = stop->displayName();
                item.on = stop->enabled;
                item.key = "noise|" + juce::String(stop->primaryManual) + "|" + stop->name;
                item.grid.stop = stop;
                item.grid.manual = stop->primaryManual;
                noises.push_back(std::move(item));
            }
        if (items.empty() && noises.empty()) return;   // no organ: nothing to show
        {
            const juce::ScopedLock lock(owner.couplerLock);
            for (auto& coupler : owner.couplers)
                if (coupler.visible)
                {
                    Item item;
                    item.kind = 1;
                    item.division = coupler.sourceManual;   // 0.9.189: the keyboard that is PLAYED - its coupler buttons stand under that manual (was the division pulled)
                    item.caption = coupler.label;
                    item.on = coupler.enabled;
                    item.key = "coupler|" + coupler.id;
                    item.target = "coupler:" + coupler.id;
                    items.push_back(std::move(item));
                }
        }
        for (int division = 0; division <= owner.manualCount && division < SamplerEngine::maxManuals; ++division)
        {
            Item item;
            item.kind = 2;
            item.division = division;
            item.caption = "Tremulant " + MidiPanel::divisionNumeral(division);
            item.on = owner.manualConfigs[(size_t) division].tremulantEnabled;
            item.key = "trem|" + juce::String(division);
            item.target = "tremulant:" + juce::String(division);
            items.push_back(std::move(item));
        }
        for (auto& noise : noises) items.push_back(std::move(noise));
    }

    const Item* itemOf(const juce::String& key) const
    {
        if (key.isEmpty() || key == "-") return nullptr;
        for (auto& item : items) if (item.key == key) return &item;
        return nullptr;
    }

    // where an item goes by itself: the most particular field the panel has for it
    static juce::String fieldFor(const Item& item, const juce::StringArray& fields)
    {
        juce::StringArray wanted;
        const auto division = "free:division:" + juce::String(item.division);
        // 0.9.189: a field of several divisions ("free:divisions:0,1" - a jamb that holds the pedal's and the first
        // manual's stops), and the couplers of one keyboard ("free:couplers:<n>" - the buttons under that manual)
        juce::String several;
        for (auto& field : fields)
            if (several.isEmpty() && field.startsWith("free:divisions:")
                && juce::StringArray::fromTokens(field.fromLastOccurrenceOf(":", false, false), ",", "").contains(juce::String(item.division))) several = field;
        if (item.kind == 3) wanted = { "free:noises", division, several, "free:all" };
        else if (item.kind == 1) wanted = { "free:couplers:" + juce::String(item.division), "free:couplers", "free:all" };
        else if (item.kind == 2) wanted = { "free:tremulants", division, several, "free:all" };
        else wanted = { division, several, "free:all" };
        for (auto& w : wanted) if (w.isNotEmpty() && fields.contains(w)) return w;
        return {};
    }

    // 0.9.213 THE WHOLE CONSOLE AT ONCE. Works out what every switch holds on the console's page: the user's own
    // order when there is one (new things of the organ join it in free places), else the automatic one - a thing goes
    // to the switches marked for it, and cards marked for the same thing continue one another across the console
    // (whatever ports they are on): the upper card first, of cards in one row the left one.
    void layout(Panel&) { layoutAll(); }

    // in which order cards continue one another: (panel, group) -> its rank by where it stands on the canvas
    std::map<std::pair<const Panel*, int>, int> cardRanks() const
    {
        struct CardAt { const Panel* panel; int group, x, y, row; };
        std::vector<CardAt> list;
        for (auto& p : panels)
            for (int g = 0; g < (int) p.groups.size(); ++g)
                list.push_back({ &p, g, juce::jmax(0, p.groups[(size_t) g].x), juce::jmax(0, p.groups[(size_t) g].y), 0 });
        std::stable_sort(list.begin(), list.end(), [](const CardAt& a, const CardAt& b) { return a.y < b.y; });
        int row = 0, rowTop = list.empty() ? 0 : list.front().y;
        for (auto& c : list)
        {
            if (c.y > rowTop + 80) { ++row; rowTop = c.y; }   // a card within 80 px of the row's first stands in that row
            c.row = row;
        }
        std::stable_sort(list.begin(), list.end(), [](const CardAt& a, const CardAt& b) { return a.row != b.row ? a.row < b.row : a.x < b.x; });
        std::map<std::pair<const Panel*, int>, int> ranks;
        for (int i = 0; i < (int) list.size(); ++i) ranks[{ list[(size_t) i].panel, list[(size_t) i].group }] = i;
        return ranks;
    }

    void layoutAll()
    {
        struct Place { Panel* panel; int index; };
        std::vector<Place> places;
        for (auto& panel : panels)
        {
            const int n = (int) panel.positions.size();
            panel.content.assign((size_t) n, {});
            panel.captions.assign((size_t) n, {});
            panel.lit.assign((size_t) n, false);
            if ((int) panel.lampSent.size() != n) resetSent(panel);
            for (int i = 0; i < n; ++i) places.push_back({ &panel, i });
        }
        const int n = (int) places.size();
        auto finish = [this] { for (auto& panel : panels) { panel.page = consolePage; panel.pages = consolePages; } };
        if (n == 0) { consolePages = 1; consolePage = 0; finish(); return; }
        auto roleAt = [&places](int slot) -> const juce::String& { return places[(size_t) slot].panel->positions[(size_t) places[(size_t) slot].index].role; };
        auto freeAt = [&places](int slot) { return places[(size_t) slot].panel->positions[(size_t) places[(size_t) slot].index].isFree(); };
        juce::StringArray fields;
        for (int slot = 0; slot < n; ++slot) if (freeAt(slot)) fields.addIfNotAlreadyThere(roleAt(slot));
        const auto own = consoleOrders.find(organKey());
        if (own != consoleOrders.end() && own->second.size() >= n && own->second.size() % n == 0)
        {
            auto& keys = own->second;
            // what the organ gained since: into the first free place of its field, else a new page.
            // 0.9.213: only once the organ stands (`ready`) - while it LOADS the grid's things come piece by piece and
            // under passing names (the rows of a stop folder as stops, no transmissions yet), and each was written
            // into the order for good: places taken by things that are gone a second later, pages of nothing.
            if (ready && tidiedFor != organKey())
            {
                // once per load of the organ, when it stands whole: the places of things the organ does not have (the
                // passing things an earlier version wrote down while organs loaded) are free again, and the pages that
                // hold nothing at the end go
                tidiedFor = organKey();
                if (!owner.engine.lastLoadWasMemoryLimited() && !owner.engine.lastLoadWasCancelled())
                {
                    int gone = 0;
                    for (int slot = 0; slot < keys.size(); ++slot)
                        if (keys[slot].isNotEmpty() && keys[slot] != "-" && itemOf(keys[slot]) == nullptr) { keys.set(slot, juce::String()); ++gone; }
                    int pagesGone = 0;
                    while (keys.size() > n)
                    {
                        bool holds = false;
                        for (int i = keys.size() - n; i < keys.size(); ++i) if (keys[i].isNotEmpty() && keys[i] != "-") holds = true;
                        if (holds) break;
                        keys.removeRange(keys.size() - n, n);
                        ++pagesGone;
                    }
                    if (gone > 0 || pagesGone > 0)
                        CrashHandler::note("MIDI hardware: the own places of the organ " + organKey() + " - " + juce::String(gone) + " place(s) of things the organ does not have are free again, "
                                           + juce::String(pagesGone) + " empty page(s) at the end gone");
                }
            }
            for (auto& item : items)
            {
                if (!ready) break;
                if (keys.contains(item.key)) continue;
                const auto field = fieldFor(item, fields);
                if (field.isEmpty()) continue;
                bool placed = false;
                for (int pass = 0; pass < 2 && !placed; ++pass)
                {
                    for (int slot = 0; slot < keys.size() && !placed; ++slot)
                        if (keys[slot].isEmpty() && roleAt(slot % n) == field) { keys.set(slot, item.key); placed = true; }
                    if (!placed && pass == 0) for (int i = 0; i < n; ++i) keys.add({});
                }
            }
            consolePages = juce::jmax(1, keys.size() / n);
            consolePage = juce::jlimit(0, consolePages - 1, consolePage);
            for (int slot = 0; slot < n; ++slot)
                if (freeAt(slot)) places[(size_t) slot].panel->content[(size_t) places[(size_t) slot].index] = keys[consolePage * n + slot];
        }
        else
        {
            const auto ranks = cardRanks();
            std::vector<int> fieldOfItem;   // per item: the index of its field, -1 = none
            for (auto& item : items) fieldOfItem.push_back(fields.indexOf(fieldFor(item, fields)));
            std::vector<std::vector<int>> slotsOf((size_t) fields.size());
            for (int f = 0; f < fields.size(); ++f)
            {
                auto& slots = slotsOf[(size_t) f];
                for (int slot = 0; slot < n; ++slot) if (roleAt(slot) == fields[f]) slots.push_back(slot);
                auto rankOf = [&](int slot)
                {
                    const auto& place = places[(size_t) slot];
                    const auto found = ranks.find({ place.panel, place.panel->positions[(size_t) place.index].group });
                    return found != ranks.end() ? found->second : 0;
                };
                std::stable_sort(slots.begin(), slots.end(), [&](int a, int b) { return rankOf(a) < rankOf(b); });
            }
            int pages = 1;
            std::vector<int> countOf((size_t) fields.size(), 0);
            for (int f : fieldOfItem) if (f >= 0) ++countOf[(size_t) f];
            for (int f = 0; f < fields.size(); ++f)
            {
                const int perPage = juce::jmax(1, (int) slotsOf[(size_t) f].size());
                pages = juce::jmax(pages, (countOf[(size_t) f] + perPage - 1) / perPage);
            }
            consolePages = pages;
            consolePage = juce::jlimit(0, pages - 1, consolePage);
            std::vector<int> next((size_t) fields.size(), 0);
            for (size_t i = 0; i < items.size(); ++i)
            {
                const int f = fieldOfItem[i];
                if (f < 0) continue;
                const auto& slots = slotsOf[(size_t) f];
                const int at = next[(size_t) f]++ - consolePage * (int) slots.size();
                if (at >= 0 && at < (int) slots.size())
                {
                    const auto& place = places[(size_t) slots[(size_t) at]];
                    place.panel->content[(size_t) place.index] = items[i].key;
                }
            }
        }
        finish();
    }

    // the order the user changes: the automatic one written down for this organ (the whole console's)
    juce::StringArray& ownOrder()
    {
        const int n = totalPositions();
        {
            const auto found = consoleOrders.find(organKey());
            if (found != consoleOrders.end() && n > 0 && found->second.size() >= n && found->second.size() % n == 0) return found->second;
        }
        consoleOrders.erase(organKey());
        const int page = consolePage;
        layoutAll();
        const int pages = juce::jmax(1, consolePages);
        juce::StringArray all;
        for (int p = 0; p < pages; ++p)
        {
            consolePage = p;
            layoutAll();
            for (auto& panel : panels) for (auto& key : panel.content) all.add(key);
        }
        consolePage = page;
        auto& fresh = consoleOrders[organKey()];
        fresh = all;
        layoutAll();
        return fresh;
    }

    //==========================================================================
    // what a position shows
    struct Shown { bool on = false; juce::String line1, line2; int colour = 0; juce::String caption; };

    Shown shownAt(const Panel& panel, int index) const
    {
        Shown s;
        if (index < 0 || index >= (int) panel.positions.size()) return s;
        const auto& position = panel.positions[(size_t) index];
        const auto& role = position.role;
        if (position.isFree())
        {
            // a switch added a moment ago has no content until the next layout (0.9.192: the canvas paints at once)
            if (const auto* item = index < (int) panel.content.size() ? itemOf(panel.content[(size_t) index]) : nullptr)
            {
                s.on = item->on;
                s.caption = item->caption;
                MidiPanel::labelLines(item->caption, s.line1, s.line2);
                s.colour = item->kind == 1 ? colours.couplers : item->kind == 2 ? colours.tremulants : item->kind == 3 ? colours.noises
                         : colours.divisions[juce::jlimit(0, 7, item->division)];
                if (s.on && colours.on != 0) s.colour = colours.on;
            }
            return s;
        }
        if (position.isGap()) return s;   // 0.9.192: a free place of a card
        s.colour = colours.buttons;
        if (role.startsWith("target:"))   // 0.9.192: learned by a right click on the console - that thing in every organ that has it
        {
            const auto target = role.fromFirstOccurrenceOf(":", false, false);
            bool there = false;
            const_cast<MidiPanelHost*>(this)->learnedState(target, s.on, s.colour, there);
            s.caption = captionOfTarget(target);
            MidiPanel::labelLines(s.caption, s.line1, s.line2);
            if (!there) { s.on = false; s.colour = 0; }
            return s;
        }
        if (role.startsWith("piston:"))
        {
            const int piston = role.fromFirstOccurrenceOf(":", false, false).getIntValue();
            // "piston:<n>" = the console's own button n (0-9) and the program's own MIDI target
            s.on = piston >= 0 && piston < owner.pistonCount && owner.pistonLit[(size_t) piston];
            s.line1 = "Combination"; s.line2 = juce::String(piston);
        }
        else if (role.startsWith("dpiston:"))   // 0.9.190: a divisional combination, "II. 3"
        {
            const auto fields = juce::StringArray::fromTokens(role, ":", "");
            const int division = fields[1].getIntValue(), button = fields[2].getIntValue();
            const bool there = division >= 0 && division <= owner.manualCount && division < SamplerEngine::maxManuals
                            && button >= 0 && button < owner.manualConfigs[(size_t) division].divisionalPistons;
            s.on = there && owner.divisionalLit[(size_t) division][(size_t) button];
            s.line1 = "Comb. " + MidiPanel::divisionNumeral(division); s.line2 = juce::String(button + 1);
            s.colour = colours.divisions[juce::jlimit(0, 7, division)];
        }
        else if (role == "handRegistration") s.line1 = "HR";
        else if (role == "set") { s.on = owner.combinationSetButton.getToggleState(); s.line1 = "Set"; }
        else if (role == "crescendo") { s.on = owner.crescendoEnabled; s.line1 = "Crescendo"; }
        else if (role == "previous") s.line1 = "<<";
        else if (role == "next") s.line1 = ">>";
        else if (role == "bankDown") { s.line1 = "Bank -"; s.line2 = "Bank " + juce::String(owner.currentBank); }
        else if (role == "bankUp") { s.line1 = "Bank +"; s.line2 = "Bank " + juce::String(owner.currentBank); }
        else if (role == "tutti") s.line1 = "Tutti";
        else if (role == "generalCancel") s.line1 = "Cancel";
        else if (role == "pageDown") { s.line1 = "Page -"; s.line2 = juce::String(panel.page + 1) + " of " + juce::String(panel.pages); }
        else if (role == "pageUp") { s.line1 = "Page +"; s.line2 = juce::String(panel.page + 1) + " of " + juce::String(panel.pages); }
        s.caption = s.line1 + (s.line2.isNotEmpty() ? " " + s.line2 : juce::String());
        if (s.on && colours.on != 0) s.colour = colours.on;
        return s;
    }

    // colour >= 0: a Launchpad's pad - the velocity of a note on (0 too, never a note off) or the controller's value
    static void appendSwitch(std::vector<juce::MidiMessage>& list, const Msg& m, bool on, int colour = -1)
    {
        if (colour >= 0 && (m.kind == Msg::note || m.kind == Msg::cc))
        {
            const int channel = juce::jlimit(1, 16, m.channel);
            if (m.kind == Msg::note) list.push_back(juce::MidiMessage(0x90 | (channel - 1), m.number & 127, colour & 127));
            else list.push_back(juce::MidiMessage::controllerEvent(channel, m.number & 127, colour & 127));
            return;
        }
        if (m.toldByValue())
        {
            // 0.9.223: told by its value - "on" is its controller with its value, "off" its other controller with the same value
            if (on) list.push_back(juce::MidiMessage::controllerEvent(m.channel, m.number & 127, m.value & 127));
            else if (m.off >= 0) list.push_back(juce::MidiMessage::controllerEvent(m.channel, m.off & 127, m.value & 127));
            return;
        }
        switch (m.kind)
        {
            case Msg::note: list.push_back(on ? juce::MidiMessage::noteOn(m.channel, m.number, (juce::uint8) 127) : juce::MidiMessage::noteOff(m.channel, m.number)); break;
            case Msg::cc: list.push_back(juce::MidiMessage::controllerEvent(m.channel, m.number, on ? 127 : 0)); break;
            case Msg::nrpn:   // the four control changes Hauptwerk sends
                list.push_back(juce::MidiMessage::controllerEvent(m.channel, 99, (m.number >> 7) & 127));
                list.push_back(juce::MidiMessage::controllerEvent(m.channel, 98, m.number & 127));
                list.push_back(juce::MidiMessage::controllerEvent(m.channel, 6, on ? 127 : 0));
                list.push_back(juce::MidiMessage::controllerEvent(m.channel, 38, on ? 127 : 0));
                break;
            case Msg::pc: if (on) list.push_back(juce::MidiMessage::programChange(m.channel, m.number)); break;
            default: break;
        }
    }

    // 0.9.192: the signals of a device - ON while their state holds; `end`: everything off (the organ or the program goes)
    void sendSignals(Panel& panel, bool end)
    {
        panel.signalSent.resize(panel.signals.size(), -1);
        for (size_t i = 0; i < panel.signals.size(); ++i)
        {
            const auto& s = panel.signals[i];
            const int state = !end && (markState(s.when) || anySourceLit(panel, Msg::parse(s.on), -1, (int) i)) ? 1 : 0;
            if (panel.signalSent[i] == state) continue;
            const bool neverOn = panel.signalSent[i] < 0 && state == 0;
            panel.signalSent[i] = state;
            if (neverOn) continue;   // it was not lit by us: nothing to switch off
            auto list = state == 1 ? signalMessages(s.on, true)
                      : s.off.trim().isNotEmpty() ? signalMessages(s.off, false)
                      : Msg::parse(s.on).kind != Msg::none ? signalMessages(s.on, false) : std::vector<juce::MidiMessage>();
            if (!list.empty()) sender.post(panel.port, 0, {}, std::move(list), end);
        }
    }

    void resetSent(Panel& panel)
    {
        std::fill(panel.signalSent.begin(), panel.signalSent.end(), -1);
        const size_t n = panel.positions.size();
        panel.lampSent.assign(n, -1);
        panel.labelSent.assign(n, juce::String("?"));
        panel.flips.assign(n, 0);
        panel.mutedUntil.assign(n, 0.0);
        panel.valueSent.assign(panel.values.size(), -1);
        panel.displaySent.clear();
        panel.sowaSent.clear();
        panel.sowaCleared.clear();
        panel.markSent.clear();
        panel.identifyUntil.clear();
        panel.variableSent.clear();
        panel.sendAll = true;
    }

    void beginSendAll(Panel& panel)
    {
        std::vector<juce::MidiMessage> first;
        if (panel.labels && panel.clearFirst) first.push_back(MidiPanel::clearFrame());   // as Hauptwerk at every MIDI start
        if (panel.lamps == 1) MidiPanel::appendLaunchpadMode(first, true);                // a Launchpad lights nothing before this
        if (!first.empty()) sender.post(panel.port, 0, {}, std::move(first), true);
    }

    void sendPositions(Panel& panel, int panelIndex, double now)
    {
        juce::ignoreUnused(panelIndex);
        for (int i = 0; i < (int) panel.positions.size(); ++i)
        {
            const auto& position = panel.positions[(size_t) i];
            const auto shown = shownAt(panel, i);
            const bool wasLit = panel.lit[(size_t) i];
            panel.captions[(size_t) i] = shown.caption;
            panel.lit[(size_t) i] = shown.on;
            // what the lamp shows: on / off, or - a Launchpad - the colour of what the position holds
            const int colour = panel.lamps != 0 ? MidiPanel::launchpadVelocity(panel.lamps, shown.colour, shown.on, shown.caption.isNotEmpty()) : -1;
            const bool lampOn = shown.on || (panel.lamps == 0 && anySourceLit(panel, position.out, i, -1));   // 0.9.212: another source of the same LED
            const int lamp = panel.lamps != 0 ? 1000 + colour : (lampOn ? 1 : 0);
            juce::ignoreUnused(wasLit);
            if (position.out.kind == Msg::none) { panel.lampSent[(size_t) i] = lamp; }   // a switch that was never learned has no LED message
            else if (panel.lampSent[(size_t) i] != lamp && now >= panel.mutedUntil[(size_t) i])
            {
                panel.lampSent[(size_t) i] = lamp;
                std::vector<juce::MidiMessage> list;
                appendSwitch(list, position.out, panel.lamps != 0 ? shown.on : lampOn, colour);
                sender.post(panel.port, 0, "L" + juce::String(i), std::move(list));
            }
            if (panel.labels && position.address > 0)
            {
                const auto label = juce::String(shown.colour) + "|" + shown.line1 + "|" + shown.line2;
                if (panel.labelSent[(size_t) i] != label)
                {
                    panel.labelSent[(size_t) i] = label;
                    sender.post(panel.port, 2, "D" + juce::String(position.address),
                        { MidiPanel::lcdFrame(position.address, shown.caption.isEmpty() ? 0 : shown.colour, shown.line1, shown.line2) });
                }
            }
        }
    }

    //==========================================================================
    // values
    double valueOf(const juce::String& item, int division, int& whole) const
    {
        whole = -1;
        if (item == "crescendo") return owner.crescendoPosition;
        if (item == "swell") return owner.expressionTargetPositions[(size_t) juce::jlimit(0, SamplerEngine::maxManuals - 1, division)].load();
        if (item == "master") return juce::jlimit(0.0, 1.0, (owner.masterVolumeSlider.getValue() - owner.masterVolumeSlider.getMinimum())
                                                           / juce::jmax(1.0, owner.masterVolumeSlider.getMaximum() - owner.masterVolumeSlider.getMinimum()));
        if (item == "loading") return juce::jlimit(0.0, 1.0, (double) MidiPanel::loadProgress().load());
        if (item == "combination") { whole = combinationNumber(); return juce::jlimit(0.0, 1.0, whole / 127.0); }
        if (item == "bank") { whole = owner.currentBank; return juce::jlimit(0.0, 1.0, whole / 127.0); }
        return 0.0;
    }

    // The number as the console's own display counts it: bank x 10 + the button (0-9). While no combination of the
    // bank is chosen the console reads "31-": a NUMBER cannot say that, so the last number stays (the text item
    // "combinationNumber" shows "31-", and the bank has a value and a text of its own).
    int combinationNumber() const
    {
        if (owner.activePiston >= 0) lastCombinationNumber = owner.currentBank * 10 + owner.activePiston;
        return lastCombinationNumber;
    }

    void sendValues(Panel& panel)
    {
        if (panel.valueSent.size() != panel.values.size()) panel.valueSent.assign(panel.values.size(), -1);
        for (int i = 0; i < (int) panel.values.size(); ++i)
        {
            const auto& value = panel.values[(size_t) i];
            if (value.item == "nothing" || value.item == "target") continue;   // no purpose yet / a slider of the program: nothing is sent back
            if (value.out.kind != Msg::cc && value.out.kind != Msg::pc && value.out.kind != Msg::nrpn) continue;
            int whole = -1;
            const double v = valueOf(value.item, value.division, whole);
            const bool wide = value.out.kind == Msg::nrpn;
            // inverse: the hardware counts the other way; 0.9.212: within the ends of its travel
            const double travelled = value.low + (value.inverse ? 1.0 - v : v) * (value.high - value.low);
            const int raw = whole >= 0 ? whole : juce::roundToInt(travelled * (wide ? 16383.0 : 127.0));
            if (panel.valueSent[(size_t) i] == raw) continue;
            panel.valueSent[(size_t) i] = raw;
            const auto& m = value.out;
            std::vector<juce::MidiMessage> list;
            if (m.kind == Msg::cc) list.push_back(juce::MidiMessage::controllerEvent(m.channel, m.number, juce::jlimit(0, 127, raw)));
            else if (m.kind == Msg::pc) list.push_back(juce::MidiMessage::programChange(m.channel, juce::jlimit(0, 127, raw)));
            else if (m.kind == Msg::nrpn)
            {
                list.push_back(juce::MidiMessage::controllerEvent(m.channel, 99, (m.number >> 7) & 127));
                list.push_back(juce::MidiMessage::controllerEvent(m.channel, 98, m.number & 127));
                list.push_back(juce::MidiMessage::controllerEvent(m.channel, 6, (raw >> 7) & 127));
                list.push_back(juce::MidiMessage::controllerEvent(m.channel, 38, raw & 127));
            }
            sender.post(panel.port, 1, "V" + juce::String(i), std::move(list));
        }
    }

    static juce::String purposeName(const MidiPanel::Value::Purpose& purpose)   // 0.9.212
    {
        MidiPanel::Value value;
        value.item = purpose.item; value.target = purpose.target; value.division = purpose.division;
        return valueName(value);
    }
    static juce::String valueName(const MidiPanel::Value& value)
    {
        if (value.item == "swell") return "Swell " + MidiPanel::divisionNumeral(value.division);
        if (value.item == "nothing") return "nothing yet";
        if (value.item == "target") return MidiPanel::sliderTargetName(value.target);
        if (value.item == "master") return "Master";
        if (value.item == "combination") return "Combination";
        if (value.item == "bank") return "Bank";
        if (value.item == "loading") return "Loading";
        return "Crescendo";
    }

    //==========================================================================
    // displays
    static juce::String fitted(const juce::String& left, const juce::String& right)
    {
        // "Swell II.    75 %": the name left, the figure right, 16 in all
        const auto l = MidiPanel::asciiOf(left), r = MidiPanel::asciiOf(right);
        if (l.isEmpty()) return r.substring(0, 16);
        const int room = 16 - r.length() - 1;
        if (room <= 0) return r.substring(0, 16);
        return l.substring(0, room).paddedRight(' ', 16 - r.length()) + r;
    }

    static bool isMeter(const juce::String& item)
    {
        return item == "polyphony" || item == "dsp" || item == "ram" || item == "level" || item == "recording" || item == "messages" || item == "loadingBar" || item == "loadingPercent" || item == "organStatus";
    }

    static bool lineHasMeter(const MidiPanel::Line& line)
    {
        if (isMeter(line.item)) return true;
        for (auto& part : line.more) if (isMeter(part.item)) return true;
        return false;
    }

    // What a line shows. A line with several things shows the one whose text changed last; one that shows nothing
    // now gives way to the one that changed before it; until anything changes, the first. The meters (polyphony,
    // DSP, level ...) move all the time and never take the line by themselves.
    // `shownThing` / `shownStamp`: which thing the line shows and when it changed (0 = never) - the display takes
    // the colour of the thing, of both its lines, that changed last.
    juce::String shownLine(Panel& panel, int address, int lineNumber, const MidiPanel::Line& line, const MidiPanel::LineItem** shownThing = nullptr, juce::int64* shownStamp = nullptr) const
    {
        const int count = 1 + (int) line.more.size();
        juce::String chosen, first;
        juce::int64 chosenStamp = 0;
        const MidiPanel::LineItem* chosenThing = nullptr;
        const MidiPanel::LineItem* firstThing = nullptr;
        for (int i = 0; i < count; ++i)
        {
            const MidiPanel::LineItem& part = i == 0 ? static_cast<const MidiPanel::LineItem&>(line) : line.more[(size_t) (i - 1)];
            const auto text = lineText(panel, part);
            auto& seen = panel.lineSeen[((juce::int64) address << 8) | (juce::int64) (lineNumber << 6) | (juce::int64) juce::jmin(i, 63)];
            if (!seen.known) { seen.known = true; seen.text = text; }
            else if (seen.text != text)
            {
                seen.text = text;
                if (!isMeter(part.item)) seen.stamp = ++panel.lineStamp;
            }
            if (text.trim().isEmpty()) continue;
            if (first.isEmpty()) { first = text; firstThing = &part; }
            if (seen.stamp > chosenStamp) { chosenStamp = seen.stamp; chosen = text; chosenThing = &part; }
        }
        if (shownThing != nullptr) *shownThing = chosenStamp > 0 ? chosenThing : firstThing;
        if (shownStamp != nullptr) *shownStamp = chosenStamp;
        return chosenStamp > 0 ? chosen : first;
    }

    // a mark at a display's side: a state of the program
    bool markState(const juce::String& item) const
    {
        if (item == "ready") return ready;
        if (item == "recording") return owner.engine.isRecording();
        if (item == "set") return owner.combinationSetButton.getToggleState();
        if (item == "crescendo") return owner.crescendoEnabled;
        if (item == "loading") return owner.activeFolderLoader != nullptr;
        if (item == "messages") return owner.unreadMessages > 0;
        if (item == "clipping") { float db = -100.0f; bool now = false, latched = false; owner.outputMeterState(db, now, latched); return now; }
        // 0.9.212: three more states. "running" = from the program's start to its end (the backlight of a display, a
        // lamp "the computer is up"); "loaded" = an organ is there (stops exist), ready or not; "error" = something
        // needs a look: a warning box is up or waits, a sound card of a cable is not there, or a device gives no audio.
        if (item == "running") return true;
        if (item == "loaded") return !items.empty();
        if (item == "error") return owner.errorWaitsNow();
        return false;
    }

    // 0.9.212 ONE LED, SEVERAL SOURCES: a lamp that a switch and a signal (or two switches) both name is lit while ANY
    // of them is on - before, each wrote its own state and the last one won.
    bool anySourceLit(const Panel& panel, const Msg& out, int exceptPosition, int exceptSignal) const
    {
        if (out.kind == Msg::none) return false;
        for (int i = 0; i < (int) panel.positions.size() && i < (int) panel.lit.size(); ++i)
            if (i != exceptPosition && panel.lit[(size_t) i] && panel.positions[(size_t) i].out == out) return true;
        for (int i = 0; i < (int) panel.signals.size(); ++i)
            if (i != exceptSignal && markState(panel.signals[(size_t) i].when) && Msg::parse(panel.signals[(size_t) i].on) == out) return true;
        return false;
    }

    // "Show its address": the display itself says which one it is, for three seconds
    void identifyDisplay(Panel& panel, const MidiPanel::Display& display)
    {
        if (display.address <= 0 || !panel.labels) return;
        if (display.kind == 4)
        {
            panel.identifyUntil[display.address] = juce::Time::getMillisecondCounterHiRes() + 3000.0;
            for (int l = 0; l < 8; ++l) panel.sowaSent.erase(display.address * 16 + l);
            panel.sowaSent[display.address * 16] = "1|2|Display " + juce::String(display.address);
            sender.post(panel.port, 2, {}, { MidiPanel::sowaLine(display.address, 1, 2, 1, "Display " + juce::String(display.address), -1, 100, true) });
            CrashHandler::note("MIDI panel \"" + panel.name + "\": display " + juce::String(display.address) + " shows its address");
            return;
        }
        for (int a = 0; a < display.addressCount(); ++a)
        {
            const int address = display.address + a;
            panel.identifyUntil[address] = juce::Time::getMillisecondCounterHiRes() + 3000.0;
            panel.displaySent[address] = "1|Display " + juce::String(address) + "|";
            sender.post(panel.port, 2, "D" + juce::String(address), { MidiPanel::lcdFrame(address, 1, "Display " + juce::String(address), {}) });
        }
        CrashHandler::note("MIDI panel \"" + panel.name + "\": display " + juce::String(display.address) + " shows its address");
    }

    juce::String lineText(const Panel& panel, const MidiPanel::LineItem& line) const
    {
        const auto& item = line.item;
        const int division = juce::jlimit(0, SamplerEngine::maxManuals - 1, line.division);
        const float loading = MidiPanel::loadProgress().load();
        const bool isLoading = owner.activeFolderLoader != nullptr;
        const int loadPercent = juce::jlimit(0, 100, juce::roundToInt(juce::jmax(0.0f, loading) * 100.0f));
        const double crescendo = owner.crescendoPosition;
        const double swell = owner.expressionTargetPositions[(size_t) division].load();
        const auto swellName = line.text.isNotEmpty() ? line.text : "Swell " + MidiPanel::divisionNumeral(division);
        const auto crescendoName = line.text.isNotEmpty() ? line.text : juce::String("Crescendo");
        if (item == "text") return line.text;
        if (item == "organ") return owner.currentConfigurationName;
        if (item == "organStatus") return isLoading ? "Loading: " + juce::String(loadPercent) + "%" : owner.currentConfigurationName;   // Hauptwerk's "Status, organ name"
        if (item == "loadingPercent") return isLoading ? fitted(line.text.isNotEmpty() ? line.text : "Loading", juce::String(loadPercent) + " %") : juce::String();
        if (item == "loadingBar") return isLoading ? MidiPanel::barText(loadPercent / 100.0, 16) : juce::String();
        if (item == "combinationsFile") return owner.combinationsFileName;
        if (item == "bank")
        {
            const auto note = owner.bankNotes.find(owner.currentBank);
            return "Bank " + juce::String(owner.currentBank) + (note != owner.bankNotes.end() && note->second.isNotEmpty() ? " " + note->second : juce::String());
        }
        // the number alone, as the console's own display: "314", and "31-" while the last digit is not chosen yet
        const auto combinationText = owner.activePiston >= 0 ? juce::String(owner.currentBank * 10 + owner.activePiston).paddedLeft('0', 2)
                                                             : juce::String(owner.currentBank) + "-";
        if (item == "combinationNumber") return line.text.isNotEmpty() ? fitted(line.text, combinationText) : combinationText;
        if (item == "bankNumber") return line.text.isNotEmpty() ? fitted(line.text, juce::String(owner.currentBank)) : juce::String(owner.currentBank);
        if (item == "combinationState")
            return fitted("Comb. " + combinationText, owner.combinationSetButton.getToggleState() ? "Set" : "");   // the number holds the bank
        if (item == "temperament") return owner.selectedTemperamentName;
        if (item == "pitch") { const int cents = juce::roundToInt(owner.pitchSlider.getValue()); return fitted(line.text.isNotEmpty() ? line.text : "Pitch", (cents > 0 ? "+" : "") + juce::String(cents) + " c"); }
        if (item == "master") return fitted(line.text.isNotEmpty() ? line.text : "Master", juce::String(owner.masterVolumeSlider.getValue(), 1) + " dB");
        if (item == "crescendoPercent") return fitted(crescendoName, juce::String(juce::roundToInt(crescendo * 100.0)) + " %");
        if (item == "crescendoStep") return fitted(line.text.isNotEmpty() ? line.text : "Cresc", juce::String(owner.crescendoStep) + "/" + juce::String(owner.crescendoStepCount));
        if (item == "crescendoBar") return MidiPanel::barText(crescendo, 16);
        if (item == "swellPercent") return fitted(swellName, juce::String(juce::roundToInt(swell * 100.0)) + " %");
        if (item == "swellValue") return fitted(swellName, juce::String(juce::roundToInt(swell * 127.0)));
        if (item == "swellBar") return MidiPanel::barText(swell, 16);
        if (item == "polyphony") return fitted(line.text.isNotEmpty() ? line.text : "Poly", juce::String(owner.engine.getCurrentPolyphony()) + "/" + juce::String(owner.engine.getMaxPolyphony()));
        if (item == "dsp") return fitted(line.text.isNotEmpty() ? line.text : "DSP", juce::String(juce::roundToInt(owner.engine.getDisplayLoad() * 100.0f)) + " %");
        if (item == "ram") return fitted(line.text.isNotEmpty() ? line.text : "RAM", juce::String((double) MainComponent::processMemoryBytes() / (1024.0 * 1024.0 * 1024.0), 1) + " GB");
        if (item == "level")
        {
            float db = -100.0f; bool clipNow = false, clipLatched = false;
            owner.outputMeterState(db, clipNow, clipLatched);
            return clipNow ? juce::String("CLIP  CLIP  CLIP ") .substring(0, 16) : MidiPanel::barText(juce::jlimit(0.0, 1.0, (db + 48.0) / 48.0), 16);
        }
        if (item == "recording") return owner.engine.isRecording() ? juce::String("Recording") : juce::String();
        if (item == "messages") return owner.unreadMessages > 0 ? fitted("Messages", juce::String(owner.unreadMessages)) : juce::String();
        if (item == "swellMoved") return lastSwell;   // 0.9.189: the swell pedal moved last, whichever it is
        if (item == "lastChanged")
        {
            // sixteen characters: the name gives way, never the "on" / "off" at its end
            if (lastChanged.length() <= 16) return lastChanged;
            const auto suffix = lastChanged.fromLastOccurrenceOf(" ", true, false);
            const auto name = lastChanged.upToLastOccurrenceOf(" ", false, false).replace("Combination", "Comb.");
            return name.substring(0, juce::jmax(1, 16 - suffix.length())).trimEnd() + suffix;
        }
        if (item == "page") return fitted(line.text.isNotEmpty() ? line.text : "Page", juce::String(panel.page + 1) + " of " + juce::String(panel.pages));
        return {};
    }

    // 0.9.170 a bar item as per cent for a display that draws bars itself; -1 = no bar now (text instead)
    int barPercentOf(const MidiPanel::LineItem& thing) const
    {
        const int division = juce::jlimit(0, SamplerEngine::maxManuals - 1, thing.division);
        if (thing.item == "crescendoBar") return juce::jlimit(0, 100, juce::roundToInt(owner.crescendoPosition * 100.0));
        if (thing.item == "swellBar") return juce::jlimit(0, 100, juce::roundToInt(owner.expressionTargetPositions[(size_t) division].load() * 100.0));
        if (thing.item == "loadingBar")
            return owner.activeFolderLoader != nullptr ? juce::jlimit(0, 100, juce::roundToInt(juce::jmax(0.0f, MidiPanel::loadProgress().load()) * 100.0f)) : -1;
        if (thing.item == "level")
        {
            float db = -100.0f; bool clipNow = false, clipLatched = false;
            owner.outputMeterState(db, clipNow, clipLatched);
            return clipNow ? -1 : juce::jlimit(0, 100, juce::roundToInt((db + 48.0f) / 48.0f * 100.0f));
        }
        return -1;
    }

    // 0.9.170 A Sowa display of the new protocol: every line is sent by itself, when it changed, in the colour of
    // the thing it shows and in its own font size; a bar item is a bar the display draws. The first time after
    // everything is sent anew the screen is cleared and all lines go in one piece.
    void sendSowaDisplay(Panel& panel, const MidiPanel::Display& display, bool meters)
    {
        const int address = display.address;
        const auto identify = panel.identifyUntil.find(address);
        if (identify != panel.identifyUntil.end())
        {
            if (juce::Time::getMillisecondCounterHiRes() < identify->second) return;   // it shows its own address now
            panel.identifyUntil.erase(identify);
            panel.sowaCleared.erase(address);
        }
        const bool first = panel.sowaCleared.count(address) == 0;
        std::vector<juce::MidiMessage> all;
        for (int l = 0; l < (int) display.lines.size() && l < 8; ++l)
        {
            const auto& line = display.lines[(size_t) l];
            const int key = address * 16 + l;
            const bool slow = lineHasMeter(line);
            const auto sent = panel.sowaSent.find(key);
            if (!first && slow && !meters && sent != panel.sowaSent.end()) continue;   // meters: four times a second
            const MidiPanel::LineItem* thing = nullptr;
            const auto text = shownLine(panel, address, l, line, &thing);
            const int colour = thing != nullptr ? colours.ofItem(*thing) : 0;
            const int bar = thing != nullptr && text.trim().isNotEmpty() ? barPercentOf(*thing) : -1;
            const auto state = juce::String(colour) + "|" + juce::String(line.font) + "|" + (bar >= 0 ? "\x01" + juce::String(bar) : text);
            if (!first && sent != panel.sowaSent.end() && sent->second == state) continue;
            panel.sowaSent[key] = state;
            const auto message = MidiPanel::sowaLine(address, l + 1, line.font, colour, text, bar, display.barSize, first && all.empty());
            if (first) all.push_back(message);
            else sender.post(panel.port, slow ? 3 : 2, "S" + juce::String(address) + "." + juce::String(l), { message });
        }
        if (first)
        {
            panel.sowaCleared.insert(address);
            if (!all.empty()) sender.post(panel.port, 2, {}, std::move(all));
        }
    }

    void sendDisplays(Panel& panel, bool meters)
    {
        if (!panel.labels) return;
        for (auto& display : panel.displays)
        {
            if (display.address <= 0) continue;
            if (display.kind == 4) { sendSowaDisplay(panel, display, meters); continue; }
            // a display of several addresses (KWIKAMO: four) is so many displays of two lines in a row
            for (int a = 0; a < display.addressCount() && a * 2 + 1 < (int) display.lines.size(); ++a)
            {
                const int address = display.address + a;
                const auto& first = display.lines[(size_t) (a * 2)];
                const auto& second = display.lines[(size_t) (a * 2 + 1)];
                const auto identify = panel.identifyUntil.find(address);
                if (identify != panel.identifyUntil.end())
                {
                    if (juce::Time::getMillisecondCounterHiRes() < identify->second) continue;   // it shows its own address now
                    panel.identifyUntil.erase(identify);
                    panel.displaySent.erase(address);
                }
                const bool slow = lineHasMeter(first) || lineHasMeter(second);
                const auto sent = panel.displaySent.find(address);
                if (slow && !meters && sent != panel.displaySent.end()) continue;   // meters: four times a second
                const MidiPanel::LineItem* thing1 = nullptr; const MidiPanel::LineItem* thing2 = nullptr;
                juce::int64 stamp1 = 0, stamp2 = 0;
                const auto line1 = shownLine(panel, address, 0, first, &thing1, &stamp1), line2 = shownLine(panel, address, 1, second, &thing2, &stamp2);
                // 0.9.166 the colour is the FUNCTION's: of the thing, of both lines, that changed last
                const auto* leading = stamp2 > stamp1 ? thing2 : (thing1 != nullptr ? thing1 : thing2);
                int colour = leading != nullptr ? colours.ofItem(*leading) : 0;
                if (display.kind == 3) colour = 1;   // black and white
                const auto text = juce::String(colour) + "|" + line1 + "|" + line2;
                if (sent != panel.displaySent.end() && sent->second == text) continue;
                panel.displaySent[address] = text;
                sender.post(panel.port, slow ? 3 : 2, "D" + juce::String(address), { MidiPanel::lcdFrame(address, colour, line1, line2) });
            }
            for (int m = 0; m < (int) display.marks.size(); ++m)
            {
                const auto& mark = display.marks[(size_t) m];
                if (mark.item == "none" || mark.out.kind == Msg::none) continue;
                const int on = markState(mark.item) ? 1 : 0;
                auto& sentState = panel.markSent.try_emplace(display.address * 16 + m, -1).first->second;
                if (sentState == on) continue;
                sentState = on;
                std::vector<juce::MidiMessage> list;
                appendSwitch(list, mark.out, on != 0);
                sender.post(panel.port, 0, "M" + juce::String(display.address) + "." + juce::String(m), std::move(list));
            }
        }
    }

    //==========================================================================
    // Hauptwerk's status variables - the ones that mean the same thing here
    void postVariable(Panel& panel, int id, const juce::String& shown, juce::MidiMessage message, int priority = 3)
    {
        const auto sent = panel.variableSent.find(id);
        if (sent != panel.variableSent.end() && sent->second == shown) return;
        panel.variableSent[id] = shown;
        sender.post(panel.port, priority, "S" + juce::String(id), { std::move(message) });
    }

    void variable(Panel& panel, int id, int value) { postVariable(panel, id, juce::String(value), MidiPanel::variable7(id, value)); }
    void variableWide(Panel& panel, int id, int value) { postVariable(panel, id, juce::String(value), MidiPanel::variable28(id, value)); }
    void variableText(Panel& panel, int id, const juce::String& text) { postVariable(panel, id, text, MidiPanel::variableText(id, text)); }

    void sendVariables(Panel& panel, bool meters, bool loading)
    {
        const bool all = panel.variableSent.empty();
        variable(panel, 38, ready ? 1 : 0);                                              // IsOrganAndAudioAndMIDIReady
        variable(panel, 86, 1);                                                          // IsMIDIReady
        variable(panel, 85, loading ? 1 : 0);                                            // IsOrganLoading
        variable(panel, 84, !items.empty() && !loading ? 1 : 0);                         // IsOrganLoaded
        variable(panel, 40, loading ? juce::jlimit(0, 100, juce::roundToInt(juce::jmax(0.0f, MidiPanel::loadProgress().load()) * 100.0f)) : (items.empty() ? 0 : 100));
        variableText(panel, 0, owner.currentConfigurationName);                          // CurrOrganShortName
        variableText(panel, 4, owner.combinationsFileName);                              // CurrCombSetShortName
        variableText(panel, 7, owner.selectedTemperamentName);                           // CurrTemperShortName
        variableWide(panel, 20, combinationNumber());                                    // CurrCombStepperFrameNum
        variable(panel, 33, owner.combinationSetButton.getToggleState() ? 1 : 0);        // IsSetterModeOn
        variable(panel, 58, owner.crescendoEnabled ? 1 : 0);                             // IsMasterCrescendoActive
        variable(panel, 47, juce::jlimit(0, 31, juce::roundToInt(owner.crescendoPosition * 31.0f)));   // MasterCrescPedCC, 0-31
        variableWide(panel, 64, juce::jlimit(0, 16383, juce::roundToInt(owner.crescendoPosition * 16383.0f)));
        int whole = 0;
        const double master = valueOf("master", 0, whole);
        variable(panel, 41, juce::roundToInt(master * 100.0));                           // MasterOutputLevelCCPct
        variableWide(panel, 65, juce::roundToInt(master * 16383.0));
        variableWide(panel, 29, juce::roundToInt(owner.masterVolumeSlider.getValue() * 10.0));   // a decimal number: times ten
        variableWide(panel, 28, juce::roundToInt(owner.pitchSlider.getValue()));         // MasterTuningIncCents
        variable(panel, 35, owner.engine.isRecording() ? 1 : 0);                         // IsRecordingAudio
        if (meters || all)
        {
            float db = -100.0f; bool clipNow = false, clipLatched = false;
            owner.outputMeterState(db, clipNow, clipLatched);
            const int limit = juce::jmax(1, owner.engine.getMaxPolyphony()), sounding = owner.engine.getCurrentPolyphony();
            const float load = owner.engine.getDisplayLoad();
            variableWide(panel, 30, limit);                                              // PolyphonyLimitSetting
            variable(panel, 48, clipNow ? 2 : db > -9.0f ? 1 : 0);                       // AudioLevelClipping: green / orange / red
            variable(panel, 49, sounding >= limit ? 2 : sounding * 10 >= limit * 9 ? 1 : 0);
            variable(panel, 50, load > 0.85f ? 2 : load > 0.6f ? 1 : 0);
        }
    }

    // "Everything ready" and its end go out at once and before anything else - with the user's own raw messages.
    void announceReady(Panel& panel, bool nowReady)
    {
        if (!sender.isOpen(panel.port)) return;
        std::vector<juce::MidiMessage> list;
        if (panel.status) { list.push_back(MidiPanel::variable7(38, nowReady ? 1 : 0)); panel.variableSent[38] = juce::String(nowReady ? 1 : 0); }
        for (auto& m : readySignal(panel, nowReady)) list.push_back(m);   // 0.9.189: "note 5 99" (on / off) or raw hex
        if (!list.empty()) sender.post(panel.port, 0, {}, std::move(list), !nowReady);
    }

    //==========================================================================
    // what comes from a panel (message thread)
    void positionInput(int panelIndex, int index, const MidiPanel::Event& event, juce::uint64 sequence)
    {
        if (panelIndex < 0 || panelIndex >= (int) panels.size()) return;
        auto& panel = panels[(size_t) panelIndex];
        if (index < 0 || index >= (int) panel.positions.size() || index >= (int) panel.content.size()) return;
        const auto& position = panel.positions[(size_t) index];
        const bool pressed = event.kind == Msg::pc || event.value >= 64;
        // 0.9.223: a switch told by its value that has no "off" message - every arrival is a press
        const bool pressOnly = position.in.toldByValue() && position.in.off < 0;
        const bool momentary = position.momentary || event.kind == Msg::pc || pressOnly;
        if (pressed && event.kind == Msg::cc && !position.in.toldByValue()) panel.positions[(size_t) index].sawOn = true;
        const auto& role = position.role;
        auto effect = [sequence](const juce::String& text) { MidiPanel::monitor().setEffect(sequence, text); };
        // the loop guard: hardware that answers every lamp with a press would flip a thing for ever
        if ((int) panel.flips.size() > index && ++panel.flips[(size_t) index] > 12)
        {
            if ((int) panel.mutedUntil.size() > index && panel.mutedUntil[(size_t) index] < juce::Time::getMillisecondCounterHiRes())
            {
                panel.mutedUntil[(size_t) index] = juce::Time::getMillisecondCounterHiRes() + 5000.0;
                owner.noteMessage("MIDI panel", "Position " + juce::String(index + 1) + " of the panel \"" + panel.name
                    + "\" sent more than twelve changes within a second - most likely it answers its own LED (a loop). It is left alone for five seconds.");
                CrashHandler::note("MIDI panel \"" + panel.name + "\": position " + juce::String(index + 1) + " loops - muted for 5 s");
            }
            effect("ignored: this position loops");
            return;
        }
        if (position.isGap()) { effect("a free place"); return; }
        // 0.9.212: what the switch operates besides the thing it holds (Position::also) goes with it
        const juce::StringArray alsoThings = position.also;
        auto also = [this, &alsoThings](bool on, bool flips)
        {
            for (auto& thing : alsoThings) owner.activateMidiTarget(thing, on, flips, flips);
        };
        const juce::String alsoText = alsoThings.isEmpty() ? juce::String() : " (+" + juce::String(alsoThings.size()) + ")";
        if (position.isFree())
        {
            const auto* item = itemOf(panel.content[(size_t) index]);
            if (item == nullptr)
            {
                if (alsoThings.isEmpty()) { effect("an empty position"); return; }
                if (momentary && !pressed) { effect("release"); return; }
                also(pressed, momentary);
                effect(captionOfTarget(alsoThings[0]) + (alsoThings.size() > 1 ? " (+" + juce::String(alsoThings.size() - 1) + ")" : juce::String()));
                return;
            }
            if (momentary && !pressed) { effect("release"); return; }
            const bool wanted = momentary ? !item->on : pressed;
            if (wanted == item->on && alsoThings.isEmpty()) { effect(item->caption + " is " + (wanted ? "on" : "off") + " already"); return; }
            const juce::String caption = item->caption;
            if (wanted == item->on) {}
            else if (item->target.isNotEmpty()) owner.activateMidiTarget(item->target, wanted, false);
            else if (item->kind == 3) { owner.engine.setStopEnabled(item->grid.stop, wanted); if (owner.voicer) owner.voicer->updateStopStates(); }
            else { owner.setGridItemEnabled(item->grid, wanted); if (owner.voicer) owner.voicer->updateStopStates(); }
            also(wanted, false);   // they follow the held thing: on with it, off with it
            effect(caption + (wanted ? " on" : " off") + alsoText);
            return;
        }
        if (role == "none")
        {
            if (alsoThings.isEmpty() || (momentary && !pressed)) { effect(alsoThings.isEmpty() ? "it holds nothing" : "release"); return; }
            also(pressed, momentary);
            effect(captionOfTarget(alsoThings[0]) + (alsoThings.size() > 1 ? " (+" + juce::String(alsoThings.size() - 1) + ")" : juce::String()));
            return;
        }
        if (role.startsWith("target:"))   // 0.9.192: a switch learned by a right click on the console
        {
            // 0.9.221: a controller (cc, NRPN) acts when it CROSSES its middle, as a learned button always did - a knob
            // swept from 64 to 127 is one press, not sixty
            if ((event.kind == Msg::cc || event.kind == Msg::nrpn) && !pressOnly)
            {
                auto& last = panel.positions[(size_t) index].lastPressed;
                const bool same = last == (pressed ? 1 : 0);
                last = pressed ? 1 : 0;
                if (same) { effect("no change"); return; }
            }
            if (momentary && !pressed) { effect("release"); return; }
            const auto target = role.fromFirstOccurrenceOf(":", false, false);
            owner.activateMidiTarget(target, pressed, momentary, momentary);   // a button that sends presses only: one step of the bank, not a held scroll
            also(pressed, momentary);
            effect(captionOfTarget(target) + alsoText);
            return;
        }
        if (role == "pageDown" || role == "pageUp") { if (pressed) { turnPage(panel, role == "pageUp" ? 1 : -1); effect("page " + juce::String(panel.page + 1) + " of " + juce::String(panel.pages)); } return; }
        if (role == "set" || role == "crescendo")
        {
            if (momentary && !pressed) return;
            owner.activateMidiTarget(role, pressed, momentary);
            also(pressed, momentary);
            effect((role == "set" ? "Set" : "Crescendo") + alsoText);
            return;
        }
        if (!pressed) { if (!momentary) also(false, false); effect("release"); return; }
        also(true, momentary);
        if (role == "bankDown" || role == "bankUp") owner.activateMidiTarget(role, true, false, true);
        else if (role.startsWith("piston:"))
        {
            const int piston = role.fromFirstOccurrenceOf(":", false, false).getIntValue();
            if (piston < 0 || piston >= owner.pistonCount) { effect("no such combination button"); return; }
            owner.activateMidiTarget(role, true, false);
        }
        else owner.activateMidiTarget(role, true, false);
        effect(shownAt(panel, index).caption);
    }

    void valueInput(int panelIndex, int index, const MidiPanel::Event& event, juce::uint64 sequence)
    {
        if (panelIndex < 0 || panelIndex >= (int) panels.size()) return;
        auto& panel = panels[(size_t) panelIndex];
        if (index < 0 || index >= (int) panel.values.size()) return;
        auto& value = panel.values[(size_t) index];
        float v = event.wide >= 0 ? (float) event.wide / 16383.0f : (float) event.value / 127.0f;
        // what the hardware said is what it shows: nothing goes back for it (a moving pedal is not fought)
        if ((int) panel.valueSent.size() > index)
            panel.valueSent[(size_t) index] = value.out.kind == Msg::nrpn ? juce::roundToInt(v * 16383.0f) : juce::roundToInt(v * 127.0f);
        // 0.9.212 THE ENDS OF ITS TRAVEL: while they are learned, what it sends at the least and at the most is noted
        // (finishEndsLearning takes them once it rests); else its travel between the two ends is the whole way
        if (value.learningEnds)
        {
            value.seenLow = juce::jmin(value.seenLow, v);
            value.seenHigh = juce::jmax(value.seenHigh, v);
            value.endsMovedMs = juce::Time::getMillisecondCounterHiRes();
        }
        else if (value.high - value.low >= 0.03f) v = juce::jlimit(0.0f, 1.0f, (v - value.low) / (value.high - value.low));
        if (value.inverse) v = 1.0f - v;   // 0.9.189: a pedal that sends 127 when closed
        value.raw = v;                      // 0.9.193: the window's knob follows the hardware at once, whatever it moves
        value.movedMs = juce::Time::getMillisecondCounterHiRes();
        auto move = [this](const juce::String& item, int division, const juce::String& target, float to)
        {
            if (item == "crescendo") owner.applyMidiSliderValue("slider:crescendo", to);
            else if (item == "swell") owner.setExpressionTarget(juce::jlimit(0, SamplerEngine::maxManuals - 1, division), to);
            else if (item == "master") owner.applyMidiSliderValue("slider:global:master", to);
            else if (item == "target" && target.isNotEmpty()) owner.applyMidiSliderValue(target, to);   // any slider that MIDI can move
        };
        move(value.item, value.division, value.target, v);
        for (auto& purpose : value.also) move(purpose.item, purpose.division, purpose.target, v);   // 0.9.212: what it moves besides
        MidiPanel::monitor().setEffect(sequence, value.learningEnds ? juce::String("its travel is being learned")
                                                 : value.item == "nothing" && value.also.empty() ? juce::String("a continuous controller that moves nothing yet")
                                                 : valueName(value) + " " + juce::String(juce::roundToInt(v * 100.0f)) + " %"
                                                   + (value.also.empty() ? juce::String() : " (+" + juce::String((int) value.also.size()) + ")"));
    }

    // 0.9.212 "Learn its ends": the controller is moved fully both ways; two seconds after it rests what it sent at the
    // least and at the most are its ends. Nothing moved for half a minute, or hardly any travel: nothing is changed.
    void beginEndsLearning(int panelIndex, int index)
    {
        if (panelIndex < 0 || panelIndex >= (int) panels.size() || index < 0 || index >= (int) panels[(size_t) panelIndex].values.size()) return;
        auto& value = panels[(size_t) panelIndex].values[(size_t) index];
        value.learningEnds = true;
        value.seenLow = 1.0f; value.seenHigh = 0.0f;
        value.endsMovedMs = 0.0;
        value.endsBegunMs = juce::Time::getMillisecondCounterHiRes();
        endsLearningAny = true;
        ++version;
        CrashHandler::note("MIDI hardware \"" + panels[(size_t) panelIndex].name + "\": the ends of the controller " + value.in.text() + " are being learned");
    }

    void setEnds(int panelIndex, int index, float low, float high)
    {
        if (panelIndex < 0 || panelIndex >= (int) panels.size() || index < 0 || index >= (int) panels[(size_t) panelIndex].values.size()) return;
        auto& value = panels[(size_t) panelIndex].values[(size_t) index];
        value.learningEnds = false;
        value.low = juce::jlimit(0.0f, 1.0f, low); value.high = juce::jlimit(0.0f, 1.0f, high);
        if (value.high - value.low < 0.03f) { value.low = 0.0f; value.high = 1.0f; }
        CrashHandler::note("MIDI hardware \"" + panels[(size_t) panelIndex].name + "\": the controller " + value.in.text() + " travels " + value.endsText() + " (of 0-127)");
        changed();
    }

    void finishEndsLearning(double now)
    {
        if (!endsLearningAny) return;
        bool any = false;
        for (int p = 0; p < (int) panels.size(); ++p)
            for (int i = 0; i < (int) panels[(size_t) p].values.size(); ++i)
            {
                auto& value = panels[(size_t) p].values[(size_t) i];
                if (!value.learningEnds) continue;
                if (value.endsMovedMs > 0.0 && now - value.endsMovedMs >= 2000.0)
                {
                    if (value.seenHigh - value.seenLow >= 0.2f)
                    {
                        setEnds(p, i, value.seenLow, value.seenHigh);
                        lastLearned = "The controller " + value.in.text() + " travels " + value.endsText() + " of 0-127.";
                    }
                    else
                    {
                        value.learningEnds = false;
                        lastLearned = "The controller " + value.in.text() + " was hardly moved - its ends stay as they were.";
                        CrashHandler::note("MIDI hardware: the ends of " + value.in.text() + " not learned (it travelled " + juce::String(juce::roundToInt(value.seenLow * 127.0f)) + "-"
                                           + juce::String(juce::roundToInt(value.seenHigh * 127.0f)) + ")");
                        ++version;
                    }
                }
                else if (value.endsMovedMs <= 0.0 && now - value.endsBegunMs >= 30000.0)
                {
                    value.learningEnds = false;
                    lastLearned = "The controller " + value.in.text() + " was not moved - its ends stay as they were.";
                    ++version;
                }
                else any = true;
            }
        endsLearningAny = any;
    }
    bool endsLearningAny = false;

    void learned(int panelIndex, const MidiPanel::Event& event, juce::uint64 sequence)
    {
        int position = -1;
        bool inARow = false;
        {
            const juce::ScopedLock lock(inputLock);
            if (learningPanel != panelIndex) return;
            position = learningPosition; inARow = learningInARow;
        }
        if (panelIndex < 0 || panelIndex >= (int) panels.size()) return;
        auto& panel = panels[(size_t) panelIndex];
        const Msg m = event.message();
        if (position >= 0 && event.kind == Msg::cc && event.told < 0)
        {
            // 0.9.223: the message of a switch told by its value - that switch, not a new plain one of the same controller
            const int told = switchToldBy(panel, event.channel, event.number, event.value);
            if (told >= 0)
            {
                lastLearned = panel.positions[(size_t) told].in.text() + " is switch " + juce::String(told + 1) + " already";
                MidiPanel::monitor().setEffect(sequence, "learning: this one is switch " + juce::String(told + 1) + " already");
                ++version;
                return;
            }
        }
        if (position < 0)
        {
            // 0.9.166 a pedal, a fader or a knob taught to a value (position = -1 - the value's index): what it sends
            // moves the value; a value that is shown nowhere yet is sent back by the same message (a motor fader)
            const int index = -1 - position;
            if (index < (int) panel.values.size() && (m.kind == Msg::cc || m.kind == Msg::nrpn || m.kind == Msg::bend || m.kind == Msg::pressure))
            {
                auto& value = panel.values[(size_t) index];
                if (value.out.kind == Msg::none || value.out == value.in) value.out = m;
                value.in = m;
                lastLearned = "Moved by " + m.text();
                MidiPanel::monitor().setEffect(sequence, "learned: it moves a value");
            }
            endLearning();
            save();
            rebuildInputMap();
            ++version;
            return;
        }
        // 0.9.189: the note of a live key of a keyboard is no switch - said, never learned
        const int keyboard = m.kind == Msg::note ? keyboardPlaying(panel.inIdentifier, m.channel, m.number) : -1;
        if (keyboard >= 0)
        {
            lastLearned = "NOT learned: note " + juce::String(m.number) + " is a key of the keyboard of " + MidiPanel::divisionNumeral(keyboard)
                        + " - the cure: another MIDI channel for the switches (the best), another note, or a narrower compass of that keyboard.";
            MidiPanel::monitor().setEffect(sequence, "not learned: a key of " + MidiPanel::divisionNumeral(keyboard));
            ++version;
            return;
        }
        if (position >= learnAddBase)
        {
            // "Learn in a row" of a group: every press adds a switch to it
            const int group = juce::jlimit(0, (int) panel.groups.size() - 1, position - learnAddBase);
            int place = 0;
            for (int i = 0; i < (int) panel.positions.size(); ++i)
            {
                if (panel.positions[(size_t) i].in == m)
                {
                    lastLearned = m.text() + " is switch " + juce::String(i + 1) + " already";
                    MidiPanel::monitor().setEffect(sequence, "learning: this one is switch " + juce::String(i + 1) + " already");
                    ++version;
                    return;
                }
                if (panel.positions[(size_t) i].group == group) ++place;
            }
            Position added;
            added.group = group;
            added.in = added.out = m;
            if (m.toldByValue() || m.kind == Msg::pc) added.out = Msg();   // 0.9.223: nothing is sent back to such a console unless the user writes it (0.9.228: nor a program change)
            added.momentary = panel.groups[(size_t) group].momentary;
            added.role = roleInGroup(panel, group, place);
            {
                // 0.9.193: a further numbered button goes on after the card's highest number (buttons 5 to 9 get a 10)
                const auto kind = added.role.startsWith("piston:") ? juce::String("piston:") : added.role.startsWith("dpiston:") ? added.role.upToLastOccurrenceOf(":", true, false) : juce::String();
                int highest = -1;
                if (kind.isNotEmpty())
                    for (auto& q : panel.positions) if (q.group == group && q.role.startsWith(kind)) highest = juce::jmax(highest, q.role.getTrailingIntValue());
                if (highest >= 0) added.role = kind + juce::String(highest + 1);
                if (added.role == "own") added.role = "free:all";
            }
            appendPosition(panel, added);
            lastLearned = "\"" + panel.groups[(size_t) group].name + "\" switch " + juce::String(place + 1) + ": " + m.text();
            MidiPanel::monitor().setEffect(sequence, "learned as a new switch of \"" + panel.groups[(size_t) group].name + "\"");
            save();
            rebuildInputMap();
            ++version;
            return;
        }
        if (position >= (int) panel.positions.size()) { endLearning(); ++version; return; }
        for (int i = 0; i < position; ++i)
            if (inARow && panel.positions[(size_t) i].in == m) { MidiPanel::monitor().setEffect(sequence, "learning: this one is position " + juce::String(i + 1) + " already"); return; }
        auto& target = panel.positions[(size_t) position];
        const bool same = target.out == target.in || target.out.kind == Msg::none;
        target.in = m;
        if (same) target.out = m.toldByValue() || m.kind == Msg::pc ? Msg() : m;   // Hauptwerk's rule: the lamp follows what the switch sends (0.9.223: nothing back to a switch told by its value)
        if (target.isGap())                       // 0.9.192: a free place of a card got its switch - it is what the card holds
        {
            int place = 0;
            for (int i = 0; i < position; ++i) if (panel.positions[(size_t) i].group == target.group) ++place;
            target.role = roleInGroup(panel, target.group, place);
            if (target.role == "own") target.role = "free:all";
            target.momentary = panel.groups[(size_t) juce::jlimit(0, (int) panel.groups.size() - 1, target.group)].momentary;
        }
        lastLearned = "Position " + juce::String(position + 1) + ": " + m.text();
        MidiPanel::monitor().setEffect(sequence, "learned as position " + juce::String(position + 1));
        {
            const juce::ScopedLock lock(inputLock);
            if (inARow && position + 1 < (int) panel.positions.size()) learningPosition = position + 1;
            else learningPanel = -1;
        }
        save();
        rebuildInputMap();
        ++version;
    }

    //==========================================================================
    // the MIDI thread's side
    // state: -1 = on / off as the message's value says; 1 / 0 = a switch told by its value going on / off (0.9.223)
    struct InputHit { int panel = 0, index = 0; bool value = false; int state = -1; };

    // 0.9.223 A SWITCH TOLD BY ITS VALUE is found by what follows its learn: a controller was learned as a switch a
    // moment ago (`partnerWait`, under inputLock) - when the next controller message of that input and channel is
    // another controller with the same value, the learned switch becomes "cc <channel> <number>=<value>/<that one>".
    // Values 1 to 126 only: 127 and 0 are what ordinary buttons send, two of them in a row are two buttons.
    struct PartnerWait { juce::String identifier; int channel = 0, number = -1, value = -1; double untilMs = 0.0; };
    PartnerWait partnerWait, lowPress;   // lowPress: a press under 64 seen while a switch is learned in the window

public:
    // MIDI thread (a right-click learn took this controller message) or message thread
    void expectPartner(const juce::String& identifier, int channel, int number, int value)
    {
        if (value < 1 || value > 126 || identifier.isEmpty()) return;
        const juce::ScopedLock lock(inputLock);
        partnerWait = { identifier, channel, number, value, juce::Time::getMillisecondCounterHiRes() + 30000.0 };
    }
private:

    // message thread: the "off" controller of the switch learned a moment ago came
    void partnerLearned(const PartnerWait& learnt, int offNumber, juce::uint64 sequence)
    {
        for (int pass = 0; pass < 2; ++pass)
            for (auto& panel : panels)
            {
                if (panel.inIdentifier != (pass == 0 ? learnt.identifier : juce::String("*"))) continue;
                for (int i = 0; i < (int) panel.positions.size(); ++i)
                {
                    auto& position = panel.positions[(size_t) i];
                    if (position.in.kind != Msg::cc || position.in.toldByValue() || position.in.channel != learnt.channel || position.in.number != learnt.number) continue;
                    const auto where = "switch " + juce::String(i + 1) + " of \"" + panel.name + "\"";
                    if (learnt.value < 64 && position.sawOn)
                    {
                        // it has worked as an ordinary button in this session: a knob or a pad that sends many values - left alone
                        CrashHandler::note("MIDI hardware: " + where + " (" + position.in.text() + ") was pressed as an ordinary button before - not taken for a switch told by its value");
                        return;
                    }
                    const bool ledFollowed = position.out == position.in;
                    position.in.value = learnt.value;
                    position.in.off = offNumber;
                    if (ledFollowed) position.out = Msg();   // nothing is sent back: on such a console the same controller with another value is another tab
                    position.lastPressed = 0;
                    save();
                    rebuildInputMap();
                    ++version;
                    const juce::String text = where + " sends controller " + juce::String(learnt.number) + " when it goes on and controller " + juce::String(offNumber)
                        + " when it goes off, with its own number " + juce::String(learnt.value) + " as the value - it is learned so (" + position.in.text() + "). No LED message is sent back to it.";
                    CrashHandler::note("MIDI hardware: " + text);
                    owner.noteMessage("MIDI hardware", text);
                    MidiPanel::monitor().setEffect(sequence, "learned as the \"off\" message of " + where);
                    return;
                }
            }
        CrashHandler::note("MIDI hardware: controller " + juce::String(offNumber) + " = " + juce::String(learnt.value) + " followed the learn of controller "
            + juce::String(learnt.number) + " = " + juce::String(learnt.value) + ", but no switch of MIDI hardware was made by that learn - nothing changed");
    }

    // a switch told by its value that this controller message belongs to (its "on" or its "off"), -1 = none
    static int switchToldBy(const Panel& panel, int channel, int number, int value)
    {
        for (int i = 0; i < (int) panel.positions.size(); ++i)
        {
            const auto& in = panel.positions[(size_t) i].in;
            if (in.toldByValue() && in.channel == channel && in.value == value && (in.number == number || in.off == number)) return i;
        }
        return -1;
    }

    void rebuildInputMap()
    {
        std::map<juce::String, std::multimap<juce::int64, InputHit>> fresh;
        std::vector<juce::String> identifiers;
        for (int p = 0; p < (int) panels.size(); ++p)
        {
            auto& panel = panels[(size_t) p];
            identifiers.push_back(panel.inIdentifier);
            if (panel.inIdentifier.isEmpty()) continue;
            auto& map = fresh[panel.inIdentifier];
            for (int i = 0; i < (int) panel.positions.size(); ++i)
            {
                const auto& in = panel.positions[(size_t) i].in;
                if (in.kind == Msg::none) continue;
                map.insert({ in.key(), InputHit{ p, i, false, in.toldByValue() ? 1 : -1 } });
                if (in.toldByValue() && in.off >= 0) map.insert({ in.offKey(), InputHit{ p, i, false, 0 } });
            }
            for (int i = 0; i < (int) panel.values.size(); ++i)
                if (panel.values[(size_t) i].in.kind != Msg::none) map.insert({ panel.values[(size_t) i].in.key(), InputHit{ p, i, true } });
        }
        const juce::ScopedLock lock(inputLock);
        inputMap.swap(fresh);
        inputPanelIdentifiers.swap(identifiers);
    }

    // Puts the control changes of an NRPN together (under inputLock). False: nothing whole yet (result 3) or not a channel message.
    bool assemble(const juce::String& identifier, const juce::MidiMessage& m, MidiPanel::Event& event, int& result)
    {
        const int channel = m.getChannel();
        if (channel < 1 || channel > 16) return false;
        event.channel = channel;
        if (m.isNoteOn()) { event.kind = Msg::note; event.number = m.getNoteNumber(); event.value = 127; return true; }
        if (m.isNoteOff()) { event.kind = Msg::note; event.number = m.getNoteNumber(); event.value = 0; return true; }
        if (m.isProgramChange()) { event.kind = Msg::pc; event.number = m.getProgramChangeNumber(); event.value = 127; return true; }
        // 0.9.193: a pitch wheel and the channel's aftertouch move a continuous controller too (never a switch)
        if (m.isPitchWheel()) { event.kind = Msg::bend; event.number = 0; event.wide = juce::jlimit(0, 16383, m.getPitchWheelValue()); event.value = event.wide >> 7; return true; }
        if (m.isChannelPressure()) { event.kind = Msg::pressure; event.number = 0; event.value = m.getChannelPressureValue(); return true; }
        if (!m.isController()) return false;
        auto& s = nrpnStates[identifier][(size_t) (channel - 1)];
        const int n = m.getControllerNumber(), v = m.getControllerValue();
        if (n == 99) { s.high = v; s.selected = true; result = 3; return false; }
        if (n == 98) { s.low = v; s.selected = true; result = 3; return false; }
        if (n == 101 || n == 100) { s.selected = false; return false; }
        if (n == 6 && s.selected) { s.value = v; event.kind = Msg::nrpn; event.number = (s.high << 7) | s.low; event.value = v; return true; }
        if (n == 38 && s.selected)
        {
            // the low part of a value: a switch has had its state from the high part already (Hauptwerk repeats it here);
            // a continuous value gets its fourteen bits
            event.kind = Msg::nrpn; event.number = (s.high << 7) | s.low; event.value = s.value; event.wide = (s.value << 7) | v;
            bool wanted = false;
            for (int pass = 0; pass < 2; ++pass)   // 0.9.220: the cards of this input and those on "Any device"
            {
                const auto found = inputMap.find(pass == 0 ? identifier : juce::String("*"));
                if (found == inputMap.end()) continue;
                const juce::int64 key = ((juce::int64) Msg::nrpn << 24) | ((juce::int64) channel << 16) | event.number;
                const auto range = found->second.equal_range(key);
                for (auto it = range.first; it != range.second; ++it) wanted = wanted || it->second.value;
            }
            if (!wanted) { event.kind = Msg::none; result = 3; return false; }
            return true;
        }
        event.kind = Msg::cc; event.number = n; event.value = v;
        return true;
    }

    struct NrpnState { int high = 0, low = 0, value = 0; bool selected = false; };
    struct TestAct { double atMs = 0.0; juce::StringArray fields; bool done = false; };
    std::vector<TestAct> testActs;
    juce::StringArray testInputs;

    void runTestAct(const juce::StringArray& f)
    {
        // 0.9.167: "<s>|learnbutton|<target>" = right-click > MIDI learn of that target (the next press teaches it; as
        // the menu's own learn: every press flips it), "<s>|leds|0" = what the taught buttons' LEDs were last sent
        if (f[1] == "learnbutton")
        {
            const juce::ScopedLock lock(owner.midiButtonBindingLock);
            owner.pendingButtonLearnTarget = f[2];
            owner.pendingButtonLearnToggle = true;
            owner.pendingButtonLearnContinuous = false;
            CrashHandler::note("ORGAN_TEST_MIDI_PANEL learnbutton: the next press teaches " + f[2]);
            return;
        }
        // 0.9.220 what operates a thing: "<s>|fakeinput|<name>" (a MIDI input that exists for the tests alone),
        // "<s>|from|<input name>|<hex bytes>" (a message as if it came from that input - the whole way in),
        // "<s>|learnkey|<division>" (the keyboard symbol's MIDI Learn), "<s>|learn|<target>|<0 on-off / 1 flips / 2 continuous>",
        // "<s>|learnswell|<division>" (one more pedal), "<s>|sources|<target>" (the lines of its list),
        // "<s>|unsource|<target>|<line 1-based>" (a click on a line), "<s>|anykeyboard|<keyboard card 1-based>" (its MIDI in:
        // Any device), "<s>|kbstate|0" (every division's keyboards, the keys held and the voices sounding)
        if (f[1] == "fakeinput")
        {
            testInputs.addIfNotAlreadyThere(f[2]);
            devicesChanged();
            CrashHandler::note("ORGAN_TEST_MIDI_PANEL fakeinput: " + testInputs.joinIntoString(", "));
            return;
        }
        if (f[1] == "from")
        {
            auto identifier = identifierOfInput(f[2]);
            if (identifier.isEmpty()) identifier = "test:" + f[2];
            juce::MemoryBlock bytes;
            bytes.loadFromHexString(f[3]);
            if (bytes.getSize() >= 1) owner.handleMidiFrom(identifier, juce::MidiMessage(bytes.getData(), (int) bytes.getSize()));
            return;
        }
        if (f[1] == "learnkey") { owner.beginKeyboardLearn(f[2].getIntValue()); CrashHandler::note("ORGAN_TEST_MIDI_PANEL learnkey " + f[2]); return; }
        if (f[1] == "learn") { owner.beginMidiLearn(f[2], f[3].getIntValue() == 1, f[3].getIntValue() == 2); CrashHandler::note("ORGAN_TEST_MIDI_PANEL learn " + f[2] + " " + f[3]); return; }
        if (f[1] == "learnswell") { owner.beginFurtherSwellLearn(f[2].getIntValue()); CrashHandler::note("ORGAN_TEST_MIDI_PANEL learnswell " + f[2]); return; }
        if (f[1] == "sources" || f[1] == "unsource")
        {
            const auto lines = owner.midiSourcesOf(f[2]);
            if (f[1] == "unsource")
            {
                const int index = f[3].getIntValue() - 1;
                if (index >= 0 && index < (int) lines.size()) owner.removeMidiSource(f[2], lines[(size_t) index]);
                return;
            }
            juce::String text = "ORGAN_TEST_MIDI_PANEL sources of " + f[2] + " (" + juce::String((int) lines.size()) + "):";
            for (auto& line : lines) text << "  [" << line.text.replace("\n", " ") << " | where " << line.where << " kind " << line.kind << "]";
            CrashHandler::note(text);
            return;
        }
        if (f[1] == "anykeyboard") { setKeyboardInput(f[2].getIntValue() - 1, anyDeviceName()); return; }
        // 0.9.223: "<s>|layout|store|<n, 1-based; one past the last = a new one>", "<s>|layout|recall|<n>", "<s>|layout|remove|<n>",
        // "<s>|layout|state" (every layout, which holds now), "<s>|setkeyboard|<division>|<input name>|<channel>" (that
        // keyboard alone plays the division), "<s>|told|<panel>" (every switch of the device with what it listens to and its LED)
        if (f[1] == "layout")
        {
            if (f[2] == "store") owner.storeKeyboardLayout(f[3].getIntValue() - 1);
            else if (f[2] == "recall") owner.recallKeyboardLayout(f[3].getIntValue() - 1);
            else if (f[2] == "remove") owner.removeKeyboardLayout(f[3].getIntValue() - 1);
            juce::String text = "ORGAN_TEST_MIDI_PANEL layouts (" + juce::String((int) owner.keyboardLayouts.size()) + "):";
            for (int i = 0; i < (int) owner.keyboardLayouts.size(); ++i)
            {
                text << "  [" << (i + 1) << (owner.keyboardLayoutHoldsNow(i) ? " HOLDS NOW:" : ":");
                for (int d = 0; d < (int) owner.keyboardLayouts[(size_t) i].divisions.size(); ++d)
                {
                    text << " " << MidiPanel::divisionNumeral(d) << "=";
                    for (auto& source : owner.keyboardLayouts[(size_t) i].divisions[(size_t) d]) text << inputNameOf(source.identifier) << "/" << source.channel << ",";
                }
                text << "]";
            }
            CrashHandler::note(text);
            return;
        }
        if (f[1] == "setkeyboard")
        {
            const int d = juce::jlimit(0, SamplerEngine::maxManuals - 1, f[2].getIntValue());
            auto identifier = identifierOfInput(f[3]);
            if (identifier.isEmpty()) identifier = "test:" + f[3];
            owner.manualConfigs[(size_t) d].clearKeyboards();
            owner.manualConfigs[(size_t) d].addKeyboard(identifier, f[4].getIntValue());
            owner.divisionKeyboardsChanged(d);
            return;
        }
        if (f[1] == "told")
        {
            const int p = f[2].getIntValue();
            if (p < 0 || p >= (int) panels.size()) return;
            juce::String text = "ORGAN_TEST_MIDI_PANEL switches of \"" + panels[(size_t) p].name + "\":";
            for (auto& q : panels[(size_t) p].positions) text << "  [in " << q.in.text() << " | LED " << q.out.text() << " | " << q.role << (q.momentary ? " | flips" : "") << "]";
            CrashHandler::note(text + "   Set " + (owner.combinationSetButton.getToggleState() ? "ON" : "off"));
            return;
        }
        if (f[1] == "kbstate")
        {
            juce::String text = "ORGAN_TEST_MIDI_PANEL kbstate:";
            for (int d = 0; d <= owner.manualCount && d < SamplerEngine::maxManuals; ++d)
            {
                text << "  " << MidiPanel::divisionNumeral(d) << " [" << owner.playedByText(d) << "] held";
                const juce::ScopedLock lock(owner.couplerLock);
                for (auto& held : owner.physicallyHeldNotes[(size_t) d]) text << " " << held.first;
            }
            text << "   cards:";
            for (int k = 0; k < (int) keyboards.size(); ++k)
            {
                text << " [" << keyboards[(size_t) k].name << " " << keyboards[(size_t) k].inName << " ch " << keyboards[(size_t) k].channel << " plays";
                for (int d = 0; d <= owner.manualCount; ++d) if (keyboardPlays(k, d)) text << " " << d;
                text << "]";
            }
            text << "   voices " << owner.engine.getCurrentPolyphony();
            CrashHandler::note(text);
            return;
        }
        if (f[1] == "leds")
        {
            juce::String state = "ORGAN_TEST_MIDI_PANEL leds:";
            for (auto& sent : learnedSent) state << " " << sent.first.fromFirstOccurrenceOf("|", false, false) << "=" << sent.second;
            CrashHandler::note(state);
            return;
        }
        // 0.9.189: "<s>|learnkeyboard|<division>" (MIDI hardware > Keyboards > Learn: the next two keys), "<s>|addgroup|<name>|<role>",
        // "<s>|learngroup|<group>" (its "Learn in a row": every press adds a switch), "<s>|endlearn|0", "<s>|signal|<1 on / 0 off>"
        // ("Send ON / OFF now"), "<s>|numbers|0" ("Show the numbers on every display"), "<s>|groups|0" (every group with its
        // switches: message = what it holds, "(passes)" when it takes no message, "(KEY)" when a keyboard plays its note)
        if (f[1] == "learnkeyboard") { beginKeyboardLearning(f[2].getIntValue()); CrashHandler::note("ORGAN_TEST_MIDI_PANEL learnkeyboard " + f[2]); return; }
        // 0.9.192 the console canvas: "<s>|canvas|mode|<0-2>", "<s>|canvas|draw|<x>|<y>|<in a row>|<rows>" (a card drawn: it waits
        // for its first press), "<s>|canvas|value|<x>|<y>" (a pedal / roller / fader: it waits for a move), "<s>|canvas|display|
        // <device>|<x>|<y>", "<s>|canvas|signal|<device>|<x>|<y>", "<s>|canvas|stop" (learning ends), "<s>|canvas|state";
        // "<s>|adddevice|<kind 0-4>", "<s>|placething|<device>|<switch>|<device>|<switch>|<0 / 1 as well>" (1-based switches),
        // "<s>|moveswitch|<device>|<switch>|<card>|<before switch, 0 = at its end>", "<s>|devices|0" (every device with its cards)
        if (f[1] == "canvas") { if (canvasTestAct) canvasTestAct(f); else CrashHandler::note("ORGAN_TEST_MIDI_PANEL canvas: the window is not open"); return; }
        if (f[1] == "adddevice") { addDevice(f[2].getIntValue()); return; }
        if (f[1] == "placething") { placeThing(f[2].getIntValue(), f[3].getIntValue() - 1, f[4].getIntValue(), f[5].getIntValue() - 1, f[6].getIntValue() != 0); return; }
        if (f[1] == "moveswitch")
        {
            const int p = f[2].getIntValue();
            if (p >= 0 && p < (int) panels.size()) movePosition(panels[(size_t) p], f[3].getIntValue() - 1, f[4].getIntValue(), f[5].getIntValue() - 1);
            return;
        }
        if (f[1] == "devices")
        {
            for (int p = 0; p < (int) panels.size(); ++p)
            {
                auto& panel = panels[(size_t) p];
                juce::String text = "ORGAN_TEST_MIDI_PANEL device " + juce::String(p) + " \"" + panel.name + "\" in \"" + panel.inName + "\" out \"" + panel.outName + "\" LEDs " + juce::String(panel.lamps)
                                  + ", " + juce::String((int) panel.values.size()) + " value(s), " + juce::String((int) panel.displays.size()) + " display(s), " + juce::String((int) panel.signals.size()) + " signal(s):";
                for (int g = 0; g < (int) panel.groups.size(); ++g)
                {
                    text << " [" << panel.groups[(size_t) g].name << " holds " << panel.groups[(size_t) g].role << " at " << panel.groups[(size_t) g].x << "," << panel.groups[(size_t) g].y
                         << " in a row " << panel.groups[(size_t) g].columns << ":";
                    for (int i = 0; i < (int) panel.positions.size(); ++i)
                    {
                        if (panel.positions[(size_t) i].group != g) continue;
                        const auto shown = shownAt(panel, i);
                        text << " " << (i + 1) << "=" << panel.positions[(size_t) i].in.text() << "/" << (panel.positions[(size_t) i].isGap() ? juce::String("gap") : shown.caption) << (shown.on ? "*" : "");
                        if (text.length() > 3000) break;
                    }
                    text << "]";
                }
                CrashHandler::note(text.substring(0, 3400));
            }
            return;
        }
        if (panels.empty()) return;
        auto& panel = panels.front();
        const auto act = f[1];
        if (act == "groups")
        {
            layout(panel);
            updateTakes(0);
            juce::String text = "ORGAN_TEST_MIDI_PANEL groups:";
            for (int g = 0; g < (int) panel.groups.size(); ++g)
            {
                text << " [" << panel.groups[(size_t) g].name << " | " << panel.groups[(size_t) g].role << (panel.groups[(size_t) g].momentary ? " | flips" : "") << ":";
                for (int i = 0; i < (int) panel.positions.size(); ++i)
                {
                    const auto& q = panel.positions[(size_t) i];
                    if (q.group != g) continue;
                    const auto* item = itemOf(panel.content[(size_t) i]);
                    text << "  " << q.in.text() << " = " << (item != nullptr ? item->caption + (item->on ? "*" : "") : q.isFree() ? juce::String("-") : q.role)
                         << (q.momentary ? " flips" : "") << (panel.takes[(size_t) i] != 0 ? "" : " (passes)") << (panel.clash[(size_t) i] > 0 ? " (KEY)" : "");
                }
                text << "]";
            }
            CrashHandler::note(text + "   last learned: " + lastLearned + "   last changed: " + lastChanged + "   swell moved: " + lastSwell);
            return;
        }
        // 0.9.212: "<s>|ends|<controller 1-based>|learn" ("Learn its ends"), "<s>|ends|<controller>|<low>|<high>" (0-127),
        // "<s>|also|<switch 1-based>|<MIDI target>" (a further thing on the switch, or taken away), "<s>|values|0" (every
        // controller: what it moves, its ends, what it said last), "<s>|temperament|<+1 / -1>" (the Temperaments window's steps)
        if (act == "ends")
        {
            if (f[3] == "learn") beginEndsLearning(0, f[2].getIntValue() - 1);
            else setEnds(0, f[2].getIntValue() - 1, (float) f[3].getIntValue() / 127.0f, (float) f[4].getIntValue() / 127.0f);
            return;
        }
        if (act == "also") { toggleAlso(panel, f[2].getIntValue() - 1, f[3]); return; }
        if (act == "temperament") { owner.stepTemperament(f[2].getIntValue()); return; }
        if (act == "values")
        {
            juce::String text = "ORGAN_TEST_MIDI_PANEL values:";
            for (auto& value : panel.values)
            {
                text << "  [" << value.in.text() << " moves " << valueName(value);
                for (auto& purpose : value.also) text << " + " << purpose.item << (purpose.item == "swell" ? " " + juce::String(purpose.division) : juce::String());
                text << ", travels " << value.endsText() << (value.learningEnds ? " (LEARNING)" : "") << ", said " << juce::String(value.raw, 3) << "]";
            }
            for (int i = 0; i < (int) panel.positions.size(); ++i)
                if (!panel.positions[(size_t) i].also.isEmpty()) text << "  switch " << (i + 1) << " also: " << panel.positions[(size_t) i].also.joinIntoString(", ");
            for (auto& signal : panel.signals) text << "  signal " << signal.name << " (" << signal.when << ") " << (markState(signal.when) ? "ON" : "off");
            text << "   swells:";
            for (int d = 0; d <= owner.manualCount; ++d) text << " " << juce::roundToInt(owner.expressionTargetPositions[(size_t) d].load() * 100.0f);
            text << "  tremulants:";
            for (int d = 0; d <= owner.manualCount; ++d) text << (owner.manualConfigs[(size_t) d].tremulantEnabled ? " on" : " off");
            for (auto& item : items) if (item.kind == 0 && item.on) text << "  [" << item.caption << " on]";
            text << "  crescendo " << juce::roundToInt(owner.crescendoPosition * 100.0f) << "  temperament " << owner.selectedTemperamentName << "   last learned: " << lastLearned;
            CrashHandler::note(text);
            return;
        }
        if (act == "addgroup") { addGroup(panel, f[2], f[3]); return; }
        if (act == "learngroup") { beginLearningGroup(0, f[2].getIntValue()); return; }
        if (act == "endlearn") { endLearning(); return; }
        if (act == "signal") { sendSignalNow(panel, f[2].getIntValue() != 0); return; }
        if (act == "numbers") { showDisplayNumbers(panel); return; }
        if (act == "swap") swapContents(panel, f[2].getIntValue() - 1, f[3].getIntValue() - 1);
        else if (act == "put") setContent(panel, f[2].getIntValue() - 1, f[3]);
        else if (act == "page") turnPage(panel, f[2].getIntValue());
        else if (act == "automatic") automaticOrder(panel);
        else if (act == "sendall") sendEverythingAgain();
        // 0.9.166: "<s>|colour|<function 0-11>|<colour 0-7>" (a click on a colour dot), "<s>|identify|<display 1-based>"
        // ("Show its address"), "<s>|learnvalue|<value 1-based>" (the Learn of a pedal: the next cc / nrpn teaches it)
        else if (act == "colour") { colours.ofFunction(juce::jlimit(0, 11, f[2].getIntValue())) = juce::jlimit(0, 7, f[3].getIntValue()); changed(); }
        else if (act == "identify") { const int d = f[2].getIntValue() - 1; if (d >= 0 && d < (int) panel.displays.size()) identifyDisplay(panel, panel.displays[(size_t) d]); }
        else if (act == "learnvalue") beginLearning(0, -f[2].getIntValue(), false);
        else if (act == "make")   // "<s>|make|<preset 0-5>": the panel's positions made anew as the window's "New positions" does
        {
            panel.positions.clear(); consoleOrders.clear();
            makePositions(panel, f[2].getIntValue(), 40, 0, 1, 1);
            changed();
        }
        juce::String state = "ORGAN_TEST_MIDI_PANEL " + f.joinIntoString("|", 1) + ": page " + juce::String(panel.page + 1) + " of " + juce::String(panel.pages)
            + (hasOwnOrder(panel) ? ", own order" : ", automatic order") + ";";
        layout(panel);
        for (int i = 0; i < (int) panel.positions.size() && i < 12; ++i)
            if (const auto* item = itemOf(panel.content[(size_t) i])) state << " " << (i + 1) << "=" << item->caption << (item->on ? "*" : "");
        CrashHandler::note(state);
    }

    MainComponent& owner;
    juce::File file;
    MidiPanel::Sender sender;
    std::vector<Item> items;
    juce::String lastOrgan, lastChanged;
    mutable int lastCombinationNumber = 0;
    int tickDivider = 0, meterDivider = 0;
    double secondStartMs = 0.0, readySinceMs = 0.0;
    bool ready = false, ended = false;

    // 0.9.167: the LEDs of buttons taught by MIDI learn
    juce::Array<juce::MidiDeviceInfo> outputDevices;
    std::map<juce::String, LearnedOut> learnedOuts;   // the input's identifier -> where its LEDs are
    std::map<juce::String, int> learnedSent;          // "<port>|<type> <channel> <number>" -> what its LED was last sent
    std::vector<LearnedLed> learnedLast;

    juce::CriticalSection inputLock;
    juce::int64 keysToldToRouting = -1;   // 0.9.228: keysSignature() as the MIDI routing knows it
    std::map<juce::String, std::multimap<juce::int64, InputHit>> inputMap;
    std::vector<juce::String> inputPanelIdentifiers;
    std::map<juce::String, juce::String> identifierNames;
    std::map<juce::String, std::array<NrpnState, 16>> nrpnStates;
    int learningPanel = -1, learningPosition = 0;
    bool learningInARow = false;
    std::atomic<bool> anyLearning{ false }, anyLearnsValue{ false };   // 0.9.192: the canvas waits for a message from any MIDI input
    std::function<void(const juce::String&, MidiPanel::Event)> anyLearnTaker;   // message thread
    friend class ConsoleCanvasContent;
    std::vector<std::vector<char>> inputTakes;         // per panel and position: 1 = it takes its message (under inputLock)
    size_t takesGiven = 0;                             // how many panels' flags the MIDI thread has
    double numbersUntilMs = 0.0;                       // "Show the numbers on every display" runs until then
    std::array<int, SamplerEngine::maxManuals> seenSwell = makeSeen();   // noteChanges: the values as seen last (-1 = not yet)
    int seenCrescendo = -1, seenBank = -1, seenPiston = -2;
    juce::String lastSwell;
    static std::array<int, SamplerEngine::maxManuals> makeSeen() { std::array<int, SamplerEngine::maxManuals> a; a.fill(-1); return a; }
    int keyboardLearning = -1, keyboardLearnStage = 0; // 0.9.189: a division's keyboard is learned (lowest key, then highest) - under inputLock
    std::atomic<double> echoNotedMs{ -1.0e9 };

    // 0.9.222 ONE KEYBOARD THAT THE SYSTEM LISTS AS TWO MIDI INPUTS (see sameInputGate)
    struct HeardMessage { juce::uint8 bytes[3] = { 0, 0, 0 }; int size = 0; double ms = 0.0; bool matched = false, judged = false; };
    juce::CriticalSection sameLock;
    std::map<juce::String, std::vector<HeardMessage>> heard;             // by the input's identifier, the last few messages (under sameLock)
    std::map<juce::String, juce::String> sameAsIdentifier;               // an input -> the input it is heard as (under sameLock)
    std::map<std::pair<juce::String, juce::String>, int> sameRuns;       // two inputs: how many messages in a row came from both alike (under sameLock)
    std::vector<std::pair<juce::String, juce::String>> sameInputNames;   // (heard as, the other one) by their names - saved; message thread
    std::vector<std::pair<juce::String, juce::String>> samePending;      // found (identifiers), joined at the next quiet second; message thread
    const bool sameInputsOff = juce::SystemStats::getEnvironmentVariable("ORGAN_MIDI_SAME_INPUTS", {}) == "0";

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MidiPanelHost)
};
