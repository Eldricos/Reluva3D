// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The world's side of a conversation (docs/engines/odyssey/games/kotor/
// systems/conversations.md): which line it's on, the links its scripts
// let through, and the scripts its lines and its end run.

#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/world/animations.h"
#include "engines/odyssey/world/world.h"

#include "common/text.h"

namespace reluva::odyssey {

// Each character times the whole part of 10 to its place, plus 1, in 32
// bits (0x59ed6c); a resref's 16 characters keep the power within the
// 64 bits the program takes it to.
ShotWalk::ShotWalk(const std::string &resref) {
    uint32_t hash = 0;
    uint64_t power = 1;
    for (const char ch : text::toLower(resref)) {
        hash += uint32_t(int32_t(static_cast<signed char>(ch))) * (uint32_t(power) + 1);
        power *= 10;
    }
    _at = hash % 19;
    _forward = (hash & 1) != 0;
    _step = hash % 5 + 1;
}

// The place is read before the step, and wraps to the other end past
// either (0x5a1450).
uint32_t ShotWalk::next(uint32_t angle) {
    static constexpr std::array<uint32_t, 19> kAngles = {1, 3, 1, 3, 2, 2, 1, 3, 1, 2, 1, 2, 1, 3, 2, 3, 1, 1, 1};
    const uint32_t walked = kAngles[_at];
    const int32_t at = int32_t(_at) + (_forward ? int32_t(_step) : -int32_t(_step));
    _at = at >= 19 ? 0 : at < 0 ? 18 : uint32_t(at);
    const bool first = _first;
    _first = false;
    return angle != 0 ? angle : first ? 2 : walked;
}

// A link with no script is always taken, and so is one whose script can't
// be had (guessed: the program's choice for a missing one isn't traced).
bool World::condition(const std::string &resref, ObjectId self) {
    if (resref.empty())
        return true;
    std::shared_ptr<const NCSScript> &script = _scripts[text::toLower(resref)];
    if (!script)
        script = _loadScript(resref);
    if (!script) {
        _log.push_back(resref + " isn't found, for " + describe(find(self)) + "; taken as true");
        return true;
    }
    _log.push_back(resref + " as " + describe(find(self)));
    _contexts.push_back({self});
    const ScriptMachine::Result r = _machine.run(script, resref, self);
    _contexts.pop_back();
    if (!r.finished)
        _log.push_back("  stopped: " + r.error);
    return r.finished && r.value.value_or(0) != 0;
}

// The first creature or placeable with the tag, case ignored, in the
// objects' order; `otherwise` for "" or none (guessed: not traced).
ObjectId World::byTag(const std::string &tag, ObjectId otherwise) {
    if (tag.empty())
        return otherwise;
    for (const auto &o : _objects)
        if (!o->destroyed && text::equalsIgnoreCase(o->info.tag, tag))
            return o->info.id;
    return otherwise;
}

// OWNER and PLAYER name the conversation's two sides: no object is tagged
// either, and 1,295 and 571 lines name them (inferred).
ObjectId World::participant(const std::string &name) {
    if (!_conversation)
        return kInvalidObject;
    if (text::equalsIgnoreCase(name, "OWNER"))
        return _conversation->owner;
    if (text::equalsIgnoreCase(name, "PLAYER"))
        return _conversation->with;
    return byTag(name, kInvalidObject);
}

// A number no script's reaches, or one the object hasn't, is passed over;
// each plays once at its own speed, as the line begins (guessed).
void World::playLineAnimations(const DialogNode &line) {
    for (const DialogAnimation &a : line.animations) {
        const ObjectId id = participant(a.participant);
        const ScriptAnimation *animation = programAnimation(a.animation);
        if (id == kInvalidObject || !animation)
            continue;
        const float length = _animationLength ? _animationLength(id, animation->number) : 0;
        if (length >= 0)
            _animations.push_back({id, animation->number, 1, length});
    }
}

bool World::startConversation(ObjectId owner, ObjectId with, const std::string &resref) {
    GameObject *o = find(owner);
    if (_conversation || !o)
        return false;
    const std::string name = resref.empty() ? o->info.conversation : resref;
    GFF gff;
    auto dialog = std::make_shared<Dialog>();
    if (name.empty() || !_blueprints || !_blueprints(name, resourceTypeOf("dlg"), gff)) {
        _log.push_back("conversation: " + name + " isn't found, for " + describe(o));
        return false;
    }
    if (Error err = dialog->read(gff)) {
        _log.push_back("conversation: " + name + ": " + err.message);
        return false;
    }
    // The first start whose script says true; the scripts after it aren't run
    // (published).
    for (const DialogLink &start : dialog->starts()) {
        if (!condition(start.active, owner))
            continue;
        _conversation.emplace();
        _conversation->resref = name;
        _conversation->dialog = dialog;
        _conversation->owner = owner;
        _conversation->with = with;
        _conversation->shots = ShotWalk(name);
        _log.push_back("conversation: " + name + " started by " + describe(o));
        enterLine(start.index);
        return true;
    }
    _log.push_back("conversation: " + name + " has no start for " + describe(o));
    return false;
}

// Goes on to an entry, leaving what its scripts leave to do for the caller
// to settle, as it may be settling already: who says it, its script, and the replies whose
// scripts say true, each tried in turn (published: every reply's script is
// run, as the player is offered all that pass).
void World::enterLine(size_t entry) {
    Conversation &c = *_conversation;
    const DialogNode &line = c.dialog->entries()[entry];
    c.entry = entry;
    c.speaker = byTag(line.speaker, c.owner);
    c.listener = byTag(line.listener, c.with);
    c.lines = ++_conversationLines;
    c.angle = c.shots.next(line.cameraAngle);
    c.replies.clear();
    // A line's quest is put at its entry as it's said (published: the
    // Aurora conversation format's Quest and QuestEntry), as a script's
    // AddJournalQuestEntry puts it (guessed).
    setJournalState(line.quest, line.questEntry);
    playLineAnimations(line);
    runScript(line.script, c.owner);
    if (!_conversation)
        return;
    for (const DialogLink &link : line.links)
        if (condition(link.active, _conversation->owner))
            _conversation->replies.push_back(link.index);
    const size_t offered = _conversation->replies.size();
    // The replies are sent as a line of their own, by the first's shot
    // (inferred: the recording shows the player's face over replies at 1).
    if (offered > 0)
        _conversation->replyAngle =
            _conversation->shots.next(_conversation->dialog->replies()[_conversation->replies[0]].cameraAngle);
    _log.push_back("conversation: entry " + std::to_string(entry) + ", text " + std::to_string(line.text.strRef) +
                   ", " + std::to_string(offered) + (offered == 1 ? " reply" : " replies"));
}

void World::chooseReply(size_t index) {
    if (!_conversation)
        return;
    if (index >= _conversation->replies.size()) {
        endConversation();
        return;
    }
    const size_t r = _conversation->replies[index];
    const DialogNode &reply = _conversation->dialog->replies()[r];
    _log.push_back("conversation: reply " + std::to_string(r) + ", text " + std::to_string(reply.text.strRef));
    setJournalState(reply.quest, reply.questEntry);
    playLineAnimations(reply);
    runScript(reply.script, _conversation->owner);
    if (!_conversation)
        return;
    for (const DialogLink &link : reply.links)
        if (condition(link.active, _conversation->owner)) {
            enterLine(link.index);
            settle();
            return;
        }
    endConversation();
}

void World::endConversation(bool aborted) {
    if (!_conversation)
        return;
    const Conversation c = std::move(*_conversation);
    _conversation.reset();
    _log.push_back("conversation: " + c.resref + (aborted ? " broken off" : " ended"));
    runScript(aborted ? c.dialog->abortScript() : c.dialog->endScript(), c.owner);
    settle();
}

// ActionStartConversation, as its turn in the owner's queue comes. Its range
// isn't walked yet: the conversation starts where they stand.
bool World::runConversationAction(const std::string &name, GameObject &o, const QueuedAction &a) {
    // Pausing holds the line said until the resume's turn comes: as
    // k_pend_traskdl40 holds Trask's first line while he walks in
    // (published: nwscript.nss's comments on the two).
    if (name == "ActionPauseConversation" || name == "ActionResumeConversation") {
        o.busyUntil = _time + kTick;
        if (_conversation)
            _conversation->paused = name == "ActionPauseConversation";
        return true;
    }
    if (name != "ActionStartConversation")
        return false;
    o.busyUntil = _time + kTick;
    const ObjectId with = a.arguments.empty() ? kInvalidObject : ObjectId(a.arguments[0].value.integer);
    const std::string resref = a.arguments.size() > 1 ? a.arguments[1].value.text : std::string();
    startConversation(o.info.id, find(with) ? with : _player, resref);
    return true;
}

} // namespace reluva::odyssey
