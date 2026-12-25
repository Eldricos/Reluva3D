// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/interface/painter.h"

#include "common/fs.h"
#include "engines/zero/formats/textures.h"

#include <algorithm>

namespace reluva::zero {

namespace {

constexpr size_t kCorners = 4;
constexpr size_t kLeastRoom = 256;

InterfaceColor withAlpha(InterfaceColor color, float share) {
    color[3] = uint8_t(std::clamp(share, 0.0f, 1.0f) * 255);
    return color;
}

} // namespace

const Font *InterfaceFonts::find(const std::string &name) {
    const auto [it, added] = _fonts.try_emplace(fs::toLower(name));
    if (!added)
        return it->second.get();
    const CatalogEntry *entry = _catalog.find(tag("font"), name, _file);
    LoadedChunk loaded;
    auto font = std::make_unique<Font>();
    if (entry && !_catalog.load(*entry, loaded) && !readFont(loaded.chunk(), *font)) {
        // The pictures' pixels are the chunk's, which doesn't last.
        font->pages.clear();
        it->second = std::move(font);
    }
    return it->second.get();
}

InterfacePainter::InterfacePainter(gfx::Renderer3D &renderer, Assets &assets, const Catalog &catalog, size_t file)
    : _renderer(renderer), _assets(assets), _catalog(catalog), _file(file), _width(float(renderer.width())),
      _height(float(renderer.height())) {
}

InterfacePainter::~InterfacePainter() {
    for (const auto &[key, texture] : _pages)
        _renderer.destroyTexture(texture);
    for (const auto &[key, texture] : _masked)
        _renderer.destroyTexture(texture);
    if (_mesh)
        _renderer.destroyMesh(_mesh);
}

void InterfacePainter::begin() {
    _vertices.clear();
    _runs.clear();
}

void InterfacePainter::add(const InterfaceObject &object) {
    addObject(object, gfx::identity(), {255, 255, 255, 255});
}

void InterfacePainter::addPicture(gfx::TextureId texture, const InterfaceRect &rect, const InterfaceColor &color,
                                  const InterfaceRect &part) {
    addQuad(texture, gfx::identity(), color, rect, part);
}

void InterfacePainter::addPicture(const std::string &texture, const InterfaceRect &rect, const InterfaceColor &color,
                                  const InterfaceRect &part) {
    if (const gfx::TextureId id = _assets.texture(texture, _file))
        addPicture(id, rect, color, part);
}

void InterfacePainter::addObject(const InterfaceObject &object, const gfx::Mat4 &parent, const InterfaceColor &color) {
    if (!object.visible)
        return;
    gfx::Mat4 place = object.matrix;
    if (const auto *anchor = dynamic_cast<const InterfaceAnchor *>(&object)) {
        place[12] += anchor->screenX * _width;
        place[13] += anchor->screenY * _height;
    }
    place = gfx::multiply(parent, place);
    const InterfaceColor own = multiply(color, object.color);
    switch (object.kind) {
    case InterfaceKind::kText:
        addText(static_cast<const InterfaceText &>(object), place, own);
        break;
    case InterfaceKind::kFlashyText:
        addFlashyText(static_cast<const InterfaceFlashyText &>(object), place, own);
        break;
    case InterfaceKind::kImage:
    case InterfaceKind::kMaskImage:
        addImage(static_cast<const InterfaceImage &>(object), place, own);
        break;
    case InterfaceKind::kModel: {
        Run run;
        run.model = static_cast<const InterfaceModel *>(&object);
        run.place = place;
        run.color = own;
        _runs.push_back(run);
        break;
    }
    case InterfaceKind::kContainer:
        break;
    }
    for (const std::unique_ptr<InterfaceObject> &child : object.children)
        addObject(*child, place, own);
}

void InterfacePainter::addQuad(gfx::TextureId texture, const gfx::Mat4 &place, const InterfaceColor &color,
                               const InterfaceRect &rect, const InterfaceRect &part, bool turned) {
    const std::array<std::array<float, 4>, kCorners> corners{{
        {rect.left, rect.top, part.left, part.top},
        {rect.right, rect.top, turned ? part.left : part.right, turned ? part.bottom : part.top},
        {rect.right, rect.bottom, part.right, part.bottom},
        {rect.left, rect.bottom, turned ? part.right : part.left, turned ? part.top : part.bottom},
    }};
    if (_runs.empty() || _runs.back().model || _runs.back().texture != texture) {
        Run run;
        run.texture = texture;
        run.first = uint32_t(_vertices.size() / kCorners);
        _runs.push_back(run);
    }
    ++_runs.back().count;
    for (const std::array<float, 4> &corner : corners) {
        gfx::Vertex v{};
        for (size_t i = 0; i < 3; ++i)
            v.pos[i] = place[i] * corner[0] + place[4 + i] * corner[1] + place[12 + i];
        v.uv[0] = corner[2];
        v.uv[1] = corner[3];
        std::copy(color.begin(), color.end(), v.color);
        _vertices.push_back(v);
    }
}

void InterfacePainter::addText(const InterfaceText &text, const gfx::Mat4 &place, const InterfaceColor &color) {
    if (color[3] == 0 || !text.font)
        return;
    const std::vector<InterfaceText::Line> lines = text.lines();
    int y = text.firstTop(lines.size());
    for (const InterfaceText::Line &line : lines) {
        const int left = text.lineLeft(line);
        int x = left;
        for (const char16_t c : line.text) {
            if (c == u'\t') {
                x += text.tabWidth() - (x - left) % text.tabWidth();
                continue;
            }
            const Glyph *glyph = text.font->find(c);
            if (!glyph)
                continue;
            const int width = text.advance(*glyph);
            if (c != u' ') {
                if (!text.passesEdge() && text.boxWidth > 0 && x + width - text.spacing > text.boxWidth)
                    break;
                const auto across = [&](uint8_t by) { return float(x + int(float(by) * text.scaleX + 0.5f)); };
                const auto down = [&](uint8_t by) { return float(y + int(float(by) * text.scaleY + 0.5f)); };
                addQuad(fontPage(*text.font, glyph->page), place, color,
                        {across(glyph->left), down(glyph->top), across(glyph->right), down(glyph->bottom)},
                        {glyph->u0, glyph->v0, glyph->u1, glyph->v1});
            }
            x += width;
        }
        y += text.lineHeight() + text.leading;
    }
}

// The background unrolls to the right, a cursor flies over it, and the text
// opens downwards and fades in (0x507f70).
void InterfacePainter::addFlashyText(const InterfaceFlashyText &text, const gfx::Mat4 &place,
                                     const InterfaceColor &color) {
    using Phase = InterfaceFlashyText::Phase;
    InterfaceRect box = text.displayRect();
    const float textWidth = box.right - box.left;
    const float high = box.bottom - box.top;
    if (text.rightJustified && text.width > 0) {
        box.left -= float(text.width) - textWidth;
        box.right -= float(text.width) - textWidth;
    }
    const float done = text.progress();
    if (text.background && text.phase > Phase::kWaiting) {
        const float left = box.left + float(text.margins[0]);
        const float top = box.top + float(text.margins[1] - text.margins[3]);
        float wide = float(2 * text.margins[2] + text.tail) + (text.width > 0 ? float(text.width) : textWidth);
        const float end = float(2 * text.margins[3]) + high; // each end's a square
        if (text.phase == Phase::kGrowing)
            wide *= done;
        InterfaceColor back = color;
        if (hashName(text.middle) != hashName("headerbuttonmid") && text.style != InterfaceText::Style::kSelected)
            back = {150, 150, 150, color[3]};
        const auto piece = [&](const std::string &texture, float from, float to, bool upsideDown) {
            InterfaceRect part{0, 0, 1, 1};
            if (text.mirrored)
                std::swap(part.left, part.right);
            if (upsideDown)
                std::swap(part.top, part.bottom);
            if (const gfx::TextureId id = _assets.texture(texture, _file))
                addQuad(id, place, back, {from, top, to, top + end}, part);
        };
        piece(text.left, left, left + end, false);
        piece(text.middle, left + end, left + wide, false);
        piece(text.right, left + wide, left + wide + end, text.flipped);
    }
    if (text.phase == Phase::kCursor || text.phase == Phase::kMoving) {
        const float at = box.left + (text.phase == Phase::kMoving ? done * (box.right - box.left) : 0);
        if (const gfx::TextureId id = _assets.texture("cursor", _file))
            addQuad(id, place, color, {at, box.top, at + high, box.bottom}, {0, 0, 1, 1});
    }
    if (text.phase < Phase::kRevealing)
        return;
    gfx::Mat4 opened = place;
    if (text.phase == Phase::kRevealing) {
        for (size_t i = 0; i < 3; ++i)
            opened[4 + i] *= done;
        opened[13] += (1 - done) * 0.5f * high;
    }
    InterfaceColor own = text.textColor;
    if (!text.background && text.style == InterfaceText::Style::kSelected)
        own = {255, uint8_t(std::min(255.0f, float(color[3]) * 1.2f + 50)), 100, 255};
    if (text.phase == Phase::kFading)
        own = multiply(own, withAlpha({255, 255, 255, 255}, done));
    addText(text, opened, multiply(own, color));
}

void InterfacePainter::addImage(const InterfaceImage &image, const gfx::Mat4 &place, const InterfaceColor &color) {
    if (image.texture.empty() || color[3] == 0)
        return;
    const gfx::TextureId id =
        image.mask.empty() ? _assets.texture(image.texture, _file) : masked(image.texture, image.mask);
    if (id)
        addQuad(id, place, color, image.rect, image.part, image.turned);
}

gfx::TextureId InterfacePainter::fontPage(const Font &font, size_t page) {
    const auto [it, added] = _pages.try_emplace({&font, page}, 0);
    if (!added)
        return it->second;
    const CatalogEntry *entry = _catalog.find(tag("font"), font.name, _file);
    LoadedChunk loaded;
    Font read;
    Surface pixels;
    if (!entry || _catalog.load(*entry, loaded) || readFont(loaded.chunk(), read) || page >= read.pages.size())
        return 0;
    const TextureImage *image = bestImage(read.pages[page]);
    gfx::TextureParams params;
    params.clamp = true;
    params.mipmaps = false;
    if (image && !decodeTexture(*image, 0, 0, 0, pixels) &&
        _renderer.createTexture(pixels.w, pixels.h, pixels.pixels.data(), params, it->second))
        it->second = 0;
    return it->second;
}

Error InterfacePainter::decode(const std::string &name, Surface &out) const {
    const CatalogEntry *entry = _catalog.find(tag("tex_"), name, _file);
    if (!entry)
        return Error::fail("no texture " + name);
    LoadedChunk loaded;
    Texture read;
    if (Error err = _catalog.load(*entry, loaded))
        return err;
    if (Error err = readTexture(loaded.chunk(), read))
        return err;
    const TextureImage *image = bestImage(read);
    return image ? decodeTexture(*image, 0, 0, 0, out) : Error::fail("no format Reluva reads");
}

// The picture with its alpha times the mask's, as one texture.
gfx::TextureId InterfacePainter::masked(const std::string &texture, const std::string &mask) {
    const auto [it, added] = _masked.try_emplace({texture, mask}, 0);
    if (!added)
        return it->second;
    Surface picture;
    Surface shape;
    if (decode(texture, picture) || decode(mask, shape))
        return 0;
    Surface out;
    out.create(std::max(picture.w, shape.w), std::max(picture.h, shape.h), picture.format);
    for (int y = 0; y < out.h; ++y)
        for (int x = 0; x < out.w; ++x) {
            const uint8_t *from =
                picture.row(y * picture.h / out.h) + size_t(x) * size_t(picture.w) / size_t(out.w) * 4;
            const uint8_t *by = shape.row(y * shape.h / out.h) + size_t(x) * size_t(shape.w) / size_t(out.w) * 4;
            uint8_t *to = out.row(y) + size_t(x) * 4;
            std::copy_n(from, 3, to);
            to[3] = uint8_t(from[3] * by[3] / 255);
        }
    gfx::TextureParams params;
    params.clamp = true;
    if (_renderer.createTexture(out.w, out.h, out.pixels.data(), params, it->second))
        it->second = 0;
    return it->second;
}

void InterfacePainter::drawModel(const Run &run) {
    DrawnModel *model = run.model->model.empty() ? nullptr : _assets.model(run.model->model, _file);
    if (!model)
        return;
    // The parent's place, as seen from the eye, brought nearer: smaller, it's
    // drawn at the same place on the screen (0x615290).
    const float far = -interfaceDistance(_width);
    gfx::Mat4 place = run.place;
    for (size_t i = 0; i < 3; ++i)
        place[4 + i] = -place[4 + i];
    place[12] = _width / 2 + (place[12] - _width / 2) * run.model->depth;
    place[13] = _height / 2 + (place[13] - _height / 2) * run.model->depth;
    place[14] = -far + (place[14] + far) * run.model->depth;
    InterfaceModel turned;
    turned.rotate(0, run.model->turn, 0);
    for (size_t i = 0; i < 12; ++i)
        turned.matrix[i] *= run.model->scale;
    place = gfx::multiply(place, turned.matrix);
    Light light = _light;
    if (!run.model->lit) {
        light.ambientTop = light.ambientBottom = {1, 1, 1};
        light.sun = {};
    }
    const std::array<float, 4> tint{float(run.color[0]) / 255, float(run.color[1]) / 255, float(run.color[2]) / 255,
                                    float(run.color[3]) / 255};
    for (const Pass pass : {Pass::kOpaque, Pass::kTranslucent})
        _assets.draw(*model, place, model->rest, light, pass, tint);
}

Error InterfacePainter::end() {
    const size_t quads = _vertices.size() / kCorners;
    if (quads > _room || !_mesh) {
        if (_mesh)
            _renderer.destroyMesh(_mesh);
        _mesh = 0;
        _room = std::max(kLeastRoom, quads * 2);
        std::vector<uint32_t> indices;
        for (uint32_t i = 0; i < _room * kCorners; i += kCorners)
            indices.insert(indices.end(), {i, i + 1, i + 2, i, i + 2, i + 3});
        if (Error err = _renderer.createMesh(std::vector<gfx::Vertex>(_room * kCorners), indices, _mesh))
            return err;
    }
    _vertices.resize(_room * kCorners);
    if (Error err = _renderer.setMeshVertices(_mesh, _vertices))
        return err;
    _renderer.setView(interfaceView(_width, _height), {_width / 2, _height / 2, interfaceDistance(_width)});
    bool depthUsed = false;
    for (const Run &run : _runs) {
        if (run.model) {
            if (!std::exchange(depthUsed, true))
                _renderer.clearDepth();
            drawModel(run);
            continue;
        }
        gfx::DrawCall call;
        call.mesh = _mesh;
        call.firstIndex = run.first * 6;
        call.indexCount = run.count * 6;
        call.texture = run.texture;
        call.rgbSource = call.alphaSource = gfx::ColorSource::kVertex;
        call.state.src = gfx::Blend::kSrcAlpha;
        call.state.dst = gfx::Blend::kOneMinusSrcAlpha;
        call.state.depthTest = false;
        call.state.depthWrite = false;
        call.state.cull = gfx::Cull::kNone;
        _renderer.draw(call);
    }
    return Error::success();
}

} // namespace reluva::zero
