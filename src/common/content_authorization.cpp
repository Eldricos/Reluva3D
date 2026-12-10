// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_authorization.h"

#include "common/content_names.h"
#include "common/sha256.h"

#include <algorithm>

namespace reluva {

Error ContentExecutableReview::capture(const ContentLaunchPlan &plan, const ContentStack &stack,
                                       const ContentExecutableRequest &request, ContentReadBudget budget,
                                       ContentExecutableReview &out, std::vector<uint8_t> &bytes) {
    const auto *review = plan.installedReview();
    if (!plan.valid() || !review || !stack._readerGeneration || !validLocalContentId(request.localId) ||
        !validContentName(request.name) || isContentStageName(request.name) || isContentManifestName(request.name))
        return Error::fail("Invalid registered executable request");
    const auto &effective = review->group.effective;
    const auto &scope = effective.scope;
    if (!validLocalContentId(scope.targetId) || !validLocalContentId(scope.profileId) ||
        !validLocalContentId(scope.profileRevision) || !validLocalContentId(scope.sessionToken))
        return Error::fail("Invalid executable review scope");

    std::string_view capability;
    switch (request.operation) {
    case ContentExecutableOperation::kGuestLoad:
        capability = "guest-code-load";
        break;
    case ContentExecutableOperation::kGuestModify:
        capability = "guest-code-modify";
        break;
    default:
        return Error::fail("Unsupported executable operation");
    }
    if (std::find(effective.capabilities.begin(), effective.capabilities.end(), capability) ==
        effective.capabilities.end())
        return Error::fail("Adapter does not support the executable operation");

    const auto &mounted = plan.mountedMods();
    const auto mod =
        std::find_if(mounted.begin(), mounted.end(), [&](const auto &item) { return item.id == request.localId; });
    const auto &selected = review->group.selectedEvidence;
    const auto row = std::find_if(selected.begin(), selected.end(),
                                  [&](const auto &item) { return item.record.id == request.localId; });
    if (mod == mounted.end() || row == selected.end() || row->observed.version.empty() ||
        mod->version != row->observed.version)
        return Error::fail("Executable requires a selected installed version");

    const auto name = normalizeArchiveName(request.name);
    const auto origin = "mod:" + request.localId;
    std::vector<ContentTransformInput> captured;
    if (Error e = stack.snapshotTransformInputs({{"executable", name, origin}}, budget, captured))
        return e;
    if (captured.front().bytes.empty())
        return Error::fail("Empty executable resource");

    Sha256 hash;
    hash.update(captured.front().bytes.data(), captured.front().bytes.size());
    ContentExecutableReview next;
    next._request = {request.operation, request.localId, name};
    next._group = review->group;
    next._official = review->official;
    next._native = plan.nativeMod();
    next._version = row->observed.version;
    next._digest = hash.hexDigest();
    next._memberIdentity = captured.front().dependency.identity;
    next._generation = stack._readerGeneration;
    bytes = std::move(captured.front().bytes);
    out = std::move(next);
    return Error::success();
}

Error ContentExecutableReview::inspect(const ContentLaunchPlan &plan, const ContentStack &stack,
                                       const ContentExecutableRequest &request, ContentReadBudget budget,
                                       ContentExecutableReview &out) {
    std::vector<uint8_t> bytes;
    return capture(plan, stack, request, budget, out, bytes);
}

Error ContentExecutableReview::confirm(const ContentLaunchPlan &plan, const ContentStack &stack,
                                       ContentExecutableOperation operation, ContentReadBudget budget,
                                       std::vector<uint8_t> &out) {
    if (operation != _request.operation)
        return Error::fail("Executable operation differs from review");
    const auto generation = _generation.lock();
    if (!generation || generation != stack._readerGeneration)
        return Error::fail("Executable review generation expired");
    ContentExecutableReview current;
    std::vector<uint8_t> bytes;
    if (Error e = capture(plan, stack, _request, budget, current, bytes))
        return e;
    if (current._group != _group || current._official != _official || current._native != _native ||
        current._version != _version || current._digest != _digest || current._memberIdentity != _memberIdentity)
        return Error::fail("Executable review evidence changed");
    _generation.reset();
    out = std::move(bytes);
    return Error::success();
}

} // namespace reluva
