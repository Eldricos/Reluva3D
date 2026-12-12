// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool awe files-check: reads every Granny file, scene and text file of an
// install, the way the engine does, and reports what fails or looks
// unusual. The regression test for anyone with the game (no game data is
// committed).

#include "engines/awe/tools/tools.h"
#include "engines/awe/games.h"

#include "common/archive.h"
#include "audio/decode.h"
#include "common/fs.h"
#include "video/bink.h"
#include "engines/awe/formats/ac2.h"
#include "engines/awe/formats/bink_texture.h"
#include "engines/awe/game/camera.h"
#include "engines/awe/formats/curves.h"
#include "engines/awe/formats/gr2.h"
#include "engines/awe/formats/granny_dll.h"
#include "engines/awe/formats/model.h"
#include "engines/awe/formats/oodle1.h"
#include "engines/awe/formats/tables.h"
#include "engines/awe/game/walk_grid.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace {

namespace awe = reluva::awe;

bool endsWith(const std::string &s, const char *suffix) {
    const size_t n = std::strlen(suffix);
    return s.size() >= n && s.compare(s.size() - n, n, suffix) == 0;
}

// What one Granny file turned out to be.
struct Gr2Result {
    std::string error; // empty if it read
    std::vector<std::string> warnings;
    bool model = false;
    bool animation = false;
    size_t bones = 0;
    size_t meshes = 0;
    size_t textures = 0;
    size_t tracks = 0;
    std::string vertexLayout; // the first mesh's vertex members
    std::set<int> degrees;    // curve degrees used
    std::set<std::string> compressions;
    uint32_t vectorTracks = 0;
    // Curves in compressed formats, by format; each expanded natively and
    // by granny2.dll, and those that differ.
    std::map<std::string, size_t> curveFormats;
    size_t curves = 0;
    size_t curvesDiffering = 0;
    // Identity curves stored with no dimension (Granny 2.7's): the DLL's
    // extraction writes nothing for them, so only -curves checks them.
    size_t curvesUnextracted = 0;
    // Bink textures by flags (SubFormat, +1 for alpha); with -textures,
    // how many differ from granny2.dll's, and the time each way took.
    std::map<uint32_t, size_t> binkTextures;
    size_t binkMismatches = 0;
    double nativeSeconds = 0;
    double dllSeconds = 0;
    // With -curves: every curve evaluated by Curve::evaluate and by
    // granny2.dll (GrannyEvaluateCurveAtT) at many times, in each way a
    // control loops; the largest difference by kind (position,
    // orientation, scale/shear) and where it was.
    struct CurveDifference {
        double most = 0;     // absolute
        double epsilons = 0; // in floats' epsilons of the curve's largest value (or of 1)
        std::string where;   // of the largest in epsilons
    };
    static constexpr int kLoopModes = 4; // once, looping, the first and the last of several
    CurveDifference curveDifferences[kLoopModes][3];
    size_t curvesEvaluated = 0;
    size_t curveSamples = 0;
};

std::string layoutOf(const awe::Gr2Object &vertexData) {
    const awe::Gr2Object::Array a = vertexData.array("Vertices");
    if (!a.type)
        return "";
    const awe::Gr2Object first = vertexData.element("Vertices", 0);
    std::string s;
    for (const awe::Gr2Member &m : first.members())
        s += (s.empty() ? "" : " ") + m.name + ":" + awe::gr2TypeName(m.type) +
             (m.arrayWidth > 1 ? "[" + std::to_string(m.arrayWidth) + "]" : "");
    return s;
}

// Checks one curve as loaded (plain, or expanded from a compressed
// format), as Curve::evaluate will read it.
void checkCurve(const awe::Curve &c, const char *name, int dimension, Gr2Result &r, const std::string &trackName) {
    if (c.knots.empty())
        return;
    r.degrees.insert(c.degree);
    if (c.degree < 0 || c.degree > 3)
        r.warnings.push_back(trackName + " " + name + ": degree " + std::to_string(c.degree));
    if (c.controls.size() != c.knots.size() * size_t(dimension))
        r.warnings.push_back(trackName + " " + name + ": " + std::to_string(c.knots.size()) + " knots but " +
                             std::to_string(c.controls.size()) + " controls (expected " +
                             std::to_string(c.knots.size() * size_t(dimension)) + ")");
    for (size_t i = 1; i < c.knots.size(); i++)
        if (c.knots[i] < c.knots[i - 1]) {
            r.warnings.push_back(trackName + " " + name + ": knots go backwards at " + std::to_string(i));
            break;
        }
    for (float v : c.controls)
        if (!std::isfinite(v)) {
            r.warnings.push_back(trackName + " " + name + ": a control isn't a number");
            break;
        }
}

// Same bits.
bool sameFloats(const std::vector<float> &a, const std::vector<float> &b) {
    return a.size() == b.size() && (a.empty() || std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0);
}

// The animation's compressed curves, as loadAnimation() expanded them,
// against granny2.dll's expansion: the same knots and controls, bit for
// bit.
void checkCompressedCurves(const awe::Gr2File &file, awe::GrannyDll &dll, const awe::Animation &anim, Gr2Result &r) {
    static const char *const kCurves[3] = {"PositionCurve", "OrientationCurve", "ScaleShearCurve"};
    const awe::Gr2Object group = file.root().element("Animations", 0).element("TrackGroups", 0);
    std::vector<std::pair<size_t, int>> compressed; // track, curve
    for (uint32_t t = 0; t < group.count("TransformTracks") && t < anim.tracks.size(); t++)
        for (int c = 0; c < 3; c++) {
            const awe::Gr2Object curve = group.element("TransformTracks", t).object(kCurves[c]);
            awe::CurveData data;
            if (!curve.valid() || curve.member("Knots") || awe::readCurveData(file, curve, data))
                continue;
            r.curveFormats[awe::curveFormatName(data.format)]++;
            if (data.format == uint8_t(awe::CurveFormat::kDaIdentity) && data.dimension == 0) {
                r.curvesUnextracted++;
                continue;
            }
            compressed.emplace_back(t, c);
        }
    if (compressed.empty())
        return;
    awe::Animation reference = anim;
    if (reluva::Error e = awe::expandCurvesWithDll(file, dll, reference)) {
        r.warnings.push_back("granny2.dll's curves: " + e.message);
        r.curvesDiffering += compressed.size();
        return;
    }
    for (const auto &[t, c] : compressed) {
        const awe::AnimationTrack &mine = anim.tracks[t];
        const awe::AnimationTrack &dlls = reference.tracks[t];
        const awe::Curve *a[3] = {&mine.position, &mine.orientation, &mine.scaleShear};
        const awe::Curve *b[3] = {&dlls.position, &dlls.orientation, &dlls.scaleShear};
        r.curves++;
        if (a[c]->degree != b[c]->degree || !sameFloats(a[c]->knots, b[c]->knots) ||
            !sameFloats(a[c]->controls, b[c]->controls)) {
            r.curvesDiffering++;
            r.warnings.push_back(mine.bone + " " + kCurves[c] + ": differs from granny2.dll's (" +
                                 std::to_string(a[c]->knots.size()) + " knots, the DLL " +
                                 std::to_string(b[c]->knots.size()) + ")");
        }
    }
}

// Every curve of the animation evaluated natively (Curve::evaluate) and by
// granny2.dll (GrannyEvaluateCurveAtT, on its own copy of the file), at
// its knots and between them, in the four ways a control can loop.
// Orientations are normalised both ways, as Granny's sampling does, and
// differences are taken relative to the curve's largest value.
void checkCurveEvaluation(const awe::Gr2File &file, awe::GrannyDll &dll, const awe::Animation &anim, Gr2Result &r) {
    static const std::vector<float> kIdentities[3] = {{0, 0, 0}, {0, 0, 0, 1}, {1, 0, 0, 0, 1, 0, 0, 0, 1}};
    static const char *const kKinds[3] = {"position", "orientation", "scale/shear"};
    awe::GrannyDll::LoadedFile loaded;
    if (reluva::Error e = dll.loadFile(file.bytes(), loaded)) {
        r.warnings.push_back("granny2.dll: " + e.message);
        return;
    }
    std::vector<std::array<uint32_t, 3>> addresses;
    if (reluva::Error e = awe::dllCurveAddresses(file, dll, loaded.info, addresses)) {
        r.warnings.push_back("granny2.dll: " + e.message);
        dll.freeFile(loaded);
        return;
    }
    const float d = anim.duration;
    std::vector<float> theirs;
    std::vector<float> mine(16);
    for (size_t t = 0; t < addresses.size() && t < anim.tracks.size(); t++) {
        const awe::AnimationTrack &track = anim.tracks[t];
        const awe::Curve *curves[3] = {&track.position, &track.orientation, &track.scaleShear};
        for (int c = 0; c < 3; c++) {
            const awe::Curve &curve = *curves[c];
            if (!addresses[t][size_t(c)] || curve.empty())
                continue;
            r.curvesEvaluated++;
            // The knots (up to 32 of them), the ends, and 96 times spread
            // over the animation (the clock stays within it).
            std::vector<float> times = {0, d};
            double scale = 1;
            for (float v : curve.controls)
                scale = std::max(scale, double(std::abs(v)));
            const size_t n = curve.knots.size();
            const size_t step = std::max<size_t>(1, n / 32);
            for (size_t k = 0; k < n; k += step)
                if (curve.knots[k] >= 0 && curve.knots[k] <= d)
                    times.push_back(curve.knots[k]);
            for (int k = 0; k < 96; k++)
                times.push_back(d * (float(k) + 0.37f) / 96);
            for (int mode = 0; mode < Gr2Result::kLoopModes; mode++) {
                awe::CurveLoop loop;
                loop.back = mode == 1 || mode == 3;
                loop.forward = mode == 1 || mode == 2;
                loop.duration = d;
                for (float at : times) {
                    if (reluva::Error e = dll.evaluateCurve(addresses[t][size_t(c)], kIdentities[c], c == 1, loop.back,
                                                            loop.forward, d, at, theirs)) {
                        r.warnings.push_back(track.bone + " " + kKinds[c] + ": granny2.dll: " + e.message);
                        dll.freeFile(loaded);
                        return;
                    }
                    const int dim = int(theirs.size());
                    curve.evaluate(at, dim, mine.data(), loop);
                    // Orientations: the direction. The DLL's Normalize is only
                    // nearly unit length; the track sampler the game's
                    // controls use normalises exactly (0x500444ff).
                    if (c == 1)
                        for (std::vector<float> *q : {&mine, &theirs}) {
                            float *v = q->data();
                            const float len = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2] + v[3] * v[3]);
                            for (int k = 0; k < 4 && len > 0; k++)
                                v[k] /= len;
                        }
                    r.curveSamples++;
                    double most = 0;
                    double epsilons = 0;
                    for (int k = 0; k < dim; k++) {
                        const double a = mine[size_t(k)];
                        const double b = theirs[size_t(k)];
                        const double diff = std::abs(a - b);
                        most = std::max(most, diff);
                        epsilons = std::max(epsilons, diff / (FLT_EPSILON * scale));
                        if (!std::isfinite(diff))
                            most = epsilons = INFINITY;
                    }
                    Gr2Result::CurveDifference &worst = r.curveDifferences[mode][c];
                    worst.most = std::max(worst.most, most);
                    if (epsilons > worst.epsilons) {
                        worst.epsilons = epsilons;
                        worst.where = track.bone + " at " + std::to_string(at) + " s (" + std::to_string(n) +
                                      " knots, degree " + std::to_string(curve.degree) + ")";
                    }
                }
            }
        }
    }
    dll.freeFile(loaded);
}

Gr2Result checkGr2(const reluva::Archive &files, const std::string &name, awe::GrannyDll &dll, bool textures,
                   bool curveValues, awe::GrannyVersion granny) {
    Gr2Result r;
    std::vector<uint8_t> data;
    if (reluva::Error e = files.read(name, data)) {
        r.error = e.message;
        return r;
    }
    awe::Gr2File file;
    if (reluva::Error e = file.open(data)) {
        r.error = e.message;
        return r;
    }
    static const char *const kCompression[] = {"none", "Oodle0", "Oodle1"};
    for (const awe::Gr2Section &s : file.sections())
        if (s.size)
            r.compressions.insert(s.compression < 3 ? kCompression[s.compression]
                                                    : "format " + std::to_string(s.compression));
    const awe::Gr2Object root = file.root();
    if (!root.valid() || root.members().empty()) {
        r.error = "no root object";
        return r;
    }

    if (root.count("Models") > 0) {
        awe::Model model;
        if (reluva::Error e = awe::loadModel(file, model)) {
            r.error = "model: " + e.message;
            return r;
        }
        r.model = !model.meshes.empty();
        r.bones = model.bones.size();
        r.meshes = model.meshes.size();
        r.textures = model.textures.size();
        for (size_t b = 0; b < model.bones.size(); b++)
            if (model.bones[b].parent >= int(b))
                r.warnings.push_back("bone " + model.bones[b].name + " has a later parent");
        for (const awe::ModelMesh &m : model.meshes) {
            if (m.indices.size() % 3)
                r.warnings.push_back("mesh " + m.name + ": " + std::to_string(m.indices.size()) + " indices");
            for (const awe::ModelVertex &v : m.vertices) {
                float total = 0;
                for (int k = 0; k < 4; k++) {
                    total += v.weights[k];
                    if (v.weights[k] > 0 && v.bones[k] >= model.bones.size()) {
                        r.warnings.push_back("mesh " + m.name + ": a vertex's bone out of range");
                        break;
                    }
                }
                if (std::abs(total - 1) > 0.02f) {
                    r.warnings.push_back("mesh " + m.name + ": weights add up to " + std::to_string(total));
                    break;
                }
            }
        }
        for (const awe::ModelTexture &t : model.textures)
            if (t.rgba.empty())
                r.warnings.push_back("texture " + t.name + " not decoded");
        // The raw data, for what loadModel might have glossed over.
        const awe::Gr2Object first = root.element("Models", 0);
        for (uint32_t i = 0; i < first.count("MeshBindings"); i++) {
            const awe::Gr2Object mesh = first.element("MeshBindings", i).object("Mesh");
            const awe::Gr2Object vd = mesh.object("PrimaryVertexData");
            if (r.vertexLayout.empty())
                r.vertexLayout = layoutOf(vd);
            const uint32_t n = vd.count("Vertices");
            const awe::Gr2Object topo = mesh.object("PrimaryTopology");
            for (const char *list : {"Indices", "Indices16"})
                for (uint32_t k = 0; k < topo.count(list); k++) {
                    const awe::Gr2Object e = topo.element(list, k);
                    const double index = e.number(std::strcmp(list, "Indices") == 0 ? "Int32" : "UInt16");
                    if (index < 0 || index >= n) {
                        r.warnings.push_back("mesh " + mesh.string("Name") + ": index " + std::to_string(index) +
                                             " past its " + std::to_string(n) + " vertices");
                        break;
                    }
                }
            if (mesh.count("MorphTargets") > 0)
                r.warnings.push_back("mesh " + mesh.string("Name") + ": " + std::to_string(mesh.count("MorphTargets")) +
                                     " morph targets (not drawn)");
        }
    }

    // Every Bink texture, decoded natively; with -textures also by the DLL,
    // which must give the same pixels.
    for (uint32_t i = 0; i < root.count("Textures"); i++) {
        const awe::Gr2Object t = root.element("Textures", i);
        if (t.number("Encoding") != 3)
            continue;
        const int w = int(t.number("Width"));
        const int h = int(t.number("Height"));
        const uint32_t flags = awe::binkTextureFlags(t);
        const std::vector<uint8_t> bytes = awe::textureBytes(file, t);
        r.binkTextures[flags]++;
        std::vector<uint8_t> native;
        std::vector<uint8_t> theirs;
        const auto t0 = std::chrono::steady_clock::now();
        const reluva::Error e = awe::decodeBinkTexture(w, h, flags, bytes, native);
        const auto t1 = std::chrono::steady_clock::now();
        r.nativeSeconds += std::chrono::duration<double>(t1 - t0).count();
        const std::string what = "texture " + std::to_string(i) + " (" + t.string("FromFileName") + ")";
        if (e) {
            r.warnings.push_back(what + ": " + e.message);
            continue;
        }
        if (!textures)
            continue;
        const reluva::Error dllError = dll.binkTexture(w, h, flags, bytes, theirs);
        r.dllSeconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - t1).count();
        if (dllError) {
            r.warnings.push_back(what + ": granny2.dll: " + dllError.message);
        } else if (theirs != native) {
            size_t differ = 0;
            for (size_t k = 0; k < std::min(theirs.size(), native.size()); k++)
                differ += theirs[k] != native[k];
            r.binkMismatches++;
            r.warnings.push_back(what + ": " + std::to_string(differ) + " bytes differ from granny2.dll's");
        }
    }

    if (root.count("Animations") > 0) {
        awe::Animation anim;
        if (reluva::Error e = awe::loadAnimation(file, anim, granny)) {
            r.error = "animation: " + e.message;
            return r;
        }
        r.animation = true;
        r.tracks = anim.tracks.size();
        if (anim.duration <= 0)
            r.warnings.push_back("duration " + std::to_string(anim.duration));
        if (root.count("Animations") > 1)
            r.warnings.push_back(std::to_string(root.count("Animations")) + " animations (only the first is read)");
        // Vector tracks are the exporter's leftovers ("Displacement Max
        // Triangles", "value", "TrackMasktrackmask"): counted, not read.
        const awe::Gr2Object a = root.element("Animations", 0);
        for (uint32_t g = 0; g < a.count("TrackGroups"); g++)
            r.vectorTracks += a.element("TrackGroups", g).count("VectorTracks");
        checkCompressedCurves(file, dll, anim, r);
        if (curveValues)
            checkCurveEvaluation(file, dll, anim, r);
        for (const awe::AnimationTrack &t : anim.tracks) {
            checkCurve(t.position, "PositionCurve", 3, r, t.bone);
            checkCurve(t.orientation, "OrientationCurve", 4, r, t.bone);
            checkCurve(t.scaleShear, "ScaleShearCurve", 9, r, t.bone);
        }
    }
    if (!r.model && !r.animation && r.error.empty())
        r.warnings.push_back("neither a model with meshes nor an animation");
    return r;
}

std::vector<std::string> filesEndingWith(const reluva::Archive &files, const char *ext) {
    std::vector<std::string> out;
    for (const std::string &n : files.list())
        if (endsWith(reluva::fs::toLower(n), ext))
            out.push_back(n);
    std::sort(out.begin(), out.end());
    return out;
}

// The .gr2 files whose names contain `filter` (any case).
std::vector<std::string> gr2Files(const reluva::Archive &files, const std::string &filter) {
    std::vector<std::string> names = filesEndingWith(files, ".gr2");
    if (!filter.empty())
        names.erase(std::remove_if(names.begin(), names.end(),
                                   [&](const std::string &n) {
                                       return reluva::fs::toLower(n).find(reluva::fs::toLower(filter)) ==
                                              std::string::npos;
                                   }),
                    names.end());
    return names;
}

int checkGr2Files(const reluva::Archive &files, const std::filesystem::path &folder, const std::string &filter,
                  bool textures, bool curveValues, unsigned jobs, bool verbose, awe::GrannyVersion granny) {
    const std::vector<std::string> names = gr2Files(files, filter);
    std::printf("== %zu Granny files\n", names.size());
    if (names.empty())
        return 0;
    std::vector<uint8_t> dllData;
    const auto dllPath = reluva::fs::findFile(folder, "granny2.dll");
    if (!dllPath || files.read("granny2.dll", dllData)) {
        std::printf("FAIL granny2.dll not found in %s\n", folder.string().c_str());
        return 1;
    }

    std::vector<Gr2Result> results(names.size());
    std::atomic<size_t> next{0};
    std::atomic<size_t> done{0};
    std::mutex mutex;
    std::string startError;
    const auto start = std::chrono::steady_clock::now();
    auto worker = [&] {
        awe::GrannyDll dll;
        if (reluva::Error e = dll.load(dllData)) {
            std::lock_guard<std::mutex> lock(mutex);
            startError = e.message;
            return;
        }
        for (size_t i; (i = next++) < names.size();) {
            results[i] = checkGr2(files, names[i], dll, textures, curveValues, granny);
            const size_t d = ++done;
            if (d % 100 == 0) {
                std::lock_guard<std::mutex> lock(mutex);
                std::fprintf(stderr, "  %zu/%zu...\n", d, names.size());
            }
        }
    };
    std::vector<std::thread> threads;
    for (unsigned j = 0; j < std::max(1u, jobs); j++)
        threads.emplace_back(worker);
    for (std::thread &t : threads)
        t.join();
    if (!startError.empty()) {
        std::printf("FAIL granny2.dll: %s\n", startError.c_str());
        return 1;
    }

    size_t failed = 0;
    size_t warned = 0;
    size_t models = 0;
    size_t animations = 0;
    size_t compressed = 0;
    size_t withVectors = 0;
    size_t curves = 0;
    size_t curvesDiffering = 0;
    size_t curvesUnextracted = 0;
    size_t binkMismatches = 0;
    double nativeSeconds = 0;
    double dllSeconds = 0;
    std::map<uint32_t, size_t> binkTextures;
    std::map<std::string, size_t> layouts;
    std::map<std::string, size_t> compressions;
    std::map<std::string, size_t> curveFormats;
    std::map<int, size_t> degrees;
    size_t curvesEvaluated = 0;
    size_t curveSamples = 0;
    Gr2Result::CurveDifference curveDifferences[Gr2Result::kLoopModes][3];
    for (size_t i = 0; i < names.size(); i++) {
        const Gr2Result &r = results[i];
        curvesEvaluated += r.curvesEvaluated;
        curveSamples += r.curveSamples;
        for (int loop = 0; loop < Gr2Result::kLoopModes; loop++)
            for (int c = 0; c < 3; c++) {
                const Gr2Result::CurveDifference &f = r.curveDifferences[loop][c];
                Gr2Result::CurveDifference &all = curveDifferences[loop][c];
                all.most = std::max(all.most, f.most);
                if (f.epsilons > all.epsilons) {
                    all.epsilons = f.epsilons;
                    all.where = names[i] + " " + f.where;
                }
            }
        if (!r.error.empty()) {
            failed++;
            std::printf("FAIL %s: %s\n", names[i].c_str(), r.error.c_str());
            continue;
        }
        models += r.model;
        animations += r.animation;
        compressed += r.curves > 0;
        curves += r.curves;
        curvesDiffering += r.curvesDiffering;
        curvesUnextracted += r.curvesUnextracted;
        for (const auto &[f, n] : r.curveFormats)
            curveFormats[f] += n;
        withVectors += r.vectorTracks > 0;
        for (const auto &[flags, n] : r.binkTextures)
            binkTextures[flags] += n;
        binkMismatches += r.binkMismatches;
        nativeSeconds += r.nativeSeconds;
        dllSeconds += r.dllSeconds;
        if (!r.vertexLayout.empty())
            layouts[r.vertexLayout]++;
        for (int d : r.degrees)
            degrees[d]++;
        for (const std::string &c : r.compressions)
            compressions[c]++;
        if (!r.warnings.empty()) {
            warned++;
            // The first few of a file's warnings (an animation can repeat one
            // for every track).
            for (size_t w = 0; w < r.warnings.size() && (verbose || w < 3); w++)
                std::printf("WARN %s: %s\n", names[i].c_str(), r.warnings[w].c_str());
            if (!verbose && r.warnings.size() > 3)
                std::printf("WARN %s: ... %zu more (-v shows them)\n", names[i].c_str(), r.warnings.size() - 3);
        } else if (verbose) {
            std::printf("ok   %s: %s%s, %zu bones, %zu meshes, %zu textures, %zu tracks\n", names[i].c_str(),
                        r.model ? "model" : "", r.animation ? (r.model ? " + animation" : "animation") : "", r.bones,
                        r.meshes, r.textures, r.tracks);
        }
    }
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::printf("Granny: %zu files, %zu failed, %zu with warnings; %zu models, %zu animations in %.1f s\n",
                names.size(), failed, warned, models, animations, seconds);
    std::printf("  %zu animations with compressed curves, %zu with vector tracks (not used)\n", compressed,
                withVectors);
    std::printf("  compressed curves: %zu, %zu differing from granny2.dll's expansion; by format:", curves,
                curvesDiffering);
    for (const auto &[f, n] : curveFormats)
        std::printf(" %s %zu", f.c_str(), n);
    if (curvesUnextracted)
        std::printf("\n    %zu identity curves of no stored dimension: checked only by -curves", curvesUnextracted);
    std::printf("\n  section compression:");
    for (const auto &[c, n] : compressions)
        std::printf(" %s in %zu files", c.c_str(), n);
    std::printf("\n  curve degrees:");
    for (const auto &[d, n] : degrees)
        std::printf(" %d in %zu files", d, n);
    size_t bink = 0;
    std::printf("\n  Bink textures:");
    for (const auto &[flags, n] : binkTextures) {
        std::printf(" %zu with flags %u", n, flags);
        bink += n;
    }
    std::printf("; decoded in %.2f s", nativeSeconds);
    if (textures)
        std::printf(", by granny2.dll in %.1f s: %zu of %zu differ", dllSeconds, binkMismatches, bink);
    std::printf("\n  vertex layouts:\n");
    for (const auto &[l, n] : layouts)
        std::printf("    %5zu  %s\n", n, l.c_str());
    // Beyond float rounding: more than a few floats' epsilons of the values.
    bool curvesOff = false;
    if (curveValues) {
        static const char *const kKinds[3] = {"position", "orientation", "scale/shear"};
        static const char *const kModes[Gr2Result::kLoopModes] = {"once", "looping", "first loop", "last loop"};
        constexpr double kTolerance = 8;
        std::printf("  curve values: %zu curves at %zu times, against GrannyEvaluateCurveAtT; largest differences "
                    "(absolute, and in floats' epsilons of the curve's values):\n",
                    curvesEvaluated, curveSamples);
        for (int loop = 0; loop < Gr2Result::kLoopModes; loop++)
            for (int c = 0; c < 3; c++) {
                const Gr2Result::CurveDifference &d = curveDifferences[loop][c];
                const bool off = !(d.epsilons <= kTolerance);
                curvesOff |= off;
                std::printf("    %-10s %-11s %.3g, %.2f%s%s%s\n", kModes[loop], kKinds[c], d.most, d.epsilons,
                            off ? " (TOO LARGE)" : "", d.where.empty() ? "" : ": ", d.where.c_str());
            }
    }
    return failed || curvesDiffering || binkMismatches || curvesOff ? 1 : 0;
}

// Decompresses every compressed section of every Granny file both
// natively and with granny2.dll, and compares them byte for byte.
int checkOodle(const reluva::Archive &files, const std::string &filter, unsigned jobs, bool verbose) {
    const std::vector<std::string> names = gr2Files(files, filter);
    std::printf("== %zu Granny files, decompressed natively and by granny2.dll\n", names.size());
    if (names.empty())
        return 0;
    std::vector<uint8_t> dllData;
    if (files.read("granny2.dll", dllData)) {
        std::printf("FAIL granny2.dll not found\n");
        return 1;
    }
    struct Result {
        std::vector<std::string> failures;
        size_t sections = 0;
        size_t bytes = 0;
    };
    std::vector<Result> results(names.size());
    std::atomic<size_t> next{0};
    // nanoseconds, summed over the threads
    std::atomic<int64_t> nativeTime{0};
    std::atomic<int64_t> dllTime{0};
    std::mutex mutex;
    std::string startError;
    auto worker = [&] {
        awe::GrannyDll dll;
        if (reluva::Error e = dll.load(dllData)) {
            std::lock_guard<std::mutex> lock(mutex);
            startError = e.message;
            return;
        }
        auto timed = [](std::atomic<int64_t> &total, auto &&f) {
            const auto start = std::chrono::steady_clock::now();
            reluva::Error e = f();
            total +=
                std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start).count();
            return e;
        };
        for (size_t i; (i = next++) < names.size();) {
            Result &r = results[i];
            std::vector<uint8_t> data;
            if (reluva::Error e = files.read(names[i], data)) {
                r.failures.push_back(e.message);
                continue;
            }
            awe::Gr2File file;
            const reluva::Error e = file.open(data, [&](uint32_t format, const std::vector<uint8_t> &in, uint32_t stop0,
                                                        uint32_t stop1, std::vector<uint8_t> &out) {
                std::vector<uint8_t> theirs(out.size());
                const std::string section = "section " + std::to_string(r.sections++) + ": ";
                const reluva::Error de =
                    timed(dllTime, [&] { return dll.decompress(format, in, stop0, stop1, theirs); });
                if (de)
                    return reluva::Error::fail("granny2.dll: " + de.message);
                const reluva::Error ne =
                    timed(nativeTime, [&] { return awe::gr2Decompress(format, in, stop0, stop1, out); });
                if (ne)
                    r.failures.push_back(section + ne.message);
                else if (out != theirs)
                    r.failures.push_back(
                        section + "differs from granny2.dll's from byte " +
                        std::to_string(std::mismatch(out.begin(), out.end(), theirs.begin()).first - out.begin()));
                r.bytes += out.size();
                out = std::move(theirs);
                return reluva::Error::success();
            });
            if (e)
                r.failures.push_back(e.message);
        }
    };
    std::vector<std::thread> threads;
    for (unsigned j = 0; j < std::max(1u, jobs); j++)
        threads.emplace_back(worker);
    for (std::thread &t : threads)
        t.join();
    if (!startError.empty()) {
        std::printf("FAIL granny2.dll: %s\n", startError.c_str());
        return 1;
    }
    size_t sections = 0;
    size_t bytes = 0;
    size_t failures = 0;
    for (size_t i = 0; i < names.size(); i++) {
        const Result &r = results[i];
        sections += r.sections;
        bytes += r.bytes;
        failures += r.failures.size();
        for (const std::string &f : r.failures)
            std::printf("FAIL %s: %s\n", names[i].c_str(), f.c_str());
        if (verbose && r.failures.empty())
            std::printf("ok   %s: %zu sections\n", names[i].c_str(), r.sections);
    }
    const double dllSeconds = double(dllTime) / 1e9;
    const double nativeSeconds = double(nativeTime) / 1e9;
    std::printf("Oodle1: %zu files, %zu compressed sections (%.1f MB), %zu failures; granny2.dll %.2f s, native "
                "%.2f s (%.0f times faster)\n",
                names.size(), sections, double(bytes) / 1e6, failures, dllSeconds, nativeSeconds,
                nativeSeconds > 0 ? dllSeconds / nativeSeconds : 0.0);
    return failures ? 1 : 0;
}

// The scene's camera as Reluva builds it, against granny2.dll's: the
// largest difference in their view matrices (translations / 100).
float cameraDifference(const awe::Ac2Record &camr, awe::GrannyDll &dll, std::string &error) {
    const awe::SceneCamera native = awe::SceneCamera::fromRecord(camr);
    awe::GrannyDll::Camera c;
    c.fovY = native.fovY, c.nearPlane = native.nearPlane, c.farPlane = native.farPlane;
    for (int k = 0; k < 3; k++)
        c.position[k] = native.position[k], c.elevAzimRoll[k] = native.elevAzimRoll[k], c.offset[k] = native.offset[k];
    float view[16];
    float projection[16];
    if (reluva::Error e = dll.camera(c, 1024, 768, view, projection)) {
        error = e.message;
        return 0;
    }
    const reluva::gfx::Mat4 v = native.view();
    float worst = 0;
    for (int k = 0; k < 16; k++)
        worst = std::max(worst, std::abs(v[size_t(k)] - view[k]) / (k >= 12 ? 100.0f : 1.0f));
    return worst;
}

int checkScenes(const reluva::Archive &files, bool verbose) {
    // Orient Express's .ac2, And Then There Were None's .ac1, Evil Under the
    // Sun's .ac3.
    std::vector<std::string> names = filesEndingWith(files, ".ac2");
    for (const char *ext : {".ac1", ".ac3"})
        for (const std::string &n : filesEndingWith(files, ext))
            names.push_back(n);
    const auto parse = [](const std::string &name, const std::vector<uint8_t> &data, awe::Ac2Scene &scene) {
        return awe::parseScene(name, data, scene);
    };
    size_t failed = 0;
    size_t scenes = 0;
    size_t saves = 0;
    size_t cameras = 0;
    size_t cameraMismatches = 0;
    awe::GrannyDll dll;
    std::vector<uint8_t> dllData;
    const bool haveDll = !files.read("granny2.dll", dllData) && !dll.load(dllData);
    std::map<std::string, size_t> tags;
    std::map<std::string, size_t> parts;
    // The cameras' walk grids: their cell sizes and values, and the cells
    // that characters, their walk points and "walk a b" commands land on.
    struct Landing {
        size_t open = 0;
        size_t blocked = 0;
        size_t off = 0;
    };
    std::map<int, size_t> cellSizes;
    std::map<int, size_t> cellValues;
    std::map<int, size_t> gridSizes;
    Landing standing;
    Landing points;
    Landing walks;
    size_t grids = 0;
    size_t reachable = 0;
    size_t unreachable = 0;
    size_t planned = 0;
    size_t unplanned = 0;
    // .ac1's: the files its objects name, and those the install hasn't.
    size_t named = 0;
    std::map<std::string, size_t> missing;
    for (const std::string &n : names) {
        // Text/Scripts' slots are saves, with records of their own.
        if (reluva::fs::toLower(n).rfind("text/scripts/", 0) == 0) {
            saves++;
            continue;
        }
        scenes++;
        std::vector<uint8_t> data;
        awe::Ac2Scene scene;
        reluva::Error e = files.read(n, data);
        if (!e)
            e = parse(n, data, scene);
        if (!e && (scene.records.empty() || scene.records.back().tag != "DONE"))
            e = reluva::Error::fail("ends without DONE");
        if (!e && scene.end != data.size())
            e = reluva::Error::fail(std::to_string(data.size() - scene.end) + " bytes after DONE");
        if (e) {
            failed++;
            std::printf("FAIL %s: %s\n", n.c_str(), e.message.c_str());
        } else if (verbose) {
            std::printf("ok   %s: %zu records\n", n.c_str(), scene.records.size());
        }
        if (const awe::Ac2Record *camr = scene.camera(); camr && haveDll) {
            cameras++;
            std::string error;
            const float d = cameraDifference(*camr, dll, error);
            if (!error.empty() || d > 0.01f) {
                cameraMismatches++;
                std::printf("WARN %s: camera differs from granny2.dll's by %g%s%s\n", n.c_str(), d,
                            error.empty() ? "" : ": ", error.c_str());
            }
        }
        if (reluva::fs::toLower(n).ends_with(".ac1"))
            for (const awe::Ac2Record *o : scene.objects()) {
                const std::string file = o->text("file");
                if (file.empty() || o->tag == "LITE")
                    continue;
                named++;
                if (!files.has(reluva::normalizeArchiveName(file))) {
                    missing[reluva::fs::toLower(file)]++;
                    if (verbose)
                        std::printf("WARN %s: %s %s isn't in the install\n", n.c_str(), o->tag.c_str(), file.c_str());
                }
            }
        // A variant (an act's) has no camera of its own: its base's grid.
        awe::WalkGrid grid;
        const awe::Ac2Record *camr = scene.camera();
        awe::Ac2Scene base;
        const awe::Ac2Record *baseRecord = nullptr;
        for (const awe::Ac2Record &r : scene.records)
            if (r.tag == "BASE")
                baseRecord = &r;
        if (!camr && baseRecord) {
            // .ac1: the scene it's built on, by name.
            std::vector<uint8_t> baseData;
            if (!files.read(reluva::normalizeArchiveName(baseRecord->text("scene")), baseData) &&
                !parse(baseRecord->text("scene"), baseData, base))
                camr = base.camera();
        } else if (!camr) {
            const size_t u = n.rfind('_');
            const size_t dot = n.rfind('.');
            std::vector<uint8_t> baseData;
            if (u != std::string::npos && dot == u + 4 && !files.read(n.substr(0, u) + n.substr(dot), baseData) &&
                !parse(n, baseData, base))
                camr = base.camera();
        }
        if (camr && grid.load(*camr) && scene.camera()) {
            grids++;
            cellSizes[grid.cellSize()]++;
            if (const awe::Ac2Value *g = camr->field("grid"))
                gridSizes[int(g->raw)]++;
            for (int a = 0; a < awe::WalkGrid::kSize; a++)
                for (int b = 0; b < awe::WalkGrid::kSize; b++)
                    cellValues[grid.at(a, b)]++;
        }
        // The cells the player's character can reach from where it stands
        // (3s open, as on the game's later tries).
        std::vector<bool> reach;
        for (const awe::Ac2Record *o : scene.objects())
            if (o->tag == "PCXX" && !grid.empty() && reach.empty()) {
                const awe::WalkGrid::Cell from = grid.cellAt(o->f("x"), o->f("z"));
                if (!from.valid())
                    continue;
                reach.assign(64 * 64, false);
                std::vector<awe::WalkGrid::Cell> todo{from};
                reach[size_t(from.a * 64 + from.b)] = true;
                while (!todo.empty()) {
                    const awe::WalkGrid::Cell c = todo.back();
                    todo.pop_back();
                    for (const auto &[da, db] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
                        const awe::WalkGrid::Cell nb{c.a + da, c.b + db};
                        if (awe::WalkGrid::inside(nb.a, nb.b) && !reach[size_t(nb.a * 64 + nb.b)] &&
                            !grid.blocked(nb, true)) {
                            reach[size_t(nb.a * 64 + nb.b)] = true;
                            todo.push_back(nb);
                        }
                    }
                }
            }
        auto land = [&](Landing &l, awe::WalkGrid::Cell c, const std::string &what) {
            if (grid.empty())
                return;
            if (!c.valid())
                l.off++;
            else if (grid.blocked(c, true))
                l.blocked++;
            else
                l.open++;
            if (verbose && (!c.valid() || grid.blocked(c, true)))
                std::printf("WARN %s: %s on %s\n", n.c_str(), what.c_str(),
                            c.valid()
                                ? ("a blocked cell (" + std::to_string(c.a) + ", " + std::to_string(c.b) + ")").c_str()
                                : "no cell");
        };
        for (const awe::Ac2Record *o : scene.objects()) {
            if (o->tag == "NPCX" || o->tag == "PCXX") {
                land(standing, grid.cellAt(o->f("x"), o->f("z")), o->tag + " " + o->text("file"));
                if (const awe::Ac2Record *w = o->part("WALK"))
                    for (const awe::Ac2Record &pt : w->parts)
                        land(points, grid.cellAt(pt.f("x"), pt.f("z")),
                             "walk point " + std::to_string(pt.i("id")) + " of " + o->text("file"));
            }
            // Scripts: "walk a b" with two numbers walks to cell (a, b).
            std::vector<std::string> scripts{o->text("script")};
            if (const awe::Ac2Value *lb = o->field("listB"))
                for (const auto &[cond, run] : lb->pairs)
                    scripts.push_back(run);
            for (const std::string &sc : scripts)
                for (const awe::Command &c : awe::parseCommands(sc)) {
                    if (c.words.size() != 3 || reluva::fs::toLower(c.verb()) != "walk")
                        continue;
                    char *e1 = nullptr;
                    char *e2 = nullptr;
                    const long a = std::strtol(c.words[1].c_str(), &e1, 10);
                    const long b = std::strtol(c.words[2].c_str(), &e2, 10);
                    if (*e1 || *e2)
                        continue;
                    const awe::WalkGrid::Cell cell{int(a), int(b)};
                    land(walks, awe::WalkGrid::inside(cell.a, cell.b) ? cell : awe::WalkGrid::Cell(),
                         "walk " + c.words[1] + " " + c.words[2]);
                    if (!reach.empty() && awe::WalkGrid::inside(cell.a, cell.b)) {
                        if (reach[size_t(cell.a * 64 + cell.b)]) {
                            const awe::WalkGrid::Cell from = [&] {
                                for (const awe::Ac2Record *p : scene.objects())
                                    if (p->tag == "PCXX")
                                        return grid.cellAt(p->f("x"), p->f("z"));
                                return awe::WalkGrid::Cell();
                            }();
                            const bool near = std::abs(from.a - cell.a) + std::abs(from.b - cell.b) < 3;
                            if (near || !grid.findPath(from, cell).empty())
                                planned++;
                            else {
                                unplanned++;
                                if (verbose)
                                    std::printf("WARN %s: the path-finder finds no way to walk %ld %ld\n", n.c_str(), a,
                                                b);
                            }
                        }
                        if (reach[size_t(cell.a * 64 + cell.b)])
                            reachable++;
                        else {
                            unreachable++;
                            if (verbose)
                                std::printf("WARN %s: walk %ld %ld can't be reached from the player\n", n.c_str(), a,
                                            b);
                        }
                    }
                }
        }
        for (const awe::Ac2Record &r : scene.records) {
            tags[r.tag]++;
            for (const awe::Ac2Record &p : r.parts)
                parts[r.tag + "/" + p.tag]++;
        }
    }
    std::printf("Scenes: %zu files, %zu failed (%zu saves in Text/Scripts not checked)\n", scenes, failed, saves);
    if (haveDll)
        std::printf("  cameras: %zu checked against granny2.dll, %zu differ\n", cameras, cameraMismatches);
    if (named > 0) {
        size_t uses = 0;
        for (const auto &[f, k] : missing)
            uses += k;
        std::printf(
            "  files the .ac1 scenes' objects name: %zu, %zu of them (%zu files) not in the install (-v lists them)\n",
            named, uses, missing.size());
    }
    std::printf("  walk grids: %zu; sizes", grids);
    for (const auto &[v, k] : gridSizes)
        std::printf(" %dx%d in %zu", v, v, k);
    std::printf("; cells of");
    for (const auto &[v, k] : cellSizes)
        std::printf(" %d in %zu", v, k);
    std::printf("; values");
    for (const auto &[v, k] : cellValues)
        std::printf(" %d: %zu", v, k);
    std::printf("\n");
    auto landing = [](const char *what, const Landing &l) {
        std::printf("  %s: %zu on open cells, %zu on blocked ones, %zu off the grid%s\n", what, l.open, l.blocked,
                    l.off, l.blocked + l.off ? " (-v lists them)" : "");
    };
    landing("characters standing", standing);
    landing("their walk points", points);
    landing("\"walk a b\" commands", walks);
    std::printf("    of those in scenes with the player: %zu reachable from where the player stands, %zu not\n",
                reachable, unreachable);
    std::printf("    the game's path-finder plans %zu of the reachable ones, not %zu\n", planned, unplanned);
    std::printf("  records:");
    for (const auto &[t, n] : tags)
        std::printf(" %s %zu", t.c_str(), n);
    std::printf("\n  parts:");
    for (const auto &[t, n] : parts)
        std::printf(" %s %zu", t.c_str(), n);
    std::printf("\n");
    return failed ? 1 : 0;
}

int checkText(const reluva::Archive &files, bool verbose) {
    size_t count = 0;
    size_t failed = 0;
    for (const std::string &n : filesEndingWith(files, ".txt")) {
        const std::string lower = reluva::fs::toLower(n);
        if (lower.rfind("text/", 0) != 0 && lower.rfind("dialogue/", 0) != 0)
            continue;
        count++;
        std::vector<uint8_t> data;
        if (reluva::Error e = files.read(n, data)) {
            failed++;
            std::printf("FAIL %s: %s\n", n.c_str(), e.message.c_str());
            continue;
        }
        const std::string text = awe::decodeText(data);
        // U+FFFD: a broken surrogate pair, or not UTF-16 after all.
        if (text.find("\xef\xbf\xbd") != std::string::npos) {
            failed++;
            std::printf("FAIL %s: undecodable characters\n", n.c_str());
        } else if (verbose) {
            const awe::Table t = awe::parseTable(text);
            std::printf("ok   %s: %zu columns, %zu rows\n", n.c_str(), t.headings.size(), t.rows.size());
        }
    }
    std::printf("Text: %zu files, %zu failed\n", count, failed);
    return failed ? 1 : 0;
}

// Decodes every frame and the sound of every Bink file.
int checkBink(const reluva::Archive &files, unsigned jobs, bool verbose) {
    const std::vector<std::string> names = filesEndingWith(files, ".bik");
    std::vector<std::string> results(names.size());
    std::atomic<size_t> next{0};
    std::atomic<uint64_t> frames{0};
    const auto start = std::chrono::steady_clock::now();
    auto worker = [&] {
        for (size_t i; (i = next++) < names.size();) {
            std::vector<uint8_t> data;
            reluva::bink::Movie bink;
            reluva::Error e = files.read(names[i], data);
            if (!e)
                e = bink.open(std::move(data));
            // The sound whole (each packet cut at the size it says it
            // decodes to), then every frame.
            std::vector<int16_t> pcm;
            if (!e && bink.audioRate() > 0) {
                e = bink.decodeAllAudio(pcm);
                if (!e && pcm.empty())
                    e = reluva::Error::fail("no sound decoded");
            }
            for (uint32_t f = 0; f < bink.frameCount() && !e; f++) {
                bool more = false;
                e = bink.nextFrame(more);
                if (e)
                    e = reluva::Error::fail("frame " + std::to_string(f) + ": " + e.message);
                else
                    frames++;
            }
            char buf[200];
            std::snprintf(buf, sizeof buf, "%dx%d, %u frames, revision %c", bink.width(), bink.height(),
                          bink.frameCount(), bink.revision() ? bink.revision() : '?');
            results[i] = e ? "FAIL " + names[i] + ": " + e.message : (verbose ? "ok   " + names[i] + ": " + buf : "");
        }
    };
    std::vector<std::thread> threads;
    for (unsigned j = 0; j < std::max(1u, jobs); j++)
        threads.emplace_back(worker);
    for (std::thread &t : threads)
        t.join();
    size_t failed = 0;
    for (const std::string &r : results) {
        failed += r.rfind("FAIL", 0) == 0;
        if (!r.empty())
            std::printf("%s\n", r.c_str());
    }
    std::printf("Bink: %zu files, %zu failed, %llu frames decoded in %.1f s\n", names.size(), failed,
                (unsigned long long)frames.load(),
                std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
    return failed ? 1 : 0;
}

int checkSound(const reluva::Archive &files, unsigned jobs, bool verbose) {
    // Every sound (Sound\..., the voices, music and effects), decoded as
    // the mixer decodes it; by format, rate and channels.
    std::vector<std::string> names = filesEndingWith(files, ".wav");
    for (const std::string &n : filesEndingWith(files, ".mp3"))
        names.push_back(n);
    std::vector<std::string> results(names.size());
    std::vector<std::string> kinds(names.size());
    std::vector<double> seconds(names.size());
    std::atomic<size_t> next{0};
    auto worker = [&] {
        for (size_t i; (i = next++) < names.size();) {
            std::vector<uint8_t> data;
            reluva::audio::Sound sound;
            reluva::Error e = files.read(names[i], data);
            if (!e)
                e = reluva::audio::decodeSound(data, sound);
            if (!e && sound.frames() == 0)
                e = reluva::Error::fail("no samples");
            if (e) {
                results[i] = e.message;
                continue;
            }
            kinds[i] = std::string(reluva::audio::formatName(sound.format)) + " " + std::to_string(sound.rate) +
                       " Hz " + (sound.channels == 1 ? "mono" : "stereo");
            seconds[i] = double(sound.frames()) / sound.rate;
        }
    };
    std::vector<std::thread> threads;
    for (unsigned t = 0; t < jobs; t++)
        threads.emplace_back(worker);
    for (std::thread &t : threads)
        t.join();
    size_t failed = 0;
    double total = 0;
    std::map<std::string, size_t> byKind;
    for (size_t i = 0; i < names.size(); i++) {
        if (!results[i].empty()) {
            failed++;
            std::printf("SOUND FAIL %s: %s\n", names[i].c_str(), results[i].c_str());
            continue;
        }
        byKind[kinds[i]]++;
        total += seconds[i];
        if (verbose)
            std::printf("  %s: %s, %.2f s\n", names[i].c_str(), kinds[i].c_str(), seconds[i]);
    }
    for (const auto &[kind, n] : byKind)
        std::printf("  %zu %s\n", n, kind.c_str());
    std::printf("Sound: %zu files, %zu failed, %.0f minutes in all\n", names.size(), failed, total / 60);
    return failed ? 1 : 0;
}

} // namespace

int aweCheckCommand(int argc, char **argv) {
    std::string folder;
    std::string filter;
    bool gr2 = true;
    bool scenes = true;
    bool text = true;
    bool bink = true;
    bool sound = true;
    bool oodle = false;
    bool textures = false;
    bool verbose = false;
    bool curveValues = false;
    unsigned jobs = std::max(1u, std::thread::hardware_concurrency());
    for (int i = 2; i < argc; i++) {
        const std::string a = argv[i];
        if (a == "-gr2" || a == "-ac2" || a == "-text" || a == "-bik" || a == "-sound" || a == "-oodle") {
            gr2 = a == "-gr2", scenes = a == "-ac2", text = a == "-text", bink = a == "-bik", sound = a == "-sound";
            oodle = a == "-oodle";
        } else if (a == "-textures") {
            textures = true;
        } else if (a == "-curves") {
            curveValues = true;
        } else if (a == "-v") {
            verbose = true;
        } else if (a == "-j" && i + 1 < argc) {
            jobs = unsigned(std::strtoul(argv[++i], nullptr, 10));
        } else if (a == "-only" && i + 1 < argc) {
            filter = argv[++i];
        } else {
            folder = a;
        }
    }
    if (folder.empty()) {
        std::fprintf(stderr, "usage: reluva-tool awe files-check <game folder> [-gr2|-ac2|-text|-bik|-sound|-oodle] "
                             "[-only text] [-textures] [-curves] [-j threads] [-v]\n");
        return 2;
    }
    // As the game opens them (attwn's renamed and scrambled ones).
    std::unique_ptr<reluva::Archive> archive;
    const awe::GameInfo *game = nullptr;
    if (reluva::Error e = reluva::awe::openInstall(folder, archive, &game)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    const reluva::Archive &files = *archive;
    int result = 0;
    if (text)
        result |= checkText(files, verbose);
    if (scenes)
        result |= checkScenes(files, verbose);
    if (gr2)
        result |= checkGr2Files(files, folder, filter, textures, curveValues, jobs, verbose,
                                game ? game->granny : awe::GrannyVersion::k26);
    if (bink)
        result |= checkBink(files, jobs, verbose);
    if (sound)
        result |= checkSound(files, jobs, verbose);
    // Only when asked: granny2.dll is slow in the interpreter.
    if (oodle)
        result |= checkOodle(files, filter, jobs, verbose);
    std::printf(result ? "Some files failed.\n" : "Everything read.\n");
    return result;
}
