// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/formats/dlg.h"

namespace reluva::odyssey {

namespace {

std::vector<DialogLink> readLinks(const GFFStruct &s, std::string_view list) {
    std::vector<DialogLink> links;
    for (const GFFStruct &l : s.getList(list))
        links.push_back(
            {uint32_t(l.getInt("Index")), l.getString("Active"), l.getBool("IsChild"), l.getString("LinkComment")});
    return links;
}

DialogNode readNode(const GFFStruct &s, std::string_view links) {
    DialogNode n;
    n.speaker = s.getString("Speaker");
    n.listener = s.getString("Listener");
    n.text = s.getLocString("Text");
    n.script = s.getString("Script");
    n.sound = s.getString("Sound");
    n.voice = s.getString("VO_ResRef");
    n.comment = s.getString("Comment");
    n.quest = s.getString("Quest");
    n.questEntry = uint32_t(s.getInt("QuestEntry"));
    n.plotIndex = int32_t(s.getInt("PlotIndex"));
    n.plotXPPercentage = s.getFloat("PlotXPPercentage");
    n.delay = uint32_t(s.getInt("Delay"));
    n.waitFlags = uint32_t(s.getInt("WaitFlags"));
    n.cameraAngle = uint32_t(s.getInt("CameraAngle"));
    n.cameraID = n.cameraAngle == 6 ? int32_t(s.getInt("CameraID")) : -1;
    n.camHeightOffset = s.getFloat("CamHeightOffset");
    n.tarHeightOffset = s.getFloat("TarHeightOffset");
    n.cameraAnimation = uint16_t(s.getInt("CameraAnimation"));
    n.camVidEffect = int32_t(s.getInt("CamVidEffect", -1));
    // Not more than 0 is the camera's own, as missing is (0x59e69f).
    n.camFieldOfView = s.getFloat("CamFieldOfView");
    if (!(n.camFieldOfView > 0))
        n.camFieldOfView = -1;
    n.fadeType = uint8_t(s.getInt("FadeType"));
    n.fadeDelay = s.getFloat("FadeDelay");
    n.fadeLength = s.getFloat("FadeLength");
    n.fadeColor = s.getFloat3("FadeColor");
    for (const GFFStruct &a : s.getList("AnimList"))
        n.animations.push_back({a.getString("Participant"), uint16_t(a.getInt("Animation"))});
    n.links = readLinks(s, links);
    return n;
}

Error checkLinks(const std::vector<DialogLink> &links, size_t count, const std::string &where) {
    for (const DialogLink &l : links)
        if (l.index >= count)
            return Error::fail(where + " leads to " + std::to_string(l.index) + " of " + std::to_string(count));
    return Error::success();
}

} // namespace

Error Dialog::read(const GFF &gff) {
    *this = Dialog();
    if (gff.kind() != "DLG ")
        return Error::fail("not a DLG file but " + gff.kind());
    const GFFStruct &root = gff.root();
    for (const GFFStruct &s : root.getList("EntryList"))
        _entries.push_back(readNode(s, "RepliesList"));
    for (const GFFStruct &s : root.getList("ReplyList"))
        _replies.push_back(readNode(s, "EntriesList"));
    _starts = readLinks(root, "StartingList");
    for (const GFFStruct &s : root.getList("StuntList"))
        _stunts.push_back({s.getString("Participant"), s.getString("StuntModel")});
    _endScript = root.getString("EndConversation");
    _abortScript = root.getString("EndConverAbort");
    _skippable = root.getBool("Skippable");
    _conversationType = int32_t(root.getInt("ConversationType"));
    _computerType = uint8_t(root.getInt("ComputerType"));
    _cameraModel = root.getString("CameraModel");
    _ambientTrack = root.getString("AmbientTrack");
    _voiceID = root.getString("VO_ID");
    _animatedCut = root.getBool("AnimatedCut");
    _oldHitCheck = root.getBool("OldHitCheck");
    _unequipItems = root.getBool("UnequipItems");
    _unequipHandItems = root.getBool("UnequipHItem");

    Error err = checkLinks(_starts, _entries.size(), "a start");
    for (size_t i = 0; !err && i < _entries.size(); ++i)
        err = checkLinks(_entries[i].links, _replies.size(), "entry " + std::to_string(i));
    for (size_t i = 0; !err && i < _replies.size(); ++i)
        err = checkLinks(_replies[i].links, _entries.size(), "reply " + std::to_string(i));
    if (err)
        *this = Dialog();
    return err;
}

} // namespace reluva::odyssey
