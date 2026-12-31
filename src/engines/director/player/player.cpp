// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/player/player.h"

#include "common/fs.h"
#include "common/log.h"
#include "common/text.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace reluva::director {

namespace {

// A script that goes to a frame in its enterFrame gets that frame's, but no further (0x4f80fd).
constexpr int kDeepestEntering = 2;

// How fast the scripts' loops turn: about as fast as the computers they were made for, or faster. The game waits in a
// loop that updates the stage each 2,000 turns, which this makes 30 times a second.
constexpr int kTurnsAMilli = 60;

} // namespace

Player::Player(System &system, PlayerSetup setup)
    : _sys(system), _setup(std::move(setup)), _lingo(*this), _input(system), _dialogs(system, _input, _setup.title),
      _xtras(
          _dialogs, [this]() -> const Surface & { return _score->screen(); }, _setup.saves, _setup.folder),
      _random(_setup.seed) {
    if (_setup.settings)
        _input.configure(*_setup.settings);
    _setup.libraries.insert(_setup.libraries.begin(), &_xtras);
}

Error Player::openMovie(const std::string &name, std::shared_ptr<ScorePlayer> &out,
                        std::shared_ptr<MovieScripts> &scripts) const {
    // A script names a movie without its extension, or with the one it had before it was protected.
    const std::string stem = name.substr(0, name.find_last_of('.'));
    const std::optional<std::filesystem::path> file = fs::findFile(_setup.folder, stem + ".dxr");
    if (!file)
        return Error::fail(stem + ".dxr isn't there");
    auto score = std::make_shared<ScorePlayer>();
    auto read = std::make_shared<MovieScripts>();
    if (Error err = score->open(*file, _setup.folder / "AVI"))
        return Error::fail(stem + ".dxr " + err.message);
    for (const Correction &correction : _setup.corrections)
        score->correct(correction.channel, correction.wrong, correction.right);
    if (Error err = read->read(score->movie()))
        return Error::fail(stem + ".dxr " + err.message);
    out = std::move(score);
    scripts = std::move(read);
    return Error::success();
}

Error Player::open(const std::string &movie) {
    if (Error err = openMovie(movie, _score, _scripts))
        return err;
    _lingo.setScripts(_scripts);
    _score->setMixer(_setup.mixer);
    _score->setListener(this);
    return Error::success();
}

void Player::run() {
    // Held while it runs, since a script can go to another movie.
    std::shared_ptr<ScorePlayer> score = _score;
    score->start(_sys.getMillis());
    begin();
    while (!_over) {
        takeEvents();
        handleMouse();
        score = _score;
        if (!_over)
            score->goOn(_sys.getMillis());
        if (score == _score && score->ended())
            _over = true;
        report();
        // Shown again now and then even if it is the same, for a window that was covered.
        constexpr uint64_t kShowAgain = 100;
        if (score != _score || _input.hasMoved() || _shown != _score->drawn() ||
            _sys.getMillis() - _shownAt >= kShowAgain)
            show();
        waitAMilli();
    }
    _score->stop();
    _sys.setMouseCursor(nullptr);
    _sys.setMouseCursorVisible(true);
}

void Player::begin() {
    if (_setup.beginning.label.empty())
        return;
    _xtras.answer(_setup.beginning.file);
    goTo({_setup.beginning.label});
    for (const std::string &handler : _setup.beginning.handlers)
        if (!_over)
            _lingo.runMovies(handler);
}

void Player::leave() {
    _over = true;
    _lingo.endAll();
}

void Player::afterBox(int shownBefore) {
    if (_dialogs.left())
        leave();
    if (_dialogs.shown() == shownBefore)
        return;
    _mouseDown = false;
    _clicks.clear();
    _sys.setMouseCursor(_cursor.empty() ? nullptr : &_cursor);
}

void Player::show() {
    _shown = _score->drawn();
    _shownAt = _sys.getMillis();
    _input.show(_score->screen());
}

void Player::report() {
    for (const std::string &text : _score->takeReports())
        log::warning("director: %s", text.c_str());
    for (const std::string &text : _lingo.takeReports())
        log::warning("director: a script ended: %s", text.c_str());
}

bool Player::goOn() {
    const uint64_t now = _sys.getMillis();
    if (now != _turnsAt) {
        _turnsAt = now;
        _turns = 0;
        takeEvents();
    } else if (++_turns >= kTurnsAMilli) {
        waitAMilli();
    }
    return !_over;
}

// ---- Events ----

std::vector<std::shared_ptr<Instance>> Player::makeBehaviors(uint32_t span, int channel) const {
    std::vector<std::shared_ptr<Instance>> made;
    const Span *found = movie().score().span(span);
    if (!found)
        return made;
    for (const Behavior &behavior : found->behaviors) {
        const LoadedScript script = _scripts->of(movie(), behavior.script);
        if (!script.script)
            continue;
        auto instance = std::make_shared<Instance>();
        instance->script = script;
        const Value settings = parseValue(behavior.settings);
        if (const auto *list = settings.as<std::shared_ptr<PropertyList>>())
            for (const auto &[property, value] : (*list)->items)
                instance->properties[text::toLower(property.text())] = value;
        instance->properties["spritenum"] = channel;
        made.push_back(std::move(instance));
    }
    return made;
}

void Player::frameBegins() {
    const Frame &frame = movie().score().frames()[size_t(_score->frame()) - 1];
    if (_frameScripts.began != _score->scriptBegan())
        _frameScripts = {_score->scriptBegan(), makeBehaviors(frame.scriptAttached, 0)};
    _attached.resize(size_t(_score->channels()));
    std::vector<std::shared_ptr<Instance>> begun;
    for (int channel = 1; channel <= _score->channels(); ++channel) {
        Attached &attached = _attached[size_t(channel) - 1];
        const LiveSprite &live = *_score->sprite(channel);
        if (attached.began == live.began)
            continue;
        attached = {live.began, makeBehaviors(live.sprite.attached, channel)};
        begun.insert(begun.end(), attached.behaviors.begin(), attached.behaviors.end());
    }
    const uint64_t moves = _moves;
    for (const std::shared_ptr<Instance> &behavior : begun) {
        runIn(behavior->script, behavior, "beginSprite");
        if (_moves != moves || _over)
            return;
    }
}

void Player::frameEntered() {
    if (_entering >= kDeepestEntering)
        return;
    ++_entering;
    sendToAll("enterFrame");
    --_entering;
}

void Player::frameEnds() {
    sendToAll("exitFrame");
}

bool Player::runIn(const LoadedScript &script, const std::shared_ptr<Instance> &instance, const std::string &event) {
    const Handler *handler = script.handler(event);
    if (!handler)
        return false;
    std::vector<Value> arguments;
    if (instance)
        arguments.emplace_back(std::shared_ptr<Object>(instance));
    _lingo.run(script, *handler, instance, std::move(arguments));
    return true;
}

void Player::sendToAll(const std::string &event) {
    const uint64_t moves = _moves;
    for (int channel = 1; channel <= _score->channels(); ++channel) {
        sendToSprite(channel, event);
        if (_moves != moves || _over)
            return;
    }
    sendToFrame(event);
}

bool Player::sendToSprite(int channel, const std::string &event) {
    const LiveSprite *live = _score->sprite(channel);
    if (!live || live->sprite.empty())
        return false;
    const uint64_t moves = _moves;
    bool handled = false;
    // Those of a span that is over are gone, and those of a new one come as it is first drawn (0x434835).
    if (size_t(channel) <= _attached.size() && _attached[size_t(channel) - 1].began == live->began) {
        const std::vector<std::shared_ptr<Instance>> behaviors = _attached[size_t(channel) - 1].behaviors;
        for (const std::shared_ptr<Instance> &behavior : behaviors) {
            handled |= runIn(behavior->script, behavior, event);
            if (_moves != moves || _over)
                return true;
        }
    }
    return handled || runIn(_scripts->of(movie(), live->sprite.what), nullptr, event);
}

void Player::sendToFrame(const std::string &event) {
    if (_frameScripts.began != _score->scriptBegan()) {
        _lingo.runMovies(event);
        return;
    }
    const std::vector<std::shared_ptr<Instance>> behaviors = _frameScripts.behaviors;
    const uint64_t moves = _moves;
    bool handled = false;
    for (const std::shared_ptr<Instance> &behavior : behaviors) {
        handled |= runIn(behavior->script, behavior, event);
        if (_moves != moves || _over)
            return;
    }
    const Frame &frame = movie().score().frames()[size_t(_score->frame()) - 1];
    if (!handled && (!behaviors.empty() || !runIn(_scripts->of(movie(), frame.script), nullptr, event)))
        _lingo.runMovies(event);
}

void Player::sendMouse(int channel, const std::string &event) {
    if (!sendToSprite(channel, event))
        sendToFrame(event);
}

// ---- The mouse ----

void Player::takeEvents() {
    Event event;
    while (_input.poll(event)) {
        if (_dialogs.leaves(event)) {
            leave();
        } else if (event.type == EventType::kMouseMove) {
            _mouse = {event.mouseX, event.mouseY};
        } else if ((event.type == EventType::kMouseDown || event.type == EventType::kMouseUp) &&
                   event.button == MouseButton::kLeft) {
            _mouse = {event.mouseX, event.mouseY};
            _mouseDown = event.type == EventType::kMouseDown;
            _clicks.push_back(event);
        }
    }
}

bool Player::answersMouse(int channel) const {
    static const char *const kEvents[] = {"mouseDown",  "mouseUp",    "mouseUpOutSide",
                                          "mouseEnter", "mouseLeave", "mouseWithin"};
    const auto answers = [](const LoadedScript &script) {
        return std::any_of(std::begin(kEvents), std::end(kEvents),
                           [&](const char *event) { return script.handler(event) != nullptr; });
    };
    const uint64_t began = _score->sprite(channel)->began;
    if (size_t(channel) <= _attached.size() && _attached[size_t(channel) - 1].began == began)
        for (const std::shared_ptr<Instance> &behavior : _attached[size_t(channel) - 1].behaviors)
            if (answers(behavior->script))
                return true;
    return answers(_scripts->of(movie(), _score->sprite(channel)->sprite.what));
}

Player::Target Player::spriteAt(Point at) {
    for (int channel = _score->channels(); channel > 0; --channel)
        if (_score->isAt(channel, at.x, at.y) && answersMouse(channel))
            return {channel, _score->sprite(channel)->began};
    return {};
}

bool Player::isThere(const Target &sprite) const {
    const LiveSprite *live = _score->sprite(sprite.channel);
    return live && live->began == sprite.began;
}

void Player::moveTo(Point at) {
    const Target under = spriteAt(at);
    if (!(under == _under)) {
        const Target last = std::exchange(_under, under);
        if (isThere(last))
            sendMouse(last.channel, "mouseLeave");
        if (isThere(under))
            sendMouse(under.channel, "mouseEnter");
    }
    if (_withinAt == _score->entered() || !isThere(_under))
        return;
    _withinAt = _score->entered();
    sendMouse(_under.channel, "mouseWithin");
}

void Player::handleMouse() {
    while (!_clicks.empty() && !_over) {
        const Event event = _clicks.front();
        _clicks.pop_front();
        const Point at(event.mouseX, event.mouseY);
        moveTo(at);
        const Target under = spriteAt(at);
        if (event.type == EventType::kMouseDown) {
            _pressed = under;
            _clickOn = under.channel;
            _clickedAt = at;
            sendMouse(under.channel, "mouseDown");
            continue;
        }
        const Target pressed = std::exchange(_pressed, {});
        if (pressed == under)
            sendMouse(under.channel, "mouseUp");
        else if (isThere(pressed))
            sendMouse(pressed.channel, "mouseUpOutSide");
    }
    if (!_over)
        moveTo(_mouse);
}

} // namespace reluva::director
