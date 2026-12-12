// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/content_start.h"

#include "common/content_manager.h"

namespace reluva {

ContentStart::Step ContentStart::begin(ContentManager &manager, const MetaEngine &meta, GameTarget target,
                                       const std::filesystem::path &savesRoot) {
    cancel();
    _manager = &manager;
    _meta = &meta;
    _savesRoot = savesRoot;
    _target = std::move(target);
    std::optional<ContentSessionReview> review;
    if (Error err = manager.prepareLaunch(meta.contentGame(*_target), review))
        return fail(err.message);
    // No profile selected: the game in the release its target chose.
    if (!review) {
        if (Error err = manager.vanillaLaunch(meta.contentGame(*_target), _target->official))
            return fail(err.message);
        return _step = Step::kLaunch;
    }
    _review = std::move(review);
    for (const ContentAddOn &addOn : manager.untakenAddOns(meta.addOnsIn(*_target)))
        _addOns.push_back(addOn.name);
    if (_review->hasWarnings() || !_addOns.empty())
        return _step = Step::kWarnings;
    return startSession(false);
}

ContentStart::Step ContentStart::acceptWarnings() {
    if (_step != Step::kWarnings)
        return _step;
    return startSession(true);
}

ContentStart::Step ContentStart::startSession(bool acceptWarnings) {
    std::shared_ptr<const ContentSession> session;
    if (Error err = _manager->startLaunch(_meta->contentGame(*_target), *_review, acceptWarnings, session))
        return fail(err.message);
    _review.reset();
    _addOns.clear();
    // The profile's own save folder, which holds what it downloaded.
    _target->content = session;
    setSavePaths(*_target, _savesRoot);
    ContentCodeReview code;
    if (Error err = _meta->reviewContentCode(*_target, *session, code))
        return fail(err.message);
    if (code.items().empty() && code.refused().empty())
        return _step = Step::kLaunch;
    _code = std::move(code);
    return _step = Step::kCode;
}

ContentStart::Step ContentStart::runCode(bool run) {
    if (_step != Step::kCode)
        return _step;
    if (run && !_code->items().empty()) {
        ContentSession approved;
        if (Error err = approveContentCode(*_code, *_target->content, approved))
            return fail(err.message);
        _target->content = std::make_shared<const ContentSession>(std::move(approved));
    }
    _code.reset();
    return _step = Step::kLaunch;
}

void ContentStart::cancel() {
    _step = Step::kIdle;
    _target.reset();
    _review.reset();
    _code.reset();
    _addOns.clear();
    _error.clear();
}

std::optional<GameTarget> ContentStart::take() {
    if (_step != Step::kLaunch)
        return std::nullopt;
    std::optional<GameTarget> target = std::move(_target);
    cancel();
    return target;
}

ContentStart::Step ContentStart::fail(std::string error) {
    _review.reset();
    _code.reset();
    _addOns.clear();
    _error = std::move(error);
    return _step = Step::kFailed;
}

} // namespace reluva
