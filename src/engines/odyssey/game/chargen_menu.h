// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Character creation's screens, from the main menu's New Game to Play
// (docs/engines/odyssey/games/kotor/systems/chargen.md).

#include "common/events.h"
#include "common/types.h"
#include "engines/odyssey/formats/gui.h"
#include "engines/odyssey/formats/ltr.h"
#include "engines/odyssey/gui/message_box.h"
#include "engines/odyssey/gui/painter.h"
#include "engines/odyssey/kotor/chargen.h"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace reluva::odyssey {

namespace kotor {
class Resources;
}
/** Character creation's screens. */
enum class CreationScreen { kClass, kSummary, kPortrait, kAbilities, kSkills, kFeats, kName };

/** What became of character creation after an event. */
enum class CreationResult { kOpen, kCancelled, kDone };

/** The character character creation makes. */
struct NewCharacter {
    int classRow = 0; // classes.2da's
    int sex = 0;      // 0 male, 1 female, as portraits.2da's
    int portrait = 0; // portraits.2da's row
    std::array<int, kotor::kAbilities> abilities{};
    std::array<int, kotor::kSkills> skills{};
    std::vector<int> feats; // feat.2da's rows, granted then chosen
    std::string name;
    bool custom = false; ///< Made step by step, not as a Quick Character
};

/** Character creation, its screens centred in the window as 640 x 480 ones. */
class CharacterCreation {
public:
    CharacterCreation();
    ~CharacterCreation();

    /**
     * Reads the screens' layouts, the classes', skills', feats',
     * portraits' and tutorial windows' tables, and the names' letters,
     * and starts on the class screen. `seed` picks each class button's
     * portrait; `tutorials` is the Tutorial Popups option.
     */
    Error open(const kotor::Resources &resources, GUIPainter &painter, int width, int height, uint32_t seed,
               bool tutorials = true);

    /** Takes a pointer's, key's or text's event. */
    CreationResult event(const Event &ev);

    /** Draws the screen into `overlay`. */
    void draw(Surface &overlay) const;

    CreationScreen screen() const { return _screen; }

    /** The layouts drawn, the last on top, joined by `+`: `confirm` is a tutorial window. */
    std::string layoutNames() const;

    /** The tag of the button under the pointer, lower case, or "". */
    const std::string &hovered() const { return _hovered; }

    /** Whether the name is being typed, so that the system's text input should be on. */
    bool typing() const { return _screen == CreationScreen::kName; }

    const NewCharacter &character() const { return _character; }

private:
    struct Shown {
        const GUILayout *layout;
        std::map<std::string, GUIControlState> state;
    };
    struct TutorialRow {
        std::vector<uint32_t> messages; // dialog.tlk's, shown one after another
        std::string icon;
    };
    struct Portrait {
        int row = 0;
        int sex = 0;
        std::string picture;
    };
    std::vector<Shown> shown() const;
    const GUILayout &layoutOf(std::string_view name) const;
    const GUIControl *buttonAt(int x, int y) const;
    void press(const std::string &tag);
    void pressClass(int button);
    void pressStep(int step);
    void finishStep();
    void quickRules();
    void abilityLabels(std::map<std::string, GUIControlState> &state) const;
    void skillLabels(std::map<std::string, GUIControlState> &state) const;
    void featLabels(std::map<std::string, GUIControlState> &state) const;
    std::vector<int> featRows() const;
    int featRowAt(int x, int y) const;
    void drawFeats(Surface &overlay) const;
    void drawDescription(Surface &overlay, std::string_view layout, uint32_t strref) const;
    std::string_view shownLayout() const;
    uint32_t shownDescription() const;
    void descriptionLines(int &shown, int &total) const;
    bool scrollDescription(int by);
    void newFeats();
    bool showTutorial(int row);
    void showNotice(std::string text, bool question = false);
    bool windowOpen() const { return _tutorial >= 0 || _notice.has_value(); }
    std::string windowText() const;
    std::optional<MessageBoxPlaces> windowPlaces() const;
    std::string windowButtonAt(int x, int y) const;
    void closeWindow(bool ok);
    void drawWindow(Surface &overlay) const;
    std::string text(uint32_t strref) const;
    const kotor::CreationClass &classOf() const;
    std::vector<int> portraitsOf(int sex) const;

    GUIPainter *_painter = nullptr;
    std::vector<std::pair<std::string, GUILayout>> _layouts;
    std::vector<kotor::CreationClass> _classes;
    std::array<uint32_t, kotor::kSkills> _skillDescriptions{}; // skills.2da's, by row
    std::vector<uint32_t> _skillNames;
    std::vector<std::pair<std::vector<kotor::CreationFeat>, int>> _classFeats; // by _classes, with the choices
    std::vector<Portrait> _portraits;
    std::array<LetterTable, 3> _names; // humanm, humanf and humanl
    std::vector<std::string> _nameFilter;
    std::vector<TutorialRow> _tutorials; // tutorial.2da's rows
    bool _tutorialPopups = true;
    std::array<int, 6> _buttonPortraits{}; // the class buttons', as rows of _portraits
    int _width = 0;
    int _height = 0;
    std::mt19937 _random;

    CreationScreen _screen = CreationScreen::kClass;
    NewCharacter _character;
    bool _chosen = false; // Quick or Custom chosen
    int _nextStep = 0;    // the first step not yet done
    int _portraitShown = 0;
    kotor::AbilityPoints _abilities;
    kotor::AbilityPoints _abilitiesBefore; // as the ability screen opened, for its Cancel
    std::unique_ptr<kotor::SkillPoints> _skills;
    std::unique_ptr<kotor::SkillPoints> _skillsBefore;
    int _skillsIntelligence = -1;
    int _abilityShown = 0;
    int _skillShown = 0;
    std::unique_ptr<kotor::FeatChoice> _feats;
    std::unique_ptr<kotor::FeatChoice> _featsBefore;
    int _featPicked = -1;    // feat.2da's row whose description shows
    int _featTop = 0;        // the list's first row shown
    int _featHovered = -1;   // the list's row under the pointer
    int _descriptionTop = 0; // LB_DESC's first line shown, of _descriptionOf's
    uint32_t _descriptionOf = 0xffffffff;
    int _pointerX = 0; // where the pointer last moved: a wheel's event doesn't say
    int _pointerY = 0;
    std::vector<bool> _tutorialsShown; // by _tutorials' rows
    int _tutorial = -1;                // the row whose window is open
    int _tutorialMessage = 0;
    std::optional<CreationScreen> _afterTutorial; // opened as the window closes
    std::string _windowPressed;                   // the window's button held, btn_ok or btn_cancel
    // A screen's own message: a limit's complaint, or the skills' question
    // whose OK goes on as their OK would.
    struct Notice {
        std::string text;
        bool question = false;
    };
    std::optional<Notice> _notice;
    std::string _typed;
    std::string _hovered;
    std::string _pressed;
};

/** The six class buttons' class (classes.2da's row) and sex, by their place (chargen.md). */
struct ClassButton {
    int classRow;
    int sex;
    uint32_t description; // dialog.tlk
};
extern const std::array<ClassButton, 6> kClassButtons;

} // namespace reluva::odyssey
