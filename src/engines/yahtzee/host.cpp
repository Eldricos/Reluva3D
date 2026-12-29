// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/yahtzee/host.h"
#include "engines/yahtzee/cd_audio.h"
#include "engines/yahtzee/gdi.h"
#include "engines/yahtzee/translation.h"

#include "common/config.h"
#include "common/fs.h"
#include "common/stream.h"
#include "common/system.h"
#include "common/text.h"
#include "emulation/x86/content_patch.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/media_libraries.h"
#include "graphics/help_viewer.h"
#include "image/image.h"
#include "image/metafile.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <optional>
#include <thread>

namespace reluva::yahtzee {

namespace {

std::string_view transferKind(const x86::Cpu &cpu, uint32_t from) {
    if (!from)
        return "host-call";
    if (from >= cpu.nativeBase())
        return "return";
    // Size, segment and branch hint prefixes may precede an indirect CALL or JMP.
    for (int i = 0; i < 15 && cpu.valid(from, 1); ++i, ++from) {
        switch (cpu.read8(from)) {
        case 0x26:
        case 0x2e:
        case 0x36:
        case 0x3e:
        case 0x64:
        case 0x65:
        case 0x66:
        case 0x67:
        case 0xf2:
        case 0xf3:
            continue;
        case 0xe8:
            return "call";
        case 0xe9:
        case 0xeb:
            return "jump";
        case 0xc2:
        case 0xc3:
            return "return";
        case 0xff:
            if (cpu.valid(from, 2)) {
                const uint32_t group = (cpu.read8(from + 1) >> 3) & 7;
                if (group == 2)
                    return "call";
                if (group == 4)
                    return "jump";
            }
            return {};
        default:
            return {};
        }
    }
    return {};
}

class RenderWareTrace {
public:
    RenderWareTrace(x86::Win32Process &process, const std::function<void(std::string_view)> &write)
        : _process(process), _write(write) {
        _write("reluva-renderware\t1\n");
        _write(
            "fields\tkind\tthread\tfrom\tto\ttarget\tordinal\tesp\teax\tedx\tstack0\tstack1\tstack2\tstack3\tstack4\n");
        _process.moduleLoaded = [this](const auto &module) { loaded(module); };
        _process.cpu().transferTrace = [this](x86::Cpu &cpu, uint32_t from) { transfer(cpu, from); };
    }

    ~RenderWareTrace() {
        _process.cpu().transferTrace = {};
        _process.moduleLoaded = {};
    }

private:
    struct Export {
        uint32_t ordinal;
        std::string name;
    };

    bool inRenderer(uint32_t address) const {
        return std::any_of(_renderers.begin(), _renderers.end(), [address](const auto *module) {
            return address >= module->base && address - module->base < module->size;
        });
    }

    void loaded(const x86::Win32Process::Module &module) {
        char addresses[64];
        std::snprintf(addresses, sizeof(addresses), "\t%08x\t%08x\t%08x\n", module.base, module.size, module.entry);
        _write("module\t" + module.name + addresses);
        if (fs::toLower(module.name).starts_with("rw"))
            _renderers.push_back(&module);
        for (const auto &symbol : module.image.exports)
            if (symbol.rva && symbol.forwarder.empty())
                _exports.try_emplace(module.base + symbol.rva, Export{symbol.ordinal, symbol.name});
    }

    void transfer(x86::Cpu &cpu, uint32_t from) const {
        const bool source = inRenderer(from);
        const bool target = inRenderer(cpu.eip);
        if (!source && !target)
            return;
        const auto kind = transferKind(cpu, from);
        // Internal branches within a routine are not separate calls.
        if (kind.empty() || (kind == "jump" && source && target && !_exports.contains(cpu.eip) &&
                             _process.moduleContaining(from) == _process.moduleContaining(cpu.eip)))
            return;
        const auto exact = _exports.find(cpu.eip);
        std::string name;
        uint32_t ordinal = 0;
        if (const auto *native = cpu.nativeName(cpu.eip))
            name = *native;
        else if (const auto *module = _process.moduleContaining(cpu.eip)) {
            name = module->name;
            if (exact != _exports.end()) {
                ordinal = exact->second.ordinal;
                if (!exact->second.name.empty())
                    name += "!" + exact->second.name;
            }
        }
        const auto *thread = _process.currentThread();
        const uint32_t stack = cpu.reg[x86::Cpu::ESP];
        const auto word = [&](uint32_t offset) {
            return cpu.valid(stack, offset + 4) ? cpu.read32(stack + offset) : 0u;
        };
        char entry[384];
        std::snprintf(
            entry, sizeof(entry), "%.*s\t%u\t%08x\t%08x\t%s\t%u\t%08x\t%08x\t%08x\t%08x\t%08x\t%08x\t%08x\t%08x\n",
            int(kind.size()), kind.data(), thread ? thread->id : 0, from, cpu.eip, name.c_str(), ordinal, stack,
            cpu.reg[x86::Cpu::EAX], cpu.reg[x86::Cpu::EDX], word(0), word(4), word(8), word(12), word(16));
        _write(entry);
    }

    x86::Win32Process &_process;
    const std::function<void(std::string_view)> &_write;
    std::vector<const x86::Win32Process::Module *> _renderers;
    std::map<uint32_t, Export> _exports;
};

void appendHtmlText(std::string &html, std::string_view text) {
    for (const char c : text) {
        switch (c) {
        case '&':
            html += "&amp;";
            break;
        case '<':
            html += "&lt;";
            break;
        case '>':
            html += "&gt;";
            break;
        default:
            html += c;
            break;
        }
    }
}

void appendPng(std::string &html, const std::vector<uint8_t> &png) {
    if (png.empty())
        return;
    constexpr std::string_view kBase64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    html += "<img alt=\"Rule illustration\" src=\"data:image/png;base64,";
    for (size_t i = 0; i < png.size(); i += 3) {
        const bool second = i + 1 < png.size();
        const bool third = i + 2 < png.size();
        const uint32_t word =
            uint32_t(png[i]) << 16 | (second ? uint32_t(png[i + 1]) << 8 : 0) | (third ? png[i + 2] : 0);
        html += kBase64[(word >> 18) & 63];
        html += kBase64[(word >> 12) & 63];
        html += second ? kBase64[(word >> 6) & 63] : '=';
        html += third ? kBase64[word & 63] : '=';
    }
    html += "\">\n";
}

struct HelpText {
    std::string title;
    std::string printError;
    std::string missingPicture;
};

HelpText helpText(std::string_view language) {
    if (language == "fr")
        return {"Aide de Yahtzee", "Vérifiez que le dossier de sauvegarde est accessible en écriture.",
                "Illustration indisponible."};
    if (language == "de")
        return {"Yahtzee-Hilfe", "Prüfen Sie, ob der Speicherordner beschreibbar ist.", "Abbildung nicht verfügbar."};
    return {"Yahtzee Help", "Check that the save folder is writable.", "Illustration unavailable."};
}

std::string printableTopic(const winhelp::Topic &topic, const std::vector<uint8_t> &help, std::string_view language,
                           std::string_view missingPicture) {
    std::string html = "<!doctype html>\n<html lang=\"";
    appendHtmlText(html, language);
    html += "\"><head><meta charset=\"utf-8\"><title>";
    appendHtmlText(html, topic.title);
    html += "</title><style>body{font:12pt/1.45 sans-serif;max-width:48em;margin:2em auto;padding:0 1em}"
            "p{white-space:pre-wrap;tab-size:4;orphans:3;widows:3}"
            "img{display:block;max-width:100%;height:auto;margin:1em 0;break-inside:avoid}"
            "h1{break-after:avoid}@media print{body{max-width:none;margin:0;padding:0}}"
            "</style></head><body><h1>";
    appendHtmlText(html, topic.title);
    html += "</h1>\n";
    std::string_view body = topic.text;
    const size_t headingEnd = body.find('\n');
    if (text::trim(body.substr(0, headingEnd)) == topic.title)
        body.remove_prefix(headingEnd == std::string_view::npos ? body.size() : headingEnd + 1);
    const auto appendParagraphs = [&](std::string_view source) {
        while (!source.empty()) {
            const size_t split = source.find("\n\n");
            const auto paragraph = text::trim(winhelp::plainText(std::string(source.substr(0, split))));
            if (!paragraph.empty()) {
                html += "<p>";
                appendHtmlText(html, paragraph);
                html += "</p>\n";
            }
            source.remove_prefix(split == std::string_view::npos ? source.size() : split + 2);
        }
    };
    size_t at = 0;
    while (at < body.size()) {
        const size_t mark = body.find(winhelp::kPictureMark, at);
        appendParagraphs(body.substr(at, mark - at));
        if (mark == std::string_view::npos)
            break;
        const size_t close = body.find(winhelp::kPictureMark, mark + 1);
        if (close == std::string_view::npos)
            break;
        int number = 0;
        const auto [end, error] = std::from_chars(body.data() + mark + 1, body.data() + close, number);
        winhelp::Picture picture;
        if (error == std::errc() && end == body.data() + close &&
            !winhelp::readPicture(help, number, picture, image::drawHelpMetafile)) {
            appendPng(html, image::encodePng({picture.width, picture.height, std::move(picture.rgba)}));
        } else {
            html += "<p>";
            appendHtmlText(html, missingPicture);
            html += "</p>\n";
        }
        at = close + 1;
    }
    html += "</body></html>\n";
    return html;
}

std::string printableName(std::string_view title, int topic) {
    std::string name;
    for (const char c : text::toLower(title)) {
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
            name += c;
        else if (!name.empty() && name.back() != '-')
            name += '-';
        if (name.size() == 64)
            break;
    }
    if (!name.empty() && name.back() == '-')
        name.pop_back();
    return "help-" + (name.empty() ? "topic" : name) + "-" + std::to_string(topic + 1) + ".html";
}

} // namespace

void addRetailDrives(x86::Win32Process &process, const HostOptions &options) {
    process.addDrive({'C', options.game, options.saves, 3, "YAHTZEE", 0x12345678, options.gameLayers});
    if (!options.disc.empty())
        process.addDrive({'D', options.disc, {}, 5, "YAHTZEE", 0x12345678, options.discLayers});
    process.mapPath = [&process, game = options.game](const std::string &path,
                                                      bool forWriting) -> std::optional<std::filesystem::path> {
        const std::string full = fs::toLower(process.fullPath(path));
        if (forWriting && !full.starts_with("c:\\"))
            return std::nullopt;
        if (!forWriting && (full == "c:\\rwdx8d20.dll" || full == "c:\\rwdx6d20.dll"))
            return fs::findFile(game, "DLLS/RWWIN/" + full.substr(3));
        const bool code = full.ends_with(".dll") || full.ends_with(".exe");
        const auto host = forWriting || !code ? process.hostPath(path, forWriting) : process.ownPath(path);
        return host.empty() ? std::nullopt : std::optional(host);
    };
    // RenderWare loads its driver for the screen's depth (RWDX8D20.DLL or
    // RWDX6D20.DLL) itself, by LoadLibrary.
    process.onLibraryLoaded = [&process, patches = options.patches](const x86::Win32Process::Module &module,
                                                                    const std::vector<uint8_t> &file) {
        return x86::applyContentPatches(process.cpu(), module, fs::toLower(module.name), file, patches,
                                        [&process](const std::string &line) {
                                            if (process.output)
                                                process.output(line);
                                        });
    };
}

std::filesystem::path retailFile(const x86::Win32Process &process, const std::string &relative,
                                 std::string_view drives) {
    std::string name = relative;
    std::replace(name.begin(), name.end(), '/', '\\');
    for (const char drive : drives) {
        const auto path = process.hostPath(std::string(1, drive) + ":\\" + name, false);
        std::error_code ec;
        if (!path.empty() && std::filesystem::is_regular_file(path, ec))
            return path;
    }
    return {};
}

Error loadRetailImage(x86::Cpu &cpu, x86::Win32Process &process, const HostOptions &options, const char *relative,
                      const x86::Win32Process::Module *&module) {
    const auto file = fs::findFile(options.game, relative);
    std::vector<uint8_t> bytes;
    if (!file || !readFile(*file, bytes))
        return Error::fail(std::string("Couldn't read ") + relative);
    const std::string name = std::filesystem::path(relative).filename().string();
    const auto translated = options.programs.find(fs::toLower(relative));
    if (Error error = process.load(name, translated == options.programs.end() ? bytes : translated->second, module))
        return error;
    // Agreed to with the release's bytes; before the program runs.
    return x86::applyContentPatches(cpu, *module, fs::toLower(name), bytes, options.patches,
                                    [&process](const std::string &line) {
                                        if (process.output)
                                            process.output(line);
                                    });
}

Error runRetail(const HostOptions &options) {
    if (options.displayBits == 16 && !fs::findFile(options.game, "DLLS/RWWIN/RWDX6D20.DLL"))
        return Error::fail("High Color requires DLLS/RWWIN/RWDX6D20.DLL from the game disc");
    if (options.game.empty() || options.saves.empty())
        return Error::fail("The retail host needs a game folder and a folder for its writes");

    x86::Cpu cpu(64u << 20);
    cpu.setInstructionLimit(options.instructionLimit);
    cpu.readableFirstPage = true;
    x86::Win32Process process(cpu, options.executable, true);
    process.codePage = options.codePage;
    // With a translation (its programs written again), the players' names
    // are typed in its letters, by the player's own keyboard layout.
    if (!options.programs.empty())
        process.typedCodePage = options.codePage;
    struct TypingOff { // text input off again once the game is left
        System *system;
        ~TypingOff() {
            if (system)
                system->setTextInput(false);
        }
    } typingOff{process.typedCodePage ? options.system : nullptr};
    if (typingOff.system)
        typingOff.system->setTextInput(true);
    std::optional<RenderWareTrace> rendererTrace;
    if (options.renderWareTrace)
        rendererTrace.emplace(process, options.renderWareTrace);
    process.useHostThreads();
    // Its sound library, Miles', plays through waveOut; found DirectSound, it
    // might choose that instead.
    x86::MediaLibraries::Machine machine;
    machine.waveMixer = options.mixer;
    machine.directSound = false;
    x86::MediaLibraries media(process, machine);
    x86::DirectX &directX = media.directX();
    directX.modes = {{640, 480, 8}, {640, 480, 16}};
    std::array<int, 2> canvasOrigin{};
    Surface pendingFrame;
    bool frameReady = false;
    bool stopped = false;
    bool relativeMouse = false;
    float relativeX = 0;
    float relativeY = 0;
    const auto stop = [&] {
        stopped = true;
        process.requestExit();
    };
    const auto owner = std::this_thread::get_id();
    const auto tick = [&]() {
        // Only the caller's thread can access the backend, including during guest waits.
        if (std::this_thread::get_id() != owner)
            return;
        if (frameReady && !process.windowPaintPending()) {
            options.system->updateScreen(pendingFrame);
            frameReady = false;
        }
        if (const bool clipped = process.cursorClipped(); clipped != relativeMouse) {
            relativeMouse = clipped;
            options.system->setRelativeMouse(relativeMouse);
            relativeX = relativeY = 0;
        }
        Event event;
        while (options.system->pollEvent(event)) {
            switch (event.type) {
            case EventType::kQuit:
            case EventType::kReturnToLauncher:
                stop();
                return;
            case EventType::kMouseMove:
            case EventType::kMouseDown:
            case EventType::kMouseUp:
                if (relativeMouse && event.type == EventType::kMouseMove) {
                    // Apply motion to the pointer the game recenters between moves (0x410e69).
                    relativeX += event.moveX;
                    relativeY += event.moveY;
                    const int dx = int(relativeX);
                    const int dy = int(relativeY);
                    relativeX -= float(dx);
                    relativeY -= float(dy);
                    if (dx || dy)
                        process.mouseMoveTo(process.cursorX + dx, process.cursorY + dy);
                } else if (!relativeMouse && process.mainWindow()) {
                    process.mouseMoveTo(event.mouseX + canvasOrigin[0], event.mouseY + canvasOrigin[1]);
                }
                if (event.type != EventType::kMouseMove && event.button != MouseButton::kNone) {
                    const int button = event.button == MouseButton::kLeft    ? 0
                                       : event.button == MouseButton::kRight ? 1
                                                                             : 2;
                    process.mouseButton(button, event.type == EventType::kMouseDown);
                }
                break;
            case EventType::kKeyDown:
            case EventType::kKeyUp: {
                uint32_t vk = 0;
                uint32_t scan = 0;
                if (x86::windowsKey(event.key, vk, scan))
                    process.key(vk, scan, event.type == EventType::kKeyDown);
                break;
            }
            case EventType::kTextInput:
                process.typed(event.text);
                break;
            default:
                break;
            }
        }
    };
    bool idleTimeout = false;
    process.idleTick = [&process, &cpu, &idleTimeout, instructions = uint64_t(0),
                        idleSince = std::chrono::steady_clock::now()]() mutable {
        const auto now = std::chrono::steady_clock::now();
        if (cpu.executed() != instructions) {
            instructions = cpu.executed();
            idleSince = now;
        }
        if (now - idleSince >= std::chrono::seconds(2)) {
            idleTimeout = true;
            process.requestExit();
        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    };
    if (options.system) {
        process.onSlice = [&](x86::Cpu &) { tick(); };
        process.idleTick = [&] {
            tick();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        };
        process.idle = tick;
    }
    process.screenWidth = 640;
    process.screenHeight = 480;
    process.screenBits = options.displayBits;
    process.setProgram(options.executable, "C:\\");
    process.output = options.log;
    constexpr uint32_t kCenteredPopup = 0x14; // TPM_CENTERALIGN | TPM_VCENTERALIGN
    const uint32_t defaultMessageBox = process.standIn("USER32.dll", "MessageBoxA");
    std::function<void(std::string_view, std::string_view)> showNotice;
    process.provideStdcall(
        "USER32.dll", "MessageBoxA", 4,
        [system = options.system, language = std::string(options.language), &process, &showNotice,
         defaultMessageBox](x86::Cpu &c) {
            constexpr uint32_t kOk = 0;
            constexpr uint32_t kOkCancel = 1;
            constexpr uint32_t kYesNo = 4;
            constexpr uint32_t kIdOk = 1;
            constexpr uint32_t kIdCancel = 2;
            constexpr uint32_t kIdYes = 6;
            constexpr uint32_t kIdNo = 7;
            const uint32_t buttons = c.arg(3) & 0xf;
            const auto message = c.arg(1) ? c.string(c.arg(1)) : std::string();
            const auto caption = c.arg(2) ? c.string(c.arg(2)) : std::string();
            const auto messageText = process.textToUtf8(message);
            const auto captionText = process.textToUtf8(caption);
            // The game's lines known by their numbers in its string tables,
            // so in any language (a translation's too).
            const auto isString = [&process](const std::string &text, uint32_t id) {
                const std::optional<std::string> line = process.programString(id);
                return line && *line == text;
            };
            // Retrying the CD check cannot find a new drive during a hosted run (string resource 0x62f).
            if (buttons == kOkCancel && isString(message, 0x62f)) {
                if (process.selectPopupMenu) {
                    const bool french = language == "fr";
                    const bool german = language == "de";
                    const char *back = french   ? "Retour"
                                       : german ? "Zur\xfc"
                                                  "ck"
                                                : "Back";
                    process.selectPopupMenu(
                        {{french || german ? message : "This game requires the Ultimate Yahtzee disc folder.", false,
                          false, false},
                         {back, true, false, false}},
                        120, 220, 0);
                }
                return kIdCancel;
            }
            // Battle Yahtzee's rule (string resource 0x5f6).
            if (showNotice && buttons == kOk && isString(caption, 0x5f6)) {
                showNotice(captionText, messageText);
                return kIdOk;
            }
            // The exit confirmation uses its own caption (string resource 0x613).
            if (system && buttons == kYesNo && isString(caption, 0x613))
                return system->confirmQuit(messageText, false, captionText) ? kIdYes : kIdNo;
            uint32_t answer = 0;
            if (Error error = c.call(defaultMessageBox, {c.arg(0), c.arg(1), c.arg(2), c.arg(3)}, answer))
                c.abort(error.message);
            return answer;
        });
    process.provideStdcall("KERNEL32.dll", "GetVersion", 0, [](x86::Cpu &) { return 0xc0000004u; });
    process.provideStdcall("KERNEL32.dll", "GetProcessVersion", 1, [](x86::Cpu &) { return 0x00040000u; });
    process.provideStdcall("KERNEL32.dll", "GetVersionExA", 1, [](x86::Cpu &thread) {
        const uint32_t address = thread.arg(0);
        if (!thread.valid(address, 148) || thread.read32(address) < 148)
            return 0u;
        thread.write32(address + 4, 4);
        thread.write32(address + 8, 0);
        thread.write32(address + 12, 1111);
        thread.write32(address + 16, 1);
        thread.write8(address + 20, 0);
        return 1u;
    });
    const std::string command = cpu.string(process.commandLineAddress());
    const uint32_t commandWide = process.memory().alloc(uint32_t((command.size() + 1) * 2));
    for (size_t index = 0; index < command.size(); ++index)
        cpu.write16(commandWide + uint32_t(index * 2), uint8_t(command[index]));
    cpu.write16(commandWide + uint32_t(command.size() * 2), 0);
    process.provideStdcall("KERNEL32.dll", "GetCommandLineW", 0, [commandWide](x86::Cpu &) { return commandWide; });
    process.provideStdcall("KERNEL32.dll", "GetTimeZoneInformation", 1, [](x86::Cpu &thread) {
        const uint32_t address = thread.arg(0);
        constexpr uint32_t kTimeZoneInformationSize = 172;
        if (!thread.valid(address, kTimeZoneInformationSize))
            return 0xffffffffu;
        std::fill_n(thread.memory().data() + address, kTimeZoneInformationSize, uint8_t(0));
        return 0u;
    });
    addRetailDrives(process, options);
    // Reluva's own lines in a translation's words, where it has them.
    const auto say = [&options](std::string_view english) {
        const auto found = options.ownText.find(english);
        return found == options.ownText.end() ? std::string(english) : found->second;
    };
    HelpViewer help;
    help.setDrawMetafile(image::drawHelpMetafile);
    help.setSay(say);
    help.setWords(options.helpWords);
    process.provideStdcall("USER32.dll", "WinHelpA", 4, [&](x86::Cpu &thread) {
        constexpr uint32_t kHelpQuit = 2;
        constexpr uint32_t kHelpFinder = 0x0b;
        if (thread.arg(2) == kHelpQuit)
            return 1u;
        if (thread.arg(2) != kHelpFinder || !thread.arg(1) || !options.system || std::this_thread::get_id() != owner)
            return 0u;
        if (!help.loaded()) {
            const auto readHelp = [&](const char *name, std::vector<uint8_t> &file) {
                const auto path = retailFile(process, name);
                return !path.empty() && readFile(path, file);
            };
            std::vector<uint8_t> file;
            const bool hasHelp = readHelp(options.help, file);
            std::vector<uint8_t> contents;
            readHelp(options.contents, contents);
            const std::string_view toc(contents.empty() ? "" : reinterpret_cast<const char *>(contents.data()),
                                       contents.size());
            HelpText labels = helpText(options.language);
            if (!options.ownText.empty())
                labels = {say(kHelpText[0]), say(kHelpText[1]), say(kHelpText[2])};
            const Error error = hasHelp ? help.loadBrowser(std::move(file), labels.title, toc, options.language)
                                        : Error::fail(std::string("Couldn't read ") + options.help);
            help.setPrintPage(
                [&options, labels](int topic, const winhelp::Topic &page, const std::vector<uint8_t> &source) {
                    auto destination = options.saves / printableName(page.title, topic);
                    std::error_code pathError;
                    auto absolute = std::filesystem::absolute(destination, pathError);
                    if (!pathError)
                        destination = std::move(absolute);
                    const std::string body = printableTopic(page, source, options.language, labels.missingPicture);
                    const auto *bytes = reinterpret_cast<const uint8_t *>(body.data());
                    const bool saved = writeFile(destination, std::vector<uint8_t>(bytes, bytes + body.size()));
                    return HelpViewer::PrintResult{std::move(destination),
                                                   saved ? Error::success() : Error::fail(labels.printError)};
                });
            if (error) {
                if (process.selectPopupMenu)
                    process.selectPopupMenu({{error.message, false, false, false}, {"OK", true, false, false}},
                                            process.screenWidth / 2, process.screenHeight / 2, kCenteredPopup);
                return 0u;
            }
        }
        // Keep guest input on hold while the help pages are in front of the table.
        help.open();
        Surface frame;
        frame.create(process.screenWidth, process.screenHeight, PixelFormat::kRGBA32);
        help.draw(frame);
        options.system->updateScreen(frame);
        bool textInput = false;
        while (help.isOpen()) {
            Event event;
            if (!options.system->pollEvent(event)) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
                continue;
            }
            if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher) {
                if (textInput || process.typedCodePage)
                    options.system->setTextInput(false);
                stop();
                return 1u;
            }
            help.handle(event);
            if (textInput != help.wantsTextInput()) {
                textInput = help.wantsTextInput();
                options.system->setTextInput(textInput || process.typedCodePage);
            }
            if (help.isOpen() && event.type != EventType::kMouseMove) {
                help.draw(frame);
                options.system->updateScreen(frame);
            }
        }
        options.system->updateScreen(pendingFrame);
        return 1u;
    });
    // RenderWare searches the Windows system directory for the drivers bundled in DLLS/RWWIN.
    process.provideStdcall("KERNEL32.dll", "GetSystemDirectoryA", 2, [](x86::Cpu &thread) {
        constexpr std::string_view kDriverDirectory = "C:\\DLLS\\RWWIN";
        const uint32_t size = thread.arg(1);
        if (size <= kDriverDirectory.size())
            return uint32_t(kDriverDirectory.size() + 1);
        return thread.writeString(thread.arg(0), kDriverDirectory, size) ? uint32_t(kDriverDirectory.size()) : 0u;
    });
    if (options.log && options.traceCalls) {
        cpu.nativeTrace = [&options](x86::Cpu &thread, const std::string &name) {
            char args[100];
            std::snprintf(args, sizeof(args), " (%08x, %08x, %08x, %08x) from %08x\n", thread.arg(0), thread.arg(1),
                          thread.arg(2), thread.arg(3), thread.read32(thread.reg[x86::Cpu::ESP]));
            if (name.ends_with("!LoadLibraryA") || name.ends_with("!FindFirstFileA"))
                options.log(name + " [" + thread.string(thread.arg(0)) + "]" + args);
            else
                options.log(name + args);
        };
        process.fileOpened = [&options](const std::string &path, bool found) {
            options.log(std::string(found ? "opened " : "missing ") + path + "\n");
        };
    }
    if (options.fileOpened) {
        process.fileOpened = [&process, &options, traced = process.fileOpened](const std::string &path, bool found) {
            if (traced)
                traced(path, found);
            const auto file = found ? process.mapPath(path, false) : std::nullopt;
            options.fileOpened(path, file.value_or(std::filesystem::path()));
        };
    }

    const auto profilePath = [](const std::string &file) {
        return file.find_first_of(":/\\") == std::string::npos ? "C:\\WINDOWS\\" + file : file;
    };
    const auto readProfile = [&process, profilePath](const std::string &file, const std::string &section,
                                                     const std::string &key, const std::string &fallback) {
        const std::string path = profilePath(file);
        const auto host = process.mapPath(path, false);
        Config config;
        if (!host || config.load(*host))
            return fallback;
        for (const auto &group : config.targets()) {
            if (fs::toLower(group) != fs::toLower(section))
                continue;
            for (const auto &[name, value] : config.values(group))
                if (fs::toLower(name) == fs::toLower(key))
                    return value;
        }
        return fallback;
    };
    process.provideStdcall("KERNEL32.dll", "GetPrivateProfileIntA", 4, [readProfile](x86::Cpu &thread) {
        const std::string value = readProfile(thread.string(thread.arg(3)), thread.string(thread.arg(0)),
                                              thread.string(thread.arg(1)), std::to_string(int32_t(thread.arg(2))));
        return uint32_t(std::strtol(value.c_str(), nullptr, 0));
    });
    const auto getProfileString = [readProfile](x86::Cpu &thread, const std::string &file) {
        if (!thread.arg(0) || !thread.arg(1))
            return 0u;
        const std::string value =
            readProfile(file, thread.string(thread.arg(0)), thread.string(thread.arg(1)), thread.string(thread.arg(2)));
        const uint32_t size = thread.arg(4);
        return thread.writeString(thread.arg(3), value, size) ? uint32_t(std::min<size_t>(size - 1, value.size())) : 0u;
    };
    process.provideStdcall("KERNEL32.dll", "GetPrivateProfileStringA", 6, [getProfileString](x86::Cpu &thread) {
        return getProfileString(thread, thread.string(thread.arg(5)));
    });
    process.provideStdcall("KERNEL32.dll", "GetProfileStringA", 5,
                           [getProfileString](x86::Cpu &thread) { return getProfileString(thread, "WIN.INI"); });

    process.provideStdcall("KERNEL32.dll", "WritePrivateProfileStringA", 4, [&process, profilePath](x86::Cpu &thread) {
        if (!thread.arg(3) || !thread.arg(0))
            return 0u;
        const std::string path = profilePath(thread.string(thread.arg(3)));
        const auto destination = process.mapPath(path, true);
        const auto source = process.mapPath(path, false);
        if (!destination)
            return 0u;
        std::error_code error;
        std::filesystem::create_directories(destination->parent_path(), error);
        if (error)
            return 0u;
        auto pending = *destination;
        pending += ".part";
        if (source && std::filesystem::exists(*source, error)) {
            std::filesystem::copy_file(*source, pending, std::filesystem::copy_options::overwrite_existing, error);
        } else if (!error) {
            std::filesystem::remove(pending, error);
        }
        if (error)
            return 0u;
        Config config;
        if (config.load(pending))
            return 0u;
        std::string section = thread.string(thread.arg(0));
        for (const auto &name : config.targets())
            if (fs::toLower(name) == fs::toLower(section)) {
                section = name;
                break;
            }
        if (!thread.arg(1)) {
            config.removeSection(section);
        } else {
            std::string key = thread.string(thread.arg(1));
            for (const auto &[name, value] : config.values(section))
                if (fs::toLower(name) == fs::toLower(key)) {
                    key = name;
                    break;
                }
            if (thread.arg(2))
                config.set(section, key, thread.string(thread.arg(2)));
            else
                config.unset(section, key);
        }
        if (config.save())
            return 0u;
        std::filesystem::rename(pending, *destination, error);
        return error ? 0u : 1u;
    });

    addCdAudio(process, options.mixer);

    showNotice = addGdiSupport(
        process,
        [&](const Surface &frame) {
            if (options.present)
                options.present(frame);
            if (options.system) {
                pendingFrame = frame;
                frameReady = true;
            }
        },
        canvasOrigin, options.system, options.saves, stop, say);
    static constexpr std::array kLibraries = {"DLLS/WIN95/MSVCRT40.DLL", "DLLS/WIN95/MFC40.DLL", "DLLS/RWWIN/RWX20.DLL",
                                              "MSS32.DLL", "SMACKW32.DLL"};
    const auto loadImage = [&](const char *relative, const x86::Win32Process::Module *&module) {
        return loadRetailImage(cpu, process, options, relative, module);
    };
    std::array<const x86::Win32Process::Module *, kLibraries.size()> modules{};
    for (size_t index = 0; index < modules.size(); ++index) {
        if (Error error = loadImage(kLibraries[index], modules[index]); error)
            return error;
    }
    if (const auto *miles = process.module("MSS32.DLL"); options.mixer && miles) {
        const uint32_t startup = miles->exportAddress("_AIL_startup@0");
        const uint32_t getPreference = miles->exportAddress("_AIL_get_preference@4");
        const uint32_t setPreference = miles->exportAddress("_AIL_set_preference@8");
        if (startup && getPreference && setPreference) {
            process.provideStdcall("MSS32.DLL", "_AIL_startup@0", 0, [=](x86::Cpu &thread) {
                const auto call = [&thread](uint32_t address, const std::vector<uint32_t> &args) {
                    uint32_t result = 0;
                    if (Error error = thread.call(address, args, result))
                        thread.abort(error.message);
                    return result;
                };
                const uint32_t result = call(startup, {});
                // Miles divides its queue budget by the fragment size (MSS32.DLL+0x9c40, +0x9d72).
                // Its defaults queue over two seconds at Yahtzee's 22 kHz mono format.
                constexpr uint32_t kQueueBytes = 3;
                constexpr uint32_t kMinFragmentBytes = 13;
                if (call(getPreference, {kQueueBytes}) == 49152 && call(getPreference, {kMinFragmentBytes}) == 2048) {
                    call(setPreference, {kQueueBytes, 4096});
                    call(setPreference, {kMinFragmentBytes, 512});
                }
                return result;
            });
        }
    }
    const x86::Win32Process::Module *exe = nullptr;
    if (Error error = loadImage(options.executable.c_str(), exe); error)
        return error;
    for (const auto *module : modules) {
        if (Error error = process.attach(*module); error)
            return error;
    }

    uint32_t exitCode = 0;
    Error result = process.run(*exe, exitCode);
    if (relativeMouse)
        options.system->setRelativeMouse(false);
    if (stopped)
        return Error::success();
    if (idleTimeout)
        return Error::fail("The diagnostic host stopped after two seconds without guest instructions");
    if (process.exited)
        exitCode = *process.exited;
    else if (result)
        return result;
    if (exitCode != 0)
        return Error::fail(options.executable + " exited with code " + std::to_string(exitCode));
    return Error::success();
}

} // namespace reluva::yahtzee
