// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tgb/interface/action_map.h"
#include "engines/tgb/interface/fields.h"
#include "engines/tgb/interface/resources.h"
#include "engines/tgb/script/machine.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace reluva::tgb {

/** The size of the screen, which the game sets as it starts. */
///@{
constexpr int kScreenWidth = 1024;
constexpr int kScreenHeight = 768;
///@}

class Canvas;
class Control;

/**
 * The screen as the scripts have it: gives a machine the classes of
 * controls, and what they're drawn with. It has to be there for as long as
 * the machine runs scripts.
 */
class Interface {
public:
    Interface(Machine &machine, std::optional<crypto::Key> key);
    ~Interface();
    Interface(const Interface &) = delete;
    Interface &operator=(const Interface &) = delete;

    Machine &machine() { return _machine; }
    Resources &resources() { return _resources; }

    /** Makes the canvas, named `Canvas`, if there isn't one. */
    Canvas &createCanvas();
    /** Null before it's made. */
    Canvas *canvas() const;

    /** Milliseconds since the program started, as the last frame had them. */
    ///@{
    uint32_t time() const { return _time; }
    void setTime(uint32_t milliseconds) { _time = milliseconds; }
    ///@}

    /** Keys that do something wherever the player is: the program's, and over them those a script has pushed. */
    ActionMaps &actions() { return _actions; }

    /** A sound for a button, by its name in the scripts. */
    void playSound(Name profile) const;
    /** What plays them; may be left out. */
    std::function<void(const std::string &)> onSound;

    /** No key or mouse is to go to a control, or to one in it, any more. */
    void forget(const Control &control) const;

    /** Adds a class of controls or of what they use, with its parent's fields and its own. */
    template<typename T>
    void addClass(std::string_view name, std::string_view parent);
    template<typename T>
    void addMethod(std::string_view className, std::string_view name, size_t least, size_t most,
                   std::function<Answer(T &, const Arguments &)> run) {
        _machine.addMethod(className, name, least, most,
                           [run = std::move(run)](Machine &, Object &object, const Arguments &a) -> Answer {
                               T *const as = dynamic_cast<T *>(&object);
                               return as ? run(*as, a) : Answer();
                           });
    }

private:
    Machine &_machine;
    Resources _resources;
    ActionMaps _actions;
    std::map<std::string, std::unique_ptr<Fields>, std::less<>> _fields; // of each class
    uint32_t _canvas = 0;
    uint32_t _time = 0;
};

template<typename T>
void Interface::addClass(std::string_view name, std::string_view parent) {
    const auto above = _fields.find(parent);
    auto fields =
        above == _fields.end() ? std::make_unique<Fields>(_machine) : std::make_unique<Fields>(*above->second);
    T::describe(*fields);
    const Fields &known = *fields;
    _fields[std::string(name)] = std::move(fields);
    _machine.addClass(name, parent, [this, &known](Name className) -> std::unique_ptr<Object> {
        if constexpr (std::is_constructible_v<T, Name, const Fields &, Interface &>)
            return std::make_unique<T>(className, known, *this);
        else
            return std::make_unique<T>(className, known);
    });
}

/** The classes of controls, a file each (interface/). */
///@{
void addCommonControls(Interface &interface);
void addCanvas(Interface &interface);
void addPictures(Interface &interface);
void addButtons(Interface &interface);
void addTexts(Interface &interface);
void addMarkup(Interface &interface);
void addLists(Interface &interface);
void addScrolling(Interface &interface);
///@}

} // namespace reluva::tgb
