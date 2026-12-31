// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/mixer.h"
#include "common/config.h"
#include "common/fs.h"
#include "common/headless_system.h"
#include "common/md5.h"
#include "common/stream.h"
#include "devtools/content_check.h"
#include "devtools/tool.h"
#include "engines/yahtzee/content.h"
#include "engines/yahtzee/host.h"
#include "engines/yahtzee/translation.h"
#include "engines/yahtzee/ui_fonts.h"
#include "engines/registry.h"
#include "graphics/draw.h"
#include "graphics/font.h"
#include "image/image.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <deque>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <span>
#include <thread>

namespace {

using namespace reluva;
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

struct Table {
    std::string_view id;
    std::string_view name;
    Point pedestal;
    Point cup;
    Point tip;
    Rect plaque;
    std::string_view ready;
    std::string_view rolled;
};

// Only static roll labels are compared. Dice positions and numbers depend on the game clock.
constexpr Table kClassic{"classic",
                         "Classic",
                         {318, 183},
                         {37, 434},
                         {274, 281},
                         {52, 55, 113, 78},
                         "370bae867624ea6712099db90e4d5268",
                         "bf46585006297e5cdb65fff98f80461d"};
constexpr Table kClassicHigh{"high-color",
                             "Classic High Color",
                             kClassic.pedestal,
                             kClassic.cup,
                             kClassic.tip,
                             kClassic.plaque,
                             "d11801f7fe70b2c374c0de4c340a5c20",
                             "6478657361b7255fa4eed54c5565f836"};
constexpr std::array kTables{
    kClassicHigh,
    Table{"triple",
          "Triple",
          {172, 224},
          {440, 384},
          {233, 278},
          {108, 30, 219, 60},
          "fbb9a96dca265299e597570823fd8ffa",
          "02ccfa3b12b2c478f43e4b57c44aebf2"},
    Table{"painted",
          "Painted",
          {86, 331},
          {425, 405},
          {232, 339},
          {46, 403, 96, 433},
          "e6c59a68031d7762c685767b32f13b5e",
          "c65d2748448d7e7fdc295498a94537fb"},
    Table{"battle",
          "Battle",
          {460, 224},
          {357, 418},
          {271, 262},
          {251, 28, 330, 41},
          "2aef5c13c9b800031b853bf22ba7685a",
          "616ae528de85986e1d3a61a2216cce03"},
    Table{"pyramid",
          "Pyramid",
          {551, 327},
          {458, 418},
          {320, 296},
          {396, 114, 453, 158},
          "6826944e2e3fee72107e3f7e67a5a9f2",
          "89601a3c6ab30da5937f6f519a2091ea"},
};

// The translated dice plaques use different artwork from the English release.
Table localizedTable(Table table, std::string_view language) {
    struct Plaque {
        std::string_view mode;
        std::string_view frenchReady;
        std::string_view frenchRolled;
        std::string_view germanReady;
        std::string_view germanRolled;
    };
    constexpr std::array kPlaques{
        Plaque{"classic", "6d5f64c36dd462bc860f10d3c8e30573", "675d39596bd7f8b5a22aac7f198fae45",
               "6765d2e385a37e4086bdb0d8bc0a03c3", "7cf00a5568d6f0e3ea023f8ed4b9033a"},
        Plaque{"triple", "7c8713973c547eebd38621d774d89f55", "5156a5e935f38118292046103fc09f3e",
               "6f62899369b303779b2c98636d44ac4b", "9d1c535cfd160d695333390de67d41b2"},
        Plaque{"painted", "aeab4063779f499634c63ee6b1616c3d", "ce39fb40fc830d60eac700f8e09cfe00",
               "50dccaa222026e916033def8db2e78d5", "36d66b6818b5b85ce39d74e5a62deeb2"},
        Plaque{"battle", "57e95a9363b8ce704d7a4021f4deb121", "0153d888dbc5b23e887ae0c2e0b03a68",
               "b64bbde59e959429fbdefb3b886fb7ad", "f9dbd9b1c695ad1f6543105bbbb07adc"},
        Plaque{"pyramid", "8bbcf6797d6fe6c4c998ecd2ce072cb1", "03ec33a16d5c2f4b5b4c1fe16b5e0293",
               "33f0de75c09f7bdd5e1e7e9da8f1fde8", "11ab43f00147731afc55cd8012f331f5"},
    };
    if (language == "en")
        return table;
    const auto plaque =
        std::find_if(kPlaques.begin(), kPlaques.end(), [&](const Plaque &item) { return item.mode == table.id; });
    if (plaque != kPlaques.end()) {
        if (table.id == "painted")
            table.plaque = {38, 408, 118, 444};
        table.ready = language == "fr" ? plaque->frenchReady : plaque->germanReady;
        table.rolled = language == "fr" ? plaque->frenchRolled : plaque->germanRolled;
    }
    return table;
}

std::string fingerprint(const Surface &frame, Rect area) {
    Md5 hash;
    for (int y = area.top; y < area.bottom; ++y)
        hash.update(frame.row(y) + area.left * 4, size_t(area.width()) * 4);
    return hash.hexDigest();
}

std::array<uint8_t, 3> pixel(const Surface &frame, Point p) {
    const auto *color = frame.row(p.y) + p.x * 4;
    return {color[0], color[1], color[2]};
}

bool title(const Surface &frame) {
    return pixel(frame, {526, 431}) == std::array<uint8_t, 3>{166, 141, 94} &&
           pixel(frame, {520, 453}) == std::array<uint8_t, 3>{55, 46, 0};
}

bool blueAt(const Surface &frame, Point point) {
    return pixel(frame, point) == std::array<uint8_t, 3>{0, 0, 128};
}

bool fileMenu(const Surface &frame) {
    return pixel(frame, {25, 77}) == std::array<uint8_t, 3>{211, 211, 211};
}

bool filePicker(const Surface &frame) {
    return blueAt(frame, {128, 134});
}

bool handoff(const Surface &frame) {
    return pixel(frame, {200, 210}) == std::array<uint8_t, 3>{192, 192, 192} &&
           pixel(frame, {234, 248}) == std::array<uint8_t, 3>{255, 255, 255} &&
           pixel(frame, {328, 248}) == std::array<uint8_t, 3>{255, 255, 255};
}

class RetailTestSystem : public HeadlessSystem {
public:
    struct Step {
        std::string name;
        std::function<bool(const Surface &)> ready;
        std::function<void()> input{};
        std::chrono::milliseconds delay{};
    };

    explicit RetailTestSystem(std::chrono::seconds stepTimeout = 20s) : _stepTimeout(stepTimeout) {}

    void add(Step step) { _steps.push_back(std::move(step)); }
    void expectGuestExit() { _expectGuestExit = true; }
    void onQuitConfirmation(std::function<bool(std::string_view, std::string_view)> confirm) {
        _confirmQuit = std::move(confirm);
    }
    void observeFrames(std::function<void(const Surface &)> observe) { _observe = std::move(observe); }
    void setRelativeMouse(bool on) override { _relativeMouse = on; }
    bool relativeMouse() const { return _relativeMouse; }

    bool confirmQuit(const std::string &text, bool, const std::string &caption) override {
        return !_confirmQuit || _confirmQuit(text, caption);
    }

    void updateScreen(const Surface &frame) override {
        if (_observe)
            _observe(frame);
        _frame = frame;
        _changed = true;
    }

    bool pollEvent(Event &event) override {
        const auto now = Clock::now();
        if (_events.empty() && !_stopped) {
            if (_steps.empty()) {
                if (!_expectGuestExit)
                    finish({});
                else if (now > _deadline)
                    finish("Timed out waiting for the guest to exit");
            } else if (now > _deadline)
                finish("Timed out waiting for " + std::string(_steps.front().name));
            else if (!_frame.pixels.empty() && now >= _after && (_changed || _steps.front().delay.count())) {
                _changed = false;
                if (_steps.front().ready(_frame)) {
                    auto step = std::move(_steps.front());
                    _steps.pop_front();
                    _deadline = now + (_steps.empty() && _expectGuestExit ? 180s : _stepTimeout);
                    _after = now + step.delay;
                    _changed = !step.input;
                    if (step.input) {
                        // Give the guest time to finish the dialog paint before sending input.
                        _inputAt = now + 60ms;
                        step.input();
                    }
                }
            }
        }
        if (_events.empty() || now < _inputAt)
            return false;
        event = _events.front();
        _events.pop_front();
        if (event.type == EventType::kMouseDown || event.type == EventType::kKeyDown)
            _inputAt = now + 35ms;
        return true;
    }

    void click(Point point, int clicks = 1) {
        _events.push_back({.type = EventType::kMouseDown,
                           .mouseX = point.x,
                           .mouseY = point.y,
                           .button = MouseButton::kLeft,
                           .clicks = clicks});
        _events.push_back({.type = EventType::kMouseUp,
                           .mouseX = point.x,
                           .mouseY = point.y,
                           .button = MouseButton::kLeft,
                           .clicks = clicks});
    }

    void drag(Point from, Point to) {
        _events.push_back(
            {.type = EventType::kMouseDown, .mouseX = from.x, .mouseY = from.y, .button = MouseButton::kLeft});
        _events.push_back({.type = EventType::kMouseMove, .mouseX = to.x, .mouseY = to.y});
        _events.push_back({.type = EventType::kMouseUp, .mouseX = to.x, .mouseY = to.y, .button = MouseButton::kLeft});
    }

    void move(Point screen, float dx, float dy) {
        _events.push_back(
            {.type = EventType::kMouseMove, .mouseX = screen.x, .mouseY = screen.y, .moveX = dx, .moveY = dy});
    }

    void press(uint32_t key, uint16_t mods = 0) {
        _events.push_back({.type = EventType::kKeyDown, .key = key, .mods = mods});
        _events.push_back({.type = EventType::kKeyUp, .key = key, .mods = mods});
    }

    void enterText(const char *name) {
        Event event{.type = EventType::kTextInput};
        std::snprintf(event.text, sizeof(event.text), "%s", name);
        _events.push_back(event);
    }

    const Surface &frame() const { return _frame; }
    bool passed() const { return (_stopped || _expectGuestExit) && _error.empty() && _steps.empty(); }
    const std::string &error() const { return _error; }

private:
    void finish(std::string error) {
        _error = std::move(error);
        _stopped = true;
        _events.push_back({.type = EventType::kQuit});
    }

    std::deque<Step> _steps;
    std::deque<Event> _events;
    Surface _frame;
    std::chrono::seconds _stepTimeout;
    Clock::time_point _deadline = Clock::now() + 120s;
    Clock::time_point _after{};
    Clock::time_point _inputAt{};
    bool _changed = false;
    bool _stopped = false;
    bool _expectGuestExit = false;
    bool _relativeMouse = false;
    std::string _error;
    std::function<bool(std::string_view, std::string_view)> _confirmQuit;
    std::function<void(const Surface &)> _observe;
};

enum class Opponent { kDefault, kHuman, kComputer };

void openTable(RetailTestSystem &system, const Table &table, Opponent opponent = Opponent::kDefault) {
    system.add({"title screen", title, [&] { system.click(table.pedestal); }});
    if (opponent != Opponent::kDefault) {
        system.add(
            {"player setup", [](const Surface &f) { return blueAt(f, {85, 133}); }, [&] { system.click({296, 284}); }});
        system.add({"player dropdown", [](const Surface &f) { return blueAt(f, {212, 297}) || blueAt(f, {212, 314}); },
                    [&, opponent] { system.click({239, opponent == Opponent::kComputer ? 341 : 314}); }});
    }
    system.add({"confirm player setup", [](const Surface &f) { return blueAt(f, {85, 133}); },
                [&] { system.click({363, 317}); }});
}

constexpr Rect kChance{582, 399, 613, 418};
constexpr Rect kPlayer{567, 32, 626, 49};

std::string playerOneTotal(const Surface &frame) {
    // The total changes from cyan to white when the active player changes.
    std::string ink;
    for (int y = 459; y < 474; ++y)
        for (int x = 20; x < 114; ++x) {
            const auto color = pixel(frame, {x, y});
            ink.push_back(*std::max_element(color.begin(), color.end()) > 128 ? '1' : '0');
        }
    return ink;
}

std::optional<Point> tripleCup(const Surface &frame, const Surface &before) {
    // The raised cup can lean left or right. Locate its gold face on the grey tray.
    int sum = 0;
    int columns = 0;
    for (int x = 200; x < 414; x += 4) {
        int matches = 0;
        for (int y = 268; y < 292; y += 4) {
            const auto color = pixel(frame, {x, y});
            if (color[0] > color[2] + 25 && color[1] > color[2] + 20 && pixel(before, {x, y})[2] > color[2] + 20)
                ++matches;
        }
        if (matches >= 3) {
            sum += x;
            ++columns;
        }
    }
    if (columns < 6)
        return {};
    return Point{sum / columns, 280};
}

void roll(RetailTestSystem &system, const Table &table, std::string *emptyChance = nullptr,
          Surface *beforeRoll = nullptr, Point scoreCell = {}) {
    system.add({"Roll 1",
                [&table, emptyChance, beforeRoll, scoreCell](const Surface &f) {
                    if (fingerprint(f, table.plaque) != table.ready)
                        return false;
                    if (emptyChance)
                        *emptyChance = fingerprint(f, kChance);
                    if (beforeRoll) {
                        // The Roll 1 plaque can appear while the scorecard is still black.
                        const auto left = pixel(f, {scoreCell.x - 6, scoreCell.y});
                        const auto right = pixel(f, {scoreCell.x + 9, scoreCell.y});
                        if (*std::max_element(left.begin(), left.end()) < 160 &&
                            *std::max_element(right.begin(), right.end()) < 160)
                            return false;
                        *beforeRoll = f;
                    }
                    return true;
                },
                [&] { system.click(table.cup); }, 750ms});
    if (emptyChance) {
        system.add({"cup captures relative motion", [&](const Surface &) { return system.relativeMouse(); },
                    [&] { system.move(table.cup, 1, 0); }, 150ms});
    }
    if (!beforeRoll || table.id != "triple") {
        system.add({"raised cup", [](const Surface &) { return true; }, [&] { system.click(table.tip); }, 1ms});
        system.add(
            {"Roll 2",
             [&](const Surface &f) { return !system.relativeMouse() && fingerprint(f, table.plaque) == table.rolled; },
             {},
             1ms});
        return;
    }

    const auto retry = std::make_shared<Clock::time_point>();
    system.add({"raised Triple cup", [beforeRoll](const Surface &f) { return tripleCup(f, *beforeRoll).has_value(); },
                [&, beforeRoll, retry] {
                    system.click(*tripleCup(system.frame(), *beforeRoll));
                    *retry = Clock::now() + 1s;
                },
                1ms});
    system.add({"Roll 2 after tipping the Triple cup",
                [&, beforeRoll, retry](const Surface &f) {
                    const auto plaque = fingerprint(f, table.plaque);
                    if (plaque == table.rolled)
                        return true;
                    const auto now = Clock::now();
                    if (plaque == table.ready && now >= *retry) {
                        if (const auto cup = tripleCup(f, *beforeRoll))
                            system.click(*cup);
                        *retry = now + 1s;
                    }
                    return false;
                },
                {},
                1ms});
}

bool run(RetailTestSystem &system, yahtzee::HostOptions options, const std::filesystem::path &failure) {
    options.system = &system;
    if (!options.log)
        options.log = [](const std::string &line) { std::fputs(line.c_str(), stderr); };
    const Error error = yahtzee::runRetail(options);
    if (!error && system.passed())
        return true;
    std::fprintf(stderr, "%s\n",
                 error                    ? error.message.c_str()
                 : system.error().empty() ? "Guest exited before the checks finished"
                                          : system.error().c_str());
    const auto &frame = system.frame();
    if (!frame.pixels.empty())
        writeFile(failure, image::encodePng({frame.w, frame.h, frame.pixels}));
    return false;
}

struct ChanceTurn {
    std::string empty;
    std::string provisional;
    std::string player;
    std::string emptyTotal;
};

void scoreChance(RetailTestSystem &system, ChanceTurn &turn, const Table &table) {
    openTable(system, table, Opponent::kHuman);
    roll(system, table, &turn.empty);
    system.add({"provisional Chance score",
                [&](const Surface &f) {
                    turn.provisional = fingerprint(f, kChance);
                    turn.player = fingerprint(f, kPlayer);
                    turn.emptyTotal = playerOneTotal(f);
                    return turn.provisional != turn.empty;
                },
                [&] { system.click({596, 407}); }});
}

bool checkClassic(const yahtzee::HostOptions &options, const std::filesystem::path &work, const Table &table) {
    auto undoOptions = options;
    undoOptions.saves = work / "undo";
    std::error_code error;
    if (!std::filesystem::create_directory(undoOptions.saves, error))
        return false;
    RetailTestSystem undo;
    ChanceTurn undone;
    scoreChance(undo, undone, table);
    undo.add({"committed Chance score and hand-off",
              [&](const Surface &f) { return handoff(f) && playerOneTotal(f) != undone.emptyTotal; },
              [&] { undo.click({365, 259}); }});
    undo.add({"Undo restoring the provisional score", [&](const Surface &f) {
                  return !handoff(f) && fingerprint(f, kChance) == undone.provisional &&
                         playerOneTotal(f) == undone.emptyTotal;
              }});
    if (!run(undo, undoOptions, work / "undo-failure.png"))
        return false;

    RetailTestSystem play;
    ChanceTurn turn;
    std::string committedTotal;
    std::string savedPlayer;
    const auto save = options.saves / "retail-check.yat";
    scoreChance(play, turn, table);
    play.add({"committed Chance score and hand-off",
              [&](const Surface &f) {
                  if (!handoff(f))
                      return false;
                  committedTotal = playerOneTotal(f);
                  return committedTotal != turn.emptyTotal;
              },
              [&] { play.click({270, 259}); }, 250ms});
    play.add({"Player Two's turn with the prompt fully removed",
              [&](const Surface &f) {
                  if (fingerprint(f, kPlayer) == turn.player || playerOneTotal(f) != committedTotal)
                      return false;
                  if (pixel(f, {200, 210}) == std::array<uint8_t, 3>{192, 192, 192} ||
                      pixel(f, {234, 248}) == std::array<uint8_t, 3>{255, 255, 255})
                      return false;
                  savedPlayer = fingerprint(f, kPlayer);
                  return true;
              },
              [&] { play.click({63, 9}); }, 1ms});
    play.add({"File menu to save", fileMenu, [&] { play.click({53, 148}); }});
    play.add({"save file picker", filePicker, [&] {
                  play.enterText("retailX-check");
                  play.press(key::kHome);
                  for (int i = 0; i < 6; ++i)
                      play.press(key::kRight);
                  play.press(key::kDelete);
                  play.press(key::kReturn);
              }});
    play.add({"written save",
              [&](const Surface &f) {
                  std::error_code error;
                  const auto size = std::filesystem::file_size(save, error);
                  return !filePicker(f) && !error && size > 0;
              },
              {},
              1ms});
    if (!run(play, options, work / "save-failure.png"))
        return false;

    RetailTestSystem reload;
    openTable(reload, table);
    reload.add({"fresh table before loading",
                [&](const Surface &f) {
                    return fingerprint(f, table.plaque) == table.ready && playerOneTotal(f) == turn.emptyTotal;
                },
                [&] { reload.click({63, 9}); }});
    reload.add({"File menu to load", fileMenu, [&] { reload.click({53, 128}); }});
    reload.add({"load file picker", filePicker, [&] { reload.click({174, 171}, 2); }});
    reload.add({"restored score and turn", [&](const Surface &f) {
                    return !filePicker(f) && fingerprint(f, kPlayer) == savedPlayer &&
                           playerOneTotal(f) == committedTotal;
                }});
    if (!run(reload, options, work / "load-failure.png"))
        return false;
    std::puts("Classic: verified Undo and restored a saved Chance score and next player after relaunch");
    return true;
}

bool checkWindowsUi(const yahtzee::HostOptions &options, const std::filesystem::path &work) {
    RetailTestSystem system;
    constexpr Rect kOptionsArea{108, 154, 528, 323};
    constexpr Rect kTripleIcon{162, 40, 243, 106};
    std::string tableUnderOptions;
    std::string tripleIcon;
    bool switching = false;
    bool flashed = false;
    const auto scoresVisible = [](const Surface &f) {
        return pixel(f, {3, 3}) == std::array<uint8_t, 3>{113, 125, 62} &&
               pixel(f, {530, 440}) == std::array<uint8_t, 3>{192, 192, 192};
    };
    system.observeFrames([&](const Surface &f) { flashed |= switching && !scoresVisible(f); });
    openTable(system, kClassic);
    system.add({"Classic before Options",
                [&](const Surface &f) {
                    if (fingerprint(f, kClassic.plaque) != kClassic.ready)
                        return false;
                    tableUnderOptions = fingerprint(f, kOptionsArea);
                    return true;
                },
                [&] { system.click({256, 9}); }});
    system.add(
        {"Options menu", [](const Surface &f) { return blueAt(f, {190, 71}); }, [&] { system.click({234, 71}); }, 1ms});
    system.add({"Game Settings dialog", [](const Surface &f) { return blueAt(f, {430, 160}); },
                [&] { system.press(key::kEscape); }, 1ms});
    system.add({"table restored without further input",
                [&](const Surface &f) { return fingerprint(f, kOptionsArea) == tableUnderOptions; },
                [&] { system.click({63, 9}); }, 1ms});
    system.add({"File menu to High Scores", fileMenu, [&] { system.click({60, 90}); }});
    system.add({"Classic high scores", scoresVisible,
                [&] {
                    tripleIcon = fingerprint(system.frame(), kTripleIcon);
                    switching = true;
                    system.click({204, 76});
                },
                250ms});
    system.add({"Triple high scores",
                [&](const Surface &f) { return scoresVisible(f) && fingerprint(f, kTripleIcon) != tripleIcon; },
                [&] {
                    switching = false;
                    system.click({551, 439});
                },
                1ms});
    roll(system, kClassic);
    if (!run(system, options, work / "failure.png"))
        return false;
    if (flashed) {
        std::fputs("High Scores exposed an incomplete frame during the mode switch\n", stderr);
        return false;
    }
    std::puts("Windows UI: restored the table after Game Settings and switched High Scores without exposing a repaint");
    return true;
}

bool checkClassicExit(const yahtzee::HostOptions &options, const std::filesystem::path &work, const Table &table) {
    RetailTestSystem system;
    int confirmations = 0;
    bool localized = true;
    system.expectGuestExit();
    system.onQuitConfirmation([&](std::string_view message, std::string_view caption) {
        const std::string_view keyword = options.language == "fr"   ? "quitter"
                                         : options.language == "de" ? "beenden"
                                                                    : "exit";
        const std::string_view expectedCaption = options.language == "fr"   ? "Quitter Yahtzee"
                                                 : options.language == "de" ? "Yahtzee beenden"
                                                                            : "Exit Yahtzee";
        localized = localized && caption == expectedCaption && message.find(keyword) != std::string_view::npos;
        return ++confirmations == 2;
    });
    openTable(system, table);
    system.add({"ready table before cancelling Exit",
                [&](const Surface &f) { return fingerprint(f, table.plaque) == table.ready; },
                [&] { system.click({63, 9}); }});
    system.add({"choose Exit and keep playing", fileMenu, [&] { system.click({52, 188}); }, 250ms});
    system.add({"cancelled Exit", [&](const Surface &) { return localized && confirmations == 1; }, {}, 1ms});
    roll(system, table);
    system.add({"open File after continuing play", [](const Surface &) { return true; }, [&] { system.click({63, 9}); },
                250ms});
    system.add({"choose Exit and confirm", fileMenu, [&] { system.click({52, 188}); }});
    if (!run(system, options, work / "failure.png") || !localized || confirmations != 2)
        return false;
    std::puts("Classic: cancelled the localized Exit confirmation, rolled again, then confirmed Exit");
    return true;
}

bool checkMissingDisc(const yahtzee::HostOptions &options, const std::filesystem::path &work) {
    const auto prompt = [](const Surface &frame) {
        return pixel(frame, {118, 218}) == std::array<uint8_t, 3>{75, 75, 75} &&
               pixel(frame, {122, 226}) == std::array<uint8_t, 3>{211, 211, 211} && blueAt(frame, {123, 248});
    };
    RetailTestSystem system;
    for (const Table &table : std::span(kTables).subspan(1)) {
        system.add({"title before " + std::string(table.name), title,
                    [&system, pedestal = table.pedestal] { system.click(pedestal); }});
        system.add({"open mode without a disc", [&](const Surface &f) { return prompt(f) || blueAt(f, {85, 133}); },
                    [&] {
                        if (!prompt(system.frame()))
                            system.click({363, 317});
                    },
                    1ms});
        system.add({"missing-disc prompt", prompt, [&] { system.press(key::kReturn); }, 250ms});
        system.add({"return to the title", [&](const Surface &frame) { return title(frame) && !prompt(frame); }});
    }
    if (!run(system, options, work / "failure.png"))
        return false;
    std::puts("Missing disc: dismissed the prompt and returned to the title from all four CD modes");
    return true;
}

constexpr std::array kClassicRows{69, 93, 117, 138, 162, 186, 267, 290, 313, 338, 360, 386, 409};
constexpr std::array kTripleRows{67, 92, 115, 140, 162, 186, 265, 289, 312, 333, 355, 380, 402};
constexpr std::array kPaintedRows{33,  50,  69,  86,  103, 121, 175, 192, 210, 228,
                                  246, 296, 313, 332, 350, 368, 387, 406, 424, 444};
constexpr std::array kPyramidRows{74, 106, 138, 169, 265, 289, 312, 338, 362, 386, 410};
constexpr std::array kClassicColumns{596};
constexpr std::array kTripleColumns{560, 590, 620};
constexpr std::array kVariantColumns{600};

using Ink = std::vector<uint16_t>;

Ink readInk(const Surface &frame, Rect area, uint8_t shade, const Surface *background = nullptr) {
    Ink columns(size_t(area.width()));
    for (int y = area.top; y < area.bottom; ++y)
        for (int x = area.left; x < area.right; ++x) {
            const auto color = pixel(frame, {x, y});
            if (color == std::array{shade, shade, shade} && (!background || pixel(*background, {x, y}) != color))
                columns[size_t(x - area.left)] |= uint16_t(1u << (y - area.top));
        }
    return columns;
}

// Compare visible tabular digits and keep the clock-dependent scores out of records.
std::optional<int> readNumber(const Surface &frame, Rect area, uint8_t shade, const Surface *background = nullptr) {
    static const auto kDigits = [] {
        std::array<Ink, 10> masks;
        for (size_t digit = 0; digit < masks.size(); ++digit) {
            Surface glyph;
            glyph.create(yahtzee::kScoreFont.advance, yahtzee::kScoreFont.capHeight, PixelFormat::kRGBA32);
            const Rect bounds{0, 0, glyph.w, glyph.h};
            yahtzee::kScoreFont.draw(glyph, 0, 0, std::to_string(digit), {255, 255, 255}, bounds);
            masks[digit] = readInk(glyph, bounds, 255);
        }
        return masks;
    }();
    for (int y = area.top; y + yahtzee::kScoreFont.capHeight <= area.bottom; ++y) {
        const Rect band{area.left, y, area.right, y + yahtzee::kScoreFont.capHeight};
        const auto columns = readInk(frame, band, shade, background);
        const auto used = [](uint16_t column) { return column != 0; };
        const auto first = std::find_if(columns.begin(), columns.end(), used);
        if (first == columns.end())
            continue;
        const auto last = std::find_if(columns.rbegin(), columns.rend(), used).base();
        const auto allInk = background ? readInk(frame, band, shade) : columns;
        for (int padding = 0; padding < yahtzee::kScoreFont.advance && first - columns.begin() >= padding; ++padding) {
            int result = 0;
            auto next = first - padding;
            for (; next < last; next += yahtzee::kScoreFont.advance) {
                if (columns.end() - next < yahtzee::kScoreFont.advance)
                    break;
                const auto digit = std::find_if(kDigits.begin(), kDigits.end(), [&](const Ink &mask) {
                    // The texture can already contain pixels the same shade as the score.
                    const auto start = size_t(next - columns.begin());
                    for (size_t i = 0; i < mask.size(); ++i) {
                        if ((next[i] & mask[i]) != next[i] || (allInk[start + i] & mask[i]) != mask[i])
                            return false;
                    }
                    return true;
                });
                if (digit == kDigits.end())
                    break;
                result = result * 10 + int(digit - kDigits.begin());
            }
            if (next >= last)
                return result;
        }
    }
    return {};
}

std::optional<int> cellScore(const Surface &frame, const Surface &background, Point cell, uint8_t shade) {
    return readNumber(frame, {cell.x - 13, cell.y - 14, cell.x + 14, cell.y + 7}, shade, &background);
}

bool highScores(const Surface &frame) {
    return pixel(frame, {505, 430}) == std::array<uint8_t, 3>{192, 192, 192} &&
           pixel(frame, {580, 435}) == std::array<uint8_t, 3>{192, 192, 192} &&
           pixel(frame, {599, 427}) == std::array<uint8_t, 3>{96, 96, 96};
}

std::filesystem::path iniPath(const yahtzee::HostOptions &options) {
    const auto windows = options.saves / "WINDOWS";
    return fs::findFile(windows, "YAHTZEE.INI").value_or(windows / "YAHTZEE.INI");
}

bool savedScore(const Config &config, const std::string &section, int rank, std::string_view player, int score) {
    const auto index = std::to_string(rank);
    return config.get(section, "Player" + index) == player &&
           config.get(section, "Score" + index) == std::to_string(score);
}

const char *retailPlayer(std::string_view language, size_t player) {
    if (language == "fr")
        return player == 0 ? "Joueur Un" : "Joueur Deux";
    if (language == "de")
        return player == 0 ? "Spieler Eins" : "Spieler Zwei";
    return player == 0 ? "Player One" : "Player Two";
}

void exitTrace(RetailTestSystem &system, std::ostream &trace) {
    system.add({"exit from title or File menu", [](const Surface &f) { return !highScores(f); },
                [&] {
                    if (title(system.frame())) {
                        trace << "mark\texit\n";
                        system.click({560, 441});
                        return;
                    }
                    system.click({63, 9});
                    system.add({"choose Exit",
                                [](const Surface &f) {
                                    constexpr std::array<uint8_t, 3> kMenuFace{211, 211, 211};
                                    return pixel(f, {70, 77}) == kMenuFace && pixel(f, {70, 180}) == kMenuFace;
                                },
                                [&] {
                                    trace << "mark\texit\n";
                                    system.click({52, 188});
                                }});
                },
                1ms});
}

bool checkSoloMatch(const yahtzee::HostOptions &options, const std::filesystem::path &work, const Table &table,
                    std::span<const int> rows, std::span<const int> columns, int faces, std::ostream *trace = nullptr) {
    RetailTestSystem system(trace ? 90s : 20s);
    const auto *player = retailPlayer(options.language, 0);
    Surface beforeRoll;
    int expected = 0;
    std::optional<int> observed;
    Point selected{};
    int total = 0;
    int finalScore = 0;
    if (trace) {
        system.expectGuestExit();
        system.add({"rendered title", title, [&] { *trace << "mark\ttitle\n"; }});
    }
    openTable(system, table);
    if (trace)
        system.add({"rendered table", [&](const Surface &f) { return fingerprint(f, table.plaque) == table.ready; },
                    [&] { *trace << "mark\ttable\n"; }});
    size_t turnNumber = 0;
    for (const int x : columns) {
        for (const int y : rows) {
            ++turnNumber;
            const Point cell{x, y};
            const bool first = x == columns.front() && y == rows.front();
            const bool last = x == columns.back() && y == rows.back();
            roll(system, table, nullptr, &beforeRoll, cell);
            const std::string turn = std::to_string(x) + "," + std::to_string(y);
            system.add({"provisional score at " + turn,
                        [&, cell, first, x](const Surface &f) {
                            const auto chance = cellScore(f, beforeRoll, {x, rows.back()}, 128);
                            if (chance.value_or(0) <= 0)
                                return false;
                            if (first) {
                                int sum = 0;
                                int dice = 0;
                                for (int face = 1; face <= faces; ++face) {
                                    const int points =
                                        cellScore(f, beforeRoll, {x, rows[size_t(face - 1)]}, 128).value_or(0);
                                    if (points % face)
                                        return false;
                                    sum += points;
                                    dice += points / face;
                                }
                                if (sum != chance || dice != 5)
                                    return false;
                                if (columns.size() == 3 &&
                                    (cellScore(f, beforeRoll, {columns[1], rows.back()}, 128) != sum * 2 ||
                                     cellScore(f, beforeRoll, {columns[2], rows.back()}, 128) != sum * 3))
                                    return false;
                                if (table.id == "painted") {
                                    int colors = 0;
                                    for (const int row : rows.subspan(6, 5))
                                        colors += cellScore(f, beforeRoll, {x, row}, 128).value_or(0);
                                    if (colors != sum)
                                        return false;
                                }
                            }
                            selected = cell;
                            observed.reset();
                            expected = cellScore(f, beforeRoll, cell, 128).value_or(0);
                            return true;
                        },
                        [&, cell, turnNumber] {
                            if (trace)
                                *trace << "mark\trolled\t" << turnNumber << '\n';
                            system.click(cell);
                        },
                        200ms});
            if (!last)
                system.add({"committed score at " + turn,
                            [&, cell, turnNumber](const Surface &f) {
                                if (fingerprint(f, table.plaque) != table.ready)
                                    return false;
                                observed = cellScore(f, beforeRoll, cell, 0);
                                if (observed != expected)
                                    return false;
                                total += expected;
                                if (trace)
                                    *trace << "mark\tscored\t" << turnNumber << '\n';
                                return true;
                            },
                            {},
                            1ms});
        }
    }
    system.add({"final high-score screen",
                [&](const Surface &f) {
                    if (!highScores(f))
                        return false;
                    const auto score = readNumber(f, {404, 124, 444, 144}, 255);
                    if (!score)
                        return false;
                    finalScore = *score;
                    return finalScore >= total + expected;
                },
                [&] {
                    const auto &frame = system.frame();
                    writeFile(work / "high-scores.png", image::encodePng({frame.w, frame.h, frame.pixels}));
                    if (trace)
                        *trace << "mark\tscored\t" << turnNumber << "\nmark\thigh-score\t" << finalScore << '\n';
                    system.click({550, 440});
                },
                trace ? 350ms : 1ms});
    system.add({"persisted high score",
                [&](const Surface &) {
                    Config config;
                    return !config.load(iniPath(options)) &&
                           savedScore(config, std::string(table.name) + " HighScores", 0, player, finalScore);
                },
                {},
                1ms});
    if (trace)
        exitTrace(system, *trace);
    if (!run(system, options, work / "failure.png")) {
        if (selected.x)
            std::fprintf(stderr, "Score at %d,%d: expected %d, read %s\n", selected.x, selected.y, expected,
                         observed ? std::to_string(*observed).c_str() : "no number");
        if (!beforeRoll.pixels.empty())
            writeFile(work / "before-roll.png", image::encodePng({beforeRoll.w, beforeRoll.h, beforeRoll.pixels}));
        return false;
    }
    std::printf("%s: verified scoring through %zu turns and saved the displayed high score\n",
                std::string(table.name).c_str(), rows.size() * columns.size());
    return true;
}

bool battleNotice(const Surface &frame) {
    return blueAt(frame, {320, 209}) && pixel(frame, {320, 241}) == std::array<uint8_t, 3>{192, 192, 192} &&
           pixel(frame, {283, 253}) == std::array<uint8_t, 3>{255, 255, 255};
}

// Whether `label` is the black text in `area`, as the dialog font draws it.
bool textIn(const Surface &frame, Rect area, std::string_view label) {
    Surface expected;
    expected.create(yahtzee::kDialogFont.measure(label), yahtzee::kDialogFont.inkHeight(), PixelFormat::kRGBA32);
    yahtzee::kDialogFont.draw(expected, 0, 0, label, {255, 255, 255}, {0, 0, expected.w, expected.h});
    const auto black = [&](int x, int y) { return pixel(frame, {x, y}) == std::array<uint8_t, 3>{0, 0, 0}; };
    int left = area.right;
    int top = area.bottom;
    int right = area.left;
    for (int y = area.top; y < area.bottom; ++y)
        for (int x = area.left; x < area.right; ++x)
            if (black(x, y)) {
                left = std::min(left, x);
                top = std::min(top, y);
                right = std::max(right, x);
            }
    // The drawn text's last inked column: most labels end in a blank one,
    // but not one ending in ')'.
    int inkRight = 0;
    for (int y = 0; y < expected.h; ++y)
        for (int x = 0; x < expected.w; ++x)
            if (pixel(expected, {x, y}) == std::array<uint8_t, 3>{255, 255, 255})
                inkRight = std::max(inkRight, x);
    if (right - left != inkRight || top + expected.h > area.bottom)
        return false;
    for (int y = 0; y < expected.h; ++y)
        for (int x = 0; x < expected.w; ++x)
            if (black(left + x, top + y) != (pixel(expected, {x, y}) == std::array<uint8_t, 3>{255, 255, 255}))
                return false;
    return true;
}

bool turnNotice(const Surface &frame, std::string_view label) {
    return handoff(frame) && textIn(frame, {220, 211, 415, 237}, label);
}

// The human asked again to score the green dice: its click on a category
// came before the game took the roll, and was lost.
bool greenScoringNotice(const Surface &frame) {
    return battleNotice(frame) &&
           textIn(frame, {176, 218, 464, 246}, "Player One must now choose a scoring option (using green dice)");
}

bool battleHandoff(const Surface &frame, size_t player, bool leads, std::string_view language = "en") {
    const std::string name = retailPlayer(language, player);
    if (language == "fr") {
        const std::string prefix = leads ? "C'est encore au tour de " : "C'est au tour de ";
        return turnNotice(frame, prefix + name);
    }
    if (language == "de")
        return turnNotice(frame, name + (leads ? " ist nochmals an der Reihe" : " ist an der Reihe"));
    return turnNotice(frame, name + (leads ? " is up again" : " is up"));
}

void rollBattle(RetailTestSystem &system, const Table &table, const std::string &label) {
    system.add({label + " raise cup", [](const Surface &) { return true; }, [&] { system.click(table.cup); }, 1200ms});
    system.add({label + " tip cup",
                [&](const Surface &f) {
                    if (handoff(f))
                        return false;
                    const auto plaque = fingerprint(f, table.plaque);
                    return plaque == table.ready || plaque == table.rolled;
                },
                [&] {
                    if (fingerprint(system.frame(), table.plaque) == table.ready)
                        system.click(table.tip);
                },
                1ms});
    // Give the board time to settle after the plaque advances.
    system.add({label + " rolled",
                [&](const Surface &f) {
                    return !system.relativeMouse() && !handoff(f) && fingerprint(f, table.plaque) == table.rolled;
                },
                {},
                300ms});
}

void playBattleGreen(RetailTestSystem &system, const Table &table, Point cell, const std::string &label,
                     const std::function<bool(const Surface &)> &scoringNotice = {}) {
    rollBattle(system, table, label + " green dice");
    system.add({label + " choose category with green dice", [](const Surface &) { return true; },
                [&, cell] { system.click(cell); }, 1ms});
    system.add({label + " explain green dice must wait", battleNotice, [&] { system.click({320, 264}); }, 300ms});
    for (int attempt = 0; attempt < 3; ++attempt) {
        system.add({label + " bank the green dice", [](const Surface &) { return true; },
                    [&, scoringNotice] {
                        const auto &frame = system.frame();
                        if (battleNotice(frame)) {
                            if (!scoringNotice || !scoringNotice(frame))
                                system.press(key::kReturn);
                        } else if (!handoff(frame)) {
                            system.click(table.cup);
                        }
                    },
                    900ms});
    }
}

void playBattleRound(RetailTestSystem &system, const Table &table, size_t round, Point cell,
                     std::string_view language = "en") {
    const auto label = "Battle round " + std::to_string(round + 1);
    if (round == 0)
        system.add({label + " opening table",
                    [&, language](const Surface &f) {
                        return fingerprint(f, table.plaque) == table.ready || battleHandoff(f, 0, false, language);
                    },
                    [&] {
                        if (handoff(system.frame()))
                            system.click({271, 262});
                    },
                    250ms});
    else
        system.add({label + " alternating lead",
                    [round, language](const Surface &f) { return battleHandoff(f, round % 2, true, language); },
                    [&] { system.click({271, 262}); }, 850ms});
    playBattleGreen(system, table, cell, label);
    system.add({label + " hand off to red dice",
                [round, language](const Surface &f) { return battleHandoff(f, 1 - round % 2, false, language); },
                [&] { system.click({271, 262}); }, 850ms});
    rollBattle(system, table, label + " red dice");
    system.add(
        {label + " score red dice", [](const Surface &) { return true; }, [&, cell] { system.click(cell); }, 1ms});
    system.add({label + " prompt to score green dice", battleNotice, [&] { system.press(key::kReturn); }, 300ms});
    system.add(
        {label + " score green dice", [](const Surface &) { return true; }, [&, cell] { system.click(cell); }, 850ms});
}

bool checkBattleMatch(const yahtzee::HostOptions &options, const std::filesystem::path &work, const Table &table) {
    constexpr std::array kRows{405, 69, 93, 116, 138, 164, 186, 262, 287, 310, 333, 356, 381};
    RetailTestSystem system;
    std::array<int, 2> scores{};
    openTable(system, table);
    for (size_t round = 0; round < kRows.size(); ++round)
        playBattleRound(system, table, round, {600, kRows[round]}, options.language);
    system.add({"Battle high-score screen",
                [&](const Surface &f) {
                    if (!highScores(f))
                        return false;
                    const auto first = readNumber(f, {404, 124, 444, 144}, 255);
                    const auto second = readNumber(f, {404, 145, 444, 164}, 255);
                    if (!first || !second || *first < *second)
                        return false;
                    scores = {*first, *second};
                    return true;
                },
                [&] {
                    const auto &frame = system.frame();
                    writeFile(work / "high-scores.png", image::encodePng({frame.w, frame.h, frame.pixels}));
                    system.click({550, 440});
                },
                1ms});
    system.add({"persisted Battle scores",
                [&](const Surface &) {
                    Config config;
                    if (config.load(iniPath(options)))
                        return false;
                    const auto matches = [&](std::string_view winner, std::string_view runnerUp) {
                        return savedScore(config, "Battle HighScores", 0, winner, scores[0]) &&
                               savedScore(config, "Battle HighScores", 1, runnerUp, scores[1]);
                    };
                    const auto *first = retailPlayer(options.language, 0);
                    const auto *second = retailPlayer(options.language, 1);
                    return matches(first, second) || matches(second, first);
                },
                {},
                1ms});
    if (!run(system, options, work / "failure.png"))
        return false;
    std::puts(
        "Battle: verified alternating leads and green/red scoring order through 13 rounds and saved both displayed scores");
    return true;
}

Point variantSaveCell(const Table &table) {
    if (table.id == "triple")
        return {590, kTripleRows.back()};
    if (table.id == "painted")
        return {600, kPaintedRows.back()};
    return {600, kPyramidRows.back()};
}

Ink variantTotals(const Surface &frame) {
    constexpr Rect kTotals{12, 458, 478, 474};
    auto totals = readInk(frame, kTotals, 255);
    for (int y = kTotals.top; y < kTotals.bottom; ++y)
        for (int x = kTotals.left; x < kTotals.right; ++x)
            if (pixel(frame, {x, y}) == std::array<uint8_t, 3>{0, 255, 255})
                totals[size_t(x - kTotals.left)] |= uint16_t(1u << (y - kTotals.top));
    return totals;
}

bool checkVariantTurn(const yahtzee::HostOptions &options, const std::filesystem::path &work, const Table &table) {
    RetailTestSystem system(40s);
    Surface beforeRoll;
    int provisional = 0;
    const Point cell = variantSaveCell(table);
    openTable(system, table, Opponent::kHuman);
    roll(system, table, nullptr, &beforeRoll, cell);
    system.add({"first provisional score",
                [&](const Surface &f) {
                    provisional = cellScore(f, beforeRoll, cell, 128).value_or(0);
                    return provisional > 0;
                },
                [&] { system.click(cell); }});
    system.add({"committed score and localized turn hand-off",
                [&](const Surface &f) {
                    return battleHandoff(f, 1, false, options.language) &&
                           cellScore(f, beforeRoll, cell, 0) == provisional;
                },
                [&] { system.click({270, 259}); }, 400ms});
    system.add({"open File after accepting the hand-off", [](const Surface &) { return true; },
                [&] { system.click({63, 9}); }});
    system.add({"table accepts input after hand-off", fileMenu});
    if (!run(system, options, work / "failure.png"))
        return false;
    std::printf("%s: committed the first score and accepted the localized hand-off to player two\n",
                std::string(table.name).c_str());
    return true;
}

bool checkBattleTurn(const yahtzee::HostOptions &options, const std::filesystem::path &work, const Table &table) {
    RetailTestSystem system(40s);
    Ink initialTotals;
    openTable(system, table, Opponent::kHuman);
    system.add({"initial Battle scores", [&](const Surface &f) {
                    if (fingerprint(f, table.plaque) != table.ready)
                        return false;
                    initialTotals = variantTotals(f);
                    return true;
                }});
    playBattleRound(system, table, 0, {600, 405}, options.language);
    system.add({"first scores and localized hand-off to the next leader",
                [&](const Surface &f) {
                    return battleHandoff(f, 1, true, options.language) && variantTotals(f) != initialTotals;
                },
                [&] { system.click({271, 262}); }, 350ms});
    system.add({"open File after accepting the hand-off", [](const Surface &) { return true; },
                [&] { system.click({63, 9}); }});
    system.add({"table accepts input after hand-off", fileMenu});
    if (!run(system, options, work / "failure.png"))
        return false;
    std::puts("Battle: checked the rule notice, scored both sides and accepted the localized hand-off to player two");
    return true;
}

bool checkVariantSave(const yahtzee::HostOptions &options, const std::filesystem::path &work, const Table &table) {
    const bool battle = table.id == "battle";
    const Point cell = battle ? Point{600, 405} : variantSaveCell(table);
    // Painted's scorecard has no title above the active player's name.
    const Rect player = table.id == "painted" ? Rect{563, 4, 629, 23} : kPlayer;
    const auto save = options.saves / "variant.yat";
    RetailTestSystem play;
    Surface beforeRoll;
    Ink totals;
    openTable(play, table, battle ? Opponent::kDefault : Opponent::kHuman);
    if (battle) {
        playBattleRound(play, table, 0, cell);
        play.add({"Player Two to lead round two", [](const Surface &f) { return battleHandoff(f, 1, true); },
                  [&] { play.click({271, 262}); }, 350ms});
    } else {
        roll(play, table, nullptr, &beforeRoll, cell);
        play.add({"positive score before saving",
                  [&](const Surface &f) { return cellScore(f, beforeRoll, cell, 128).value_or(0) > 0; },
                  [&] { play.click(cell); }});
        play.add({"Player Two hand-off", [](const Surface &f) { return battleHandoff(f, 1, false); },
                  [&] { play.click({270, 259}); }, 350ms});
    }
    play.add({"save at the turn hand-off",
              [&](const Surface &f) {
                  totals = variantTotals(f);
                  return true;
              },
              [&] { play.click({63, 9}); }});
    play.add({"File menu to save", fileMenu, [&] { play.click({53, 148}); }});
    play.add({"variant save picker", filePicker, [&] {
                  play.enterText("variant");
                  play.press(key::kReturn);
              }});
    play.add({"written variant save",
              [&](const Surface &f) {
                  std::error_code error;
                  const auto size = std::filesystem::file_size(save, error);
                  return !filePicker(f) && !error && size > 0;
              },
              {},
              1ms});
    if (!run(play, options, work / "save-failure.png"))
        return false;

    RetailTestSystem reload;
    std::string firstPlayer;
    openTable(reload, table);
    if (battle) {
        reload.add({"fresh Battle opening",
                    [&](const Surface &f) {
                        return fingerprint(f, table.plaque) == table.ready || battleHandoff(f, 0, false);
                    },
                    [&] {
                        if (handoff(reload.frame()))
                            reload.click({271, 262});
                    },
                    350ms});
    }
    reload.add({"fresh variant before loading",
                [&](const Surface &f) {
                    if (handoff(f) || fingerprint(f, table.plaque) != table.ready || variantTotals(f) == totals)
                        return false;
                    firstPlayer = fingerprint(f, player);
                    return true;
                },
                [&] { reload.click({63, 9}); }, 1ms});
    reload.add({"File menu to load", fileMenu, [&] { reload.click({53, 128}); }});
    reload.add({"variant load picker", filePicker, [&] { reload.click({174, 171}, 2); }});
    reload.add({"restored scores and active player",
                [&](const Surface &f) {
                    return !filePicker(f) && !handoff(f) && fingerprint(f, table.plaque) == table.ready &&
                           variantTotals(f) == totals && fingerprint(f, player) != firstPlayer;
                },
                {},
                350ms});
    if (battle)
        rollBattle(reload, table, "restored Battle leader");
    else
        roll(reload, table, nullptr, &beforeRoll, cell);
    if (!run(reload, options, work / "load-failure.png"))
        return false;
    std::printf("%s: restored a saved score and the next turn after relaunch, then completed a roll\n",
                std::string(table.name).c_str());
    return true;
}

bool checkComputer(const yahtzee::HostOptions &options, const std::filesystem::path &work) {
    RetailTestSystem system(40s);
    constexpr Point kCell{596, 407};
    Surface beforeRoll;
    openTable(system, kClassic, Opponent::kComputer);
    roll(system, kClassic, nullptr, &beforeRoll, kCell);
    system.add({"human Chance score",
                [&](const Surface &f) { return cellScore(f, beforeRoll, kCell, 128).value_or(0) > 0; },
                [&] { system.click(kCell); }, 250ms});
    system.add({"computer finished and returned control", [](const Surface &f) { return battleHandoff(f, 0, false); },
                [&] { system.click({270, 259}); }, 350ms});
    roll(system, kClassic);
    if (!run(system, options, work / "failure.png"))
        return false;
    Config config;
    if (config.load(iniPath(options)) || config.get("Players", "Player1") != "Mr. Dumb") {
        std::fputs("Expected Mr. Dumb as the second player\n", stderr);
        return false;
    }
    std::puts("Classic: Mr. Dumb completed a turn and Player One rolled again");
    return true;
}

bool checkBattleComputer(const yahtzee::HostOptions &options, const std::filesystem::path &work, const Table &table) {
    RetailTestSystem system(40s);
    bool redDiceRolled = false;
    const auto scoringNotice = [](const Surface &f) {
        // The computer can reach its red-dice scoring prompt before the test sees the hand-off.
        return battleNotice(f) && fingerprint(f, {222, 225, 418, 239}) == "2243b6ec1c5d67ebb1510437ee85bb8d";
    };
    openTable(system, table, Opponent::kComputer);
    system.add(
        {"Battle opening with a computer opponent",
         [&](const Surface &f) { return fingerprint(f, table.plaque) == table.ready || battleHandoff(f, 0, false); },
         [&] {
             if (handoff(system.frame()))
                 system.click({271, 262});
         },
         350ms});
    constexpr Point kChance{600, 405};
    playBattleGreen(system, table, kChance, "Human", scoringNotice);
    // The human's click on Chance can come before the game takes the roll
    // and be lost: then, the red dice rolled, the game asks the human again,
    // and is answered; the computer's own notices are left to it. Answered,
    // the computer scores its red dice at once and hands back to the human.
    bool chooseAgain = false;
    bool answered = false;
    bool handedBack = false;
    for (int step = 0; step < 4; ++step)
        system.add({"Battle hands off to Mr. Dumb",
                    [&](const Surface &f) {
                        redDiceRolled = scoringNotice(f);
                        handedBack = answered && turnNotice(f, "Player One is up");
                        return redDiceRolled || handedBack || greenScoringNotice(f) ||
                               turnNotice(f, "Mr. Dumb is up") || (chooseAgain && !battleNotice(f));
                    },
                    [&] {
                        const auto &frame = system.frame();
                        if (redDiceRolled || handedBack)
                            return;
                        if (greenScoringNotice(frame)) {
                            system.press(key::kReturn);
                            chooseAgain = answered = true;
                        } else if (chooseAgain) {
                            system.click(kChance);
                            chooseAgain = false;
                        } else {
                            system.click({271, 262});
                        }
                    },
                    850ms});
    system.add({"computer's red-dice scoring prompt",
                [&](const Surface &f) { return handedBack || scoringNotice(f); },
                {},
                1ms});
    if (!run(system, options, work / "failure.png"))
        return false;
    std::puts("Battle: Mr. Dumb took the red dice and rolled after the human green turn");
    return true;
}

class AudioCapture {
public:
    explicit AudioCapture(int rate)
        : _mixer(rate), _thread([this, rate](const std::stop_token &stop) {
              // WaveOut buffer completion depends on steady callbacks even while the guest is busy.
              const int frames = rate / 50;
              std::vector<int16_t> samples(size_t(frames) * 2);
              auto next = Clock::now();
              while (!stop.stop_requested()) {
                  _mixer.mix(samples.data(), frames);
                  const auto audible =
                      std::count_if(samples.begin(), samples.end(), [](int16_t sample) { return sample != 0; });
                  _audibleSamples.fetch_add(size_t(audible), std::memory_order_relaxed);
                  next += 20ms;
                  std::this_thread::sleep_until(next);
              }
          }) {}

    audio::Mixer &mixer() { return _mixer; }
    size_t audibleSamples() const { return _audibleSamples.load(std::memory_order_relaxed); }

private:
    audio::Mixer _mixer;
    std::atomic<size_t> _audibleSamples{0};
    std::jthread _thread;
};

bool setAudioOptions(const yahtzee::HostOptions &options, bool cd, bool loop, bool effects) {
    const auto windows = options.saves / "WINDOWS";
    const auto name = std::filesystem::path(options.executable).replace_extension(".INI").string();
    const auto ini = fs::findFile(windows, name).value_or(windows / name);
    std::error_code error;
    if (!std::filesystem::create_directories(ini.parent_path(), error))
        return false;
    Config config;
    if (config.load(ini))
        return false;
    config.set("Yahtzee", "cdMusic", cd ? "1" : "0");
    config.set("Yahtzee", "loopMusic", loop ? "1" : "0");
    config.set("Yahtzee", "soundEffects", effects ? "1" : "0");
    return !config.save();
}

bool checkAudio(const yahtzee::HostOptions &options, const std::filesystem::path &work) {
    for (const std::string_view mode : {"muted", "effects", "loop"}) {
        auto audioOptions = options;
        audioOptions.saves = work / mode;
        if (!setAudioOptions(audioOptions, false, mode == "loop", mode == "effects"))
            return false;
        RetailTestSystem system;
        AudioCapture capture(system.audioRate());
        audioOptions.mixer = &capture.mixer();
        size_t initial = 0;
        openTable(system, kClassic);
        system.add({"Classic ready for audio capture",
                    [&](const Surface &f) {
                        if (fingerprint(f, kClassic.plaque) != kClassic.ready)
                            return false;
                        initial = capture.audibleSamples();
                        return true;
                    },
                    {},
                    mode == "loop" ? 2s : 350ms});
        if (mode != "loop") {
            system.add({"idle table without Short Loop Music",
                        [&](const Surface &) { return capture.audibleSamples() == initial; },
                        {},
                        1ms});
            roll(system, kClassic);
            system.add({"let dice audio finish", [](const Surface &) { return true; }, {}, 500ms});
        }
        system.add({"completed audio capture", [](const Surface &) { return true; }, {}, 1ms});
        if (!run(system, audioOptions, work / (std::string(mode) + "-failure.png")))
            return false;
        const size_t heard = capture.audibleSamples() - initial;
        if (mode == "muted" ? heard != 0 : heard < 100) {
            std::fprintf(stderr, "Unexpected audio in %s mode with %zu nonzero samples\n", std::string(mode).c_str(),
                         heard);
            return false;
        }
    }
    std::puts("Audio: verified dice effects, idle short loop and silence during a muted roll");
    return true;
}

bool checkCdMusic(yahtzee::HostOptions options, const std::filesystem::path &work) {
    if (!setAudioOptions(options, true, false, false))
        return false;
    const Table classic = localizedTable(kClassic, options.language);
    RetailTestSystem system;
    AudioCapture capture(system.audioRate());
    options.mixer = &capture.mixer();
    std::optional<size_t> trackStart;
    options.log = [&](const std::string &line) {
        if (line.starts_with("CD music track 3 from "))
            trackStart = capture.audibleSamples();
        std::fputs(line.c_str(), stderr);
    };
    openTable(system, classic);
    system.add({"Classic CD track 03 and audible PCM",
                [&](const Surface &f) {
                    return fingerprint(f, classic.plaque) == classic.ready && trackStart &&
                           capture.audibleSamples() - *trackStart >= 1000;
                },
                {},
                1ms});
    if (!run(system, options, work / "failure.png"))
        return false;
    std::puts("CD music: Classic played track 03 and delivered PCM to the mixer");
    return true;
}

bool checkMovieAudio(yahtzee::HostOptions options, const std::filesystem::path &work) {
    if (!setAudioOptions(options, false, false, false))
        return false;
    RetailTestSystem system;
    AudioCapture capture(system.audioRate());
    options.mixer = &capture.mixer();
    size_t initial = 0;
    system.add({"intro playback and title",
                [&](const Surface &f) {
                    if (!title(f) || capture.audibleSamples() < 1000)
                        return false;
                    initial = capture.audibleSamples();
                    return true;
                },
                [&] { system.click({560, 441}); }, 1ms});
    system.add({"credits playback",
                [&](const Surface &f) { return !title(f) && capture.audibleSamples() - initial >= 1000; },
                {},
                1ms});
    if (!run(system, options, work / "failure.png"))
        return false;
    std::puts("Movies: verified PCM playback from the retail intro and credits");
    return true;
}

bool helpTextAt(const Surface &frame, Point position, std::string_view label, Color ink, int scale = 1) {
    Surface expected;
    expected.create(int(font::length(label)) * font::kAdvance * scale, font::kLineHeight * scale, PixelFormat::kRGBA32);
    font::drawText(expected, 0, 0, label, ink, scale);
    const std::array color{ink.r, ink.g, ink.b};
    for (int y = 0; y < expected.h; ++y)
        for (int x = 0; x < expected.w; ++x)
            if ((pixel(expected, {x, y}) == color) != (pixel(frame, {position.x + x, position.y + y}) == color))
                return false;
    return true;
}

bool helpHeading(const Surface &frame, std::string_view label) {
    return helpTextAt(frame, {24, 12}, label, {255, 230, 140}, 2);
}

bool helpContents(const Surface &frame) {
    return pixel(frame, {0, 12}) == std::array<uint8_t, 3>{30, 30, 90};
}

bool printedClassicTopic(const std::filesystem::path &path) {
    std::vector<uint8_t> bytes;
    if (!readFile(path, bytes) || bytes.empty())
        return false;
    const std::string_view html(reinterpret_cast<const char *>(bytes.data()), bytes.size());
    constexpr std::string_view kImage = "data:image/png;base64,iVBORw0KGgo";
    int illustrations = 0;
    for (size_t at = html.find(kImage); at != std::string_view::npos; at = html.find(kImage, at + kImage.size()))
        ++illustrations;
    return html.starts_with("<!doctype html>") &&
           html.find("<title>Classic Yahtzee</title>") != std::string_view::npos &&
           html.find("<h1>Classic Yahtzee</h1>") != std::string_view::npos &&
           html.find("<p>Classic Yahtzee</p>") == std::string_view::npos &&
           html.find("Full House") != std::string_view::npos &&
           html.find("Chance (Any combination)") != std::string_view::npos && illustrations == 9;
}

bool checkHelp(const yahtzee::HostOptions &options, const std::filesystem::path &work) {
    const auto blockedExport = options.saves / "help-pyramid-yahtzee-27.html";
    std::error_code error;
    if (!std::filesystem::create_directory(blockedExport, error))
        return false;
    RetailTestSystem system;
    openTable(system, kClassic);
    system.add({"Classic table", [](const Surface &f) { return fingerprint(f, kClassic.plaque) == kClassic.ready; },
                [&] { system.press(key::kF1); }});
    const bool hasContents = fs::findFile(options.game, "YAHTZEE.CNT") ||
                             (!options.disc.empty() && fs::findFile(options.disc, "YAHTZEE.CNT"));
    if (hasContents) {
        system.add({"retail contents tree", helpContents,
                    [&] {
                        for (const auto key : {key::kDown, key::kDown, key::kRight, key::kRight, key::kLeft, key::kLeft,
                                               key::kRight, key::kRight, key::kDown, key::kReturn})
                            system.press(key);
                    },
                    1ms});
    } else {
        system.add({"title fallback", helpContents, [&] { system.click({73, 104}); }, 160ms});
        system.add({"help index link",
                    [](const Surface &f) { return pixel(f, {24, 118}) == std::array<uint8_t, 3>{255, 255, 120}; },
                    [&] { system.click({68, 140}); }, 1ms});
    }
    constexpr std::array<uint8_t, 3> kThumb{112, 125, 204};
    const auto printNotice = [](const Surface &f) { return pixel(f, {40, 240}) == std::array<uint8_t, 3>{30, 30, 90}; };
    const auto printable = options.saves / "help-classic-yahtzee-25.html";
    system.add({"Classic rules illustration",
                [](const Surface &f) {
                    return helpHeading(f, "Classic Yahtzee") &&
                           pixel(f, {27, 307}) == std::array<uint8_t, 3>{255, 255, 255};
                },
                [&] { system.drag({610, 62}, {610, 444}); }, 1ms});
    system.add({"scrollbar reaches the bottom",
                [&](const Surface &f) { return pixel(f, {610, 441}) == kThumb && pixel(f, {610, 62}) != kThumb; },
                [&] { system.click({294, 465}); }, 1ms});
    system.add({"printable Classic topic",
                [&](const Surface &f) { return printNotice(f) && printedClassicTopic(printable); },
                [&] { system.press(key::kEscape); }, 1ms});
    system.add({"export preserves the scroll position",
                [&](const Surface &f) { return !printNotice(f) && pixel(f, {610, 441}) == kThumb; },
                [&] { system.click({475, 465}); }, 1ms});
    system.add({"return to Help browser", [](const Surface &f) { return helpHeading(f, "Yahtzee Help"); },
                [&] { system.click({152, 56}); }, 1ms});
    system.add({"keyword index",
                [](const Surface &f) { return pixel(f, {121, 50}) == std::array<uint8_t, 3>{60, 60, 140}; },
                [&] {
                    system.enterText("Loading saved games");
                    system.press(key::kReturn);
                },
                1ms});
    system.add({"keyword's Load command topic",
                [](const Surface &f) { return helpHeading(f, "Load command (File menu)"); },
                [&] { system.click({475, 465}); }, 1ms});
    system.add({"return to index", [](const Surface &f) { return helpHeading(f, "Yahtzee Help"); },
                [&] { system.click({244, 56}); }, 1ms});
    system.add({"Find tab", [](const Surface &f) { return pixel(f, {216, 50}) == std::array<uint8_t, 3>{60, 60, 140}; },
                [&] {
                    system.enterText("unused query");
                    system.press('a', keymod::kCtrl);
                    system.enterText("lesser pyramid");
                    system.press(key::kReturn);
                },
                1ms});
    system.add({"full-text result", [](const Surface &f) { return helpHeading(f, "Pyramid Yahtzee"); },
                [&] { system.press('p', keymod::kCtrl); }, 1ms});
    system.add({"export failure stays in Help",
                [&](const Surface &f) { return printNotice(f) && std::filesystem::is_directory(blockedExport); },
                [&] { system.press(key::kReturn); }, 1ms});
    system.add({"return to Pyramid rules",
                [&](const Surface &f) { return !printNotice(f) && helpHeading(f, "Pyramid Yahtzee"); },
                [&] { system.click({570, 465}); }, 1ms});
    roll(system, kClassic);
    if (!run(system, options, work / "failure.png"))
        return false;
    std::puts(
        "Help: opened retail topics, checked the Classic illustration, exported the illustrated page, searched the index and body, and resumed play");
    return true;
}

bool checkLocalizedHelp(const yahtzee::HostOptions &options, const std::filesystem::path &work, const Table &table) {
    const bool french = options.language == "fr";
    const auto browserTitle = french ? "Aide de Yahtzee" : "Yahtzee-Hilfe";
    constexpr Color kControlText{235, 235, 235};
    constexpr Color kControlHint{150, 200, 255};
    constexpr Color kSelectedControl{255, 255, 120};
    const char *indexQuery = french ? "REDÉMARRER JEU" : "EINFÜHRUNG";
    const char *findQuery = french ? "RÉDUIRE LA FENÊTRE" : "MEHR SPAẞ MACHT";
    const std::string_view indexTitle = french ? "Commande Redémarrer (Menu Fichier)" : "(Einführung):";
    const std::string_view findTitle = french ? "Commande Minimiser du système" : "(Einführung):";
    const std::string_view body = french ? "Utilisez cette commande pour réduire la fenêtre Yahtzee à une icône."
                                         : "Im Schüttelfieber? Es ist Zeit für Ultimate Yahtzee!";
    std::filesystem::path exported;
    const auto printedPage = [&] {
        std::error_code error;
        for (std::filesystem::directory_iterator it(options.saves, error), end; !error && it != end;
             it.increment(error)) {
            std::vector<uint8_t> bytes;
            if (it->path().extension() != ".html" || !readFile(it->path(), bytes) || bytes.empty())
                continue;
            const std::string_view html(reinterpret_cast<const char *>(bytes.data()), bytes.size());
            const std::string language = "<html lang=\"" + std::string(options.language) + "\">";
            exported = it->path();
            return html.starts_with("<!doctype html>") && html.find(language) != std::string_view::npos &&
                   html.find("<meta charset=\"utf-8\">") != std::string_view::npos &&
                   html.find("<h1>" + std::string(findTitle) + "</h1>") != std::string_view::npos &&
                   html.find(body) != std::string_view::npos;
        }
        return false;
    };
    const auto control = [&](const Surface &f, int left, int right, int y, std::string_view label) {
        return helpTextAt(f, {(left + right - int(font::length(label)) * font::kAdvance) / 2, y}, label, kControlText);
    };
    const auto printFeedback = [&](const Surface &f, bool success) {
        if (!helpContents(f) || pixel(f, {40, 240}) != std::array<uint8_t, 3>{30, 30, 90})
            return false;
        const auto heading = success ? (french ? "Prêt à imprimer" : "Druckdatei gespeichert")
                                     : (french ? "Échec de l'enregistrement" : "Speichern fehlgeschlagen");
        const auto message = success ? (french ? "Ouvrez le fichier HTML dans un navigateur et choisissez Imprimer."
                                               : "Öffnen Sie die HTML-Datei im Browser und wählen Sie Drucken.")
                                     : (french ? "Vérifiez que le dossier de sauvegarde est accessible en écriture."
                                               : "Prüfen Sie, ob der Speicherordner beschreibbar ist.");
        int top = 40;
        while (top < 240 && pixel(f, {34, top}) != std::array<uint8_t, 3>{30, 30, 90})
            ++top;
        return top < 240 && helpTextAt(f, {50, top + 17}, heading, kSelectedControl, 2) &&
               helpTextAt(f, {50, top + 48}, message, kControlText) &&
               control(f, 275, 365, 449 - top, french ? "Terminé" : "Fertig");
    };

    RetailTestSystem system;
    openTable(system, table);
    system.add({"Classic table", [&](const Surface &f) { return fingerprint(f, table.plaque) == table.ready; },
                [&] { system.press(key::kF1); }});
    system.add({"localized Help browser",
                [&](const Surface &f) {
                    return helpHeading(f, browserTitle) &&
                           helpTextAt(f, {33, 53}, french ? "Sommaire" : "Inhalt", kSelectedControl) &&
                           helpTextAt(f, {221, 53}, french ? "Rechercher" : "Suchen", kControlText) &&
                           control(f, 523, 616, 461, french ? "Fermer" : "Schließen");
                },
                [&] { system.press('i', keymod::kCtrl); }, 1ms});
    system.add({"Index tab",
                [&](const Surface &f) {
                    return helpTextAt(f, {127, 53}, "Index", kSelectedControl) &&
                           helpTextAt(f, {29, 81}, french ? "Saisissez un mot-clé" : "Stichwort eingeben",
                                      kControlHint);
                },
                [&] {
                    system.enterText(indexQuery);
                    system.press(key::kReturn);
                },
                1ms});
    system.add({"accented Index result", [&](const Surface &f) { return helpHeading(f, indexTitle); },
                [&] { system.press('f', keymod::kCtrl); }, 1ms});
    system.add({"Find tab",
                [&](const Surface &f) {
                    return helpTextAt(f, {29, 81}, french ? "Rechercher dans l'aide" : "Hilfetext durchsuchen",
                                      kControlHint);
                },
                [&] { system.enterText("no-such-topic-013"); }, 1ms});
    system.add({"localized empty search result",
                [&](const Surface &f) {
                    return helpTextAt(f, {24, 102}, french ? "Aucune rubrique trouvée" : "Keine passenden Themen",
                                      kControlText);
                },
                [&] {
                    system.press('a', keymod::kCtrl);
                    system.enterText(findQuery);
                    system.press(key::kReturn);
                },
                1ms});
    system.add({"accented Find result and text",
                [&](const Surface &f) {
                    return helpHeading(f, findTitle) && helpTextAt(f, {24, 80}, body, kControlText) &&
                           control(f, 224, 340, 461, french ? "Enreg. pour impr." : "Druckdatei sichern") &&
                           control(f, 346, 426, 461, french ? "Retour" : "Zurück") &&
                           control(f, 432, 517, 461, french ? "Rubriques" : "Themen");
                },
                [&] { system.press('p', keymod::kCtrl); }, 1ms});
    system.add({"localized print confirmation and accented export",
                [&](const Surface &f) { return printFeedback(f, true) && printedPage(); },
                [&] { system.press(key::kReturn); }, 1ms});
    bool blockedExport = false;
    system.add({"dismiss print confirmation", [&](const Surface &f) { return helpHeading(f, findTitle); },
                [&] {
                    std::error_code error;
                    if (std::filesystem::remove(exported, error))
                        blockedExport = std::filesystem::create_directory(exported, error);
                    if (blockedExport)
                        system.press('p', keymod::kCtrl);
                },
                1ms});
    system.add({"localized print failure", [&](const Surface &f) { return blockedExport && printFeedback(f, false); },
                [&] { system.press(key::kReturn); }, 1ms});
    system.add({"return to the topic after print failure", [&](const Surface &f) { return helpHeading(f, findTitle); },
                [&] { system.click({570, 465}); }, 1ms});
    roll(system, table);
    if (!run(system, options, work / "failure.png"))
        return false;
    std::puts("Help: verified localized controls, search, print feedback and the UTF-8 export");
    return true;
}

bool checkImport(const std::filesystem::path &source, const std::filesystem::path &dest) {
    const MetaEngine *engine = findEngine("yahtzee");
    const auto plans = engine ? engine->planImport(source) : std::vector<ImportPlan>{};
    const auto english =
        std::find_if(plans.begin(), plans.end(), [](const ImportPlan &plan) { return plan.game.language == "en"; });
    if (english == plans.end() || english->files.empty()) {
        std::fputs("Expected an English installation plan\n", stderr);
        return false;
    }
    const auto &plan = *english;
    if (Error error = runImport(plan, dest, {})) {
        std::fprintf(stderr, "%s\n", error.message.c_str());
        return false;
    }
    for (const auto &file : plan.files) {
        const auto sourceHash = fs::md5File(file.from, 0);
        if (!sourceHash || fs::md5File(dest / file.to, 0) != sourceHash) {
            std::fprintf(stderr, "Imported data differs from source: %s\n", file.to.c_str());
            return false;
        }
    }
    if (fs::findFile(source, "YAHTZEE.ID")) {
        for (const char *name : {"YAHTZEE.ID", "YAHTZEE.SMK", "CREDITS.SMK"}) {
            if (fs::findFile(source, name) && !fs::findFile(dest, name)) {
                std::fprintf(stderr, "Imported copy is missing CD file %s\n", name);
                return false;
            }
        }
    }
    if (engine->detect(dest).size() != 1) {
        std::fputs("The imported copy was not detected\n", stderr);
        return false;
    }
    std::puts("Import: copied the English installation and detected it at the destination");
    return true;
}

// A translation's text where the program shows it (T30): the players'
// dialog, the Options menu, Game Settings, the File menu and leaving's
// question, each saved as a picture in `work`. Leaving's question is the
// game's own message box, known by its caption's string number: it has to
// reach Reluva's, in the pack's words where there's a pack. With `typed`,
// Player One's name typed in its place first, shot as typed.png.
bool checkTranslation(const yahtzee::HostOptions &options, const std::filesystem::path &work,
                      const std::string &typed) {
    RetailTestSystem system;
    const auto shot = [&work](const Surface &frame, const char *name) {
        writeFile(work / name, image::encodePng({frame.w, frame.h, frame.pixels}));
    };
    std::string caption;
    std::string message;
    system.expectGuestExit();
    system.onQuitConfirmation([&](std::string_view text, std::string_view titleText) {
        message = text;
        caption = titleText;
        return true;
    });
    system.add({"title screen", title, [&] { system.click(kClassic.pedestal); }});
    // Once its die is drawn too, which comes a little after the dialog.
    system.add({"player setup",
                [](const Surface &f) {
                    return blueAt(f, {85, 133}) && pixel(f, {112, 204}) != std::array<uint8_t, 3>{192, 192, 192};
                },
                [&] {
                    shot(system.frame(), "players.png");
                    if (typed.empty()) {
                        system.click({363, 317});
                        return;
                    }
                    // Player One's box, its name taken off and the text typed.
                    system.click({130, 283});
                    system.press(key::kEnd);
                    for (int i = 0; i < 16; ++i)
                        system.press(key::kBackspace);
                    system.enterText(typed.c_str());
                },
                250ms});
    if (!typed.empty()) {
        // The next step comes once the letters are taken: half a second
        // more for the program to have drawn them.
        system.add({"name typed", [](const Surface &) { return true; }, {}, 500ms});
        system.add({"typed name", [](const Surface &) { return true; },
                    [&] {
                        shot(system.frame(), "typed.png");
                        system.click({363, 317});
                    },
                    250ms});
    }
    system.add({"Classic before Options",
                [&](const Surface &f) { return fingerprint(f, kClassic.plaque) == kClassic.ready; },
                [&] { system.click({256, 9}); }});
    system.add({"Options menu", [](const Surface &f) { return blueAt(f, {190, 71}); },
                [&] {
                    shot(system.frame(), "options-menu.png");
                    system.click({234, 71});
                },
                250ms});
    system.add({"Game Settings dialog", [](const Surface &f) { return blueAt(f, {430, 160}); },
                [&] {
                    shot(system.frame(), "settings.png");
                    system.press(key::kEscape);
                },
                250ms});
    system.add({"table after Game Settings",
                [&](const Surface &f) { return fingerprint(f, kClassic.plaque) == kClassic.ready; },
                [&] { system.click({63, 9}); }, 250ms});
    system.add({"File menu", fileMenu,
                [&] {
                    shot(system.frame(), "file-menu.png");
                    system.click({53, 148});
                },
                250ms});
    // Reluva's own: the Save dialog and the help.
    system.add({"Save dialog", filePicker,
                [&] {
                    shot(system.frame(), "save-dialog.png");
                    system.press(key::kEscape);
                },
                250ms});
    system.add({"table after the Save dialog",
                [&](const Surface &f) { return fingerprint(f, kClassic.plaque) == kClassic.ready; },
                [&] { system.press(key::kF1); }, 250ms});
    system.add({"help", helpContents,
                [&] {
                    shot(system.frame(), "help.png");
                    system.press(key::kEscape);
                },
                250ms});
    system.add({"table after the help",
                [&](const Surface &f) { return fingerprint(f, kClassic.plaque) == kClassic.ready; },
                [&] { system.click({63, 9}); }, 250ms});
    system.add({"File menu to leave", fileMenu, [&] { system.click({52, 188}); }, 250ms});
    if (!run(system, options, work / "failure.png"))
        return false;
    if (caption.empty()) {
        std::fputs("Leaving's question didn't reach Reluva: its caption wasn't known by its number\n", stderr);
        return false;
    }
    std::printf("Translation: the players' dialog, the Options menu, Game Settings, the File menu, the Save dialog "
                "and the help shown; "
                "leaving asked \"%s\": \"%s\"\n",
                caption.c_str(), message.c_str());
    return true;
}

int cmdRetailCheck(int argc, char **argv) {
    const char *language = nullptr;
    const char *pack = nullptr;
    std::string typed;
    bool usage = argc < 6;
    for (int a = 6; a < argc && !usage; a += 2) {
        const std::string_view flag = argv[a];
        if (a + 1 >= argc)
            usage = true;
        else if (flag == "--language" && !language)
            language = argv[a + 1];
        else if (flag == "--translation" && !pack)
            pack = argv[a + 1];
        else if (flag == "--type" && typed.empty())
            typed = argv[a + 1];
        else
            usage = true;
    }
    if (usage) {
        std::fputs("usage: reluva-tool yahtzee retail-check <game> <disc or -> <work folder> <scenario> "
                   "[--language <code>] [--translation <pack folder>] [--type <name>]\n",
                   stderr);
        return 2;
    }
    yahtzee::HostOptions options;
    if (language && !yahtzee::selectRetailEdition(options, language)) {
        std::fputs("Choose one of the retail languages en, fr or de\n", stderr);
        return 2;
    }
    const Table classic = localizedTable(kClassic, options.language);
    options.game = argv[2];
    if (std::string_view(argv[3]) != "-")
        options.disc = argv[3];
    const std::filesystem::path work = argv[4];
    const std::string_view scenario = argv[5];
    constexpr std::string_view kMatchSuffix = "-match";
    const bool match = scenario.ends_with(kMatchSuffix);
    constexpr std::string_view kSaveSuffix = "-save";
    const bool save = scenario.ends_with(kSaveSuffix);
    const auto mode = match  ? scenario.substr(0, scenario.size() - kMatchSuffix.size())
                      : save ? scenario.substr(0, scenario.size() - kSaveSuffix.size())
                             : scenario;
    const auto table = std::find_if(kTables.begin(), kTables.end(), [mode](const Table &t) { return t.id == mode; });
    const bool knownMatch = match && (mode == "classic" || (table != kTables.end() && mode != "high-color"));
    const bool knownSave = save && table != kTables.end() && mode != "high-color";
    if (!knownMatch && !knownSave &&
        (match || save ||
         (table == kTables.end() && scenario != "classic" && scenario != "help" && scenario != "import" &&
          scenario != "audio" && scenario != "movie-audio" && scenario != "cd-music" && scenario != "computer" &&
          scenario != "battle-computer" && scenario != "classic-exit" && scenario != "missing-disc" &&
          scenario != "windows-ui" && scenario != "translation"))) {
        std::fprintf(stderr, "Unknown retail check: %s\n", argv[5]);
        return 2;
    }
    if (options.language != "en" && scenario != "classic" && !knownMatch && scenario != "classic-exit" &&
        scenario != "missing-disc" && scenario != "triple" && scenario != "painted" && scenario != "pyramid" &&
        scenario != "battle" && scenario != "help" && scenario != "cd-music") {
        std::fputs("This retail check expects English artwork or English resources\n", stderr);
        return 2;
    }
    std::error_code error;
    if (!std::filesystem::create_directories(work, error)) {
        std::fputs("Choose a fresh work folder for the retail check\n", stderr);
        return 1;
    }
    if (scenario == "import")
        return checkImport(options.disc.empty() ? options.game : options.disc, work / "library") ? 0 : 1;
    options.saves = work / "saves";
    if (!std::filesystem::create_directory(options.saves, error)) {
        std::fputs("Couldn't create the retail check's save folder\n", stderr);
        return 1;
    }
    if (scenario == "classic")
        return checkClassic(options, work, classic) ? 0 : 1;
    if (scenario == "windows-ui")
        return checkWindowsUi(options, work) ? 0 : 1;
    if (scenario == "translation") {
        // A pack is shown over the English edition, as the engine shows it;
        // without one, the same places as the game draws them.
        yahtzee::TranslatedPrograms translated;
        std::vector<std::string> told;
        if (Error e = yahtzee::translatePrograms(options.game, nullptr, pack ? pack : "", told, translated)) {
            std::fprintf(stderr, "%s\n", e.message.c_str());
            return 1;
        }
        for (const std::string &line : told)
            std::printf("%s\n", line.c_str());
        options.programs = std::move(translated.images);
        options.codePage = translated.codePage;
        options.ownText = std::move(translated.own);
        options.helpWords = std::move(translated.help);
        font::setExtraLetters(std::move(translated.letters));
        const bool passed = checkTranslation(options, work, typed);
        font::setExtraLetters(nullptr);
        return passed ? 0 : 1;
    }
    if (scenario == "classic-exit")
        return checkClassicExit(options, work, classic) ? 0 : 1;
    if (scenario == "missing-disc")
        return options.disc.empty() && checkMissingDisc(options, work) ? 0 : 1;
    if (scenario == "computer")
        return checkComputer(options, work) ? 0 : 1;
    if (scenario == "battle-computer") {
        const auto battle =
            std::find_if(kTables.begin(), kTables.end(), [](const Table &t) { return t.id == "battle"; });
        return !options.disc.empty() && checkBattleComputer(options, work, *battle) ? 0 : 1;
    }
    if (save)
        return !options.disc.empty() && checkVariantSave(options, work, *table) ? 0 : 1;
    if (scenario == "help") {
        const bool passed =
            options.language == "en" ? checkHelp(options, work) : checkLocalizedHelp(options, work, classic);
        return passed ? 0 : 1;
    }
    if (scenario == "cd-music")
        return checkCdMusic(options, work) ? 0 : 1;
    if (scenario == "movie-audio")
        return !options.disc.empty() && checkMovieAudio(options, work) ? 0 : 1;
    if (scenario == "audio")
        return checkAudio(options, work) ? 0 : 1;
    if (match) {
        if (mode == "classic")
            return checkSoloMatch(options, work, classic, kClassicRows, kClassicColumns, 6) ? 0 : 1;
        if (options.disc.empty())
            return 2;
        const Table editionTable = localizedTable(*table, options.language);
        if (mode == "triple")
            return checkSoloMatch(options, work, editionTable, kTripleRows, kTripleColumns, 6) ? 0 : 1;
        if (mode == "painted")
            return checkSoloMatch(options, work, editionTable, kPaintedRows, kVariantColumns, 6) ? 0 : 1;
        if (mode == "pyramid")
            return checkSoloMatch(options, work, editionTable, kPyramidRows, kVariantColumns, 4) ? 0 : 1;
        return checkBattleMatch(options, work, editionTable) ? 0 : 1;
    }
    if (scenario == "high-color")
        options.displayBits = 16;
    else if (options.disc.empty())
        return 2;
    if (options.language != "en") {
        const Table editionTable = localizedTable(*table, options.language);
        const bool passed = mode == "battle" ? checkBattleTurn(options, work, editionTable)
                                             : checkVariantTurn(options, work, editionTable);
        return passed ? 0 : 1;
    }
    RetailTestSystem system;
    openTable(system, *table);
    roll(system, *table);
    if (!run(system, options, work / "failure.png"))
        return 1;
    std::printf("%s: reached the table and completed the first roll\n", std::string(table->name).c_str());
    return 0;
}

constexpr const char *kTraceArguments = "<game> <disc or -> <work folder> <mode> [--high-color] [--full-match]";

int cmdRenderWareTrace(int argc, char **argv) {
    const std::span arguments(argv, size_t(argc));
    const auto flags = arguments.subspan(std::min(size_t(6), arguments.size()));
    const auto highColor = std::ranges::count(flags, std::string_view("--high-color"));
    const auto fullMatch = std::ranges::count(flags, std::string_view("--full-match"));
    const std::string_view mode = argc >= 6 ? argv[5] : "";
    const auto variant =
        std::find_if(kTables.begin() + 1, kTables.end(), [mode](const Table &t) { return mode == t.id; });
    if (argc < 6 || highColor > 1 || fullMatch > 1 || flags.size() != size_t(highColor + fullMatch) ||
        (mode != "classic" && (variant == kTables.end() || highColor || fullMatch))) {
        std::fprintf(stderr, "usage: reluva-tool yahtzee renderware-trace %s (flags are supported for Classic)\n",
                     kTraceArguments);
        return 2;
    }
    const Table &table = mode == "classic" ? (highColor ? kClassicHigh : kClassic) : *variant;
    yahtzee::HostOptions options;
    options.game = argv[2];
    if (std::string_view(argv[3]) != "-")
        options.disc = argv[3];
    if (mode != "classic" && options.disc.empty()) {
        std::fputs("This mode needs the English CD folder\n", stderr);
        return 2;
    }
    const std::filesystem::path work = argv[4];
    options.saves = work / "saves";
    options.displayBits = highColor ? 16 : 8;
    std::error_code error;
    if (!std::filesystem::create_directories(work, error) || !std::filesystem::create_directory(options.saves, error)) {
        std::fputs("Choose a fresh work folder for the RenderWare trace\n", stderr);
        return 1;
    }
    if (!options.disc.empty()) {
        // The retail check for the CD needs its marker. Smacker's clock is outside the renderer trace.
        const auto marker = fs::findFile(options.disc, "YAHTZEE.ID");
        const auto traceDisc = work / "disc";
        if (!marker || !std::filesystem::create_directory(traceDisc, error) ||
            !std::filesystem::copy_file(*marker, traceDisc / "YAHTZEE.ID", error)) {
            std::fputs("Couldn't prepare the English CD marker for tracing\n", stderr);
            return 1;
        }
        options.disc = traceDisc;
    }
    std::ofstream output(work / "renderware.tsv", std::ios::binary);
    if (!output) {
        std::fputs("Couldn't create renderware.tsv\n", stderr);
        return 1;
    }
    options.renderWareTrace = [&output](std::string_view row) { output << row; };
    if (fullMatch) {
        Table classic = table;
        classic.name = kClassic.name;
        if (!checkSoloMatch(options, work, classic, kClassicRows, kClassicColumns, 6, &output))
            return 1;
    } else {
        RetailTestSystem system(90s);
        system.expectGuestExit();
        system.add({"rendered title", [&](const Surface &f) {
                        if (!title(f))
                            return false;
                        output << "mark\ttitle\n";
                        return true;
                    }});
        openTable(system, table);
        system.add({"rendered table", [&](const Surface &f) {
                        if (fingerprint(f, table.plaque) != table.ready)
                            return false;
                        output << "mark\ttable\n";
                        return true;
                    }});
        if (mode == "battle") {
            system.add({"Battle opening hand-off",
                        [&](const Surface &f) { return !handoff(f) || battleHandoff(f, 0, false); },
                        [&] {
                            if (handoff(system.frame()))
                                system.click({271, 262});
                        },
                        850ms});
            rollBattle(system, table, "Battle first roll");
        } else {
            roll(system, table);
        }
        if (mode == "classic") {
            system.add({"Classic score selection", [](const Surface &) { return true; },
                        [&] {
                            output << "mark\tfirst-roll\n";
                            system.click({596, 407});
                        },
                        400ms});
            system.add({"Classic turn committed",
                        [&table](const Surface &f) { return fingerprint(f, table.plaque) == table.ready; },
                        [&] { output << "mark\tfirst-score\n"; }});
        } else {
            system.add({"completed first roll", [](const Surface &) { return true; },
                        [&] { output << "mark\tfirst-roll\n"; }});
        }
        exitTrace(system, output);
        if (!run(system, options, work / "failure.png"))
            return 1;
    }
    output << "mark\tguest-exited\n";
    output.close();
    if (!output) {
        std::fputs("Couldn't finish writing renderware.tsv\n", stderr);
        return 1;
    }
    std::printf("RenderWare trace written to %s\n", (work / "renderware.tsv").generic_string().c_str());
    return 0;
}

int fail(const Error &err) {
    std::fprintf(stderr, "%s\n", err.message.c_str());
    return 1;
}

// The game's folders under `target` and what its start gave from the
// profile, as the engine's run gives them to the host.
yahtzee::HostOptions profileOptions(const yahtzee::HostOptions &edition, const GameTarget &target,
                                    const ContentFolderStart &content) {
    yahtzee::HostOptions options = edition;
    options.game = yahtzee::gameFolder(target.path);
    options.disc = yahtzee::discFolder(options.game);
    options.saves = target.savePath;
    options.gameLayers = driveLayers(content.layers, target.path, options.game);
    options.discLayers = driveLayers(content.layers, target.path, options.disc);
    options.patches = content.patches;
    return options;
}

// What the game finds on its drives without running it, as its Windows
// functions do: each file by its drive and path, lower case
// ("c:/scripts/table.rwx"), with its bytes' SHA-256. A name listed twice,
// or listed and not read, is counted in `problems`.
tool::FileDigests driveFiles(const yahtzee::HostOptions &options, int &problems) {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu, options.executable, true);
    yahtzee::addRetailDrives(process, options);
    tool::FileDigests out;
    std::function<void(const std::string &, const std::string &)> walk = [&](const std::string &folder,
                                                                             const std::string &below) {
        for (const auto &entry : process.folderEntries(folder)) {
            if (entry.name == "." || entry.name == "..")
                continue;
            const std::string windows = folder.ends_with('\\') ? folder + entry.name : folder + "\\" + entry.name;
            const std::string path = below + "/" + fs::toLower(entry.name);
            std::error_code ec;
            if (std::filesystem::is_directory(entry.host, ec)) {
                walk(windows, path);
                continue;
            }
            const auto file = process.mapPath(windows, false);
            std::vector<uint8_t> bytes;
            if (!file || !readFile(*file, bytes)) {
                std::printf("  listed, not read: %s\n", path.c_str());
                ++problems;
            } else if (!out.emplace(path, tool::digestBytes(std::string(bytes.begin(), bytes.end()))).second) {
                std::printf("  listed twice: %s\n", path.c_str());
                ++problems;
            }
        }
    };
    walk("C:\\", "c:");
    if (!options.disc.empty())
        walk("D:\\", "d:");
    return out;
}

// A name of the release's (from its top) as each drive has it.
std::vector<std::string> driveNames(const std::filesystem::path &release, const yahtzee::HostOptions &options,
                                    const std::string &name) {
    std::vector<std::string> out;
    for (const auto &[letter, root] : {std::pair{"c:", options.game}, std::pair{"d:", options.disc}}) {
        if (root.empty())
            continue;
        const auto within = root.lexically_normal().lexically_relative(release.lexically_normal());
        if (within.empty() || *within.begin() == "..")
            continue;
        const std::string prefix = within == "." ? "" : fs::toLower(within.generic_string()) + "/";
        if (name.starts_with(prefix))
            out.push_back(std::string(letter) + "/" + name.substr(prefix.size()));
    }
    return out;
}

bool within(const std::filesystem::path &file, const std::filesystem::path &folder) {
    const auto rest = file.lexically_relative(folder);
    return !file.empty() && !rest.empty() && *rest.begin() != "..";
}

// A run of the program to the classic table and its first roll, as the
// game-files test's classic step plays: the data files it read (not its
// programs or settings), by their names from `release`'s top, in order;
// and those it read from `mod` and `rival`.
struct Run {
    bool passed = false;
    std::vector<std::string> read;
    std::set<std::string> fromMod;
    std::set<std::string> fromRival;
    Surface table;                 // the table before its first roll
    std::vector<std::string> said; // the host's lines: the patches applied, the libraries asked for
};

// The pixels of `a` that aren't `b`'s, all of them if they aren't the same size.
size_t pixelsChanged(const Surface &a, const Surface &b) {
    if (a.w != b.w || a.h != b.h || a.pixels.size() != b.pixels.size())
        return size_t(std::max(a.w * a.h, b.w * b.h));
    const size_t bytes = size_t(bytesPerPixel(a.format));
    size_t changed = 0;
    for (size_t i = 0; i + bytes <= a.pixels.size(); i += bytes)
        changed += std::memcmp(&a.pixels[i], &b.pixels[i], bytes) != 0 ? 1 : 0;
    return changed;
}

Run runTable(const yahtzee::HostOptions &options, const std::filesystem::path &release,
             const std::filesystem::path &work, const std::filesystem::path &mod = {},
             const std::filesystem::path &rival = {}, bool libraries = false) {
    Run out;
    std::mutex mutex;
    yahtzee::HostOptions run = options;
    // With `libraries`, the calls traced for the libraries asked for.
    run.traceCalls = libraries;
    run.log = [&](const std::string &line) {
        if (!line.starts_with("patched by ") && line.find("!LoadLibraryA [") == std::string::npos)
            return;
        const std::lock_guard lock(mutex);
        out.said.push_back(line);
    };
    run.fileOpened = [&](const std::string &, const std::filesystem::path &file) {
        const std::lock_guard lock(mutex);
        const std::string ext = fs::toLower(file.extension().string());
        if (file.empty() || ext == ".dll" || ext == ".exe" || ext == ".ini")
            return;
        if (within(file, release)) {
            const std::string name = fs::toLower(file.lexically_relative(release).generic_string());
            if (std::find(out.read.begin(), out.read.end(), name) == out.read.end())
                out.read.push_back(name);
        }
        if (within(file, mod))
            out.fromMod.insert(fs::toLower(file.lexically_relative(mod).generic_string()));
        if (within(file, rival))
            out.fromRival.insert(fs::toLower(file.lexically_relative(rival).generic_string()));
    };
    RetailTestSystem system;
    const Table classic = localizedTable(kClassic, options.language);
    openTable(system, classic);
    system.add({"the table", [&](const Surface &f) {
                    if (fingerprint(f, classic.plaque) != classic.ready)
                        return false;
                    out.table = f;
                    return true;
                }});
    roll(system, classic);
    out.passed = ::run(system, run, work / "failure.png");
    return out;
}

int cmdContentCheck(int argc, char **argv) {
    if (argc != 3 && argc != 4) {
        std::fputs("usage: reluva-tool yahtzee content-check <game folder> [scratch folder]\n", stderr);
        return 2;
    }
    const std::filesystem::path release = argv[2];
    const std::filesystem::path scratch =
        argc == 4 ? std::filesystem::path(argv[3]) : std::filesystem::temp_directory_path() / "reluva-yahtzee-content";
    const MetaEngine *meta = findEngine("yahtzee");
    const auto found = meta ? meta->detect(release) : std::vector<DetectedGame>{};
    yahtzee::HostOptions edition;
    if (found.empty() || !yahtzee::selectRetailEdition(edition, found[0].language)) {
        std::fprintf(stderr, "No Ultimate Yahtzee in %s\n", argv[2]);
        return 1;
    }
    std::printf("the game: %s\n", found[0].description.c_str());
    const GameTarget base{
        "Ultimate Yahtzee (content check)", "yahtzee", found[0].gameId, found[0].description, release, {}, {}, {}};
    GameTarget plain = base;
    plain.savePath = scratch / "plain";
    const yahtzee::HostOptions vanillaOptions = profileOptions(edition, plain, {});
    std::printf("the disc: %s\n", vanillaOptions.disc.empty() ? "not found" : "found");
    const tool::FileDigests installBefore = tool::digestFiles(release);
    int problems = 0;

    const tool::FileDigests vanilla = driveFiles(vanillaOptions, problems);
    std::printf("the game's files without a profile: %zu\n", vanilla.size());
    // The data files it reads to its first roll: the test mod has a copy,
    // byte for byte, of the first, the rival mod a marker for the second,
    // which the profile takes from the release.
    const Run probe = runTable(vanillaOptions, release, scratch / "probe");
    std::printf("the game run without a profile: %s, %zu data files read\n", probe.passed ? "ok" : "failed",
                probe.read.size());
    // Two of C:'s, the game's folder's, which the mods' copies sit under.
    std::vector<std::string> fromGame;
    for (const std::string &name : probe.read) {
        const auto names = driveNames(release, vanillaOptions, name);
        if (std::any_of(names.begin(), names.end(), [](const std::string &n) { return n.starts_with("c:/"); }))
            fromGame.push_back(name);
    }
    if (!probe.passed || fromGame.size() < 2)
        return fail(Error::fail("The game didn't start as expected"));
    const std::string copied = fromGame[0];
    const std::string rivalled = fromGame[1];
    // The Classic table's top, shown before the first roll: a mod of its
    // own has it inverted.
    const auto top = std::find_if(fromGame.begin(), fromGame.end(),
                                  [](const std::string &n) { return n.ends_with("/clstop8.bmp"); });
    if (top == fromGame.end())
        return fail(Error::fail("The game didn't read the Classic table's top"));
    const std::string shown = *top;
    std::printf("the test mod's copy of a file it reads: %s\n", copied.c_str());
    std::printf("a rival mod above it changes readme.txt and %s, taken from the release\n", rivalled.c_str());
    std::map<std::string, std::string> testFiles{{"readme.txt", "changed by the test mod\r\n"},
                                                 {"reluva-check.txt", "added by the test mod\r\n"}};
    {
        std::vector<uint8_t> bytes;
        const auto file = fs::findFile(release, copied);
        if (!file || !readFile(*file, bytes))
            return fail(Error::fail("Can't read " + copied));
        testFiles[copied].assign(bytes.begin(), bytes.end());
    }
    // And a patch to the program (P6.7), its time stamp's.
    const std::string program = fs::toLower(edition.executable);
    uint32_t patchedAt = 0;
    uint8_t patchedTo = 0;
    const auto programFile = fs::findFile(vanillaOptions.game, program);
    const std::string patch = programFile ? tool::stampPatch(*programFile, patchedAt, patchedTo) : std::string();
    std::printf("a patch to %s in the test mod: %s\n", program.c_str(), patch.empty() ? "no, none made" : "yes");
    if (!patch.empty())
        testFiles[program + ".rpatch"] = patch;
    // And one to RenderWare's driver at 256 colours, which RWX20.DLL loads
    // itself: the name of KERNEL32 it asks for (0x1004b61f, its 2) made
    // KERNEL33, shown in a trace (P9.5d), not under a relocation.
    const std::string driver = "rwdx8d20.dll";
    {
        std::vector<uint8_t> bytes;
        const auto file = fs::findFile(vanillaOptions.game, "DLLS/RWWIN/RWDX8D20.DLL");
        if (!file || !readFile(*file, bytes))
            return fail(Error::fail("Can't read DLLS/RWWIN/RWDX8D20.DLL"));
        testFiles[driver + ".rpatch"] = "reluva-patch 1\nprogram " +
                                        tool::digestBytes(std::string(bytes.begin(), bytes.end())) +
                                        "\n1004b61f 32 33\n";
        std::printf("a patch to %s, below the top, in the test mod: 1004b61f 32 33\n", driver.c_str());
    }
    // And a script (P6.8): it adds a file made from the mod's readme.
    // Code runs only from a mod with a version.
    testFiles["reluva.mod.ini"] = "[mod]\nschema=1\nname=Test\nversion=1\n";
    testFiles["reluva.mod.lua"] =
        "-- reluva-script 1\n-- level content\n"
        "function build()\n"
        "    local readme = reluva.read('readme.txt')\n"
        "    reluva.write('reluva-script.txt', 'written by the test mod\\'s script from ' ..\n"
        "        #readme .. ' bytes of readme.txt\\r\\n')\n"
        "end\n";
    const std::string marker = "RELUVA-UNUSED-MOD-MARKER";
    const std::map<std::string, std::string> rivalFiles{
        {"readme.txt", marker}, {"reluva-rival.txt", "the rival's own\r\n"}, {rivalled, marker}};
    tool::ContentCheck check;
    check.runCode = true;
    if (Error err = check.open(scratch, base);
        err || (err = check.addMod("test", testFiles, true)) || (err = check.addMod("rival", rivalFiles, true)) ||
        (err = check.choose("readme.txt", "test")) || (err = check.choose(rivalled, "")) ||
        (err = check.addMod("unused", {{"readme.txt", marker}, {copied, marker}}, false)))
        return fail(err);
    {
        std::vector<uint8_t> bytes;
        const auto file = fs::findFile(release, shown);
        if (!file || !readFile(*file, bytes))
            return fail(Error::fail("Can't read " + shown));
        if (Error err =
                check.addMod("shown", {{shown, tool::invertedBitmap(std::string(bytes.begin(), bytes.end()))}}, false))
            return fail(err);
        std::printf("a mod of the file the table shows: %s, inverted\n", shown.c_str());
    }
    Surface moddedTable;
    const tool::FileDigests modsBefore = tool::digestFiles(scratch / "mods");
    for (const bool withMod : {false, true}) {
        GameTarget target;
        ContentFolderStart content;
        std::vector<std::string> log;
        if (Error err = check.launch(*meta, withMod, target);
            err || (err = yahtzee::startContent(target, content, nullptr, &log)))
            return fail(err);
        for (const std::string &line : log)
            std::printf("  script: %s\n", line.c_str());
        const yahtzee::HostOptions options = profileOptions(edition, target, content);
        const size_t patches = withMod ? (patch.empty() ? 1 : 2) : 0;
        if (options.patches.size() != patches) {
            std::printf("  %zu patch(es) agreed to\n", options.patches.size());
            ++problems;
        }
        if (target.content->approvedScripts().size() != (withMod ? 1u : 0u)) {
            std::printf("  %zu script(s) agreed to\n", target.content->approvedScripts().size());
            ++problems;
        }
        const tool::FileDigests seen = driveFiles(options, problems);
        if (!withMod) {
            problems += tool::compareDigests(vanilla, seen, "the game's files with an empty profile, against none");
            continue;
        }
        std::set<std::string> changed;
        for (const std::string &name :
             {std::string("readme.txt"), std::string("reluva-check.txt"), program + ".rpatch", driver + ".rpatch",
              std::string("reluva.mod.lua"), std::string("reluva-script.txt"), std::string("reluva-rival.txt"), copied})
            for (const std::string &onDrive : driveNames(release, options, name))
                changed.insert(onDrive);
        problems += tool::compareDigests(vanilla, seen, "the game's files with the test mod, against none", changed);
        const auto has = [&](const std::string &name, const std::string &bytes) {
            const auto names = driveNames(release, options, name);
            return !names.empty() && std::all_of(names.begin(), names.end(), [&](const std::string &onDrive) {
                return seen.count(onDrive) && (bytes.empty() || seen.at(onDrive) == tool::digestBytes(bytes));
            });
        };
        if (!has("readme.txt", testFiles["readme.txt"]) || !has("reluva-check.txt", "") || !has(copied, "")) {
            std::printf("  the test mod's files aren't the game's\n");
            ++problems;
        }
        if (!has("reluva-rival.txt", "") || has(rivalled, marker)) {
            std::printf("  the rival mod's files aren't as the profile chose\n");
            ++problems;
        }
        const std::string scriptFile = "written by the test mod's script from " +
                                       std::to_string(testFiles["readme.txt"].size()) + " bytes of readme.txt\r\n";
        if (!has("reluva-script.txt", scriptFile)) {
            std::printf("  the test mod's script's file isn't the game's\n");
            ++problems;
        }
        // The program as loaded, patched.
        if (!patch.empty()) {
            x86::Cpu cpu(64u << 20);
            x86::Win32Process process(cpu, options.executable, true);
            yahtzee::addRetailDrives(process, options);
            process.output = [](const std::string &) {};
            const x86::Win32Process::Module *exe = nullptr;
            const Error e = yahtzee::loadRetailImage(cpu, process, options, options.executable.c_str(), exe);
            const bool patched = !e && cpu.read8(patchedAt) == patchedTo;
            std::printf("%s as loaded: %s\n", program.c_str(),
                        e         ? e.message.c_str()
                        : patched ? "patched by the test mod"
                                  : "not patched");
            problems += patched ? 0 : 1;
        }
        // The program itself under the profile, to its first roll: which of
        // the files it read came from the mods.
        const Run run =
            runTable(options, release, scratch / "run", check.modFolder("test"), check.modFolder("rival"), true);
        std::printf("the game run with the test mod: %s\n", run.passed ? "reached the table and rolled" : "failed");
        problems += run.passed ? 0 : 1;
        moddedTable = run.table;
        const auto said = [&run](std::string_view text) {
            return std::any_of(run.said.begin(), run.said.end(),
                               [text](const std::string &line) { return line.find(text) != std::string::npos; });
        };
        const bool applied = said(": " + driver + ".rpatch");
        const bool shown = said("!LoadLibraryA [KERNEL33]");
        std::printf("%s as RenderWare loaded it: %s\n", driver.c_str(),
                    !applied ? "not patched"
                    : shown  ? "patched by the test mod, and its effect seen"
                             : "patched, its effect not seen");
        problems += applied && shown ? 0 : 1;
        for (const std::string &name : run.fromMod)
            std::printf("  from the test mod: %s\n", name.c_str());
        for (const std::string &name : run.fromRival)
            std::printf("  from the rival mod: %s\n", name.c_str());
        if (run.fromMod.count(copied) == 0) {
            std::printf("  the test mod's %s wasn't read\n", copied.c_str());
            ++problems;
        }
        if (run.fromRival.count(rivalled) != 0) {
            std::printf("  the rival's %s was read\n", rivalled.c_str());
            ++problems;
        }
        for (const auto &[name, digest] : tool::digestFiles(scratch / "saves"))
            if (!within(scratch / "saves" / name, target.savePath)) {
                std::printf("  written outside the profile's folder: %s\n", name.c_str());
                ++problems;
            }
    }
    // The mod of the table's top too: the table not as without a profile,
    // by more than the test mod's (a copy of a file) is.
    {
        GameTarget target;
        ContentFolderStart content;
        if (Error err = check.use("shown", true); err || (err = check.choose(shown, "shown")) ||
                                                  (err = check.launch(*meta, true, target)) ||
                                                  (err = yahtzee::startContent(target, content)))
            return fail(err);
        const yahtzee::HostOptions options = profileOptions(edition, target, content);
        const Run run = runTable(options, release, scratch / "shown", check.modFolder("shown"));
        const size_t copy = pixelsChanged(probe.table, moddedTable);
        const size_t inverted = pixelsChanged(probe.table, run.table);
        std::printf("the game run with the shown mod too: %s; the table, against none: %zu pixels changed, "
                    "%zu with the test mod\n",
                    run.passed ? "reached the table and rolled" : "failed", inverted, copy);
        if (!run.passed || run.fromMod.count(shown) == 0 || inverted <= copy) {
            std::printf("  %s isn't shown changed\n", shown.c_str());
            ++problems;
        }
    }
    // Safe mode, the modded profile selected: what the game finds without a
    // profile, the game's own save folder, no mod's code, and the profile
    // left as it was (P6.2).
    {
        if (Error err = check.select(true))
            return fail(err);
        const tool::FileDigests dataBefore = tool::digestFiles(check.dataFolder());
        GameTarget target;
        if (Error err = check.launchSafe(*meta, target))
            return fail(err);
        ContentFolderStart content;
        if (Error err = yahtzee::startContent(target, content))
            return fail(err);
        const yahtzee::HostOptions options = profileOptions(edition, target, content);
        problems +=
            tool::compareDigests(vanilla, driveFiles(options, problems), "the game's files in safe mode, against none");
        if (target.content || target.savePath != sharedSavePath(target) || !options.patches.empty()) {
            std::printf("  safe mode isn't the game without a profile\n");
            ++problems;
        }
        problems += tool::compareDigests(dataBefore, tool::digestFiles(check.dataFolder()),
                                         "the content system after safe mode");
    }
    problems += tool::compareDigests(modsBefore, tool::digestFiles(scratch / "mods"), "the mods after");
    problems += tool::compareDigests(installBefore, tool::digestFiles(release), "the game's folder after");
    std::printf("content check: %d problem(s)\n", problems);
    return problems ? 1 : 0;
}

int cmdCaptureCheck(int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        std::fputs("usage: reluva-tool yahtzee capture-check <release folder> <changed copy> [scratch folder]\n",
                   stderr);
        return 2;
    }
    const std::filesystem::path scratch =
        argc == 5 ? std::filesystem::path(argv[4]) : std::filesystem::temp_directory_path() / "reluva-yahtzee-capture";
    const MetaEngine *meta = findEngine("yahtzee");
    const auto found = meta ? meta->detect(argv[2]) : std::vector<DetectedGame>{};
    if (found.empty()) {
        std::fprintf(stderr, "No Ultimate Yahtzee in %s\n", argv[2]);
        return 1;
    }
    std::printf("the game: %s\n", found[0].description.c_str());
    const GameTarget base{
        "Ultimate Yahtzee (capture check)", "yahtzee", found[0].gameId, found[0].description, argv[2], {}, {}, {}};
    return tool::captureCheck(*meta, base, argv[3], scratch);
}

const tool::Commands
    kCommands("yahtzee", {{"retail-check", "<game> <disc or -> <work folder> <scenario>",
                           "exercise the English retail game with scripted headless input", cmdRetailCheck},
                          {"renderware-trace", "<game> <disc or -> <work folder> <mode> [--high-color]",
                           "record guest RenderWare calls from startup through orderly exit", cmdRenderWareTrace},
                          {"content-check", "<game folder> [scratch folder]",
                           "the game under mod profiles of a scratch content system, started as the launcher starts "
                           "them: the files it finds on its drives with an empty profile and a test mod (a copy of "
                           "a file it reads, a patch to its program and a script) against none, a rival's file "
                           "taken from the release, its program run to the classic table's first roll, and again "
                           "with a mod of the table's top inverted, the table changed by more than the test mod's "
                           "copy changes it; safe mode, and the game's folder and mods unchanged after",
                           cmdContentCheck},
                          {"capture-check", "<release folder> <changed copy> [scratch folder]",
                           "a copy of the game changed outside Reluva against a release: what is the same, what is "
                           "kept as a mod, the official files still missing and the programs left out; the mod "
                           "kept, and both folders unchanged after",
                           cmdCaptureCheck}});

} // namespace
