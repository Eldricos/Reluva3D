// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The data viewer's page drawing the SI files' 3D models and playing
// their animations (docs/engines/legoisland/formats/obj.md).

#include "common/fs.h"
#include "common/maths.h"
#include "engines/legoisland/formats/dta.h"
#include "engines/legoisland/pages/viewers.h"
#include "graphics/font.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

namespace reluva::legoisland {

namespace {

constexpr int kRowH = font::kLineHeight + 1;
constexpr Color kText = {230, 230, 230};
constexpr Color kTitle = {150, 200, 255};
constexpr Color kError = {255, 120, 120};

std::string withoutDigits(std::string s) {
    while (!s.empty() && s.back() >= '0' && s.back() <= '9')
        s.pop_back();
    return s;
}

// A name without the `*` copies have in front.
std::string base(const std::string &name) {
    return fs::toLower(name.starts_with('*') ? name.substr(1) : name);
}

// Whether a model's ROIs (in any case) hold one of this name.
bool findRoi(const WdbRoi &roi, const std::string &name) {
    if (fs::toLower(roi.name) == name)
        return true;
    for (const WdbRoi &child : roi.children)
        if (findRoi(child, name))
            return true;
    return false;
}

} // namespace

SiScenePage::SiScenePage(System &sys, Surface &screen, const WdbFile &wdb, CharacterLooks looks,
                         std::vector<std::filesystem::path> files)
    : _sys(sys), _screen(screen), _lib(wdb), _looks(std::move(looks)), _files(std::move(files)) {
}

SiScenePage::~SiScenePage() {
    deactivate();
}

void SiScenePage::activate() {
    if (Error e = _sys.init3D(kViewerW, kViewerH, _renderer)) {
        _renderer = nullptr;
        for (int y = 0; y < _screen.h; y++)
            std::fill_n(_screen.row(y), size_t(_screen.w) * 4, uint8_t(40));
        font::drawText(_screen, 4, 4, "The SI files' models need 3D rendering, which isn't available:", kError);
        font::drawText(_screen, 4, 4 + kRowH, e.message, kText);
        return;
    }
    _scene = std::make_unique<RoiScene>(*_renderer);
    _scene->setColorNames(&_looks);
    _overlay.create(kViewerW, kViewerH, PixelFormat::kRGBA32);
    if (_objects.empty() && _fileError.empty())
        openFile(_file);
    else
        show(_current);
}

void SiScenePage::deactivate() {
    _scene.reset();
    _bindings.clear();
    _renderer = nullptr;
}

void SiScenePage::openFile(size_t index) {
    _file = index;
    _objects.clear();
    _fileError.clear();
    if (Error e = _si.open(_files[index])) {
        _fileError = e.message;
        _si = SiFile();
    }
    for (const SiObject *o : _si.all()) {
        const std::string kind = objectKind(*o);
        if (kind == "ani" || kind == "mod")
            _objects.push_back(o);
    }
    show(0);
}

void SiScenePage::show(size_t index) {
    _current = index;
    _time = 0;
    _cameraView = false;
    build();
    // Frame all the pieces cover as it plays, a few dozen moments of it:
    // characters walk well outside the circle its header gives.
    gfx::Vec3 lo{1e30f, 1e30f, 1e30f};
    gfx::Vec3 hi{-1e30f, -1e30f, -1e30f};
    bool any = false;
    NodePlaces places;
    const uint32_t stepMs = std::max<uint32_t>(100, _animation.duration / 40);
    for (uint32_t t = 0; t <= _animation.duration; t += stepMs) {
        placeNodes(_animation.root, t, places);
        for (const Binding &b : _bindings)
            if (places.isShown(b.node.empty() ? b.parent : b.node))
                any |= _scene->grow(b.piece, placeOf(b, places), lo, hi);
    }
    _orbit.frame(lo, hi, any);
}

bool SiScenePage::findModel(const std::string &name, WdbModel &out) const {
    const std::string n = base(name);
    if (_lib.model(n, out) || _lib.model(withoutDigits(n), out))
        return true;
    // The SI file's own models, by their root's name.
    for (const SiObject *o : _objects) {
        if (objectKind(*o) != "mod")
            continue;
        std::vector<SiPiece> pieces;
        if (_si.readPieces(o->id, pieces) || parseModel(objectData(pieces), out))
            continue;
        if (fs::toLower(out.roi.name) == n || fs::toLower(out.roi.name) == withoutDigits(n))
            return true;
    }
    return false;
}

void SiScenePage::build() {
    _scene->clear();
    _bindings.clear();
    _actorModels.clear();
    _drawnAs.clear();
    _character = -1;
    _error.clear();
    _animation = WdbAnimation();
    _isAnimation = false;
    if (_current >= _objects.size())
        return;
    const SiObject &o = *_objects[_current];
    std::vector<SiPiece> pieces;
    if (Error e = _si.readPieces(o.id, pieces)) {
        _error = e.message;
        return;
    }
    const std::vector<uint8_t> data = objectData(pieces);
    if (objectKind(o) == "mod") {
        if (Error e = parseModel(data, _model)) {
            _error = e.message;
            return;
        }
        // A model stands as its own animation places it at its start.
        _animation.root = _model.animation;
        bindModel(_model, "");
        return;
    }
    if (Error e = parseAnimation(data, _animation)) {
        _error = e.message;
        return;
    }
    _isAnimation = true;
    for (const WdbActor &actor : _animation.actors) {
        const WdbAnimNode *node = findNode(_animation.root, actor.name);
        if (!node) {
            _drawnAs.push_back(actor.name + ": no node");
            continue;
        }
        if (actor.kind == uint32_t(DtaModelKind::kCharacter)) {
            const size_t before = _bindings.size();
            _dressing = _looks.find(base(actor.name));
            _character++;
            _pieceKeyed.fill(false);
            for (const WdbAnimNode &child : node->children)
                bindCharacter(child);
            bindUnkeyedPieces(node->name);
            _drawnAs.push_back(actor.name + ": a character, " + std::to_string(_bindings.size() - before) + " pieces" +
                               (_dressing ? ", dressed" : ""));
            _dressing = nullptr;
            continue;
        }
        auto model = std::make_unique<WdbModel>();
        if (findModel(actor.name, *model)) {
            _drawnAs.push_back(actor.name + ": model " + model->roi.name);
            bindModel(*model, node->name);
            _actorModels.push_back(std::move(model));
            continue;
        }
        // A part's, or the shared part's, by its name without digits.
        const std::string n = withoutDigits(base(actor.name));
        const WdbPart *part = _lib.part(base(actor.name));
        if (!part)
            part = _lib.part(n);
        const WdbRoi *roi = part && !part->rois.empty() ? &part->rois[0] : _lib.sharedRoi(n);
        if (!roi) {
            _drawnAs.push_back(actor.name + ": not found");
            _scene->addMissing(actor.name);
            continue;
        }
        TextureLists lists;
        if (part)
            lists.push_back(&part->textures);
        lists.push_back(&_lib.file().sharedPart().textures);
        lists.push_back(&_lib.file().sharedTextures());
        const size_t piece = _scene->add(roi->lods, _lod, lists);
        if (piece != RoiScene::kNone)
            _bindings.push_back({piece, node->name, "", gfx::identity()});
        _drawnAs.push_back(actor.name + ": part " + roi->name);
    }
}

// A model's ROIs: each where the animation's node of its name puts it, or
// else where the model's own animation puts it, from the actor's node.
void SiScenePage::bindModel(const WdbModel &model, const std::string &actorNode) {
    NodePlaces own;
    placeNodes(model.animation, 0, own);
    std::vector<std::pair<size_t, const WdbRoi *>> pieces;
    addModelRois(*_scene, _lib, model, _lod, {}, pieces);
    for (const auto &[piece, roi] : pieces) {
        if (findNode(_animation.root, roi->name) || actorNode.empty()) {
            _bindings.push_back({piece, roi->name, "", gfx::identity()});
        } else {
            const gfx::Mat4 *at = own.find(roi->name);
            _bindings.push_back({piece, "", actorNode, at ? *at : gfx::identity()});
        }
    }
}

// A character's nodes are named after the shared part's pieces: BODY,
// HEAD, ARM-RT; the legs (LEG-RT, LEG-LFT) are both its "leg", and the
// right claw its "claw-lft" (inferred).
// The shared part's ROI drawn for a character's piece: the character's own
// body or hat for those, else the piece's, the right ones taking the left's
// LODs and the legs "leg"'s.
const WdbRoi *SiScenePage::pieceRoi(const std::string &n, const CharacterPieceLook *dress) const {
    const WdbRoi *roi = dress && !dress->part.empty() ? _lib.sharedRoi(dress->part) : nullptr;
    if (!roi)
        roi = _lib.sharedRoi(n);
    if (!roi && n.ends_with("-rt"))
        roi = _lib.sharedRoi(n.substr(0, n.size() - 3) + "-lft");
    if (!roi && n.find('-') != std::string::npos)
        roi = _lib.sharedRoi(n.substr(0, n.find('-')));
    return roi;
}

void SiScenePage::addPiece(const WdbRoi &roi, const CharacterPieceLook *dress, Binding binding) {
    const TextureLists lists = {&_lib.file().sharedPart().textures, &_lib.file().sharedTextures()};
    PieceLook look;
    if (dress) {
        look.texture = dress->texture;
        if (const LegoColor *c = _looks.color(dress->color))
            look.color = c->rgb;
    }
    binding.piece = _scene->add(roi.lods, _lod, lists, dress ? &look : nullptr);
    if (binding.piece != RoiScene::kNone)
        _bindings.push_back(std::move(binding));
}

void SiScenePage::bindCharacter(const WdbAnimNode &node) {
    // Another actor it carries is drawn as that actor.
    for (const WdbActor &actor : _animation.actors)
        if (fs::toLower(actor.name) == fs::toLower(node.name))
            return;
    std::string n = fs::toLower(node.name);
    // A node named with a "-" first only groups others.
    if (n.starts_with('-')) {
        for (const WdbAnimNode &child : node.children)
            bindCharacter(child);
        return;
    }
    // The character's own body and hat for those pieces, and its colours and
    // pictures, if the game's tables have it.
    const CharacterPieceLook *dress = nullptr;
    for (size_t p = 0; p < kCharacterPieces.size(); p++)
        if (n == kCharacterPieces[p]) {
            _pieceKeyed[p] = true;
            if (_dressing)
                dress = &_dressing->pieces[p];
        }
    if (const WdbRoi *roi = pieceRoi(n, dress))
        addPiece(*roi, dress, {0, node.name, "", gfx::identity(), _character, n == "head" || n == "infohat"});
    else
        bindProp(node);
    for (const WdbAnimNode &child : node.children)
        bindCharacter(child);
}

// A node under a character that's none of its pieces: a model or part of
// its name without "*" or digits, as an actor is (Papa's PIZPIE01, the
// model pizpie); an ROI of one of the animation's models, drawn by it; or
// a node only (INHAND-R, SPRAY), which the game's data has nothing of.
void SiScenePage::bindProp(const WdbAnimNode &node) {
    const std::string n = base(node.name);
    for (const WdbActor &actor : _animation.actors) {
        WdbModel m;
        if (actor.kind != uint32_t(DtaModelKind::kCharacter) && findModel(actor.name, m) && findRoi(m.roi, n))
            return;
    }
    auto model = std::make_unique<WdbModel>();
    if (findModel(n, *model)) {
        _drawnAs.push_back(node.name + ": model " + model->roi.name + ", carried");
        bindModel(*model, node.name);
        _actorModels.push_back(std::move(model));
        return;
    }
    const WdbPart *part = _lib.part(n);
    if (!part)
        part = _lib.part(withoutDigits(n));
    const WdbRoi *roi = part && !part->rois.empty() ? &part->rois[0] : _lib.sharedRoi(withoutDigits(n));
    if (!roi) {
        _drawnAs.push_back(node.name + ": a node only");
        return;
    }
    TextureLists lists;
    if (part)
        lists.push_back(&part->textures);
    lists.push_back(&_lib.file().sharedPart().textures);
    lists.push_back(&_lib.file().sharedTextures());
    const size_t piece = _scene->add(roi->lods, _lod, lists);
    if (piece != RoiScene::kNone)
        _bindings.push_back({piece, node.name, "", gfx::identity()});
    _drawnAs.push_back(node.name + ": part " + roi->name + ", carried");
}

// The pieces no node of the character's moves stand where the game's
// pieces' table starts them, in the character's own space: its node's
// (formats/characters.md). Not for one none of whose pieces is moved: its
// slot carries something else (the jet race's ACTOR_01, a shark).
void SiScenePage::bindUnkeyedPieces(const std::string &characterNode) {
    if (!_looks.hasStarts || std::none_of(_pieceKeyed.begin(), _pieceKeyed.end(), [](bool k) { return k; }))
        return;
    for (size_t p = 0; p < kCharacterPieces.size(); p++) {
        if (_pieceKeyed[p])
            continue;
        const CharacterPieceLook *dress = _dressing ? &_dressing->pieces[p] : nullptr;
        const WdbRoi *roi = pieceRoi(kCharacterPieces[p], dress);
        if (!roi)
            continue;
        const CharacterPieceStart &st = _looks.starts[p];
        // The game's rows: right (up across direction), up again, direction, position.
        auto norm = [](gfx::Vec3 v) {
            const float l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
            return l > 0 ? gfx::Vec3{v[0] / l, v[1] / l, v[2] / l} : v;
        };
        auto cross = [](const gfx::Vec3 &a, const gfx::Vec3 &b) {
            return gfx::Vec3{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
        };
        const gfx::Vec3 d = norm({st.direction[0], st.direction[1], st.direction[2]});
        const gfx::Vec3 r = norm(cross(norm({st.up[0], st.up[1], st.up[2]}), d));
        const gfx::Vec3 u = cross(d, r);
        const gfx::Mat4 start = {r[0], r[1], r[2], 0, u[0],           u[1],           u[2],           0,
                                 d[0], d[1], d[2], 0, st.position[0], st.position[1], st.position[2], 1};
        addPiece(*roi, dress, {0, "", characterNode, start, _character, false});
    }
}

gfx::Mat4 SiScenePage::placeOf(const Binding &b, const NodePlaces &places) const {
    if (!b.node.empty())
        if (const gfx::Mat4 *at = places.find(b.node))
            return *at;
    if (!b.parent.empty())
        if (const gfx::Mat4 *at = places.find(b.parent))
            return gfx::multiply(*at, b.offset);
    return b.offset;
}

void SiScenePage::handleEvent(const Event &ev) {
    if (!_renderer || _orbit.handle(ev) || ev.type != EventType::kKeyDown)
        return;
    const size_t n = _objects.size();
    switch (ev.key) {
    case key::kLeft:
    case key::kRight:
        if (!_files.empty())
            openFile((_file + (ev.key == key::kRight ? 1 : _files.size() - 1)) % _files.size());
        return;
    case key::kUp:
        if (_current > 0)
            show(_current - 1);
        return;
    case key::kDown:
        if (_current + 1 < n)
            show(_current + 1);
        return;
    case key::kPageUp:
        show(_current > 20 ? _current - 20 : 0);
        return;
    case key::kPageDown:
        if (n)
            show(std::min(_current + 20, n - 1));
        return;
    case key::kHome:
        show(0);
        return;
    case key::kEnd:
        if (n)
            show(n - 1);
        return;
    case ' ':
        _paused = !_paused;
        return;
    case 'c':
        _cameraView = !_cameraView && _animation.hasCamera;
        return;
    case 'l':
        _lod = (_lod + 1) % std::max(1, _scene->lodLevels());
        build();
        return;
    case 'r':
        show(_current);
        return;
    case 'i':
        _showInfo = !_showInfo;
        return;
    default:
        return;
    }
}

void SiScenePage::drawInfo() {
    std::fill(_overlay.pixels.begin(), _overlay.pixels.end(), 0);
    int y = 4;
    auto line = [&](const std::string &s, Color c) {
        if (y > kViewerH - kRowH)
            return;
        font::drawText(_overlay, 4, y, s, c);
        y += kRowH;
    };
    std::string title = std::to_string(_file + 1) + "/" + std::to_string(_files.size()) + "  " +
                        _files[_file].filename().string() + ": ";
    if (_objects.empty())
        title += "no 3D models or animations (Left/Right: another SI file)";
    else
        title += _objects[_current]->name + "  (" + std::to_string(_current + 1) + "/" +
                 std::to_string(_objects.size()) + ", Tab: next page)";
    line(title, kTitle);
    for (const std::string &e : {_fileError, _error})
        if (!e.empty())
            line(e, kError);
    if (!_showInfo || _objects.empty())
        return;
    line(_objects[_current]->fileName, kText);
    char buf[200];
    if (_isAnimation) {
        std::snprintf(buf, sizeof buf, "%.2f of %.2f s%s%s; LOD %d (L), %zu triangles; I hides this", _time / 1000.0,
                      _animation.duration / 1000.0, _paused ? ", paused (Space)" : "",
                      _animation.hasCamera ? (_cameraView ? ", through its camera (C)" : ", has a camera (C)") : "",
                      _lod + 1, _scene->triangles());
        line(buf, kText);
        std::snprintf(buf, sizeof buf, "looking at (%.2f, %.2f, %.2f) from %.2f away; R resets", _orbit.center[0],
                      _orbit.center[1], -_orbit.center[2], _orbit.distance);
        line(buf, kText);
        for (const std::string &a : _drawnAs)
            line("  " + a, kText);
    } else {
        std::snprintf(buf, sizeof buf, "model %s, %zu pieces; LOD %d (L), %zu triangles; I hides this",
                      _model.roi.name.c_str(), _bindings.size(), _lod + 1, _scene->triangles());
        line(buf, kText);
    }
    for (const std::string &m : _scene->missing())
        line("not found: " + m, kError);
}

// The game turns a character's head round the vertical, through its
// middle, to face the camera across the ground, keeping the animation's
// tilt (formats/obj.md), and its hat with it.
void SiScenePage::turnHeads(std::vector<gfx::Mat4> &at, const gfx::Vec3 &eye) const {
    for (size_t h = 0; h < _bindings.size(); h++) {
        if (!_bindings[h].turnsToEye || fs::toLower(_bindings[h].node) != "head")
            continue;
        const gfx::Mat4 head = at[h];
        // A row-vector matrix: rows 0 to 2 its axes, row 3 where it is.
        const float fx = -head[8];
        const float fz = -head[10];
        const float dx = eye[0] - head[12];
        const float dz = eye[2] - head[14];
        if ((fx == 0 && fz == 0) || (dx == 0 && dz == 0))
            continue;
        const float a = maths::atan2(dz, dx) - maths::atan2(fz, fx);
        const float c = maths::cos(a);
        const float s = maths::sin(a);
        auto turn = [&](float &x, float &z) {
            const float nx = x * c - z * s;
            z = x * s + z * c;
            x = nx;
        };
        for (size_t i = 0; i < _bindings.size(); i++) {
            if (!_bindings[i].turnsToEye || _bindings[i].character != _bindings[h].character)
                continue;
            gfx::Mat4 &m = at[i];
            for (int row = 0; row < 3; row++)
                turn(m[size_t(row * 4)], m[size_t(row * 4 + 2)]);
            float px = m[12] - head[12];
            float pz = m[14] - head[14];
            turn(px, pz);
            m[12] = head[12] + px;
            m[14] = head[14] + pz;
        }
    }
}

void SiScenePage::update(uint64_t nowMs) {
    if (!_renderer)
        return;
    if (!_paused && _lastMs && _animation.duration)
        _time = uint32_t((_time + (nowMs - _lastMs)) % _animation.duration);
    _lastMs = nowMs;

    NodePlaces places;
    placeNodes(_animation.root, _time, places);
    gfx::Vec3 eye{};
    gfx::Mat4 viewProj = _orbit.viewProj(kViewerW, kViewerH, eye);
    if (_cameraView && !_animation.cameraEye.empty() && !_animation.cameraTarget.empty()) {
        // The camera's keys are placed by the root node, as its children
        // are (the escape's matching the game's camera), then mirrored, as
        // the models are.
        const gfx::Mat4 *root = places.find(_animation.root.name);
        auto point = [&](const std::array<float, 4> &k) {
            gfx::Vec3 v{k[0], k[1], k[2]};
            if (root)
                v = gfx::transformPoint(*root, v);
            return gfx::Vec3{v[0], v[1], -v[2]};
        };
        eye = point(keyValue(_animation.cameraEye, _time));
        const gfx::Vec3 target = point(keyValue(_animation.cameraTarget, _time));
        const gfx::Vec3 forward{target[0] - eye[0], target[1] - eye[1], target[2] - eye[2]};
        viewProj = gfx::multiply(gfx::perspective(0.8f, float(kViewerW) / float(kViewerH), 0.05f, 500.0f),
                                 gfx::lookAlong(eye, forward, {0, 1, 0}));
    }
    _renderer->beginFrame(viewProj, eye, {70, 74, 82});
    std::vector<gfx::Mat4> at;
    at.reserve(_bindings.size());
    for (const Binding &b : _bindings)
        at.push_back(placeOf(b, places));
    turnHeads(at, {eye[0], eye[1], -eye[2]});
    for (size_t i = 0; i < _bindings.size(); i++) {
        const Binding &b = _bindings[i];
        if (places.isShown(b.node.empty() ? b.parent : b.node))
            _scene->put(b.piece, at[i]);
    }
    _scene->flush();
    drawInfo();
    _renderer->endFrame(&_overlay);
}

} // namespace reluva::legoisland
