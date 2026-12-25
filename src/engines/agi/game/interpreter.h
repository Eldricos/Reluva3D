// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/agi/formats/objects.h"
#include "engines/agi/formats/words.h"
#include "engines/agi/game/input.h"
#include "engines/agi/game/library.h"
#include "engines/agi/game/menus.h"
#include "engines/agi/game/own_texts.h"
#include "engines/agi/game/save_folder.h"
#include "engines/agi/game/sound_player.h"
#include "engines/agi/game/stage.h"
#include "engines/agi/game/state.h"
#include "engines/agi/game/typed_words.h"
#include "engines/agi/graphics/screen.h"
#include "engines/agi/graphics/text.h"

#include <bitset>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::agi {

/** How many times a second the game's clock ticks. */
constexpr int kTicksPerSecond = 20;

/** What the interpreter needs of whatever runs it. */
class Host {
public:
    virtual ~Host() = default;
    /**
     * Shows the screen, and waits for the clock's next tick. What the
     * player does meanwhile goes to the interpreter's input().
     * @return False when the game is to end.
     */
    virtual bool nextTick(const Surface &screen) = 0;
    /**
     * A sound begins, or is cut short. One that comes to its end isn't
     * stopped: a host that lets it be heard has played it out by itself.
     */
    ///@{
    virtual void playSound(const std::shared_ptr<const Sound> & /*sound*/) {}
    virtual void stopSound() {}
    ///@}
    /** The player turns the sound down, or up again: by so many steps, 0 at first. */
    virtual void setQuieter(uint8_t /*steps*/) {}
};

/**
 * Plays a game: runs its scripts, cycle by cycle, as the original
 * interpreter does (docs/engines/agi/games/mumg/systems/scripts.md).
 */
class Interpreter : private TextValues {
public:
    /**
     * @param seed   What the game's random numbers start from.
     * @param device What sounds are played on, which the game's scripts are told of.
     */
    Interpreter(Host &host, uint16_t seed, SoundDevice device = SoundDevice::kTandy);

    /** Reads the game's files. @return An error naming one that's missing or damaged. */
    Error open(const std::filesystem::path &dir);
    /** Where games are saved; until it's told, none can be. */
    void setSaves(const std::filesystem::path &dir) { _saves.setPath(dir); }
    /**
     * Has the game go on with a saved one, by its number, as if it had been
     * chosen from the list at the start. One that can't be ends it with an error.
     */
    void goOnWith(int number) { _toGoOnWith = number; }
    /** Plays until the game or the host ends it. @return An error if the game can't go on, saying why. */
    Error run();

    /** Where what the player does goes. */
    InputQueue &input() { return _input; }
    /** Whether the player is typing in a line. */
    bool typing() const { return _typing; }
    /** The game as it is, to look at. */
    ///@{
    const State &state() const { return _state; }
    const Screen &screen() const { return _screen; }
    Stage &stage() { return _stage; }
    /** How many cycles have begun. */
    uint32_t cycles() const { return _cycles; }
    ///@}

    /** Whether an action, or a test, can be done. */
    static bool can(const Command &command);

private:
    struct Actions;
    struct Tests;

    // The cycle.
    bool going() const { return !_ending && _state.fault.empty(); }
    bool tick();
    void start();
    void cycle();
    void takeInput();
    void changeRoom(uint8_t room);

    // The scripts.
    bool load(ResourceType type, uint8_t number);
    void drawPicture(uint8_t number);
    void addToPicture(uint8_t view, uint8_t loop, uint8_t cel, int x, int y, uint8_t priorityAndMargin);
    void discard(ResourceType type, uint8_t number);
    void runScript(uint8_t number);
    void follow(const Script &script);
    void act(const Instruction &instruction);
    bool isTrue(const Instruction &instruction);
    void goBack();

    // Text, and what waits for the player.
    std::string messageText(int number) const;
    void showStatus();
    void openMenus();
    void print(const std::string &message, const WindowPlace &place);
    bool waitAtWindow();
    void closeWindow() { _screen.closeWindow(_stage.canvas()); }
    void display(int row, int column, const std::string &message);
    std::string ask(int row, int column, const std::string &prompt, size_t most);
    std::string typedLine(int row, int column, const std::string &prompt, size_t most);
    uint16_t waitForKey();
    bool haveKey();
    void understand(const std::string &line);

    // Saving and loading (saving.cpp).
    void keepEvent(const SavedEvent &event);
    bool loadForRoom(ResourceType type, uint8_t number);
    void saveGame();
    void restoreGame();
    void startInSavedGame();
    void tell(const std::string &message);
    std::optional<int> chooseSlot(bool toSave);
    std::optional<size_t> chooseFrom(const std::vector<SaveFolder::Slot> &slots, const std::string &message);
    SavedGame gameNow();
    Error goBackTo(const SavedGame &game);
    Error doAgain(const SavedEvent &event);

    void tellComputer();
    void playSound(uint8_t number, uint8_t doneFlag);
    void stopSound();
    void endSound();
    void stepSound();

    /** A variable, by its number. */
    uint8_t &value(uint8_t number) { return _state.variables[number]; }

    // TextValues: what the codes in a message stand for.
    uint8_t variable(int number) const override;
    std::string string(int number) const override;
    std::string message(int number) const override { return messageText(number); }
    std::string commonMessage(int number) const override;
    std::string word(int number) const override;
    std::string itemName(int number) const override;

    Host &_host;
    State _state;
    Dice _dice;
    Screen _screen;
    Stage _stage;
    Library _library;
    ObjectList _objects;
    std::vector<Word> _words;

    InputQueue _input;
    KeyMap _keys;
    std::bitset<256> _controllers; // worked since the last cycle
    Menus _menus;
    bool _menusAsked = false;
    char _cursor = 0;
    bool _typing = false;
    TypedWords _typed; // the last line's, as `parse` found them

    const Script *_script = nullptr; // running
    bool _roomChanged = false;
    bool _ending = false;
    bool _askedForKey = false; // since the last tick
    int _timesBack = 0;        // the same: how often a script went back

    uint32_t _cycles = 0;
    uint32_t _ticks = 0;
    uint32_t _ticksOfCycle = 0;
    int _ticksOfSecond = 0;
    bool _clockStopped = false; // but for _ticks, while a game is saved or loaded
    bool _statusShown = false;
    int _statusRow = 0;
    int _typingRow = 0;

    SaveFolder _saves;
    OwnTexts _texts;
    std::string _gameId;
    std::string _saveName; // the player's game's
    bool _slotsListed = false;
    std::optional<int> _toGoOnWith;  // until the scripts have set the game up
    std::vector<SavedEvent> _events; // in this room, to be done again
    int _mostEvents = 0;
    int _picture = 0; // the last drawn

    bool _sounding = false;
    uint8_t _soundDone = 0; // the flag to set at its end
    SoundPlayer _player;    // for its length: what's heard is the host's
    uint8_t _quieter = 0;   // what the host was told
};

} // namespace reluva::agi
