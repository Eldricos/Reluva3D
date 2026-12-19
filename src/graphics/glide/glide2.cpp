// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/glide/glide2.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace reluva::glide {

namespace {

// GR_RESOLUTION_* (sst1vid.h's values) by number.
constexpr int kResolutions[][2] = {
    {320, 200},  {320, 240},  {400, 256},   {512, 384},   {640, 200},   {640, 350},   {640, 400},   {640, 480},
    {800, 600},  {960, 720},  {856, 480},   {512, 256},   {1024, 768},  {1280, 1024}, {1600, 1200}, {400, 300},
    {1152, 864}, {1280, 960}, {1600, 1024}, {1792, 1344}, {1856, 1392}, {1920, 1440}, {2048, 1536}, {2048, 2048},
};

constexpr uint32_t kStateMagic = 0x52474c53; // "SLGR": a GrState Reluva filled

} // namespace

Glide2::Glide2(Board board) : _board(board), _pipeline(board) {
}

void Glide2::notImplemented(const std::string &function, const std::string &what) {
    if (_noted.insert(function).second && log)
        log(logName + ": " + function + ": " + what);
}

void Glide2::glideInit() {
}

void Glide2::glideShutdown() {
    if (_pipeline.isOpen())
        _pipeline.close();
}

std::string Glide2::glideGetVersion() const {
    // NFS III's voodoo2a.dll wants at least 2.42 and rates up to 2.5 best
    // (its THRASH_is, 0x60001bf0); a Voodoo2 Glide 2.4x it is.
    return "Glide Version 2.46";
}

bool Glide2::sstQueryBoards(Glide2HwConfig &out) const {
    out.numSst = 1;
    return true;
}

bool Glide2::sstQueryHardware(Glide2HwConfig &out) const {
    out.numSst = 1;
    switch (_board.generation) {
    case Generation::kVoodoo1:
        out.type = 0;
        break;
    case Generation::kVoodooRush:
        out.type = 1;
        break;
    case Generation::kVoodoo2:
        out.type = 3;
        break;
    default:
        out.type = 4;
        break; // GR_SSTTYPE_Banshee
    }
    out.fbRamMb = int(_board.frameBufferMemory >> 20);
    out.fbiRev = _board.fbiRevision;
    out.nTexelfx = _board.tmus;
    out.sliDetect = _board.sli;
    for (int i = 0; i < 2; ++i) {
        out.tmuRev[i] = _board.tmuRevision;
        out.tmuRamMb[i] = i < _board.tmus ? int(_board.tmuMemory >> 20) : 0;
    }
    return true;
}

void Glide2::sstSelect(int) {
}

bool Glide2::resolutionSize(int resolution, int &width, int &height) {
    if (resolution < 0 || resolution >= int(std::size(kResolutions)))
        return false;
    width = kResolutions[resolution][0];
    height = kResolutions[resolution][1];
    return true;
}

bool Glide2::sstWinOpen(uint32_t hwnd, int resolution, int, int colorFormat, int origin, int colorBuffers,
                        int auxBuffers) {
    if (_pipeline.isOpen())
        return false; // "If grSstWinOpen is called on an already open window, FXFALSE will be returned."
    int w = 0;
    int h = 0;
    // GR_RESOLUTION_NONE (a window's own size) is for the Voodoo Rush only;
    // elsewhere it fails (Glide 2.4 Reference Manual, grSstWinOpen: "This
    // signals Glide to use the user specified window"). In a window its
    // buffers share the memory with the 2D desktop (Pipeline::fits; SST-96
    // specification, System Resolutions); a named resolution is full
    // screen, the whole memory the 3D buffers'.
    const bool windowed = resolution == kResolutionNone && _board.windowed;
    if (windowed) {
        w = 640;
        h = 480;
        if (windowSize && !windowSize(hwnd, w, h))
            return false;
    } else if (!resolutionSize(resolution, w, h)) {
        return false;
    }
    if (!_pipeline.open(w, h, colorBuffers, auxBuffers, windowed))
        return false;
    _window = hwnd;
    _colorFormat = colorFormat & 3;
    _lfbColorFormat = -1;
    _lfbSwizzleBytes = _lfbSwapWords = false;
    _pipeline.state().originLowerLeft = origin == 1;
    _active = true;
    return true;
}

void Glide2::sstWinClose() {
    _pipeline.close();
}

bool Glide2::sstControl(uint32_t code) {
    switch (code) {
    case kControlActivate:
        _active = true;
        return true;
    case kControlDeactivate:
        _active = false;
        return true;
    case kControlResize: {
        // "GR_CONTROL_RESIZE is ignored under DOS, SST-1, and SST-96 in
        // full screen mode. For windowed Glide applications, this call
        // resizes the back buffers and auxiliary buffers ... may fail if
        // there is not enough offscreen video memory to accommodate the
        // resized buffers" (Glide 2.4 Reference Manual, grSstControlMode).
        if (!_pipeline.windowed())
            return true;
        int w = _pipeline.width();
        int h = _pipeline.height();
        if (windowSize && !windowSize(_window, w, h))
            return false;
        if (w == _pipeline.width() && h == _pipeline.height())
            return true;
        return _pipeline.resize(w, h);
    }
    // "used to validate the location and clip region associated with the
    // front buffer when the user moves a window": nothing to move here.
    case kControlMove:
        return true;
    default:
        return true;
    }
}

uint32_t Glide2::sstScreenWidth() const {
    return uint32_t(_pipeline.width());
}
uint32_t Glide2::sstScreenHeight() const {
    return uint32_t(_pipeline.height());
}

uint32_t Glide2::sstStatus() const {
    // Idle with empty FIFOs (Reference Manual, grSstStatus): PCI FIFO free
    // 0x3f, not in retrace, nothing busy, buffer 0 shown, memory FIFO free
    // 0xffff, no swaps pending.
    return 0x3fu | 0x40u | 0xffffu << 12;
}

bool Glide2::sstVRetraceOn() {
    // Alternates, so that a program waiting for the retrace to begin or to
    // end moves on.
    return (_retraceCalls++ & 1) != 0;
}

uint32_t Glide2::sstVideoLine() {
    return (_retraceCalls++ * 37) % uint32_t(std::max(_pipeline.height(), 1));
}

void Glide2::sstOrigin(int origin) {
    _pipeline.state().originLowerLeft = origin == 1;
}

uint32_t Glide2::toArgb(uint32_t c, int format) {
    switch (format & 3) {
    case kColorAbgr:
        return (c & 0xff00ff00u) | (c >> 16 & 0xff) | (c & 0xff) << 16;
    case kColorRgba:
        return c >> 8 | c << 24;
    case kColorBgra:
        return (c & 0xff) << 24 | (c >> 8 & 0xff) << 16 | (c >> 16 & 0xff) << 8 | c >> 24;
    default:
        return c;
    }
}

Vertex Glide2::convert(const Glide2Vertex &v) const {
    Vertex o;
    o.x = v.x;
    o.y = v.y;
    if (_board.generation == Generation::kVoodoo1 || _board.generation == Generation::kVoodooRush) {
        // A snapped coordinate (Programming Guide, Floating Point Vertex
        // Snapping: x + 3 << 18, a float whose last bit is 1/16) passed
        // without taking the snapper off again, as NFS III's voodooa.dll
        // does (RE, THRASH_drawtri 0x60003610: fadd 786.432e3, no fsub):
        // read as its low 16 bits, the 12.4 two's complement the SST-1's
        // vertexAx registers take (its specification, vertex registers).
        // Reluva's reading of how that board's Glide took them.
        auto unsnap = [](float f) {
            uint32_t bits;
            std::memcpy(&bits, &f, 4);
            if ((bits >> 23 & 0xff) != 127 + 19 || (bits >> 31))
                return f;
            return float(int16_t(bits & 0xffff)) / 16.0f;
        };
        o.x = unsnap(v.x);
        o.y = unsnap(v.y);
    }
    o.ooz = v.ooz;
    o.oow = v.oow;
    o.r = v.r;
    o.g = v.g;
    o.b = v.b;
    o.a = v.a;
    for (int i = 0; i < 2; ++i) {
        o.tmu[size_t(i)].sow = v.tmuvtx[i].sow;
        o.tmu[size_t(i)].tow = v.tmuvtx[i].tow;
        o.tmu[size_t(i)].oow = v.tmuvtx[i].oow;
    }
    o.tmu[2] = o.tmu[1];
    return o;
}

void Glide2::drawTriangle(const Glide2Vertex &a, const Glide2Vertex &b, const Glide2Vertex &c) {
    _pipeline.triangle(convert(a), convert(b), convert(c));
    drawn();
}

void Glide2::drawLine(const Glide2Vertex &a, const Glide2Vertex &b) {
    _pipeline.line(convert(a), convert(b));
    drawn();
}

void Glide2::drawPoint(const Glide2Vertex &a) {
    _pipeline.point(convert(a));
    drawn();
}

void Glide2::drawPolygon(int count, const Glide2Vertex *v) {
    for (int i = 1; i + 1 < count; ++i)
        drawTriangle(v[0], v[i], v[i + 1]);
}

void Glide2::aaDrawTriangle(const Glide2Vertex &a, const Glide2Vertex &b, const Glide2Vertex &c, bool ab, bool bc,
                            bool ca) {
    aaTriangle(convert(a), convert(b), convert(c), ab, bc, ca);
}

void Glide2::aaDrawLine(const Glide2Vertex &a, const Glide2Vertex &b) {
    aaLine(convert(a), convert(b));
}
void Glide2::aaDrawPoint(const Glide2Vertex &a) {
    aaPoint(convert(a));
}

void Glide2::aaDrawPolygon(int count, const Glide2Vertex *v) {
    std::vector<Vertex> list;
    for (int i = 0; i < count; ++i)
        list.push_back(convert(v[i]));
    aaPolygon(count, list.data());
}

void Glide2::aaTriangle(const Vertex &a, const Vertex &b, const Vertex &c, bool ab, bool bc, bool ca) {
    _pipeline.aaTriangle(a, b, c, ab, bc, ca);
    drawn();
}

void Glide2::aaLine(const Vertex &a, const Vertex &b) {
    _pipeline.aaLine(a, b);
    drawn();
}

void Glide2::aaPoint(const Vertex &a) {
    _pipeline.aaPoint(a);
    drawn();
}

void Glide2::aaPolygon(int count, const Vertex *v, const bool *edges) {
    // Fan triangle (0, i, i + 1): its edge i to i + 1 is always outside;
    // 0 to i only for the first, i + 1 to 0 only for the last.
    auto edge = [edges](int i) { return !edges || edges[i]; };
    for (int i = 1; i + 1 < count; ++i)
        aaTriangle(v[0], v[i], v[i + 1], i == 1 && edge(0), edge(i), i + 2 == count && edge(count - 1));
}

void Glide2::triangle(const Vertex &a, const Vertex &b, const Vertex &c) {
    _pipeline.triangle(a, b, c);
    drawn();
}

void Glide2::line(const Vertex &a, const Vertex &b) {
    _pipeline.line(a, b);
    drawn();
}

void Glide2::point(const Vertex &a) {
    _pipeline.point(a);
    drawn();
}

void Glide2::bufferClear(uint32_t color, int alpha, int depth) {
    _pipeline.clear(toArgb(color), alpha, depth);
    drawn();
}

void Glide2::bufferSwap(int) {
    _pipeline.swap();
    _frontChanged = false;
    if (onSwap)
        onSwap();
}

void Glide2::renderBuffer(int buffer) {
    if (buffer == kBufferFront || buffer == kBufferBack)
        _pipeline.state().renderBuffer = buffer;
}

void Glide2::colorCombine(int function, int factor, int local, int other, bool invert) {
    _pipeline.state().color = {{function, factor, invert}, local, other};
}

void Glide2::alphaCombine(int function, int factor, int local, int other, bool invert) {
    _pipeline.state().alpha = {{function, factor, invert}, local, other};
}

void Glide2::alphaControlsITRGBLighting(bool enable) {
    _pipeline.state().alphaControlsLighting = enable;
}

void Glide2::alphaBlendFunction(int rgbSrc, int rgbDst, int alphaSrc, int alphaDst) {
    State &s = _pipeline.state();
    s.blendRgbSrc = rgbSrc;
    s.blendRgbDst = rgbDst;
    s.blendAlphaSrc = alphaSrc;
    s.blendAlphaDst = alphaDst;
}

void Glide2::alphaTestFunction(int function) {
    _pipeline.state().alphaTest = function & 7;
}
void Glide2::alphaTestReferenceValue(int value) {
    _pipeline.state().alphaRef = value & 0xff;
}
void Glide2::chromakeyMode(int mode) {
    _pipeline.state().chromakey = mode != 0;
}
void Glide2::chromakeyValue(uint32_t color) {
    _pipeline.state().chromakeyColor = toArgb(color) & 0xffffff;
}

void Glide2::chromaRangeMode(bool enable) {
    // "Chroma-keying must be enabled (using grChromakeyMode()) before
    // grChromaRangeModeExt() is executed, and it will remain enabled after
    // chroma-ranging is disabled" (Glide 3.0 Programming Guide, chapter 13).
    _pipeline.state().chromaRange = enable && (_board.extensions & kExtChromaRange);
}

void Glide2::chromaRange(uint32_t color0, uint32_t color1, int mode) {
    if (!(_board.extensions & kExtChromaRange))
        return;
    if (mode != 0)
        notImplemented("grChromaRangeExt mode " + std::to_string(mode), "only GR_CHROMARANGE_RGB_ALL_EXT: taken as it");
    // "order-insensitive packed RGB values" in the window's colour format.
    const uint32_t a = toArgb(color0);
    const uint32_t b = toArgb(color1);
    uint32_t lo = 0;
    uint32_t hi = 0;
    for (int shift = 0; shift < 24; shift += 8) {
        const uint32_t x = a >> shift & 0xff;
        const uint32_t y = b >> shift & 0xff;
        lo |= std::min(x, y) << shift;
        hi |= std::max(x, y) << shift;
    }
    _pipeline.state().chromaRangeMin = lo;
    _pipeline.state().chromaRangeMax = hi;
}

void Glide2::clipWindow(uint32_t minX, uint32_t minY, uint32_t maxX, uint32_t maxY) {
    // Values past the screen are ignored (Programming Guide, Clipping):
    // here, held to it.
    State &s = _pipeline.state();
    const uint32_t w = uint32_t(_pipeline.width());
    const uint32_t h = uint32_t(_pipeline.height());
    s.clip[0] = int(std::min(minX, w));
    s.clip[1] = int(std::min(minY, h));
    s.clip[2] = int(std::min(maxX, w));
    s.clip[3] = int(std::min(maxY, h));
}

void Glide2::colorMask(bool rgb, bool alpha) {
    _pipeline.state().colorMask = rgb;
    _pipeline.state().alphaMask = alpha;
}

void Glide2::constantColorValue(uint32_t color) {
    _pipeline.state().constantColor = toArgb(color);
}

void Glide2::constantColorValue4(float a, float r, float g, float b) {
    auto c = [](float v) { return uint32_t(std::clamp(int(v), 0, 255)); };
    _pipeline.state().constantColor = c(a) << 24 | c(r) << 16 | c(g) << 8 | c(b);
}

void Glide2::cullMode(int mode) {
    _pipeline.state().cull = mode;
}
void Glide2::depthBiasLevel(int level) {
    _pipeline.state().depthBias = int(int16_t(level));
}
void Glide2::depthBufferFunction(int function) {
    _pipeline.state().depthFunc = function & 7;
}
void Glide2::depthBufferMode(int mode) {
    // The compare-to-bias modes "are not available in revision 1 of the
    // Pixelfx chip" (Glide 2.4 Programming Guide, Depth Buffering): there,
    // plain z or w buffering.
    if (_board.generation == Generation::kVoodoo1 && _board.fbiRevision < 2 &&
        (mode == kDepthZCompareToBias || mode == kDepthWCompareToBias)) {
        notImplemented("grDepthBufferMode compare to bias", "not on Pixelfx revision 1: plain depth buffering");
        mode = mode == kDepthZCompareToBias ? kDepthZBuffer : kDepthWBuffer;
    }
    _pipeline.state().depthMode = mode;
}
void Glide2::depthMask(bool enable) {
    _pipeline.state().depthMask = enable;
}

void Glide2::disableAllEffects() {
    // Blending, alpha test, chroma-key, fog and depth buffering off; clip,
    // dither and masks stay (Reference Manual, grDisableAllEffects).
    State &s = _pipeline.state();
    s.blendRgbSrc = s.blendAlphaSrc = kBlendOne;
    s.blendRgbDst = s.blendAlphaDst = kBlendZero;
    s.alphaTest = kCmpAlways;
    s.chromakey = false;
    s.fogMode = kFogDisable;
    s.depthMode = kDepthDisable;
}

void Glide2::ditherMode(int mode) {
    _pipeline.state().dither = mode;
}
void Glide2::fogColorValue(uint32_t color) {
    _pipeline.state().fogColor = toArgb(color) & 0xffffff;
}
void Glide2::fogMode(int mode) {
    _pipeline.state().fogMode = mode;
}

void Glide2::fogTable(const uint8_t table[64]) {
    std::copy(table, table + 64, _pipeline.state().fogTable.begin());
}

void Glide2::gammaCorrectionValue(float gamma) {
    if (_board.gammaTableEntries == 0) {
        // "It is a no-op on SST-96 systems, which may lack gamma correction
        // hardware" (Glide 2.4 Reference Manual, grGammaCorrectionValue).
        notImplemented("grGammaCorrectionValue", "this board has no gamma table: a no-op");
        return;
    }
    if (gamma > 0 && gamma <= 20) {
        _pipeline.state().gamma = {gamma, gamma, gamma};
        _pipeline.setGammaValue();
    }
}

void Glide2::hints(int type, uint32_t mask) {
    if (type == kHintStw)
        _pipeline.state().stwHints = mask;
}

uint32_t Glide2::glideGetState() {
    const uint32_t token = _nextStateToken++;
    _savedStates[token] = _pipeline.state();
    // Applications save and restore in pairs; the oldest go.
    while (_savedStates.size() > 64)
        _savedStates.erase(_savedStates.begin());
    return token ^ kStateMagic;
}

void Glide2::glideSetState(uint32_t token) {
    auto it = _savedStates.find(token ^ kStateMagic);
    if (it != _savedStates.end())
        _pipeline.state() = it->second;
    else
        notImplemented("grGlideSetState", "a GrState Reluva didn't fill: ignored");
}

TextureInfo Glide2::textureInfo(int smallLod, int largeLod, int aspect, int format) {
    TextureInfo t;
    t.smallLod = lodToLog2(std::clamp(smallLod, 0, 8));
    t.largeLod = lodToLog2(std::clamp(largeLod, 0, 8));
    if (t.smallLod > t.largeLod)
        std::swap(t.smallLod, t.largeLod);
    t.aspect = aspectToLog2(std::clamp(aspect, 0, 6));
    t.format = format;
    return t;
}

// The lowest start address: 0, or on a UMA board the first after the
// window's buffers.
uint32_t Glide2::texMinAddress(int) const {
    return _pipeline.textureBase();
}

uint32_t Glide2::texMaxAddress(int) const {
    // "the highest valid texture start address and is valid only for the
    // smallest mipmap level GR_LOD_1" (Reference Manual): the start of a
    // 1x1 level (one 8-byte unit, the specification's level table) that
    // ends at the memory's end, on the board's texture alignment (16 bytes
    // on the Banshee and Voodoo3: the last 16-byte boundary but one).
    const uint32_t align = uint32_t(std::max(_board.textureAlign, 8));
    return (_pipeline.tmuMemorySize() - 8) / align * align;
}

uint32_t Glide2::texCalcMemRequired(int smallLod, int largeLod, int aspect, int format) const {
    return textureBytes(textureInfo(smallLod, largeLod, aspect, format), kLevelsBoth);
}

uint32_t Glide2::texTextureMemRequired(int evenOdd, const Glide2TexInfo &info) const {
    return textureBytes(textureInfo(info.smallLod, info.largeLod, info.aspectRatio, info.format), evenOdd);
}

uint32_t Glide2::levelDataBytes(int lod, int aspect, int format) {
    int w = 0;
    int h = 0;
    levelSize(lodToLog2(std::clamp(lod, 0, 8)), aspectToLog2(std::clamp(aspect, 0, 6)), w, h);
    return uint32_t(w * h * texelBytes(format));
}

uint32_t Glide2::mipmapDataBytes(const Glide2TexInfo &info) {
    const TextureInfo t = textureInfo(info.smallLod, info.largeLod, info.aspectRatio, info.format);
    uint32_t bytes = 0;
    for (int l = t.largeLod; l >= t.smallLod; --l) {
        int w = 0;
        int h = 0;
        levelSize(l, t.aspect, w, h);
        bytes += uint32_t(w * h * texelBytes(t.format));
    }
    return bytes;
}

void Glide2::texSource(int tmu, uint32_t start, int evenOdd, const Glide2TexInfo &info) {
    if (tmu < 0 || tmu >= _board.tmus)
        return;
    TmuState &t = _pipeline.state().tmus[size_t(tmu)];
    t.hasSource = true;
    t.start = start;
    t.evenOdd = evenOdd & 3 ? evenOdd & 3 : kLevelsBoth;
    t.info = textureInfo(info.smallLod, info.largeLod, info.aspectRatio, info.format);
    if (!knownFormat(info.format))
        notImplemented("grTexSource format " + std::to_string(info.format), "a reserved format");
    // The source's own address stands for GR_TEXBASE_256 (Reference
    // Manual, grTexMultibaseAddress).
    t.multibaseAddress[0] = start;
}

void Glide2::texDownloadMipMap(int tmu, uint32_t start, int evenOdd, const Glide2TexInfo &info, const uint8_t *data) {
    // The data holds every level, largest first; the levels evenOdd names
    // go to this TMU.
    const TextureInfo t = textureInfo(info.smallLod, info.largeLod, info.aspectRatio, info.format);
    const int eo = evenOdd & 3 ? evenOdd & 3 : kLevelsBoth;
    uint32_t at = 0;
    for (int l = t.largeLod; l >= t.smallLod; --l) {
        int w = 0;
        int h = 0;
        levelSize(l, t.aspect, w, h);
        if (levelIncluded(l, eo))
            _pipeline.downloadLevel(tmu, start, t, eo, l, data + at, 0, h - 1);
        at += uint32_t(w * h * texelBytes(t.format));
    }
}

void Glide2::texDownloadMipMapLevel(int tmu, uint32_t start, int thisLod, int largeLod, int aspect, int format,
                                    int evenOdd, const uint8_t *data) {
    texDownloadMipMapLevelPartial(tmu, start, thisLod, largeLod, aspect, format, evenOdd, data, 0, 255);
}

void Glide2::texDownloadMipMapLevelPartial(int tmu, uint32_t start, int thisLod, int largeLod, int aspect, int format,
                                           int evenOdd, const uint8_t *data, int firstRow, int lastRow) {
    // The start address is the mipmap's (its largest level's); the data
    // the level's rows from firstRow.
    TextureInfo t = textureInfo(thisLod, largeLod, aspect, format);
    const int eo = evenOdd & 3 ? evenOdd & 3 : kLevelsBoth;
    _pipeline.downloadLevel(tmu, start, t, eo, lodToLog2(std::clamp(thisLod, 0, 8)), data, firstRow, lastRow);
}

void Glide2::texDownloadTable(int tmu, int type, const uint8_t *data) {
    texDownloadTablePartial(tmu, type, data, 0, 255);
}

void Glide2::texDownloadTablePartial(int tmu, int type, const uint8_t *data, int first, int last) {
    if (type == kTablePalette6666) {
        // Glide 3's GR_TEXTABLE_PALETTE_6666_EXT, where the board has the
        // format (Pipeline::setPalette6666).
        if (!(_board.extensions & kExtPalette6666)) {
            notImplemented("grTexDownloadTable(GR_TEXTABLE_PALETTE_6666_EXT)", "not on this board: ignored");
            return;
        }
        uint32_t entries[256];
        first = std::clamp(first, 0, 255);
        last = std::clamp(last, first, 255);
        for (int i = first; i <= last; ++i)
            std::memcpy(&entries[i - first], data + 4 * i, 4);
        _pipeline.setPalette6666(tmu, first, last, entries);
        return;
    }
    if (type == kTablePalette && !_board.palette) {
        notImplemented("grTexDownloadTable(GR_TEXTABLE_PALETTE)", "this board's TMUs have no palette: ignored");
        return;
    }
    if (type == kTablePalette) {
        uint32_t entries[256];
        first = std::clamp(first, 0, 255);
        last = std::clamp(last, first, 255);
        for (int i = first; i <= last; ++i)
            std::memcpy(&entries[i - first], data + 4 * i, 4);
        _pipeline.setPalette(tmu, first, last, entries);
        return;
    }
    // GuNccTable: yRGB[16] bytes, then iRGB[4][3] and qRGB[4][3] as signed
    // 16-bit values.
    NccTable t;
    std::memcpy(t.y, data, 16);
    std::memcpy(t.i, data + 16, 24);
    std::memcpy(t.q, data + 40, 24);
    _pipeline.setNcc(tmu, type & 1, t);
}

void Glide2::texNCCTable(int tmu, int table) {
    if (tmu >= 0 && tmu < kMaxTmus)
        _pipeline.state().tmus[size_t(tmu)].nccTable = table & 1;
}

void Glide2::texClampMode(int tmu, int s, int t) {
    if (tmu < 0 || tmu >= kMaxTmus)
        return;
    // GR_TEXTURECLAMP_MIRROR_EXT where the board mirrors (the TEXMIRROR
    // extension); else wrapped.
    const bool mirror = _board.extensions & kExtTexMirror;
    if ((s == kClampMirror || t == kClampMirror) && !mirror)
        notImplemented("grTexClampMode mirror", "not on this board: wrapped");
    TmuState &ts = _pipeline.state().tmus[size_t(tmu)];
    ts.clampS = s == kClampClamp;
    ts.clampT = t == kClampClamp;
    ts.mirrorS = s == kClampMirror && mirror;
    ts.mirrorT = t == kClampMirror && mirror;
}

void Glide2::texCombine(int tmu, int rgbFunction, int rgbFactor, int alphaFunction, int alphaFactor, bool rgbInvert,
                        bool alphaInvert) {
    if (tmu < 0 || tmu >= kMaxTmus)
        return;
    TmuState &t = _pipeline.state().tmus[size_t(tmu)];
    t.rgb = {rgbFunction, rgbFactor, rgbInvert};
    t.alpha = {alphaFunction, alphaFactor, alphaInvert};
}

void Glide2::texCombineFunction(int tmu, int function) {
    // GR_TEXTURECOMBINE_*, as the Reference Manual's guTexCombineFunction
    // describes each, put as grTexCombine settings (Reluva's reading).
    int fn = kFuncLocal;
    int rgbFactor = kFactorZero;
    int alphaFactor = kFactorZero;
    bool invert = false;
    switch (function) {
    case 0x0: // ZERO
        fn = kFuncZero;
        break;
    case 0x1: // DECAL
        fn = kFuncLocal;
        break;
    case 0x2: // OTHER
        fn = kFuncScaleOther;
        rgbFactor = alphaFactor = kFactorOne;
        break;
    case 0x3: // ADD
        fn = kFuncScaleOtherAddLocal;
        rgbFactor = alphaFactor = kFactorOne;
        break;
    case 0x4: // MULTIPLY
        fn = kFuncScaleOther;
        rgbFactor = kFactorLocal;
        alphaFactor = kFactorLocalAlpha;
        break;
    case 0x5: // SUBTRACT
        fn = kFuncScaleOtherMinusLocal;
        rgbFactor = alphaFactor = kFactorOne;
        break;
    case 0x6: // DETAIL
        fn = kFuncScaleOtherMinusLocalAddLocal;
        rgbFactor = alphaFactor = kFactorTextureAlpha;
        break;
    case 0x7:
        fn = kFuncScaleOtherMinusLocalAddLocal;
        rgbFactor = alphaFactor = kFactorOneMinusTextureAlpha;
        break;
    case 0x8: // TRILINEAR_ODD
        fn = kFuncScaleOtherMinusLocalAddLocal;
        rgbFactor = alphaFactor = kFactorTextureRgb;
        break;
    case 0x9:
        fn = kFuncScaleOtherMinusLocalAddLocal;
        rgbFactor = alphaFactor = kFactorOneMinusLodFraction;
        break;
    case 0xa: // ONE
        fn = kFuncZero;
        invert = true;
        break;
    default:
        notImplemented("grTexCombineFunction " + std::to_string(function), "unknown function");
        return;
    }
    texCombine(tmu, fn, rgbFactor, fn, alphaFactor, invert, invert);
}

void Glide2::texDetailControl(int tmu, int lodBias, int detailScale, float detailMax) {
    if (tmu < 0 || tmu >= kMaxTmus)
        return;
    TmuState &t = _pipeline.state().tmus[size_t(tmu)];
    t.detailBias = lodBias;
    t.detailScale = std::clamp(detailScale, 0, 7);
    t.detailMax = std::clamp(detailMax, 0.0f, 1.0f);
}

void Glide2::texFilterMode(int tmu, int minFilter, int magFilter) {
    if (tmu < 0 || tmu >= kMaxTmus)
        return;
    _pipeline.state().tmus[size_t(tmu)].minFilter = minFilter;
    _pipeline.state().tmus[size_t(tmu)].magFilter = magFilter;
}

void Glide2::texLodBiasValue(int tmu, float bias) {
    if (tmu >= 0 && tmu < kMaxTmus) // rounded to the nearest quarter
        _pipeline.state().tmus[size_t(tmu)].lodBias = std::round(std::clamp(bias, -8.0f, 7.75f) * 4) / 4;
}

void Glide2::texMipMapMode(int tmu, int mode, bool lodBlend) {
    if (tmu < 0 || tmu >= kMaxTmus)
        return;
    _pipeline.state().tmus[size_t(tmu)].mipmapMode = mode;
    _pipeline.state().tmus[size_t(tmu)].lodBlend = lodBlend;
}

void Glide2::texMultibase(int tmu, bool enable) {
    if (tmu >= 0 && tmu < kMaxTmus)
        _pipeline.state().tmus[size_t(tmu)].multibase = enable;
}

void Glide2::texMultibaseAddress(int tmu, int range, uint32_t start, int, const Glide2TexInfo &) {
    if (tmu >= 0 && tmu < kMaxTmus && range >= 0 && range < 4)
        _pipeline.state().tmus[size_t(tmu)].multibaseAddress[size_t(range)] = start;
}

void Glide2::guColorCombineFunction(int function) {
    // GR_COLORCOMBINE_*, as the Reference Manual's guColorCombineFunction
    // describes each, put as grColorCombine settings (Reluva's reading).
    auto set = [&](int fn, int factor, int local, int other, bool invert = false) {
        colorCombine(fn, factor, local, other, invert);
    };
    switch (function) {
    case 0x0:
        set(kFuncZero, kFactorZero, kLocalConstant, kOtherConstant);
        break;
    case 0x1: // CCRGB
        set(kFuncLocal, kFactorZero, kLocalConstant, kOtherConstant);
        break;
    case 0x2: // ITRGB
    case 0x3: // ITRGB_DELTA0
        set(kFuncLocal, kFactorZero, kLocalIterated, kOtherConstant);
        break;
    case 0x4: // DECAL_TEXTURE
        set(kFuncScaleOther, kFactorOne, kLocalConstant, kOtherTexture);
        break;
    case 0x5: // TEXTURE_TIMES_CCRGB
        set(kFuncScaleOther, kFactorLocal, kLocalConstant, kOtherTexture);
        break;
    case 0x6: // TEXTURE_TIMES_ITRGB, and its _DELTA0
    case 0x7:
        set(kFuncScaleOther, kFactorLocal, kLocalIterated, kOtherTexture);
        break;
    case 0x8:
        set(kFuncScaleOtherAddLocalAlpha, kFactorLocal, kLocalIterated, kOtherTexture);
        break;
    case 0x9: // TEXTURE_TIMES_ALPHA
        set(kFuncScaleOther, kFactorLocalAlpha, kLocalIterated, kOtherTexture);
        break;
    case 0xa: // TEXTURE_TIMES_ALPHA_ADD_ITRGB
    case 0xe: // DIFF_SPEC_A
        set(kFuncScaleOtherAddLocal, kFactorLocalAlpha, kLocalIterated, kOtherTexture);
        break;
    case 0xb: // TEXTURE_ADD_ITRGB
        set(kFuncScaleOtherAddLocal, kFactorOne, kLocalIterated, kOtherTexture);
        break;
    case 0xc: // TEXTURE_SUB_ITRGB
        set(kFuncScaleOtherMinusLocal, kFactorOne, kLocalIterated, kOtherTexture);
        break;
    case 0xd:
        set(kFuncScaleOtherMinusLocalAddLocal, kFactorTextureAlpha, kLocalConstant, kOtherIterated);
        break;
    case 0xf: // DIFF_SPEC_B
        set(kFuncScaleOtherAddLocalAlpha, kFactorLocal, kLocalIterated, kOtherTexture);
        break;
    case 0x10: // ONE
        set(kFuncZero, kFactorZero, kLocalConstant, kOtherConstant, true);
        break;
    default:
        notImplemented("guColorCombineFunction " + std::to_string(function), "unknown function");
        break;
    }
}

void Glide2::guAlphaSource(int mode) {
    switch (mode) {
    case 0x0: // CC_ALPHA
        alphaCombine(kFuncLocal, kFactorZero, kLocalConstant, kOtherConstant, false);
        break;
    case 0x1: // ITERATED
        alphaCombine(kFuncLocal, kFactorZero, kLocalIterated, kOtherConstant, false);
        break;
    case 0x2: // TEXTURE
        alphaCombine(kFuncScaleOther, kFactorOne, kLocalConstant, kOtherTexture, false);
        break;
    case 0x3:
        alphaCombine(kFuncScaleOther, kFactorLocal, kLocalIterated, kOtherTexture, false);
        break;
    default:
        notImplemented("guAlphaSource " + std::to_string(mode), "unknown mode");
        break;
    }
}

uint32_t Glide2::guTexAllocateMemory(int tmu, int evenOdd, int width, int height, int format, int mipmapMode,
                                     int smallLod, int largeLod, int aspect, int clampS, int clampT, int minFilter,
                                     int magFilter, float lodBias, bool lodBlend) {
    if (tmu < 0 || tmu >= _board.tmus)
        return kNullMipMap;
    MipMap m;
    m.valid = true;
    m.tmu = tmu;
    m.evenOdd = evenOdd & 3 ? evenOdd & 3 : kLevelsBoth;
    m.width = width;
    m.height = height;
    m.info = {smallLod, largeLod, aspect, format};
    m.mipmapMode = mipmapMode;
    m.clampS = clampS;
    m.clampT = clampT;
    m.minFilter = minFilter;
    m.magFilter = magFilter;
    m.lodBias = lodBias;
    m.lodBlend = lodBlend;
    m.size = texTextureMemRequired(m.evenOdd, m.info);
    // From the TMU's next free address; a mipmap level can't straddle the
    // 2 MB line (Glide 2.4 Programming Guide, Texture Memory: "a mipmap
    // level cannot straddle the 2Mbyte boundary"), so a mipmap that would
    // cross it starts on it.
    uint32_t start = std::max(_texNext[size_t(tmu)], texMinAddress(tmu));
    constexpr uint32_t k2Mb = 2u << 20;
    if (m.size && start / k2Mb != (start + m.size - 1) / k2Mb)
        start = (start / k2Mb + 1) * k2Mb;
    if (uint64_t(start) + m.size > uint64_t(_pipeline.tmuMemorySize()))
        return kNullMipMap; // "If the texture memory can not be allocated"
    m.start = start;
    _texNext[size_t(tmu)] = start + m.size;
    _mipmaps.push_back(m);
    return uint32_t(_mipmaps.size() - 1);
}

bool Glide2::guTexChangeAttributes(uint32_t id, int width, int height, int format, int mipmapMode, int smallLod,
                                   int largeLod, int aspect, int clampS, int clampT, int minFilter, int magFilter) {
    if (id >= _mipmaps.size() || !_mipmaps[id].valid)
        return false;
    MipMap m = _mipmaps[id];
    auto set = [](int &field, int value) {
        if (value != -1)
            field = value;
    };
    set(m.width, width);
    set(m.height, height);
    set(m.info.format, format);
    set(m.mipmapMode, mipmapMode);
    set(m.info.smallLod, smallLod);
    set(m.info.largeLod, largeLod);
    set(m.info.aspectRatio, aspect);
    set(m.clampS, clampS);
    set(m.clampT, clampT);
    set(m.minFilter, minFilter);
    set(m.magFilter, magFilter);
    // The memory stays where it is ("a section of texture memory to be
    // reused"): a mipmap that no longer fits it is refused (Reluva's
    // reading).
    if (texTextureMemRequired(m.evenOdd, m.info) > m.size)
        return false;
    _mipmaps[id] = m;
    return true;
}

void Glide2::guTexDownloadMipMap(uint32_t id, const uint8_t *data, const uint8_t *ncc) {
    if (id >= _mipmaps.size() || !_mipmaps[id].valid || !data)
        return;
    MipMap &m = _mipmaps[id];
    if (ncc && (m.info.format == kTexYiq422 || m.info.format == kTexAyiq8422)) {
        std::memcpy(m.ncc.y, ncc, 16);
        std::memcpy(m.ncc.i, ncc + 16, 24);
        std::memcpy(m.ncc.q, ncc + 40, 24);
        m.hasNcc = true;
    }
    texDownloadMipMap(m.tmu, m.start, m.evenOdd, m.info, data);
}

uint32_t Glide2::guTexDownloadMipMapLevel(uint32_t id, int lod, const uint8_t *data) {
    if (id >= _mipmaps.size() || !_mipmaps[id].valid || !data)
        return 0;
    const MipMap &m = _mipmaps[id];
    // "lod must lie between mmid's smallLod and largeLod" (Glide 2's
    // numbers count down: GR_LOD_256 is 0).
    if (lod < m.info.largeLod || lod > m.info.smallLod)
        return 0;
    texDownloadMipMapLevel(m.tmu, m.start, lod, m.info.largeLod, m.info.aspectRatio, m.info.format, m.evenOdd, data);
    return levelDataBytes(lod, m.info.aspectRatio, m.info.format);
}

uint32_t Glide2::guTexGetCurrentMipMap(int tmu) const {
    return tmu >= 0 && tmu < kMaxTmus ? _texCurrent[size_t(tmu)] : kNullMipMap;
}

const Glide2::MipMap *Glide2::guTexGetMipMapInfo(uint32_t id) const {
    return id < _mipmaps.size() && _mipmaps[id].valid ? &_mipmaps[id] : nullptr;
}

uint32_t Glide2::guTexMemQueryAvail(int tmu) const {
    if (tmu < 0 || tmu >= _board.tmus)
        return 0;
    const uint64_t end = _pipeline.tmuMemorySize();
    const uint64_t next = std::max(_texNext[size_t(tmu)], texMinAddress(tmu));
    return next < end ? uint32_t(end - next) : 0;
}

void Glide2::guTexMemReset() {
    // "frees up all allocated texture memory": every handle goes.
    _mipmaps.clear();
    _texNext.fill(0);
    _texCurrent.fill(kNullMipMap);
}

void Glide2::guTexSource(uint32_t id) {
    if (id >= _mipmaps.size() || !_mipmaps[id].valid)
        return;
    const MipMap &m = _mipmaps[id];
    // "When a mipmap is made current, all of its attributes take effect."
    texSource(m.tmu, m.start, m.evenOdd, m.info);
    texClampMode(m.tmu, m.clampS, m.clampT);
    texFilterMode(m.tmu, m.minFilter, m.magFilter);
    texMipMapMode(m.tmu, m.mipmapMode, m.lodBlend);
    texLodBiasValue(m.tmu, m.lodBias);
    if (m.hasNcc) {
        // Its NCC table into the TMU's table 0, selected (Reluva's reading
        // of guTexDownloadMipMap's nccTable).
        uint8_t raw[64];
        std::memcpy(raw, m.ncc.y, 16);
        std::memcpy(raw + 16, m.ncc.i, 24);
        std::memcpy(raw + 40, m.ncc.q, 24);
        texDownloadTable(m.tmu, kTableNcc0, raw);
        texNCCTable(m.tmu, 0);
    }
    _texCurrent[size_t(m.tmu)] = id;
}

bool Glide2::lfbLock(int type, int buffer, int writeMode, int origin, bool pixelPipeline, Glide2LfbLock &out) {
    if (!_pipeline.isOpen() || !_pipeline.buffer(buffer))
        return false;
    const bool aux = buffer == kBufferAux || buffer == kBufferDepth || buffer == kBufferAlpha;
    out.buffer = buffer;
    if ((type & 1) == 0) // reads are always 16-bit (Voodoo2 specification, Linear frame buffer Reads)
        writeMode = aux ? kLfbZA16 : kLfb565;
    else if (writeMode == kLfbAny)
        writeMode = aux ? kLfbZA16 : kLfb565;
    // A board whose linear frame buffer goes through the 2D chip (the
    // Voodoo Rush) takes only the buffers' own formats and no pixel
    // pipeline: "If the destination pixel format specified is not
    // supported on the target hardware, then the lock will fail"; "If the
    // underlying hardware is incapable of processing pixels through the
    // pixel pipeline, then the lock will fail" (Glide 2.4 Reference
    // Manual, grLfbLock).
    if ((type & 1) && !_board.lfbFormats && writeMode != kLfb565 && writeMode != kLfbZA16)
        return false;
    if ((type & 1) && pixelPipeline && !_board.lfbPixelPipeline)
        return false;
    switch (writeMode) {
    case kLfb565:
    case kLfb555:
    case kLfb1555:
    case kLfbZA16:
        out.bytesPerPixel = 2;
        break;
    case kLfb888:
    case kLfb8888:
    case kLfb565Depth:
    case kLfb555Depth:
    case kLfb1555Depth:
        out.bytesPerPixel = 4;
        break;
    default:
        return false; // a mode the board doesn't take: the lock fails
    }
    if (aux != (writeMode == kLfbZA16))
        return false;
    out.writeMode = writeMode;
    out.originLowerLeft = origin == 1;
    out.pixelPipeline = pixelPipeline && (type & 1);
    out.strideBytes = _pipeline.lfbStride() * out.bytesPerPixel; // Board::lfbStride
    // What the lock's copy is made from: its buffer, and the depth too in
    // the modes with depth. A lock is a few a frame, and a GPU backend
    // reads back only what's asked for.
    _pipeline.syncBuffer(buffer);
    if (writeMode == kLfb565Depth || writeMode == kLfb555Depth || writeMode == kLfb1555Depth)
        _pipeline.syncBuffer(kBufferAux);
    ++_locks;
    return true;
}

bool Glide2::lfbUnlock(int, int) {
    _locks = std::max(0, _locks - 1);
    return true;
}

void Glide2::lfbConstantAlpha(int alpha) {
    _pipeline.state().lfbConstantAlpha = alpha & 0xff;
}
void Glide2::lfbConstantDepth(int depth) {
    _pipeline.state().lfbConstantDepth = depth & 0xffff;
}

void Glide2::lfbWriteColorFormat(int format) {
    if (format >= kColorArgb && format <= kColorBgra)
        _lfbColorFormat = format;
}

void Glide2::lfbWriteColorSwizzle(bool swizzleBytes, bool swapWords) {
    _lfbSwizzleBytes = swizzleBytes;
    _lfbSwapWords = swapWords;
}

uint32_t Glide2::lfbSwizzle(int mode, uint32_t w) const {
    // Bytes first, then words (Voodoo2 specification, lfbMode: "byte
    // swizzling is performed first", word swapping "never performed ...
    // when data formats 4 and 5 are used").
    if (_lfbSwizzleBytes)
        w = (w >> 24) | (w >> 8 & 0xff00u) | (w << 8 & 0xff0000u) | (w << 24);
    if (_lfbSwapWords && mode != kLfb888 && mode != kLfb8888)
        w = w >> 16 | w << 16;
    return w;
}

uint32_t Glide2::lfbCanonical(int mode, uint32_t v) const {
    const int format = _lfbColorFormat >= 0 ? _lfbColorFormat : _colorFormat;
    const bool bgr = format == kColorAbgr || format == kColorBgra;
    const bool alphaLast = format == kColorRgba || format == kColorBgra;
    // The 16-bit colour of a mode, as Glide 2.4 Programming Guide tables
    // 11.2 and 11.3 and the Voodoo2 specification's lfbMode tables lay it
    // out for each colour format.
    auto color16 = [&](uint32_t c, int base) -> uint32_t {
        if (base == kLfb565) // ARGB and RGBA alike: red high; ABGR and BGRA blue high
            return bgr ? (c & 0x07e0u) | (c >> 11 & 31) | (c & 31) << 11 : c;
        // 5:5:5 and 1:5:5:5: alpha (or nothing) at bit 15, or at bit 0 for
        // RGBA and BGRA, the colour above it.
        if (alphaLast)
            c = (c & 1u) << 15 | c >> 1;
        if (bgr)
            c = (c & 0x83e0u) | (c >> 10 & 31) | (c & 31) << 10;
        return c;
    };
    switch (mode) {
    case kLfb565:
    case kLfb555:
    case kLfb1555:
        return color16(v & 0xffff, mode == kLfb565 ? kLfb565 : kLfb555);
    case kLfb565Depth:
    case kLfb555Depth:
    case kLfb1555Depth:
        return color16(v >> 16, mode == kLfb565Depth ? kLfb565 : kLfb555) << 16 | (v & 0xffff);
    case kLfb888:
        return toArgb(v, format) & 0xffffffu;
    case kLfb8888:
        return toArgb(v, format);
    default:
        return v;
    }
}

void Glide2::lfbWrite(const Glide2LfbLock &lock, int x, int y, uint32_t value) {
    const int row = lock.originLowerLeft ? _pipeline.height() - 1 - y : y;
    const uint32_t v = lfbCanonical(lock.writeMode, value);
    _pipeline.lfbWrite(lock.buffer, x, row, lock.writeMode, v, lock.pixelPipeline);
    _frontChanged |= lock.buffer == kBufferFront;
}

void Glide2::lfbWritePixels(const Glide2LfbLock &lock, std::vector<LfbPixel> &pixels) {
    for (LfbPixel &px : pixels) {
        px.y = lock.originLowerLeft ? _pipeline.height() - 1 - px.y : px.y;
        px.value = lfbCanonical(lock.writeMode, px.value);
    }
    _pipeline.lfbWritePixels(lock.buffer, lock.writeMode, pixels, lock.pixelPipeline);
    _frontChanged |= lock.buffer == kBufferFront && !pixels.empty();
}

uint16_t Glide2::lfbRead(int buffer, int x, int y, bool originLowerLeft) const {
    const uint16_t *b = _pipeline.buffer(buffer);
    if (!b || x < 0 || y < 0 || x >= _pipeline.width() || y >= _pipeline.height())
        return 0;
    const int row = originLowerLeft ? _pipeline.height() - 1 - y : y;
    return b[size_t(row) * size_t(_pipeline.width()) + size_t(x)];
}

bool Glide2::lfbWriteRegion(int buffer, uint32_t x, uint32_t y, int format, uint32_t width, uint32_t height, int stride,
                            const uint8_t *data, size_t dataBytes, bool pixelPipeline) {
    if (!_pipeline.isOpen() || !_pipeline.buffer(buffer))
        return false;
    // "The grLfbWriteRegion function will fail, returning FXFALSE, if pixel
    // pipeline processing is enabled on a system that doesn't support it";
    // "Not all 3Dfx graphics subsystems will support all source image
    // formats" (Glide 3.0 Reference Manual, grLfbWriteRegion; the Voodoo
    // Rush named for both): there, the buffers' own 16-bit formats (and
    // RLE16, which is 5:6:5 once expanded: Reluva's reading).
    if (pixelPipeline && !_board.lfbPixelPipeline)
        return false;
    if (!_board.lfbFormats && format != kLfb565 && format != kLfbZA16 && format != kLfbRle16)
        return false;
    _pipeline.sync();
    const int bpp = format == kLfb565 || format == kLfb555 || format == kLfb1555 || format == kLfbZA16 ? 2
                    : format == kLfbRle16                                                              ? 0
                                                                                                       : 4;
    if (format == kLfbRle16) {
        // A 16-bit count, then a 16-bit colour (Reference Manual,
        // grLfbWriteRegion): runs across the rows, stride ignored.
        notImplemented("grLfbWriteRegion RLE16", "runs read across rows as Reluva's reading");
        uint32_t px = 0;
        uint32_t py = 0;
        const uint8_t *p = data;
        const uint8_t *end = dataBytes == SIZE_MAX ? nullptr : data + dataBytes;
        while (py < height && (!end || end - p >= 4)) {
            const int16_t count = int16_t(p[0] | p[1] << 8);
            const uint16_t color = uint16_t(p[2] | p[3] << 8);
            p += 4;
            for (int i = 0; i < count && py < height; ++i) {
                _pipeline.lfbWrite(buffer, int(x + px), int(y + py), kLfb565, color, false);
                if (++px == width) {
                    px = 0;
                    ++py;
                }
            }
            if (count <= 0 && px == 0 && py == 0)
                break; // nothing usable
        }
        return true;
    }
    if (format != kLfb565 && format != kLfb555 && format != kLfb1555 && format != kLfb888 && format != kLfb8888 &&
        format != kLfb565Depth && format != kLfb555Depth && format != kLfb1555Depth && format != kLfbZA16)
        return false;
    for (uint32_t row = 0; row < height; ++row) {
        const uint8_t *p = data + int64_t(row) * stride;
        for (uint32_t col = 0; col < width; ++col) {
            uint32_t v = 0;
            std::memcpy(&v, p + size_t(col) * size_t(bpp), size_t(bpp));
            v = lfbCanonical(format, v); // the channels as grLfbWriteColorFormat says
            // Glide 3's pixelPipeline: through the pipeline as a lock with
            // it writes (Glide 3.0 Reference Manual, grLfbWriteRegion).
            _pipeline.lfbWrite(buffer, int(x + col), int(y + row), format, v, pixelPipeline);
        }
    }
    _frontChanged |= buffer == kBufferFront;
    return true;
}

bool Glide2::lfbReadRegion(int buffer, uint32_t x, uint32_t y, uint32_t width, uint32_t height, uint32_t stride,
                           uint8_t *data) {
    if (!_pipeline.isOpen() || !_pipeline.buffer(buffer) || stride < width * 2)
        return false;
    _pipeline.sync();
    for (uint32_t row = 0; row < height; ++row)
        for (uint32_t col = 0; col < width; ++col) {
            const uint16_t v = lfbRead(buffer, int(x + col), int(y + row), false);
            std::memcpy(data + size_t(row) * stride + size_t(col) * 2, &v, 2);
        }
    return true;
}

void Glide2::sstPerfStats(uint32_t out[5]) const {
    const PixelStats &s = _pipeline.stats;
    const uint64_t v[5] = {s.pixelsIn, s.chromaFail, s.depthFail, s.alphaFail, s.pixelsOut};
    for (int i = 0; i < 5; ++i)
        out[i] = uint32_t((v[i] - _statsBase[i]) & 0xffffff); // 24-bit counters
}

void Glide2::sstResetPerfStats() {
    const PixelStats &s = _pipeline.stats;
    const uint64_t v[5] = {s.pixelsIn, s.chromaFail, s.depthFail, s.alphaFail, s.pixelsOut};
    std::copy(v, v + 5, _statsBase);
}

void Glide2::triStats(uint32_t &processed, uint32_t &drawn) const {
    processed = uint32_t(_pipeline.stats.trianglesIn - _triBase[0]);
    drawn = uint32_t(_pipeline.stats.trianglesOut - _triBase[1]);
}

void Glide2::resetTriStats() {
    _triBase[0] = _pipeline.stats.trianglesIn;
    _triBase[1] = _pipeline.stats.trianglesOut;
}

} // namespace reluva::glide
