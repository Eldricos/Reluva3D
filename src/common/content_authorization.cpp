// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_authorization.h"

#include "common/content_names.h"
#include "common/sha256.h"

#include <algorithm>

namespace reluva {

namespace {

bool reservedExecutableName(std::string_view name) {
    return !validContentName(name) || isContentStageName(name) || isContentManifestName(name);
}

std::string digestOf(const std::vector<uint8_t> &bytes) {
    Sha256 hash;
    hash.update(bytes.data(), bytes.size());
    return hash.hexDigest();
}

} // namespace

struct ContentExecutableReview::Capture {
    std::vector<ContentCacheInput> inputs;
    std::vector<ContentTransformInput> snapshots;
};

Error ContentExecutableReview::capture(const ContentLaunchPlan &plan, const ContentStack &stack,
                                       const ContentExecutableRequest &request, ContentReadBudget budget,
                                       ContentExecutableReview &out, Capture &bytes) {
    const auto *review = plan.installedReview();
    if (!plan.valid() || !review || !stack._readerGeneration || !validLocalContentId(request.localId) ||
        reservedExecutableName(request.name))
        return Error::fail("Invalid registered executable request");
    const auto &effective = review->group.effective;
    const auto &scope = effective.scope;
    if (!validLocalContentId(scope.targetId) || !validLocalContentId(scope.profileId) ||
        !validLocalContentId(scope.profileRevision) || !validLocalContentId(scope.sessionToken))
        return Error::fail("Invalid executable review scope");

    const bool modify = request.operation == ContentExecutableOperation::kGuestModify;
    std::string_view capability;
    switch (request.operation) {
    case ContentExecutableOperation::kGuestLoad:
        capability = "guest-code-load";
        break;
    case ContentExecutableOperation::kGuestModify:
        capability = "guest-code-modify";
        break;
    case ContentExecutableOperation::kScript:
        capability = "content-script";
        break;
    default:
        return Error::fail("Unsupported executable operation");
    }
    if (std::find(effective.capabilities.begin(), effective.capabilities.end(), capability) ==
        effective.capabilities.end())
        return Error::fail("Adapter does not support the executable operation");

    const auto name = normalizeArchiveName(request.name);
    std::string target;
    if (modify) {
        if (request.target.empty() || reservedExecutableName(request.target))
            return Error::fail("Guest modification requires a valid executable target");
        target = normalizeArchiveName(request.target);
        if (target == name)
            return Error::fail("Guest modification cannot target its own resource");
    } else if (!request.target.empty()) {
        return Error::fail("Only guest modifications name an executable target");
    }

    const auto &mounted = plan.mountedMods();
    const auto mod =
        std::find_if(mounted.begin(), mounted.end(), [&](const auto &item) { return item.id == request.localId; });
    const auto &selected = review->group.selectedEvidence;
    const auto row = std::find_if(selected.begin(), selected.end(),
                                  [&](const auto &item) { return item.record.id == request.localId; });
    if (mod == mounted.end() || row == selected.end() || row->observed.version.empty() ||
        mod->version != row->observed.version)
        return Error::fail("Executable requires a selected installed version");

    Capture next;
    if (modify) {
        const auto targetOrigin = stack.source(target);
        if (targetOrigin.empty())
            return Error::fail("Executable target is not visible");
        next.inputs.push_back({"target", target, targetOrigin});
    }
    next.inputs.push_back({modify ? "modification" : "executable", name, "mod:" + request.localId});
    if (Error e = stack.snapshotTransformInputs(next.inputs, budget, next.snapshots))
        return e;
    for (const auto &snapshot : next.snapshots)
        if (snapshot.bytes.empty())
            return Error::fail("Empty executable resource");

    const auto &code = next.snapshots.back();
    ContentExecutableReview result;
    const auto container = request.container.empty() ? std::string() : normalizeArchiveName(request.container);
    result._request = {request.operation, request.localId, name, target, container};
    result._group = review->group;
    result._official = review->official;
    result._native = plan.nativeMod();
    result._version = row->observed.version;
    result._digest = digestOf(code.bytes);
    result._memberIdentity = code.dependency.identity;
    if (modify) {
        const auto &observed = next.snapshots.front();
        result._targetOrigin = next.inputs.front().origin;
        result._targetDigest = digestOf(observed.bytes);
        result._targetIdentity = observed.dependency.identity;
    }
    result._generation = stack._readerGeneration;
    bytes = std::move(next);
    out = std::move(result);
    return Error::success();
}

Error ContentExecutableReview::inspect(const ContentLaunchPlan &plan, const ContentStack &stack,
                                       const ContentExecutableRequest &request, ContentReadBudget budget,
                                       ContentExecutableReview &out) {
    if (!request.container.empty())
        return Error::fail("Container executable requires its container collection");
    Capture bytes;
    return capture(plan, stack, request, budget, out, bytes);
}

Error ContentExecutableReview::inspect(const ContentLaunchPlan &plan, const ContentContainers &containers,
                                       const ContentExecutableRequest &request, ContentReadBudget budget,
                                       ContentExecutableReview &out) {
    const auto *stack = request.container.empty() ? nullptr : containers.find(request.container);
    if (!stack)
        return Error::fail("Executable container is not mounted");
    Capture bytes;
    return capture(plan, *stack, request, budget, out, bytes);
}

Error ContentExecutableReview::recheck(const ContentLaunchPlan &plan, const ContentStack &stack,
                                       ContentExecutableOperation operation, ContentReadBudget budget,
                                       Capture &out) const {
    if (operation != _request.operation)
        return Error::fail("Executable operation differs from review");
    const auto generation = _generation.lock();
    if (!generation || generation != stack._readerGeneration)
        return Error::fail("Executable review generation expired");
    ContentExecutableReview current;
    Capture bytes;
    if (Error e = capture(plan, stack, _request, budget, current, bytes))
        return e;
    if (current._group != _group || current._official != _official || current._native != _native ||
        current._version != _version || current._digest != _digest || current._memberIdentity != _memberIdentity ||
        current._targetOrigin != _targetOrigin || current._targetDigest != _targetDigest ||
        current._targetIdentity != _targetIdentity)
        return Error::fail("Executable review evidence changed");
    out = std::move(bytes);
    return Error::success();
}

Error ContentExecutableReview::confirm(const ContentLaunchPlan &plan, const ContentStack &stack,
                                       ContentExecutableOperation operation, ContentReadBudget budget,
                                       std::vector<uint8_t> &out) {
    if (operation == ContentExecutableOperation::kGuestModify)
        return Error::fail("Guest modification requires confirmModification");
    Capture bytes;
    if (Error e = recheck(plan, stack, operation, budget, bytes))
        return e;
    _generation.reset();
    out = std::move(bytes.snapshots.back().bytes);
    return Error::success();
}

Error ContentExecutableReview::confirm(const ContentLaunchPlan &plan, const ContentContainers &containers,
                                       ContentExecutableOperation operation, ContentReadBudget budget,
                                       std::vector<uint8_t> &out) {
    const auto *stack = _request.container.empty() ? nullptr : containers.find(_request.container);
    if (!stack)
        return Error::fail("Executable container is not mounted");
    return confirm(plan, *stack, operation, budget, out);
}

Error ContentExecutableReview::confirmModification(const ContentLaunchPlan &plan, const ContentStack &stack,
                                                   ContentReadBudget budget, ContentExecutableModification &out) {
    Capture bytes;
    if (Error e = recheck(plan, stack, ContentExecutableOperation::kGuestModify, budget, bytes))
        return e;
    _generation.reset();
    out = {std::move(bytes.inputs), std::move(bytes.snapshots)};
    return Error::success();
}

ContentReplaceResult executeContentModification(const ContentStack &stack,
                                                const ContentExecutableModification &modification,
                                                const ContentTransformRequest &request,
                                                const ContentWritablePaths &paths, bool temporaryVanilla,
                                                const std::vector<ProtectedContentRoot> &sources,
                                                const ContentTransformAdapter &adapter, std::string &outKey) {
    const auto &inputs = modification.inputs;
    const auto &snapshots = modification.snapshots;
    const auto &dependencies = request.descriptor.dependencies;
    bool matches = inputs.size() == 2 && snapshots.size() == 2 && request.inputs.size() == 2 &&
                   dependencies.size() == 2 && inputs[0].role == "target" && inputs[1].role == "modification";
    for (size_t i = 0; matches && i < inputs.size(); ++i)
        matches = request.inputs[i].role == inputs[i].role && request.inputs[i].origin == inputs[i].origin &&
                  normalizeArchiveName(request.inputs[i].name) == inputs[i].name &&
                  dependencies[i].role == snapshots[i].dependency.role &&
                  dependencies[i].identity == snapshots[i].dependency.identity;
    if (!matches)
        return {ContentReplaceState::kRefused, Error::fail("Transformation is not the confirmed modification"), {}};
    return executeContentTransform(stack, request, paths, temporaryVanilla, sources, adapter, outKey);
}

} // namespace reluva
