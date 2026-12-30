/*
  ==============================================================================

    This file contains the basic startup code for a JUCE application.

  ==============================================================================
*/

#include <JuceHeader.h>
#include "MainComponent.h"
#include "CrashHandler.h"
#include "PlatformAudio.h"
#include "UIScale.h"
#include "EngineSelfTest.h"
#include "StopNames.h"
#include "StopKinds.h"
#include "PluginHost.h"
#include "CardCheck.h"

#if JUCE_MSVC
 #pragma comment(lib, "dbghelp.lib")
#endif

//==============================================================================
// 0.9.79 (#237): the start splash - a borderless window shown BEFORE the main window is built (the build takes
// seconds: the settings, the audio devices, the voice pool, the filled pipes cache - 11 s on 16 Nov 2026 with
// nothing on the screen), with every note of the start as its status line. The message loop does not run while
// the main window is built, so the splash paints itself synchronously (performAnyPendingRepaintsNow) at every
// note. Not on a Linux Wayland session: a separate window never appeared on KDE Wayland (0.8.167); the StartCover
// inside the window stays there. On a Linux X11 session (0.9.227) the splash shows the picture alone, painted once.
// 0.9.114 (the user: "stále je odlišná splash screen na windows a linux ... na linuxu jsou píšťaly krásně velké,
// ale chybí jim texty; na windows jsou píšťaly ostudně malé, ale mají pod sebou užitečné texty"): ONE picture for
// every system - the pipes large, under them the name, the version and (where the start can tell it) the status.
// The Windows / macOS splash window and the Linux cover inside the main window both paint through this.
// Everything is proportional to the area's height; an area too small for texts (the placeholder size a Wayland
// compositor maps the window at for a moment) shows the picture alone, as the Linux cover always did.
namespace StartPicture
{
    // One of the six pipe pictures of the website (Source/Splash, JPEG at 1024 px, 80 KB each), chosen anew at
    // every start (the user: "že by se i tady náhodně vybíralo, který se zrovna při startu zobrazí").
    inline juce::Image random()
    {
        struct Entry { const char* data; int size; };
        static const Entry pictures[] = {
            { BinaryData::pipes1_jpg, BinaryData::pipes1_jpgSize }, { BinaryData::pipes2_jpg, BinaryData::pipes2_jpgSize },
            { BinaryData::pipes3_jpg, BinaryData::pipes3_jpgSize }, { BinaryData::pipes4_jpg, BinaryData::pipes4_jpgSize },
            { BinaryData::pipes5_jpg, BinaryData::pipes5_jpgSize }, { BinaryData::pipes6_jpg, BinaryData::pipes6_jpgSize } };
        static const int index = juce::Random::getSystemRandom().nextInt(6);   // one picture a start: the splash and the Linux cover show the same
        const auto& chosen = pictures[index];
        auto image = juce::ImageFileFormat::loadFrom(chosen.data, (size_t)chosen.size);
        if (!image.isValid()) image = juce::ImageCache::getFromMemory(BinaryData::AppIcon_png, BinaryData::AppIcon_pngSize);   // (never expected)
        return image;
    }

    inline void paint(juce::Graphics& g, juce::Rectangle<int> area, const juce::Image& picture, const juce::String& status)
    {
        // The background is the picture's own edge colour (the pictures are dark to their corners), so its square
        // does not show; a picture with clear corners (the icon) keeps the dark grey.
        juce::Colour background(0xff1c1f24);
        if (picture.isValid() && picture.getWidth() > 16)
            if (const auto corner = picture.getPixelAt(6, 6); corner.isOpaque()) background = corner;
        g.setColour(background);
        g.fillRect(area);
        const float h = (float)area.getHeight(), w = (float)area.getWidth();
        if (h < 300.0f || w < 300.0f)
        {
            g.drawImage(picture, area.toFloat(), juce::RectanglePlacement::centred);
            return;
        }
        const float nameFont = juce::jlimit(20.0f, 46.0f, h * 0.045f), smallFont = juce::jlimit(13.0f, 24.0f, h * 0.024f);
        const float nameHeight = nameFont * 1.35f, versionHeight = smallFont * 1.5f, statusHeight = status.isNotEmpty() ? smallFont * 2.9f : 0.0f;
        const float gap = h * 0.015f, margin = h * 0.025f;
        const float texts = nameHeight + versionHeight + statusHeight;
        const float side = juce::jmin(w - 2.0f * margin, h - 2.0f * margin - gap - texts);
        float y = (float)area.getY() + (h - (side + gap + texts)) / 2.0f;
        g.drawImage(picture, juce::Rectangle<float>((float)area.getX() + (w - side) / 2.0f, y, side, side), juce::RectanglePlacement::centred);
        y += side + gap;
        const auto line = [&](float height) { const juce::Rectangle<float> r((float)area.getX() + margin, y, w - 2.0f * margin, height); y += height; return r; };
        g.setColour(juce::Colours::white);
        g.setFont(juce::FontOptions(nameFont, juce::Font::bold));
        g.drawText("LibreOrgan Sampler", line(nameHeight), juce::Justification::centred);
        g.setColour(juce::Colours::lightgrey);
        g.setFont(juce::FontOptions(smallFont));
        g.drawText(juce::String("version ") + ProjectInfo::versionString, line(versionHeight), juce::Justification::centred);
        if (status.isNotEmpty())
            g.drawFittedText(status, line(statusHeight).toNearestInt(), juce::Justification::centred, 2, 0.8f);
    }
}

struct StartSplash final : public juce::TopLevelWindow
{
    StartSplash() : juce::TopLevelWindow("LibreOrgan Sampler", true)
    {
        picture = StartPicture::random();
        setOpaque(true);
        // 0.9.114: seven tenths of the screen's height, whatever the interface size is (460 x 500 at the interface
        // scale was 345 x 375 px at 75 % - "ostudně malé píšťaly").
        juce::Rectangle<int> area(0, 0, 1920, 1080);
        if (auto* display = UIScale::startDisplay()) area = display->userArea;
        const int h = juce::jmax(420, area.getHeight() * 7 / 10), w = juce::jmin(area.getWidth() - 40, h * 82 / 100);
        setBounds(area.getCentreX() - w / 2, area.getCentreY() - h / 2, w, h);
       #if JUCE_WINDOWS
        // 0.9.227 (the user: "je tam Starting..., ale neříká, že se ptá na audio karty nebo něco dalšího"): the status
        // line never moved - since 0.9.79. A window of JUCE's Direct2D renderer paints only from the message loop
        // (its performAnyPendingRepaintsNow is empty) and no loop runs while the program is built: the first paint
        // was the only one. The software renderer paints at once when asked.
        if (auto* peer = getPeer())
            if (const int software = peer->getAvailableRenderingEngines().indexOf("Software Renderer"); software >= 0)
                peer->setCurrentRenderingEngine(software);
       #endif
       #if JUCE_LINUX
        status.clear();   // the picture, the name and the version alone (see below)
       #endif
        setVisible(true);
        toFront(false);
       #if JUCE_LINUX
        // 0.9.227 (the user: "Důležité je, aby uživatel ihned viděl, že se něco děje" - an X11 session; never on
        // Wayland, where a second window never appeared): painted ONCE. What is drawn before the window manager has
        // mapped the window is lost, and JUCE's X11 painter takes no second paint until the message loop has run
        // (it waits for the first one's completion event) - so the window is waited for (half a second at the most),
        // painted, and what was drawn is sent to the X server at once. Its status line cannot move for the same
        // reason: it has none.
        if (auto* peer = getPeer())
        {
            const auto handle = (unsigned long)(juce::pointer_sized_uint)peer->getNativeHandle();
            for (int i = 0; i < 50 && !LinuxWindowPlacement::windowViewable(handle); ++i) juce::Thread::sleep(10);
            repaint();
            peer->performAnyPendingRepaintsNow();
            peer->toFront(false);   // (ends with XSync: the picture is on the screen now)
        }
       #else
        paintNow();
       #endif
    }
   #if JUCE_LINUX
    void setStatus(const juce::String&) {}
   #else
    void setStatus(const juce::String& text) { status = text; repaint(); paintNow(); }
   #endif
    void paintNow() { if (auto* peer = getPeer()) peer->performAnyPendingRepaintsNow(); }
    void paint(juce::Graphics& g) override
    {
        StartPicture::paint(g, getLocalBounds(), picture, status);
        g.setColour(juce::Colours::darkgrey);
        g.drawRect(getLocalBounds(), 1);
    }
    juce::Image picture;
    juce::String status{ "Starting ..." };
};

class LibreOrganApplication  : public juce::JUCEApplication
{
public:
    //==============================================================================
    LibreOrganApplication() {}

    const juce::String getApplicationName() override       { return ProjectInfo::projectName; }
    const juce::String getApplicationVersion() override    { return ProjectInfo::versionString; }
    // One instance only: a second one would open the same audio devices. The
    // running instance is told (anotherInstanceStarted) and warns the user.
    // Offline modes (--selftest, --asiotest) do not open the GUI and may run alongside.
    bool moreThanOneInstanceAllowed() override
    {
        const auto commandLine = juce::JUCEApplicationBase::getCommandLineParameters();
        return commandLine.contains("--selftest") || commandLine.contains("--asiotest") || commandLine.contains("--kerneltest") || commandLine.contains("--treecheck") || PluginHost::isScanWorker(commandLine) || CardCheck::isWorker(commandLine) || PluginHost::isEditorTrial(commandLine);
    }

    //==============================================================================
    void initialise([[maybe_unused]] const juce::String& commandLine) override
    {
        // 0.9.102: the scan of ONE plug-in file in a process of its own (PluginHost.h) - before the crash handler
        // and everything else: a plug-in that crashes its scan must leave no crash report of ours, no window.
        if (PluginHost::isScanWorker(commandLine)) PluginHost::runScanWorker(commandLine);
        // 0.9.107: the trial of a plug-in's window in a process of its own - the window is up when this returns, the
        // message loop runs it and the trial's timer ends the process (no crash handler, no window of ours).
        if (PluginHost::isEditorTrial(commandLine)) { PluginHost::startEditorTrial(commandLine); return; }
        if (CardCheck::isWorker(commandLine))   // 0.9.107: "is this sound card there?" asked in a process of its own
        {
            PluginHost::helperDiesQuietly();   // a crashing driver must raise no system dialog
            CardCheck::runWorker(commandLine);
        }
        // Any fatal error writes <AppData>/LibreOrgan/CrashLogs/crash-<time>.txt (+ .dmp).
        CrashHandler::install(getApplicationName(), getApplicationVersion());
       #if JUCE_LINUX
        {
            // JACK through PipeWire, before any audio device type is created (PlatformAudio.h).
            const auto jack = preloadPipeWireJack();
            CrashHandler::note(jack.isNotEmpty() ? "JACK: PipeWire's libjack loaded from " + jack
                                                 : juce::String("JACK: no PipeWire libjack found, the system's libjack.so.0 is used"));
        }
       #endif
        // JUCE's own audio-driver diagnostics (ASIO buffer creation, resets)
        // go to CrashLogs/juce-audio.log so device problems can be traced.
        juceLog = std::make_unique<juce::FileLogger>(juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
            .getChildFile("LibreOrgan").getChildFile("CrashLogs").getChildFile("juce-audio.log"),
            "LibreOrgan Sampler " + getApplicationVersion() + " (build " __DATE__ " " __TIME__ ")", 512 * 1024);
        juce::Logger::setCurrentLogger(juceLog.get());
        if (commandLine.contains("--asiotest"))
        {
            // Driver probe: LibreOrgan.exe --asiotest "Fireface"
            const auto filter = commandLine.fromFirstOccurrenceOf("--asiotest", false, false).trim().unquoted().trim();
            const auto report = EngineSelfTest::runAsioProbe(filter);
            juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                .getChildFile("LibreOrgan").getChildFile("asiotest.txt").replaceWithText(report);
            std::fputs(report.toRawUTF8(), stdout);
            quit();
            return;
        }
        if (commandLine.contains("--kerneltest"))
        {
            // The interpolation kernels of this CPU against the scalar one, and
            // their speed (also kerneltest.txt beside the settings): the CI runs
            // it on every platform - Apple silicon included, where the NEON kernel
            // cannot be tried by hand here.
            // 0.9.209: a footage glued to a word or to the dot of an abbreviation, as a button shows it.
            const auto gluedFootages = []
            {
                const std::pair<const char*, const char*> cases[] = { { "Contra Salic.16", "Contra Salic. 16'" }, { "Geig. Princip.8", "Geig. Princip. 8'" },
                    { "Quinta3", "Quinta 2 2/3'" }, { "Quint.223", "Quint. 2 2/3'" }, { "Mixt.4", "Mixt.4" }, { "Mixtur4", "Mixtur4" },
                    { "Cymb.3", "Cymb.3" }, { "Principal 8", "Principal 8" }, { "Flauta8", "Flauta 8'" } };
                juce::StringArray wrong;
                for (const auto& [name, expected] : cases)
                    if (const auto got = SamplerEngine::ungluedFootageName(name); got != expected) wrong.add(juce::String("  ") + name + ": \"" + got + "\", expected \"" + expected + "\"");
                return "Footages glued to a name: " + juce::String((int)(sizeof(cases) / sizeof(cases[0]))) + " cases -> "
                    + (wrong.isEmpty() ? juce::String("OK") : juce::String(wrong.size()) + " MISMATCH\n" + wrong.joinIntoString("\n"));
            };
            const auto report = SamplerEngine::runKernelSelfCheck() + "\n" + StopNames::selfCheck()   // the name rule too (0.8.200)
                + "\n" + StopKinds::selfCheck()   // 0.9.205: the kinds of stops by their names
                + "\n" + gluedFootages();
            juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("LibreOrgan").getChildFile("kerneltest.txt").replaceWithText(report);
            std::fputs(report.toRawUTF8(), stdout);
            std::fflush(stdout);
            setApplicationReturnValue(report.contains("MISMATCH") ? 2 : 0);
            quit();
            return;
        }
        if (commandLine.contains("--treecheck"))
        {
            // 0.9.178 dev: LibreOrgan.exe --treecheck "<configuration.json>" - where a load would take every folder
            // tree of the configuration from (treecheck.txt beside the settings; nothing else is written). It may
            // run beside a running program.
            const juce::File configurationFile(commandLine.fromFirstOccurrenceOf("--treecheck", false, false).trim().unquoted().trim());
            const auto report = MainComponent::treeCheckReport(configurationFile);
            juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("LibreOrgan").getChildFile("treecheck.txt").replaceWithText(report);
            std::fputs(report.toRawUTF8(), stdout);
            std::fflush(stdout);
            quit();
            return;
        }
        if (commandLine.contains("--hauptwerk"))
        {
            // Development aid: LibreOrgan.exe --hauptwerk "<file>.Organ_Hauptwerk_xml" parses the
            // organ definition and prints what the import would make of it (hauptwerk.txt as well).
            const juce::File odfFile(commandLine.fromFirstOccurrenceOf("--hauptwerk", false, false).trim().unquoted().trim());
            juce::String report;
            const auto odf = HauptwerkOdf::parse(odfFile);
            report << "Hauptwerk ODF: " << odfFile.getFullPathName() << "\n" << (odf.error.isNotEmpty() ? "ERROR " + odf.error + "\n" : juce::String())
                   << "organ \"" << odf.organName << "\" by " << odf.builder << ", " << odf.location << "; supplier " << odf.supplier
                   << "; " << (odf.compacted ? "compacted" : "plain") << "; main package " << odf.mainPackageId << ", packages:";
            for (int id : odf.packageIds) report << " " << id;
            report << "\ndivisions " << (int)odf.divisions.size() << ", keyboards " << (int)odf.keyboards.size() << ", stops " << (int)odf.stops.size()
                   << ", ranks " << (int)odf.ranks.size() << ", pipe samples " << odf.sampleCount << " (encrypted " << odf.encryptedSamples << ")\n";
            for (const auto& [id, d] : odf.divisions) report << "  division " << id << ": " << d.name << "\n";
            for (const auto& k : odf.keyboards)
            {
                report << "  keyboard " << k.id << ": " << k.name << " -> division " << k.divisionId;
                if (k.divisionIds.size() > 1) { report << " (all:"; for (int id : k.divisionIds) report << " " << id; report << ")"; }
                report << ", keys " << k.lowNote << "-" << k.highNote << "\n";
            }
            int shown = 0;
            for (const auto& [id, r] : odf.ranks)
                if (shown++ < 12) report << "  rank " << id << ": " << r.name << " [" << r.perspective << (r.tremmed ? ", tremmed" : "") << (r.noise ? ", noise" : "")
                    << "] " << (int)r.pipes.size() << " pipes, folder " << r.folder.getFullPathName() << "\n";
            const auto root = HauptwerkOdf::hauptwerkRootFor(odfFile);
            const auto plan = odf.plan(root);
            report << "root " << root.getFullPathName() << "\nplan: " << (plan.error.isNotEmpty() ? "ERROR " + plan.error : juce::String("ok")) << "\n";
            for (size_t i = 0; i < plan.divisions.size(); ++i)
            {
                const auto& d = plan.divisions[i];
                report << "  [" << (int)i << "] " << d.name << " keys " << d.lowNote << "-" << d.highNote << ", " << (int)d.stops.size() << " stops";
                if (d.tremulantRateHz > 0.0f) report << ", tremulant " << juce::String(d.tremulantRateHz, 2) << " Hz";
                report << "\n";
                for (const auto& t : d.trees) report << "      tree " << t.getFullPathName() << "\n";
                // 0.9.150: the recordings with a tremulant of a stop (rows of the Stop List's second level)
                auto printTremmed = [&](const HauptwerkOdf::PlanStop& s, const char* pad)
                {
                    for (const auto& t : s.tremmed)
                    {
                        report << pad << "TREMMED by the tremulant of division " << t.tremulantDivision << " (definition's tremulant " << t.tremulantId << "):\n";
                        for (const int rankId : t.rankIds)
                            if (const auto it = odf.ranks.find(rankId); it != odf.ranks.end())
                                report << pad << "    rank " << rankId << " of " << it->second.alternateOfRankId << " " << it->second.folder.getFullPathName() << "\n";
                    }
                };
                if (d.tremulantId > 0)
                    report << "      tremulant " << d.tremulantId << " sits here, " << juce::String(d.tremulantRateHz, 2) << " Hz, target mask " << d.tremulantTargetMask << "\n";
                for (const auto& stop : d.stops)
                {
                    report << "      stop " << stop.name << " ->";
                    for (const auto& f : stop.folders) report << " " << f.getFullPathName();
                    if (stop.extensionOfStopId > 0)
                        report << " EXTENSION of stop " << stop.extensionOfStopId << " (" << (odf.stops.count(stop.extensionOfStopId) > 0 ? odf.stops.at(stop.extensionOfStopId).name : juce::String("?"))
                               << ") shift " << stop.shift;
                    if (stop.gridColumn >= 0) report << " cell " << stop.gridColumn << "," << stop.gridRow;
                    if (const auto p = odf.stopPositions.find(stop.stopId); p != odf.stopPositions.end()) report << " at " << p->second.x << "," << p->second.y;
                    if (!stop.children.empty()) report << " STOP FOLDER with " << (int)stop.children.size() << " children";
                    report << "\n";
                    for (const auto& child : stop.children)
                    {
                        report << "          child " << child.name << " ->";
                        for (const auto& f : child.folders) report << " " << f.getFullPathName();
                        report << "\n";
                        for (int rankId : child.rankIds)
                            if (const auto it = odf.ranks.find(rankId); it != odf.ranks.end())
                                report << "              rank " << rankId << " [" << it->second.perspective << "] " << it->second.folder.getFullPathName() << "\n";
                        printTremmed(child, "              ");
                    }
                    if (!stop.children.empty()) continue;
                    for (int rankId : stop.rankIds)
                        if (const auto it = odf.ranks.find(rankId); it != odf.ranks.end())
                            report << "          rank " << rankId << " [" << it->second.perspective << "] " << it->second.folder.getFullPathName() << "\n";
                    printTremmed(stop, "          ");
                }
            }
            for (const auto& p : plan.perspectivePatterns) report << "  perspective pattern: " << p << "\n";
            {   // 0.9.211: the definition's level of every division in every perspective (the middle one of its pipes'
                // levels) - what the import tells apart into Division volume, the perspective's volume and the rest
                std::map<std::pair<int, juce::String>, std::vector<float>> levels;
                std::function<void(int, const HauptwerkOdf::PlanStop&)> take = [&](int division, const HauptwerkOdf::PlanStop& stop)
                {
                    for (const auto& child : stop.children) take(division, child);
                    for (const int rankId : stop.rankIds)
                        if (const auto it = odf.ranks.find(rankId); it != odf.ranks.end())
                            for (const auto& [note, db] : odf.levelsForFolders({ it->second.folder }))
                                levels[{ division, it->second.perspective.isEmpty() ? juce::String("default") : it->second.perspective }].push_back(db);
                };
                for (size_t i = 0; i < plan.divisions.size(); ++i)
                    for (const auto& stop : plan.divisions[i].stops) take((int)i, stop);
                for (auto& [key, values] : levels)
                {
                    std::sort(values.begin(), values.end());
                    const float middle = values.size() % 2 == 1 ? values[values.size() / 2] : 0.5f * (values[values.size() / 2 - 1] + values[values.size() / 2]);
                    report << "  level division " << key.first << " [" << key.second << "]: " << juce::String(middle, 2) << " dB (" << (int)values.size() << " pipes)\n";
                }
            }
            if (!plan.crescendo.empty())
            {
                report << "  crescendo: " << (int)plan.crescendo.size() << " stage(s)\n";
                for (const auto& stage : plan.crescendo)
                {
                    if (stage.stage > 6 && stage.stage != plan.crescendo.back().stage) continue;   // the first six and the last
                    report << "      stage " << stage.stage << ":";
                    for (const int id : stage.stopIds) report << " [" << (odf.stops.count(id) > 0 ? odf.stops.at(id).name : juce::String(id)) << "]";
                    for (const int sw : stage.couplerSwitchIds) for (const auto& c : plan.couplers) if (c.switchId == sw) report << " {" << c.label << "}";
                    report << "\n";
                }
            }
            report << "  tremmed ranks skipped " << plan.skippedTremmedRanks << ", noise ranks " << plan.skippedNoiseRanks << ", stops without samples " << plan.stopsWithoutSamples
                   << ", extensions/transmissions " << plan.extensions << "\n";
            for (const auto& n : plan.notes) report << "  note: " << n << "\n";
            for (const auto& f : plan.oneShotFolders) report << "  one-shot folder: " << f << "\n";
            for (const auto& c : plan.couplers) report << "  coupler " << c.id << " = \"" << c.label << "\" (switch " << c.switchId << ")\n";
            if (plan.couplersUnmapped > 0) report << "  couplers without one of ours: " << plan.couplersUnmapped << "\n";
            {   // 0.9.127: the noises, one line per kind + edge + division + perspective (the buttons by name)
                std::map<juce::String, std::pair<int, int>> kinds;   // line -> noises, files
                std::map<juce::String, juce::String> example;
                for (const auto& n : plan.noises)
                {
                    juce::String line = n.kind + " " + n.edge;
                    if (n.kind == "button") line << " \"" << n.name << "\"" << (n.defaultOn ? " (on from the load)" : "");
                    else if (n.kind == "coupler") line << (n.couplerId.isNotEmpty() ? " of ours" : " (any)");
                    else line << " division " << n.division << (n.followsCouplers ? " (through the couplers)" : "");
                    line << " [" << (n.perspective.isNotEmpty() ? n.perspective : juce::String("every perspective")) << "]";
                    auto& entry = kinds[line];
                    ++entry.first;
                    entry.second += (int)n.files.size();
                    if (example.count(line) == 0 && !n.files.empty())
                        example[line] = n.files.front().getFullPathName().fromLastOccurrenceOf("OrganInstallationPackages", false, true)
                            + (n.releaseFiles.empty() ? juce::String() : " + release") + (n.files.front().existsAsFile() ? "" : " (NOT ON DISK)");
                }
                for (const auto& [line, counts] : kinds)
                    report << "  noise " << line << ": " << counts.first << " (" << counts.second << " file(s)), e.g. " << example[line] << "\n";
            }
            report << "  configuration: " << plan.configurationFile.getFullPathName() << "\n";
            juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("LibreOrgan").getChildFile("hauptwerk.txt").replaceWithText(report);
            std::fputs(report.toRawUTF8(), stdout);
            quit();
            return;
        }
        if (commandLine.contains("--selftest"))
        {
            // Offline engine stress test: LibreOrgan.exe --selftest "<sample folder>"
            // Several folders may be given separated by ';' (loaded as divisions 0, 1, ...).
            juce::String path = commandLine.fromFirstOccurrenceOf("--selftest", false, false).trim().unquoted().trim();
            std::vector<juce::File> folders;
            bool allFound = true;
            for (const auto& part : juce::StringArray::fromTokens(path, ";", "\""))
            {
                const juce::File folder(part.trim().unquoted());
                if (folder.isDirectory()) folders.push_back(folder);
                else if (part.trim().isNotEmpty()) allFound = false;
            }
            // The user's lists when saved (and not empty), otherwise the defaults.
            std::vector<juce::String> perspectives, ignored;
            const auto settings = juce::JSON::parse(juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                .getChildFile("LibreOrgan").getChildFile("settings.json").loadFileAsString());
            if (auto* array = settings.getProperty("perspectivePatterns", juce::var()).getArray())
                for (const auto& item : *array) if (item.toString().trim().isNotEmpty()) perspectives.push_back(item.toString());
            if (auto* array = settings.getProperty("ignoredPatterns", juce::var()).getArray())
                for (const auto& item : *array) if (item.toString().trim().isNotEmpty()) ignored.push_back(item.toString());
            if (perspectives.empty()) perspectives = SamplerEngine::defaultPerspectivePatterns();
            if (ignored.empty()) ignored = SamplerEngine::defaultIgnoredPatterns();
            const auto report = allFound && !folders.empty() ? EngineSelfTest::run(folders, perspectives, ignored)
                : juce::String("Self test: folder not found: " + path + "\n");
            juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                .getChildFile("LibreOrgan").getChildFile("selftest.txt").replaceWithText(report);
            std::fputs(report.toRawUTF8(), stdout);
            quit();
            return;
        }
        // 0.9.168: LibreOrgan.exe --retune "<configuration>" (a dry run: everything computed and reported, no file
        // touched) or --retune-write "<configuration>": the program starts as ever, loads that configuration
        // without its questions and retunes the sample folders it uses on the disk (MainComponent::startRetune).
        if (commandLine.contains("--retune"))
        {
            // 0.9.172: --retune-bake "<configuration>" = --retune-write with the voicing put into the files (stop volume,
            // volume and treble per key, attack gain and time). The configuration named is never written to: the
            // organ is saved beside it under another name.
            // 0.9.197: --retune-perspectives "<configuration>" (dry) / --retune-perspectives-write: nothing goes to
            // 440 Hz - only the files of a pipe that stand off its other perspectives are resampled to them, every
            // other file stays as it is (SamplerEngine::runPerspectiveRetune). No configuration is written.
            // 0.9.199: --retune-perspectives-layers "<configuration>" (dry) / --retune-perspectives-layers-write: the
            // same, and the velocity layers of every key and the releases are brought to the key's plain file by the
            // lowest harmonic that sounds (RetuneOptions::alignLayers).
            const bool perspectives = commandLine.contains("--retune-perspectives");
            const bool layers = commandLine.contains("--retune-perspectives-layers");
            const bool bake = !perspectives && commandLine.contains("--retune-bake");
            const bool write = bake || commandLine.contains("--retune-write") || commandLine.contains("--retune-perspectives-write") || commandLine.contains("--retune-perspectives-layers-write");
            const juce::String switchName = layers ? (write ? "--retune-perspectives-layers-write" : "--retune-perspectives-layers")
                                          : (perspectives ? (write ? "--retune-perspectives-write" : "--retune-perspectives") : (bake ? "--retune-bake" : (write ? "--retune-write" : "--retune")));
            const auto path = commandLine.fromFirstOccurrenceOf(switchName, false, false).trim().unquoted().trim();
            if (juce::File::isAbsolutePath(path) && juce::File(path).existsAsFile())
            {
               #if JUCE_WINDOWS
                _putenv_s("ORGAN_LOAD_CONFIGURATION", path.toRawUTF8());
                _putenv_s("ORGAN_RETUNE", write ? "write" : "dry");
                if (bake) _putenv_s("ORGAN_RETUNE_BAKE", "1");
                if (perspectives) _putenv_s("ORGAN_RETUNE_PERSPECTIVES", "1");
                if (layers) _putenv_s("ORGAN_RETUNE_LAYERS", "1");
               #else
                setenv("ORGAN_LOAD_CONFIGURATION", path.toRawUTF8(), 1);
                setenv("ORGAN_RETUNE", write ? "write" : "dry", 1);
                if (bake) setenv("ORGAN_RETUNE_BAKE", "1", 1);
                if (perspectives) setenv("ORGAN_RETUNE_PERSPECTIVES", "1", 1);
                if (layers) setenv("ORGAN_RETUNE_LAYERS", "1", 1);
               #endif
                CrashHandler::note(juce::String("--retune: ") + (perspectives ? "the perspectives of every pipe to one pitch, " : "")
                    + (write ? (bake ? "WRITING, the voicing baked in" : "WRITING") : "dry run") + " for " + path);
            }
            else CrashHandler::note("--retune: configuration not found: " + path);
        }
        // The interface size before any window exists: the saved percentage, or
        // the screen's estimate at the first start (MainComponent reads the same
        // key and saves the estimate, see UIScale.h).
        {
            const auto settings = juce::JSON::parse(juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                .getChildFile("LibreOrgan").getChildFile("settings.json").loadFileAsString());
            int percent = UIScale::percentFromSettings(settings);
            if (percent <= 0) percent = UIScale::estimatePercent();
            UIScale::set(percent);
            CrashHandler::note("Interface size " + juce::String(UIScale::percent()) + " % (screen estimate "
                + juce::String(UIScale::estimatePercent()) + " %)");
        }
        lookAndFeel = std::make_unique<UIScale::LookAndFeel>();
        juce::LookAndFeel::setDefaultLookAndFeel(lookAndFeel.get());
        // 0.9.79 (#237): the splash with the start's notes as its status, until the main window stands.
        // 0.9.227: on Linux too - the picture alone, on an X11 session (not on Wayland: see the top of this file).
        bool splashWanted = true;
       #if JUCE_LINUX
        splashWanted = !LinuxWindowPlacement::waylandSession();
       #endif
        if (splashWanted)
        {
            startSplash = std::make_unique<StartSplash>();
            CrashHandler::noteListener() = [splash = startSplash.get()](const juce::String& text) { splash->setStatus(text); };
        }
        // A stall of the message thread (a frozen window) goes to the activity
        // log with the thread's stack, so it can be traced afterwards.
        stallWatchdog = std::make_unique<CrashHandler::StallWatchdog>();
        MainComponent::startupFile = fileFromCommandLine(commandLine);   // before the MainComponent exists (0.9.16)
        mainWindow.reset(new MainWindow(getApplicationName()));
        CrashHandler::noteListener() = nullptr;   // the splash's last note; the window is up, the splash goes once it has painted
        if (startSplash != nullptr) juce::Timer::callAfterDelay(700, [this] { startSplash.reset(); });
    }

    // A file named on the command line (0.9.16): a configuration, a published zip, a RAR archive or a
    // Hauptwerk definition dropped on the program's icon ("Open with", the Linux entry's %f). The whole
    // line unquoted when it is one path; else the first token that is no "--" switch and exists.
    static juce::File fileFromCommandLine(const juce::String& commandLine)
    {
        // 0.9.63: a line with a "--" switch (--hauptwerk, --selftest ...) is a developer run, never a file to
        // open - a second instance started so handed its ODF to the user's running program (two imports of
        // Hradec Kralove on 5 Nov 2026 he never asked for).
        if (commandLine.contains(" --") || commandLine.trim().startsWith("--")) return {};
        const auto whole = commandLine.trim().unquoted().trim();
        if (whole.isNotEmpty() && !whole.startsWith("--") && juce::File::isAbsolutePath(whole) && juce::File(whole).existsAsFile()) return juce::File(whole);
        juce::StringArray tokens;
        tokens.addTokens(commandLine, " ", "\"");
        for (const auto& token : tokens)
        {
            const auto path = token.trim().unquoted().trim();
            if (path.isEmpty() || path.startsWith("--") || !juce::File::isAbsolutePath(path)) continue;
            if (juce::File(path).existsAsFile()) return juce::File(path);
        }
        return {};
    }

    void shutdown() override
    {
        // The windows disappear first: closing the audio devices, saving the state
        // and winding the engine down take a moment, which must not look like a
        // frozen program.
        if (mainWindow != nullptr) mainWindow->setVisible(false);
        for (int i = juce::Desktop::getInstance().getNumComponents(); --i >= 0;)
            if (auto* window = juce::Desktop::getInstance().getComponent(i)) window->setVisible(false);
        mainWindow = nullptr; // (deletes our window)
        stallWatchdog.reset();   // after the window: a slow shutdown is logged like any stall
        juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
        lookAndFeel.reset();
        juce::Logger::setCurrentLogger(nullptr);
        juceLog.reset();
       #if JUCE_WINDOWS
        // 0.9.108: a sound card's driver failed in this session and its thread was stopped - the driver's own
        // unloading at the end of the process could wait for that thread for ever. Everything is saved by now.
        if (CrashHandler::detail::driverWasParked().load()) TerminateProcess(GetCurrentProcess(), 0);
       #endif
    }

    //==============================================================================
    void systemRequestedQuit() override
    {
        // This is called when the app is being asked to quit: you can ignore this
        // request and let the app carry on running, or call quit() to allow the app to close.
        quit();
    }

    void anotherInstanceStarted(const juce::String& commandLine) override
    {
        // A second LibreOrgan Sampler was started (and refused, see moreThanOneInstanceAllowed):
        // bring this one to the front and say so.
        if (commandLine.contains("--selftest") || commandLine.contains("--asiotest")) return;
        if (mainWindow != nullptr)
        {
            mainWindow->setMinimised(false);
            mainWindow->toFront(true);
            // A file dropped on the icon while the program runs (0.9.16): the running instance loads it.
            if (const auto file = fileFromCommandLine(commandLine); file != juce::File())
                if (auto* main = dynamic_cast<MainComponent*>(mainWindow->getContentComponent())) { main->openFileFromDesktop(file); return; }
        }
        juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon, "LibreOrgan Sampler is already running",
            "Another LibreOrgan Sampler was started and closed again: only one instance can run at a time "
            "(a second one would open the same audio devices). This is the running instance.");
    }

    //==============================================================================
    /*
        This class implements the desktop window that contains an instance of
        our MainComponent class.
    */
    class MainWindow    : public juce::DocumentWindow
    {
    public:
        // 0.9.29: the main window became the active one while a modal box exists (Alt+Tab from another program
        // lands on it, the box behind it invisible and holding the modal state): the box comes to the front.
        void activeWindowStatusChanged() override
        {
            DocumentWindow::activeWindowStatusChanged();
            if (isActiveWindow()) MainComponent::bringLostModalsToFront();
        }
        MainWindow (juce::String name)
            : DocumentWindow (name,
                              juce::Desktop::getInstance().getDefaultLookAndFeel()
                                                          .findColour (juce::ResizableWindow::backgroundColourId),
                              DocumentWindow::allButtons
                             #if JUCE_LINUX
                              // Not on the desktop yet: a component is visible by birth, so
                              // DocumentWindow's own addToDesktop MAPS the 1 x 1 pixel X window
                              // JUCE creates - KWin showed it as its smallest frame in the
                              // top-left corner from the first moment of the start (#78). The
                              // window is put on the desktop unshown below. 0.8.171.
                              , false
                             #endif
                              )
        {
            setUsingNativeTitleBar (true);
            // The program's icon on the window (title bar, task bar, dock): the
            // 1024 px icon embedded at build time, scaled by the window system.
           #if JUCE_LINUX
            // X11 takes one image for _NET_WM_ICON and the window manager scales
            // it to its 16-32 px: the hand-tuned 48 px icon scales down crisp,
            // the 1024 px picture came out as a blur (antiX, 0.8.136).
            setIcon (juce::ImageCache::getFromMemory (BinaryData::icon48_png, BinaryData::icon48_pngSize));
           #else
            setIcon (juce::ImageCache::getFromMemory (BinaryData::AppIcon_png, BinaryData::AppIcon_pngSize));
           #endif
            setContentOwned (new MainComponent(), true);
            UIScale::dialogAnchor = this;   // message boxes are centred on this window (UIScale.h, 0.8.172)
           #if JUCE_LINUX
            // Our picture over the console for the first moment (0.8.167, #78): a
            // Wayland compositor shows the window small in the corner for a second
            // before it is placed, and a separate splash window never appeared
            // there at all - so the picture lies inside the window itself, whatever
            // its size, and goes away once the window stands where it belongs.
            startCover.setImage (StartPicture::random());   // 0.9.114: one of the six pipe pictures (was the icon's picture)
            startCover.setImagePlacement (juce::RectanglePlacement::centred);
            startCover.setInterceptsMouseClicks (false, false);
            addAndMakeVisible (startCover);
            startCover.setBounds (getLocalBounds());
           #endif

           #if JUCE_IOS || JUCE_ANDROID
            setFullScreen (true);
           #else
            setResizable (true, true);
            centreWithSize (getWidth(), getHeight());
           #endif
           #if JUCE_LINUX
            // The X window first (unshown): its place and the saved maximised state
            // go onto it before the window manager maps it, and the first paint
            // follows the map at once (showMainWindow) - a Wayland compositor shows
            // a window from its first painted buffer on, and showed KWin's smallest
            // frame in the top-left corner until then (#78, 0.8.170).
            setVisible (false);
            addToDesktop();
            if (auto* main = dynamic_cast<MainComponent*>(getContentComponent())) main->placeMainWindow(*this);
            setVisible (true);
            if (auto* main = dynamic_cast<MainComponent*>(getContentComponent())) main->showMainWindow(*this);
           #else
            setVisible (true);
            // Where the user left it last time (or centred), with the title bar on
            // the screen: placed after the window exists, so its frame size is known.
            if (auto* main = dynamic_cast<MainComponent*>(getContentComponent())) main->placeMainWindow(*this);
           #endif
        }

        // The interface size (UIScale.h): the window's content is drawn and laid out at this scale.
        float getDesktopScaleFactor() const override { return UIScale::factor(); }
       #if JUCE_LINUX
        void resized() override { DocumentWindow::resized(); startCover.setBounds (getLocalBounds()); }
        // The picture hides a second and a half after it was first PAINTED: the window
        // is built a second or more before the message loop paints anything, and a
        // timer from the construction (0.8.167) ran out before the picture was seen.
        struct StartCover final : public juce::ImageComponent
        {
            bool painted = false;
            void paint (juce::Graphics& g) override
            {
                // 0.9.114: the one start picture of every system (StartPicture, above): the pipes, the name and the
                // version. ONLY what is painted changed - the cover itself, its place in the window, its first-paint
                // timer and the whole way the window comes up (0.8.165-0.8.171) are as they were.
                StartPicture::paint (g, getLocalBounds(), getImage(), {});
                if (painted) return;
                painted = true;
                CrashHandler::note("Start picture first painted at " + juce::String(getWidth()) + " x " + juce::String(getHeight()) + " px");
                juce::Timer::callAfterDelay (1500, [safe = juce::Component::SafePointer<juce::Component> (this)] { if (safe != nullptr) safe->setVisible (false); });
            }
        };
        StartCover startCover;
       #endif

        void closeButtonPressed() override
        {
            // Let the main component ask about unsaved configuration changes first.
            if (auto* main = dynamic_cast<MainComponent*>(getContentComponent()))
            {
                main->requestQuit([] { JUCEApplication::getInstance()->systemRequestedQuit(); });
                return;
            }
            JUCEApplication::getInstance()->systemRequestedQuit();
        }

        /* Note: Be careful if you override any DocumentWindow methods - the base
           class uses a lot of them, so by overriding you might break its functionality.
           It's best to do all your work in your content component instead, but if
           you really have to override any DocumentWindow methods, make sure your
           subclass also calls the superclass's method.
        */

    private:
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
    };

private:
    std::unique_ptr<UIScale::LookAndFeel> lookAndFeel;   // the default look and feel: alert boxes at the interface size
    std::unique_ptr<CrashHandler::StallWatchdog> stallWatchdog;
    std::unique_ptr<MainWindow> mainWindow;
    std::unique_ptr<StartSplash> startSplash;   // 0.9.79 (#237): until the main window stands
    std::unique_ptr<juce::FileLogger> juceLog;
};

//==============================================================================
// This macro generates the main() routine that launches the app.
START_JUCE_APPLICATION (LibreOrganApplication)
