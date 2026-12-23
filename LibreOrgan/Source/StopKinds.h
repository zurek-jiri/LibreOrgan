#pragma once

#include <JuceHeader.h>

//==============================================================================
// 0.9.205 WHAT KIND OF STOP A NAME IS (the user: the grid laid out "podle obvyklých standardů" - the flues from the
// lowest to the highest, then the mixtures and the cornet, the reeds beyond them; the principal chorus (the
// pyramid), its mixtures and the chorus reeds in the left column, everything else in the right one; "můžeš se to
// naučit podle toho, jak se obvykle rejstříky jmenují ... nanejvýš někde budou chyby, které časem opravíme").
// A name is read word by word (letters alone, lower case, accents folded: "Prästant" = "prastant", "Flûte" =
// "flute"); a word of the lists below may stand anywhere INSIDE a word of the name ("Principalbass",
// "Trompetenregal"), never across two of them. Names lie now and then - a wrong guess is put right by a drag.
namespace StopKinds
{
    enum Kind
    {
        principal = 0,     // the principal chorus: Principal, Prestant, Montre, Octave, Quinte 2 2/3' ...
        flute,             // every other flue that is no string and no celeste (the default of an unknown name)
        string,
        celeste,
        chorusMixture,     // Mixtur, Scharf, Cymbel, Rauschquinte, Fourniture ...
        soloCompound,      // Cornet, Sesquialtera, Terzian, Carillon
        chorusReed,        // Trompete, Posaune, Bombarde, Clairon, Tuba; a Fagott of 16' and lower
        soloReed,          // Oboe, Krummhorn, Vox humana, Schalmei, Regal ...
        toy                // Zimbelstern, bells, drums, birds
    };

    // Letters by their code (never the C library: its tables know ASCII alone in the "C" locale - the 0.9.135 lesson).
    inline juce::String foldedLetter(juce::juce_wchar c)
    {
        if (c >= 'a' && c <= 'z') return juce::String::charToString(c);
        if (c >= 'A' && c <= 'Z') return juce::String::charToString((juce::juce_wchar)(c + 32));
        switch ((int)c)
        {
            case 0xC0: case 0xC1: case 0xC2: case 0xC3: case 0xC4: case 0xC5: case 0xE0: case 0xE1: case 0xE2: case 0xE3: case 0xE4: case 0xE5:
            case 0x100: case 0x101: case 0x102: case 0x103: case 0x104: case 0x105: return "a";
            case 0xC6: case 0xE6: return "ae";
            case 0xC7: case 0xE7: case 0x106: case 0x107: case 0x10C: case 0x10D: return "c";
            case 0x10E: case 0x10F: case 0x110: case 0x111: return "d";
            case 0xC8: case 0xC9: case 0xCA: case 0xCB: case 0xE8: case 0xE9: case 0xEA: case 0xEB:
            case 0x112: case 0x113: case 0x116: case 0x117: case 0x118: case 0x119: case 0x11A: case 0x11B: return "e";
            case 0xCC: case 0xCD: case 0xCE: case 0xCF: case 0xEC: case 0xED: case 0xEE: case 0xEF: case 0x12A: case 0x12B: return "i";
            case 0x139: case 0x13A: case 0x13D: case 0x13E: case 0x141: case 0x142: return "l";
            case 0xD1: case 0xF1: case 0x143: case 0x144: case 0x147: case 0x148: return "n";
            case 0xD2: case 0xD3: case 0xD4: case 0xD5: case 0xD6: case 0xD8: case 0xF2: case 0xF3: case 0xF4: case 0xF5: case 0xF6: case 0xF8:
            case 0x150: case 0x151: return "o";
            case 0x152: case 0x153: return "oe";
            case 0x154: case 0x155: case 0x158: case 0x159: return "r";
            case 0x15A: case 0x15B: case 0x15E: case 0x15F: case 0x160: case 0x161: return "s";
            case 0xDF: return "ss";
            case 0x162: case 0x163: case 0x164: case 0x165: return "t";
            case 0xD9: case 0xDA: case 0xDB: case 0xDC: case 0xF9: case 0xFA: case 0xFB: case 0xFC: case 0x16E: case 0x16F: case 0x170: case 0x171: return "u";
            case 0xDD: case 0xFD: case 0xFF: return "y";
            case 0x179: case 0x17A: case 0x17B: case 0x17C: case 0x17D: case 0x17E: return "z";
            default: return {};
        }
    }

    // The words of a name: letters alone, folded; anything else parts them.
    inline juce::StringArray wordsOf(const juce::String& name)
    {
        juce::StringArray words;
        juce::String word;
        for (auto p = name.getCharPointer(); !p.isEmpty();)
        {
            const auto letter = foldedLetter(p.getAndAdvance());
            if (letter.isNotEmpty()) word << letter;
            else if (word.isNotEmpty()) { words.add(word); word.clear(); }
        }
        if (word.isNotEmpty()) words.add(word);
        return words;
    }

    inline bool anyHolds(const juce::StringArray& words, std::initializer_list<const char*> parts)
    {
        for (const auto& word : words)
            for (const char* part : parts)
                if (word.contains(part)) return true;
        return false;
    }
    inline bool anyIs(const juce::StringArray& words, std::initializer_list<const char*> whole)
    {
        for (const auto& word : words)
            for (const char* w : whole)
                if (word == w) return true;
        return false;
    }

    // names: everything the button is called by (alias, name, folder), joined; footage: semitones against 8'
    // (16' = -12, 4' = +12) as the button shows it; pedal: the division is the pedal.
    inline Kind kindOf(const juce::String& names, int footageSemitones, bool pedal)
    {
        const auto words = wordsOf(names);
        // Toys first: "Cymbelstern" is no Cymbel, "Glockenspiel" no flue.
        if ((anyHolds(words, { "stern", "cimbelster", "cymbelster", "glock", "klok", "chime", "celesta", "nachtigal", "rossignol", "vogel", "kuckuck",
                               "cuckoo", "pauke", "tambor", "tympan", "trommel", "tubular", "campan", "zvon", "bells" })
             || anyIs(words, { "harp", "harfe", "harpe", "drum", "drums" }))
            && !anyHolds(words, { "glockenton", "glockleinton" }))
            return toy;
        // Celestes before the reeds: "Voce umana" (Italian) is an undulating principal, "Vox humana" a reed.
        if (anyHolds(words, { "celest", "coelest", "schwebung", "piffaro", "fiffaro", "bifara", "bifera", "bifra", "suavial", "angelica" })
            || anyIs(words, { "unda", "umana" }))
            return celeste;
        // Solo reeds that hold a chorus reed's word: "Clarinet" ("clarin"), "Trompetenregal".
        const bool regal = anyHolds(words, { "regal" });
        if (anyHolds(words, { "clarinet", "klarinet", "oboe", "hautbois", "hautboy", "hobo", "krummhorn", "krumhorn", "cromorne", "cromhorn", "kromhoorn",
                              "cremona", "schalme", "chalumeau", "salmaj", "dulzian", "dulciaan", "ranket", "rankett", "sordun", "zink",
                              "musette", "euphon", "physharm", "physarm", "cornopean", "baryton", "bajoncillo", "orlos", "dulzaina", "saxophon" })
            || regal
            || (anyHolds(words, { "dulcian" }) && !anyHolds(words, { "dulciana" }))
            || anyIs(words, { "humana", "humaine", "humane", "humain", "anglais", "horn", "hoorn" })
            || anyHolds(words, { "englishhorn", "englischhorn", "frenchhorn", "voxhum", "voixhum" }))
            return soloReed;
        // A Fagott / Basson: with the chorus at 16' and lower, a solo voice above.
        if (anyHolds(words, { "fagot", "basson", "bason", "bassoon" })) return footageSemitones <= -12 ? chorusReed : soloReed;
        if (anyHolds(words, { "trumpet", "trompet", "trompe", "tromba", "trombon", "trubka", "posaun", "pozoun", "puzon", "bazuin", "bombard", "clairon",
                              "clarion", "clarin", "klarin", "chamade", "ophicl", "serpent", "trombeta", "kopftromp" })
            || (anyHolds(words, { "tuba" }) && !anyHolds(words, { "tubal" })))
            return chorusReed;
        const bool cornet = anyHolds(words, { "cornet", "kornet", "corneta" });
        // The pedal "Cornet 2'" (or 4') of the Dutch and North German organs is a reed of the pedal's reed chorus.
        if (cornet && pedal && footageSemitones >= 12 && !anyHolds(words, { "mixtur" }) && !anyIs(words, { "ii", "iii", "iv", "v", "vi" })) return chorusReed;
        if (anyHolds(words, { "mixtur", "mixtuur", "mikstur", "mixture", "scharf", "scherp", "cymbel", "cimbel", "zimbel", "cymbal", "cimbal", "rausch",
                              "ruisch", "ruispijp", "fournit", "hintersatz", "acuta", "akuta", "ripieno", "progressio", "lleno", "pleinjeu", "plenum" })
            || anyIs(words, { "plein" }))
            return chorusMixture;
        if (cornet || anyHolds(words, { "sesquialter", "sexquialter", "sesquialtra", "terzian", "tertian", "terciaan", "terznone", "carillon", "glockenton", "aetherea" }))
            return soloCompound;
        // Flues that hold a principal's word: "Stopped Diapason", "Quintadena", "Octavin", "Oktavflöte", "Quintflöte".
        const bool fluteWord = anyHolds(words, { "flot", "flut", "flet", "fluit", "gedac", "gedak", "gedec", "gedek", "bourdon", "bordun", "burdon", "bordon",
                                                   "kryt", "pommer", "quintad", "quintat", "kwintad", "kvintad", "nachthorn", "gemshorn", "octavin", "nasat", "nasard",
                                                   "nazard", "nassat", "larigot", "terz", "tierce", "terts", "tercie", "septim", "piccolo", "flageol", "stopped",
                                                   "copula", "copl", "subbas", "untersatz", "sifflet", "sifflot", "siffloet", "nachthoorn", "baarpijp",
                                                   "rohr", "roer", "holpijp", "hohl" })
            || anyIs(words, { "none", "koppel" })
            || (anyHolds(words, { "flaut" }) && !anyHolds(words, { "flautado" }));
        if (!fluteWord)
        {
            if (anyHolds(words, { "princip", "prinzip", "prestant", "praestant", "prastant", "montre", "diapason", "octav", "oktav", "octaaf", "ottava",
                                  "doublet", "choral", "fifteenth", "twelfth", "nineteenth", "flautado", "decima", "vigesima", "trigesima", "sedecima" }))
                return principal;
            // A plain Quinte at a quint's footage (10 2/3', 5 1/3', 2 2/3', 1 1/3') belongs to the chorus.
            const int inOctave = ((footageSemitones % 12) + 12) % 12;
            if (anyHolds(words, { "quint", "kvint", "kwint" }) && inOctave == 7) return principal;
        }
        if (anyHolds(words, { "gamb", "viol", "cello", "salic", "saliz", "aeolin", "eolin", "fugara", "geigen", "dulciana", "contrabas", "kontrabas" }))
            return fluteWord ? flute : string;
        return flute;
    }

    // 0.9.207 (the user): a Viola or a Gamba stands in for a missing principal before a Salicional or another soft string.
    inline bool strongString(const juce::String& names)
    {
        return anyHolds(wordsOf(names), { "gamb", "viol", "cello", "geigen", "fugara", "contrabas", "kontrabas" });
    }
    // ... and an Oboe may stand in for the chorus reeds a division has not.
    inline bool oboe(const juce::String& names)
    {
        return anyHolds(wordsOf(names), { "oboe", "hautbois", "hautboy", "hobo" });
    }

    inline bool goesLeft(Kind kind) { return kind == principal || kind == chorusMixture || kind == chorusReed; }
    // The place in the one sequence "flues, compound stops, reeds, toys" (the lowest first within each).
    inline int stage(Kind kind)
    {
        switch (kind)
        {
            case principal: case flute: case string: case celeste: return 0;
            case chorusMixture: return 1;
            case soloCompound: return 2;
            case chorusReed: case soloReed: return 3;
            default: return 4;
        }
    }

    inline const char* nameOf(Kind kind)
    {
        static const char* const names[] = { "principal chorus", "flute", "string", "celeste", "chorus mixture", "solo compound stop", "chorus reed", "solo reed", "toy" };
        return names[juce::jlimit(0, 8, (int)kind)];
    }

    // Run with the kernel test: a wrong word list fails the build's check.
    inline juce::String selfCheck()
    {
        struct Case { const char* name; int footage; bool pedal; Kind expected; };
        const Case cases[] =
        {
            { "HW Principal 8'", 0, false, principal }, { "Pr\xc3\xa4stant 4", 12, false, principal }, { "Octaaf 2", 24, false, principal },
            { "Montre 16", -12, false, principal }, { "Open Diapason 8", 0, false, principal }, { "Stopped Diapason 8", 0, false, flute },
            { "Quinte 2 2/3'", 19, false, principal }, { "Quintadena 16", -12, false, flute }, { "Quintfl\xc3\xb6te 2 2/3", 19, false, flute },
            { "Rohrfl\xc3\xb6te 8", 0, false, flute }, { "Gedackt 8", 0, false, flute }, { "Bourdon 16", -12, false, flute }, { "Subbass 16", -12, true, flute },
            { "Octavbass 8", 0, true, principal }, { "Principalbass 16", -12, true, principal }, { "Choralbass 4", 12, true, principal },
            { "Nasard 2 2/3", 19, false, flute }, { "Terz 1 3/5", 28, false, flute }, { "Nachthorn 2", 24, true, flute }, { "Gemshorn 8", 0, false, flute },
            { "Viola da Gamba 8", 0, false, string }, { "Salicional 8", 0, false, string }, { "Violon 16", -12, true, string },
            { "Unda maris 8", 0, false, celeste }, { "Voix c\xc3\xa9leste 8", 0, false, celeste }, { "Voce umana 8", 0, false, celeste },
            { "Mixtur IV", 24, false, chorusMixture }, { "Scharf III", 31, false, chorusMixture }, { "Cymbel II", 36, false, chorusMixture },
            { "Rauschquinte II", 19, false, chorusMixture }, { "Plein jeu V", 24, false, chorusMixture }, { "Fourniture IV", 19, false, chorusMixture },
            { "Cornet V", 0, false, soloCompound }, { "Sesquialtera II", 19, false, soloCompound }, { "Cornet 2", 24, true, chorusReed },
            { "Trompete 8", 0, false, chorusReed }, { "Posaune 16", -12, true, chorusReed }, { "Bombarde 32", -24, true, chorusReed },
            { "Clairon 4", 12, false, chorusReed }, { "Bazuin 16", -12, true, chorusReed }, { "Tuba 8", 0, false, chorusReed }, { "Tubalfl\xc3\xb6te 8", 0, false, flute },
            { "Fagott 16", -12, false, chorusReed }, { "Basson 8", 0, false, soloReed }, { "Oboe 8", 0, false, soloReed }, { "Hautbois 8", 0, false, soloReed },
            { "Krummhorn 8", 0, false, soloReed }, { "Vox humana 8", 0, false, soloReed }, { "Dulcian 16", -12, false, soloReed },
            { "Dulciana 8", 0, false, string }, { "Clarinette 8", 0, false, soloReed }, { "Trompetenregal 8", 0, false, soloReed },
            { "Cor anglais 8", 0, false, soloReed }, { "Zimbelstern", 0, false, toy }, { "Glockenspiel", 0, false, toy }, { "Flautado 8", 0, false, principal },
            { "Fl\xc3\xbbte harmonique 8", 0, false, flute }, { "fletna 4", 12, false, flute }, { "kryt 8", 0, false, flute },
            { "Akuta IV", 31, false, chorusMixture }, { "Geig. Princip. 8", 0, false, principal }, { "QuintBas 10 2/3", -5, true, principal },
            { "Copula maior 8", 0, false, flute }, { "Contra Viol 16", -12, true, string },
            { "Roerquint 5 1/3", 7, true, flute }, { "Rohrschalmei 4", 12, false, soloReed }, { "Sexquialter II", 19, false, soloCompound }
        };
        int wrong = 0;
        juce::StringArray lines;
        for (const auto& c : cases)
        {
            const auto got = kindOf(juce::String(juce::CharPointer_UTF8(c.name)), c.footage, c.pedal);
            if (got != c.expected)
            {
                ++wrong;
                lines.add(juce::String("  ") + juce::String(juce::CharPointer_UTF8(c.name)) + ": " + nameOf(got) + ", expected " + nameOf(c.expected));
            }
        }
        return "Stop kinds by their names: " + juce::String((int)(sizeof(cases) / sizeof(cases[0]))) + " cases -> "
            + (wrong == 0 ? juce::String("OK") : juce::String(wrong) + " MISMATCH\n" + lines.joinIntoString("\n"));
    }
}
