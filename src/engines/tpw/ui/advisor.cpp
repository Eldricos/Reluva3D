// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tpw/ui/advisor.h"

#include "common/fs.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace reluva::tpw {

namespace {

constexpr const char *kSpeechFolder = "global/Speech";
constexpr const char *kSpeechCategory = "speech";
// The cues' lines, by their numbers in the speech category, as the
// recordings' sound matches them where the player first does each
// (inferred: one or two sightings each).
constexpr std::array<std::pair<Advisor::Cue, uint32_t>, 16> kLines{{
    {Advisor::Cue::kBuyWindow, 380},
    {Advisor::Cue::kChallenges, 959},
    {Advisor::Cue::kVisitorStats, 965},
    {Advisor::Cue::kResearchLab, 864},
    {Advisor::Cue::kPathTool, 376},
    {Advisor::Cue::kPlacing, 502},
    {Advisor::Cue::kMissionDone, 1109},
    {Advisor::Cue::kRideWindow, 395},
    {Advisor::Cue::kSideshowWindow, 396},
    {Advisor::Cue::kShopWindow, 397},
    {Advisor::Cue::kStaffWindow, 772},
    {Advisor::Cue::kRenameWindow, 940},
    {Advisor::Cue::kMessageCenter, 982},
    {Advisor::Cue::kParkAwards, 889},
    {Advisor::Cue::kPlaced, 392},
    {Advisor::Cue::kBuyFacility, 989},
}};
// The briefings' lines run on from the first mission's, one a mission,
// to the front end's at 1018 (the second recording's 1000, 1001, 1003
// and 1004 for missions 0, 1, 3 and 4).
constexpr uint32_t kFirstBriefingLine = 1000;
constexpr int kMissions = 18;
// The missions done: 1109 and 1110 for the first two; 1112 and 1120 say
// other things, so the run doesn't go on.
constexpr std::array<uint32_t, 2> kMissionDoneLines{1109, 1110};
// His body's meshes; the model has his props too, his hats, his mouths
// for each sound and his shut eyes, which the game shows by what he says
// (guessed: the recording mostly shows him bare).
constexpr std::array<const char *, 9> kBody{"Body",           "Bug Head",   "Left Antennae",
                                            "Right Antennae", "Left Eye",   "Right Eye",
                                            "Mouth - Normal", "Right hand", "Left Hand"};
// How long a line lasts when there's nothing to play it on.
constexpr uint32_t kSilentLineMillis = 6000;
// His view: turned to face us, from a little above.
constexpr float kPitch = 0.15f;
constexpr float kDistance = 64;
constexpr float kLookAtHeight = -6;

} // namespace

Error Advisor::load(const SearchSet &files, const std::string &worldFolder) {
    // The world's own, as Advisor_SCI.MD2: the shortest model in its folder,
    // the others its animations.
    const std::string folder = fs::toLower(worldFolder + "/advisor/");
    std::string model;
    for (const std::string &name : files.list()) {
        const std::string low = fs::toLower(name);
        if (low.compare(0, folder.size(), folder) == 0 && low.size() > 4 &&
            low.compare(low.size() - 4, 4, ".md2") == 0 && (model.empty() || name.size() < model.size()))
            model = name;
    }
    if (model.empty())
        return Error::fail("no advisor in " + worldFolder);
    if (Error err = _model.load(files, model))
        return err;
    _shown.assign(_model.model.meshes().size(), false);
    for (size_t m = 0; m < _shown.size(); ++m)
        _shown[m] = std::find(kBody.begin(), kBody.end(), _model.model.meshes()[m].name) != kBody.end();
    _talkAnimation = _model.animations.empty() ? -1 : 0;
    _loaded = true;
    _speechLoaded = !_speech.load(files, kSpeechFolder, {kSpeechCategory});
    return Error::success();
}

uint32_t Advisor::lineOf(Cue cue) {
    for (const auto &[c, line] : kLines)
        if (c == cue)
            return line;
    return 0;
}

uint32_t Advisor::briefingLine(int mission) {
    return mission >= 0 && mission < kMissions ? kFirstBriefingLine + uint32_t(mission) : 0;
}

uint32_t Advisor::missionDoneLine(int mission) {
    return mission >= 0 && size_t(mission) < kMissionDoneLines.size() ? kMissionDoneLines[size_t(mission)] : 0;
}

void Advisor::setEnabled(bool enabled) {
    _enabled = enabled;
    if (enabled || !_line)
        return;
    if (_sound != audio::kNoSound && _mixer)
        _mixer->stop(_sound);
    _sound = audio::kNoSound;
    _line = 0;
    _waiting.clear();
}

void Advisor::cue(Cue cue) {
    if (_enabled && _cued.insert(cue).second)
        say(lineOf(cue));
}

void Advisor::say(uint32_t line) {
    if (!_enabled || line == 0)
        return;
    if (_line)
        _waiting.push_back(line);
    else
        start(line);
}

void Advisor::start(uint32_t line) {
    _line = line;
    _lineStarted = _clock;
    _said.push_back(line);
    _sound = _mixer && _speechLoaded ? _speech.play(*_mixer, line, audio::SoundType::kSpeech) : audio::kNoSound;
}

void Advisor::advance(uint32_t ms) {
    _clock += ms;
    if (!_line)
        return;
    const bool done =
        _sound != audio::kNoSound ? !_mixer->isPlaying(_sound) : _clock - _lineStarted >= kSilentLineMillis;
    if (!done)
        return;
    _line = 0;
    _sound = audio::kNoSound;
    if (!_waiting.empty()) {
        const uint32_t next = _waiting.front();
        _waiting.pop_front();
        start(next);
    }
}

// Drawn into his corner over what's there; the model stands along its z,
// as the gates do, and faces its −y.
int Advisor::meshNamed(const std::string &name) const {
    const std::vector<Model::Mesh> &meshes = _model.model.meshes();
    for (size_t m = 0; m < meshes.size(); ++m)
        if (meshes[m].name == name)
            return int(m);
    return -1;
}

void Advisor::present(const std::string &prop, uint32_t ms) {
    if (!_loaded)
        return;
    _prop = meshNamed(prop);
    _presentUntil = _clock + ms;
}

void Advisor::draw(Surface &screen) const {
    if (!_loaded || (!_line && !presenting()))
        return;
    Surface view;
    view.create(kPlace.w, kPlace.h, PixelFormat::kRGBA32);
    const float frame = _talkAnimation < 0
                            ? 0
                            : std::fmod(float(_clock - _lineStarted) * Animation::kFramesPerSecond / 1000,
                                        float(std::max(1u, _model.animations[size_t(_talkAnimation)].frames())));
    std::vector<gfx::Mat4> transforms = meshTransforms(_model, _talkAnimation, frame);
    const gfx::Mat4 upright{1, 0, 0, 0, 0, 0, -1, 0, 0, 1, 0, 0, 0, 0, 0, 1};
    for (size_t m = 0; m < transforms.size(); ++m)
        transforms[m] =
            _shown[m] || (presenting() && int(m) == _prop) ? gfx::multiply(upright, transforms[m]) : gfx::Mat4{};
    const std::vector<std::vector<gfx::Vec3>> positions = meshPositions(_model, _talkAnimation, frame);
    const soft3d::OrbitCamera camera({0, 0, kLookAtHeight}, 0, kPitch, kDistance, view.w, view.h);
    _rasterizer.begin(view);
    const std::vector<TexCoords> texCoords = meshTexCoords(_model, _talkAnimation, frame);
    drawMeshes(_rasterizer, camera, _model, true, defaultLight(), &transforms, &positions, &texCoords);
    for (int y = 0; y < view.h && kPlace.y + y < screen.h; ++y)
        for (int x = 0; x < view.w && kPlace.x + x < screen.w; ++x) {
            const uint8_t *src = view.row(y) + x * 4;
            if (src[0] == 0 && src[1] == 0 && src[2] == 0)
                continue;
            std::copy(src, src + 3, screen.row(kPlace.y + y) + (kPlace.x + x) * 4);
        }
}

// The prop is moved to the middle of its box and stood as he holds it,
// its thinnest side to us; the camera's distance sizes it.
void Advisor::drawProp(Surface &screen, const std::string &prop, int x, int y, int height, float turn,
                       float roll) const {
    const int m = _loaded && height > 0 ? meshNamed(prop) : -1;
    if (m < 0)
        return;
    const std::vector<gfx::Mat4> rest = meshTransforms(_model, -1, 0);
    const gfx::Mat4 upright{1, 0, 0, 0, 0, 0, -1, 0, 0, 1, 0, 0, 0, 0, 0, 1};
    const gfx::Mat4 held = gfx::multiply(upright, rest[size_t(m)]);
    gfx::Vec3 low{1e9f, 1e9f, 1e9f};
    gfx::Vec3 high{-1e9f, -1e9f, -1e9f};
    for (const gfx::Vec3 &p : _model.model.meshes()[size_t(m)].positions) {
        const gfx::Vec3 q = gfx::transformPoint(held, p);
        for (size_t i = 0; i < 3; ++i) {
            low[i] = std::min(low[i], q[i]);
            high[i] = std::max(high[i], q[i]);
        }
    }
    // Upright here is the model's y, which the viewer's world takes as its z.
    const float tall = high[1] - low[1];
    if (tall <= 0)
        return;
    const size_t facing = high[0] - low[0] < high[2] - low[2] ? 0 : 2;
    const float c = std::cos(roll);
    const float s = std::sin(roll);
    // Rolled about the axis it faces along, after its middle's put at 0.
    gfx::Mat4 rolled = facing == 0 ? gfx::Mat4{1, 0, 0, 0, 0, c, -s, 0, 0, s, c, 0, 0, 0, 0, 1}
                                   : gfx::Mat4{c, s, 0, 0, -s, c, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    const gfx::Mat4 centred{
        1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, -(low[0] + high[0]) / 2, -(low[1] + high[1]) / 2, -(low[2] + high[2]) / 2,
        1};
    std::vector<gfx::Mat4> transforms(rest.size(), gfx::Mat4{});
    transforms[size_t(m)] = gfx::multiply(rolled, gfx::multiply(centred, held));
    // Room for it turned and rolled: its height twice over each way.
    const int side = height * 2;
    Surface view;
    view.create(side, side, PixelFormat::kRGBA32);
    const float distance = float(side) * 1.2f * tall / float(height);
    const float facingYaw = facing == 0 ? -1.5707963f : 0;
    const soft3d::OrbitCamera camera({0, 0, 0}, facingYaw + turn, 0, distance, side, side);
    _rasterizer.begin(view);
    // Lit from where we look, as the recording's are bright face on.
    drawMeshes(_rasterizer, camera, _model, true, camera.forward, &transforms);
    const int left = x - side / 2;
    const int top = y - side / 2;
    for (int row = std::max(0, -top); row < side && top + row < screen.h; ++row)
        for (int col = std::max(0, -left); col < side && left + col < screen.w; ++col) {
            const uint8_t *src = view.row(row) + col * 4;
            if (src[0] == 0 && src[1] == 0 && src[2] == 0)
                continue;
            std::copy(src, src + 3, screen.row(top + row) + (left + col) * 4);
        }
}

} // namespace reluva::tpw
