// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ishell/game/runtime.h"

#include "common/content_folders.h"
#include "common/fs.h"
#include "common/stream.h"
#include "engines/ishell/game/panorama.h"
#include "video/pict.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <utility>

namespace reluva::ishell {

namespace {

// How deep events may run events, as the original's own limit.
constexpr int kDeepest = 32;

ElementKind kindOf(const std::string &type) {
    static const std::pair<const char *, ElementKind> kKinds[] = {
        {"cImage", ElementKind::kImage},
        {"cField", ElementKind::kField},
        {"cMovie", ElementKind::kMovie},
        {"cSound", ElementKind::kMovie},
        {"cDocument", ElementKind::kDocument},
        {"cListMedia", ElementKind::kList},
        {"cItemListMedia", ElementKind::kListItem},
        {"cKR_TextFile", ElementKind::kTextFile},
        {"cASTable", ElementKind::kTable},
        {"cDiskChangeElement", ElementKind::kDiskChange},
        {"cVRElement", ElementKind::kPanorama},
    };
    for (const auto &[name, kind] : kKinds)
        if (type == name)
            return kind;
    return ElementKind::kBox;
}

// Whether it's shown from a file of its own.
bool isMedia(ElementKind kind) {
    return kind == ElementKind::kImage || kind == ElementKind::kMovie || kind == ElementKind::kDocument ||
           kind == ElementKind::kTextFile || kind == ElementKind::kTable || kind == ElementKind::kPanorama;
}

// The items of a list object a property holds.
const std::vector<Value> &listItems(const Object &object, const char *property) {
    static const std::vector<Value> kNone;
    const Value &list = object.get(property);
    return list.object ? list.object->get("Items").list : kNone;
}

bool isEditable(const Element &element) {
    return element.kind == ElementKind::kField && element.shown && element.object->flag("Editable", true);
}

std::string unescaped(const std::string &url) {
    std::string out;
    for (size_t n = 0; n < url.size(); n++) {
        if (url[n] == '%' && n + 2 < url.size() && std::isxdigit(uint8_t(url[n + 1])) &&
            std::isxdigit(uint8_t(url[n + 2]))) {
            out += char(std::strtol(url.substr(n + 1, 2).c_str(), nullptr, 16));
            n += 2;
        } else {
            out += url[n];
        }
    }
    return out;
}

// A document is found by its file's name alone, in capitals, as the archive names them.
std::string documentName(const std::string &url) {
    std::string name = unescaped(url);
    if (const size_t slash = name.rfind('/'); slash != std::string::npos)
        name.erase(0, slash + 1);
    for (char &c : name)
        c = char(std::toupper(uint8_t(c)));
    return name;
}

} // namespace

Runtime::~Runtime() {
    if (_root)
        terminate(*_root);
    if (_mixer)
        _mixer->stop(_ambientHandle);
}

Error Runtime::open(const std::filesystem::path &folder, const std::filesystem::path &saves,
                    std::vector<ContentFolderLayer> layers) {
    _folder = folder;
    _saves = saves;
    _layers = std::move(layers);
    _screen.create(kWidth, kHeight, PixelFormat::kRGBA32);
    return _db.open(folder / "Content");
}

void Runtime::start(const std::string &document) {
    _inCursor = "oArrowCursor";
    _outCursor = "oDontCursor";
    _busyCursor = "oBusyCursor";
    _cursor = _busyCursor;
    _now = _host.now();
    load(document);
}

void Runtime::browse(const std::string &url) {
    if (!_url.empty())
        _historic.push_back(_url);
    load(url);
}

void Runtime::report(const std::string &text) {
    _reports.push_back(text);
}

std::vector<std::string> Runtime::takeReports() {
    return std::exchange(_reports, {});
}

// Loading.

std::optional<std::filesystem::path> Runtime::findFile(const std::string &url, const std::string &option) const {
    const std::string name = unescaped(url);
    // Names are from the document's own folder, Content, or from the disc's, which holds it.
    if (option == "GetSiteURL" || option == "GetDiskURL")
        return find(name);
    if (auto file = find("Content/" + name))
        return file;
    return find(name);
}

void Runtime::setLetters(text::CodePage codePage, std::shared_ptr<ttf::Font> fallback) {
    _codePage = codePage;
    _fallback = std::move(fallback);
    for (auto &[which, font] : _fonts)
        font.setFallback(_fallback.get());
}

std::optional<std::filesystem::path> Runtime::find(const std::string &relative) const {
    auto found = findLayeredPath(_folder, _layers, relative);
    if (found && _found)
        _found(*found);
    return found;
}

std::shared_ptr<const Document> Runtime::readDocument(const std::string &url) {
    const std::string name = documentName(url);
    if (const auto it = _documents.find(name); it != _documents.end())
        return it->second;
    std::string text;
    auto document = std::make_shared<Document>();
    // The release keeps its documents in MEDIADB alone, so one loose in Content is a mod's, read in its place.
    if (const auto loose = find("Content/" + name)) {
        std::vector<uint8_t> bytes;
        if (!readFile(*loose, bytes)) {
            report(name + " can't be read");
            return nullptr;
        }
        text.assign(bytes.begin(), bytes.end());
    } else if (!_db.read(name, text)) {
        report("no document " + name);
        return nullptr;
    }
    if (Error err = parseDocument(text, *document)) {
        report(name + ": " + err.message);
        return nullptr;
    }
    if (!document->root) {
        report(name + ": no element to show");
        return nullptr;
    }
    _documents[name] = document;
    return document;
}

std::shared_ptr<const image::Image> Runtime::readPicture(const std::filesystem::path &file) {
    std::weak_ptr<const image::Image> &kept = _pictures[file.string()];
    if (auto picture = kept.lock())
        return picture;
    std::vector<uint8_t> data;
    auto picture = std::make_shared<image::Image>();
    if (!readFile(file, data)) {
        report(file.filename().string() + " can't be read");
        return nullptr;
    }
    if (Error err =
            pict::isPict(data) ? pict::decode(data, *picture, pict::Alpha::kKeep) : image::decode(data, *picture)) {
        report(file.filename().string() + ": " + err.message);
        return nullptr;
    }
    kept = picture;
    return picture;
}

void Runtime::load(const std::string &url) {
    _status = Status::kLoading;
    _mouseEnabled = false;
    _pendingRoot = url;
}

void Runtime::backRoot() {
    if (_historic.empty())
        return;
    const std::string url = _historic.back();
    _historic.pop_back();
    load(url);
}

Runtime::ElementPtr Runtime::build(const std::string &url) {
    const auto document = readDocument(url);
    if (!document)
        return nullptr;
    auto scope = std::make_shared<Scope>();
    scope->document = document;
    return create(document->root, scope, nullptr);
}

void Runtime::loadPending() {
    // What a document loads as it comes in is loaded with it, to a limit in case it's itself.
    for (int turn = 0; turn < kDeepest && (_pendingRoot || !_pendingDocuments.empty()); turn++) {
        if (_pendingRoot) {
            const std::string url = *std::exchange(_pendingRoot, std::nullopt);
            loadRoot(url);
            continue;
        }
        const ElementPtr element = _pendingDocuments.front().lock();
        _pendingDocuments.erase(_pendingDocuments.begin());
        if (element && element->alive && !element->url.empty() && element->children.empty())
            loadDocument(*element);
    }
}

void Runtime::loadRoot(const std::string &url) {
    ElementPtr root = build(url);
    if (!root)
        return;
    if (_root)
        terminate(*_root);
    _pendingDocuments.clear();
    _root = std::move(root);
    _url = documentName(url);
    wake(*_root);
    initialize(*_root);
    _dirty = true;
}

void Runtime::loadDocument(Element &element) {
    ElementPtr child = build(element.url);
    if (!child)
        return;
    child->parent = &element;
    element.children.push_back(child);
    wake(*child);
    initialize(*child);
    mediaReady(element);
}

Runtime::ElementPtr Runtime::create(const std::shared_ptr<const Object> &object, const std::shared_ptr<Scope> &scope,
                                    Element *parent) {
    auto element = std::make_shared<Element>();
    Element &e = *element;
    e.object = object;
    e.scope = scope;
    e.parent = parent;
    e.kind = kindOf(object->type);
    if (!object->name.empty())
        scope->elements.emplace_back(object->name, element);
    e.enabled = object->flag("Enabled", true);
    e.shown = object->flag("Shown", true);
    e.clipping = object->flag("Clipping", false);
    e.cursor = object->text("Cursor");
    e.x = object->number("X");
    e.y = object->number("Y");
    e.width = object->number("Width");
    e.height = object->number("Height");
    e.adjustX = object->text("AdjustX");
    e.adjustY = object->text("AdjustY");
    if (const Value &region = object->get("Region"); region.kind == Value::Kind::kData) {
        e.hasRegion = e.region.parse(region.data);
        if (!e.hasRegion)
            report(object->name + ": a region that can't be read");
    }
    const double scale = object->number("TimeScale", 1000);
    if (object->get("Duration").kind != Value::Kind::kNone && scale > 0)
        e.clock.duration = object->real("Duration") * 1000 / scale;
    e.clock.rate = object->number("Rate", 100);
    e.clock.looping = object->flag("Looping", false);
    e.url = object->text("URL");
    e.urlOption = object->text("URLOption", "GetRootURL");
    e.cell = object->number("CellIndex", 1);
    e.boxKind = object->text("Kind");
    e.text = object->text("Text");
    for (const Value &child : object->get("Elements").list) {
        const std::shared_ptr<const Object> its =
            child.object ? std::shared_ptr<const Object>(child.object) : scope->document->find(child.text);
        if (its)
            e.children.push_back(create(its, scope, &e));
        else
            report(object->name + ": no element " + child.text);
    }
    return element;
}

void Runtime::wake(Element &element) {
    element.alive = true;
    for (const ElementPtr &child : element.children)
        wake(*child);
}

void Runtime::initialize(Element &element) {
    element.status = ElementStatus::kReady;
    if (isMedia(element.kind)) {
        element.status = ElementStatus::kNone;
        loadMedia(element);
    }
    const std::vector<ElementPtr> children = element.children;
    for (const ElementPtr &child : children)
        initialize(*child);
}

void Runtime::mediaReady(Element &element) {
    element.status = ElementStatus::kReady;
    if (_status == Status::kOffscreen || _status == Status::kOnscreen)
        _status = Status::kReady;
    execute(element, "cLoadedEvent");
}

void Runtime::loadMedia(Element &element) {
    if (element.url.empty()) {
        const std::weak_ptr<Element> kept = element.weak_from_this();
        _delayed.emplace_back([this, kept] {
            const ElementPtr e = kept.lock();
            if (e && e->alive && e->url.empty())
                execute(*e, "cNotLoadedEvent");
        });
        return;
    }
    if (element.kind == ElementKind::kDocument) {
        // One inside itself would never end.
        for (const Element *outer = element.parent; outer; outer = outer->parent)
            if (outer->kind == ElementKind::kDocument && documentName(outer->url) == documentName(element.url))
                return;
        if (documentName(element.url) != _url)
            _pendingDocuments.push_back(element.weak_from_this());
        return;
    }
    const auto file = element.kind == ElementKind::kTable && !_saves.empty() &&
                              std::filesystem::exists(_saves / std::filesystem::path(element.url).filename())
                          ? _saves / std::filesystem::path(element.url).filename()
                          : findFile(element.url, element.urlOption);
    if (!file) {
        report("no file " + element.url);
        return;
    }
    switch (element.kind) {
    case ElementKind::kImage:
        element.picture = readPicture(*file);
        if (!element.picture)
            return;
        break;
    case ElementKind::kMovie: {
        auto clip = std::make_unique<Clip>();
        if (Error err = clip->open(*file)) {
            report(element.url + ": " + err.message);
            return;
        }
        element.clip = std::move(clip);
        element.clock.duration = element.clip->duration();
        element.clock.goTo(0, now());
        element.lastTime = 0;
        element.shownFrame = -1;
        break;
    }
    case ElementKind::kTextFile:
        break;
    case ElementKind::kTable: {
        std::vector<uint8_t> data;
        if (!readFile(*file, data) || !element.table.parse(std::string(data.begin(), data.end()))) {
            report(element.url + ": not a table");
            return;
        }
        break;
    }
    case ElementKind::kPanorama: {
        auto panorama = std::make_shared<Panorama>();
        if (Error err = panorama->open(*file, element.object->number("CurrentNode", Panorama::kDefaultNode))) {
            report(element.url + ": " + err.message);
            return;
        }
        element.panorama = std::move(panorama);
        break;
    }
    default:
        break;
    }
    mediaReady(element);
    if (element.panorama)
        changeNode(element, kEntering);
}

void Runtime::terminate(Element &element) {
    const std::vector<ElementPtr> children = element.children;
    for (const ElementPtr &child : children)
        terminate(*child);
    element.clock.run(false, now());
    stopSound(element);
    element.alive = false;
    element.status = ElementStatus::kNone;
    if (element.kind == ElementKind::kDocument)
        element.children.clear();
    const auto drop = [&](std::weak_ptr<Element> &held) {
        if (held.lock().get() == &element)
            held.reset();
    };
    drop(_mouseElement);
    drop(_cursorElement);
    drop(_keyElement);
    invalidate();
}

void Runtime::setUrl(Element &element, const std::string &url, const std::string &option) {
    if (element.kind == ElementKind::kDocument) {
        setDocumentUrl(element, url, option);
        return;
    }
    if (!isMedia(element.kind))
        return;
    const ElementPtr kept = element.shared_from_this();
    // Taken out and put back, as the original does it: it, and what's in it, come on as if new.
    terminate(element);
    element.url = url;
    element.urlOption = option;
    element.picture.reset();
    element.clip.reset();
    element.panorama.reset();
    element.file = {};
    element.table = {};
    if (element.kind == ElementKind::kMovie)
        element.clock.duration = -1;
    wake(element);
    initialize(element);
}

void Runtime::setDocumentUrl(Element &element, const std::string &url, const std::string &option) {
    const ElementPtr kept = element.shared_from_this();
    if (!element.url.empty() && !element.children.empty())
        element.backUrls.push_back(element.url);
    terminate(element);
    element.url = url;
    element.urlOption = option;
    wake(element);
    initialize(element);
}

void Runtime::backDocument(Element &element) {
    if (element.backUrls.empty())
        return;
    const std::string url = element.backUrls.back();
    element.backUrls.pop_back();
    const ElementPtr kept = element.shared_from_this();
    terminate(element);
    element.url = url;
    wake(element);
    initialize(element);
}

// The loop.

void Runtime::idle() {
    _now = _host.now();
    loadPending();
    for (const auto &run : std::exchange(_delayed, {}))
        run();
    if (_root) {
        std::vector<ElementPtr> clocks;
        collectClocks(_root, clocks);
        // The one added last comes first.
        for (auto it = clocks.rbegin(); it != clocks.rend(); ++it)
            if ((*it)->alive)
                stepClock(*it);
    }
    holdMouse();
    if (_ambientRunning && _mixer && !_mixer->isPlaying(_ambientHandle)) {
        _ambientRunning = false;
        _ambientAt = 0;
        _cookies.set("AmbientRunning", "0");
        broadcastToken(_root, "AmbientFinished");
    }
    refresh();
}

void Runtime::refresh() {
    if (_status == Status::kLoading && !_pendingRoot)
        _status = Status::kReady;
    if (_status == Status::kReady && _root) {
        _status = Status::kOffscreen;
        adjust(*_root, _root->width, _root->height);
        beforeDisplay(_root);
        invalidate();
    }
    const bool shown = _status == Status::kOffscreen || _status == Status::kOnscreen;
    // One still to be loaded would leave a hole for a moment.
    if (shown && _pendingDocuments.empty())
        showScreen();
    if (_status == Status::kOffscreen && _root) {
        _mouseEnabled = true;
        _status = Status::kOnscreen;
        afterDisplay(_root);
        if (_keyElement.expired())
            giveNextKeys(nullptr);
    }
}

void Runtime::beforeDisplay(const ElementPtr &element) {
    if (element->status == ElementStatus::kReady) {
        element->status = ElementStatus::kOffscreen;
        execute(*element, "cOffscreenEvent");
        invalidate();
    }
    const std::vector<ElementPtr> children = element->children;
    for (const ElementPtr &child : children)
        if (child->alive)
            beforeDisplay(child);
}

void Runtime::afterDisplay(const ElementPtr &element) {
    if (element->status == ElementStatus::kOffscreen) {
        element->status = ElementStatus::kOnscreen;
        execute(*element, "cOnscreenEvent");
    }
    const std::vector<ElementPtr> children = element->children;
    for (const ElementPtr &child : children)
        if (child->alive)
            afterDisplay(child);
}

// Clocks and sound.

void Runtime::collectClocks(const ElementPtr &element, std::vector<ElementPtr> &out) const {
    if (element->clock.running || element->panorama)
        out.push_back(element);
    for (const ElementPtr &child : element->children)
        collectClocks(child, out);
}

void Runtime::startSound(Element &element) {
    if (!_mixer || !element.clip || !element.clip->sound() || element.clock.rate <= 0)
        return;
    const auto sound = element.clip->sound();
    element.sound = _mixer->play(sound, audio::SoundType::kEffects);
    if (element.clock.rate != 100)
        _mixer->setRate(element.sound, element.clock.rate / 100);
    if (const double time = element.clock.at(now()); time > 0)
        _mixer->seek(element.sound, time * sound->rate / 1000);
}

void Runtime::stopSound(Element &element) {
    if (_mixer && element.sound != audio::kNoSound)
        _mixer->stop(element.sound);
    element.sound = audio::kNoSound;
}

void Runtime::runClock(Element &element, bool on) {
    if (element.clock.running == on)
        return;
    element.clock.run(on, now());
    element.lastTime = element.clock.at(now());
    stopSound(element);
    if (element.clock.running)
        startSound(element);
}

void Runtime::goTo(Element &element, double time) {
    element.clock.goTo(time, now());
    element.lastTime = element.clock.at(now());
    if (element.clock.running) {
        stopSound(element);
        startSound(element);
    }
    invalidate();
}

void Runtime::stepClock(const ElementPtr &element) {
    Element &e = *element;
    if (e.panorama) {
        if (e.panorama->idle(now())) {
            updateCursor(); // a hot spot may have come under it
            invalidate();
        }
        return;
    }
    if (!e.clock.running)
        return;
    const double before = e.lastTime;
    const double time = e.clock.at(now());
    e.lastTime = time;
    if (e.clip && e.clip->frameAt(time) != e.shownFrame)
        invalidate();
    for (const Value &event : e.object->get("Events").list) {
        if (!event.object || event.object->type != "cTimeEvent" || event.object->flag("Commented"))
            continue;
        const double at = event.object->real("Time") * 1000 / std::max(event.object->number("TimeScale", 1000), 1);
        if (e.clock.rate >= 0 ? before < at && at <= time : time <= at && at < before)
            runCommands(e, event.object->get("Commands").list, {});
    }
    if (e.alive && e.clock.running && (e.clock.rate >= 0 ? time >= e.clock.duration : time <= 0))
        finished(element);
}

void Runtime::finished(const ElementPtr &element) {
    runClock(*element, false);
    if (element->clock.looping && element->clock.duration > 0) {
        goTo(*element, element->clock.rate >= 0 ? 0 : element->clock.duration);
        runClock(*element, true);
        return;
    }
    execute(*element, "cFinishedEvent");
}

// The mouse and the keys.

void Runtime::origin(const Element &element, int &x, int &y) const {
    x = 0;
    y = 0;
    for (const Element *e = &element; e; e = e->parent) {
        x += e->x;
        y += e->y;
    }
}

bool Runtime::hitSelf(const Element &element, int x, int y) const {
    const bool shown = element.status == ElementStatus::kOffscreen || element.status == ElementStatus::kOnscreen;
    if (!shown)
        return false;
    if (element.hasRegion)
        return element.region.contains(x, y);
    return x >= 0 && y >= 0 && x < element.width && y < element.height;
}

bool Runtime::hit(Element &element, int x, int y, int originX, int originY) {
    const int left = originX + element.x;
    const int top = originY + element.y;
    if (element.clipping && !hitSelf(element, x - left, y - top))
        return false;
    // Being hidden keeps the mouse from what's in it, but not from itself: a menu's choices, shown while pointed at.
    if (element.shown)
        for (auto it = element.children.rbegin(); it != element.children.rend(); ++it)
            if (hit(**it, x, y, left, top))
                return true;
    if (!element.enabled || !hitSelf(element, x - left, y - top))
        return false;
    _mouseElement = element.weak_from_this();
    return true;
}

void Runtime::updateCursor() {
    const ElementPtr under = _cursorElement.lock();
    std::string cursor = _outCursor;
    if (_status == Status::kLoading)
        cursor = _busyCursor;
    else if (under)
        cursor = under->cursor.empty() ? _inCursor : under->cursor;
    if (under && under->panorama && _status != Status::kLoading)
        cursor = under->panorama->pointer();
    _cursor = cursor;
}

void Runtime::mouseOver(int x, int y) {
    _mouseX = x;
    _mouseY = y;
    if (_mouseEnabled && _root) {
        _mouseElement.reset();
        hit(*_root, x, y, 0, 0);
        const ElementPtr over = _mouseElement.lock();
        const ElementPtr was = _cursorElement.lock();
        _mouseElement.reset();
        if (over != was) {
            if (was && was->enabled)
                execute(*was, "cMouseLeaveEvent", {x, y, {}});
            _cursorElement = over;
            if (over && over->alive)
                execute(*over, "cMouseEnterEvent", {x, y, {}});
        }
        if (over && over->panorama)
            pointInPanorama(*over, x, y);
    }
    updateCursor();
}

void Runtime::mouseDown(int x, int y) {
    _heldAt = now();
    _mouseX = x;
    _mouseY = y;
    if (_mouseEnabled && _root) {
        _mouseElement.reset();
        hit(*_root, x, y, 0, 0);
        if (const ElementPtr pressed = _mouseElement.lock()) {
            pressed->mouseInside = true;
            if (isEditable(*pressed)) {
                giveKeys(pressed);
                _textSelected = false; // the press puts the cursor in the text
            }
            if (pressed->panorama)
                pressPanorama(*pressed, x, y);
            else
                execute(*pressed, "cMouseDownEvent", {x, y, {}});
        }
    }
    refresh();
}

void Runtime::mouseDragged(int x, int y) {
    _heldAt = now();
    _mouseX = x;
    _mouseY = y;
    const ElementPtr pressed = _mouseElement.lock();
    if (pressed && pressed->enabled && pressed->panorama) {
        int left = 0;
        int top = 0;
        origin(*pressed, left, top);
        pressed->panorama->drag(x - left, y - top);
        updateCursor();
    } else if (pressed && pressed->enabled) {
        int left = 0;
        int top = 0;
        origin(*pressed, left, top);
        const bool inside = hit(*pressed, x, y, left - pressed->x, top - pressed->y);
        _mouseElement = pressed;
        if (inside != pressed->mouseInside) {
            pressed->mouseInside = inside;
            execute(*pressed, "cMouseMovedEvent", {x, y, inside});
        }
        if (pressed->alive)
            execute(*pressed, "cMouseMovedEvent", {x, y, {}});
    }
    refresh();
}

void Runtime::holdMouse() {
    // The original's is each turn of its loop, as fast as the computer.
    constexpr double kTurnMs = 30;
    const ElementPtr pressed = _mouseElement.lock();
    if (!pressed || !pressed->enabled || now() - _heldAt < kTurnMs)
        return;
    _heldAt = now();
    execute(*pressed, "cMouseIdleEvent", {_mouseX, _mouseY, pressed->mouseInside});
}

void Runtime::mouseUp(int x, int y) {
    _mouseX = x;
    _mouseY = y;
    const ElementPtr pressed = _mouseElement.lock();
    if (pressed && pressed->panorama)
        pressed->panorama->release();
    updateCursor();
    if (pressed && pressed->enabled && pressed->panorama) {
        const int node = pressed->panorama->node();
        const int spot = pressed->panorama->hotSpot();
        const bool clicked = pressed->panorama->clicked(now());
        executeNode(*pressed, spot, ofType("cMouseUpEvent"), {x, y, {}});
        // The way into the cone has a script that only changes the sound.
        if (clicked && pressed->panorama && pressed->panorama->node() == node)
            followLink(*pressed, spot);
    } else if (pressed && pressed->enabled) {
        execute(*pressed, "cMouseUpEvent", {x, y, pressed->mouseInside});
        pressed->mouseInside = false;
    }
    _mouseElement.reset();
    refresh();
}

void Runtime::giveKeys(const ElementPtr &element) {
    if (_keyElement.lock() == element)
        return;
    _keyElement = element;
    _textSelected = element && isEditable(*element);
    invalidate();
}

void Runtime::giveNextKeys(const Element *after) {
    ElementPtr first;
    ElementPtr next;
    bool passed = false;
    const std::function<void(const ElementPtr &)> each = [&](const ElementPtr &element) {
        if (!element->shown)
            return;
        if (isEditable(*element)) {
            if (!first)
                first = element;
            if (passed && !next)
                next = element;
        }
        passed = passed || element.get() == after;
        for (const ElementPtr &child : element->children)
            each(child);
    };
    if (_root)
        each(_root);
    giveKeys(next ? next : first ? first : _root);
}

void Runtime::keysToShown(const ElementPtr &element) {
    for (const Element *e = element.get(); e; e = e->parent)
        if (!e->shown)
            return;
    if (isEditable(*element))
        giveKeys(element);
    for (const ElementPtr &child : element->children)
        keysToShown(child);
}

bool Runtime::typing() const {
    const ElementPtr element = _keyElement.lock();
    return element && isEditable(*element);
}

void Runtime::zoom(int direction) {
    const std::function<void(const ElementPtr &)> each = [&](const ElementPtr &element) {
        if (element->panorama)
            element->panorama->zoom(element->shown && element->enabled ? direction : 0);
        for (const ElementPtr &child : element->children)
            each(child);
    };
    if (_root)
        each(_root);
}

void Runtime::keyDown(char key) {
    constexpr char kReturn = 13;
    constexpr char kEscape = 27;
    constexpr char kBackspace = 8;
    const auto matches = [&](const Object &event) {
        if (event.type != "cKeyboardEvent")
            return false;
        const std::string test = event.text("Test", "Equal");
        if (test == "IsEscape")
            return key == kEscape;
        if (test == "IsReturn")
            return key == kReturn;
        const std::string value = event.text("Value", "k");
        return test == "Equal" && !value.empty() && value[0] == key;
    };
    // To the element given the keys, then outwards until one has a use for it.
    for (ElementPtr e = _keyElement.lock(); e && e->alive;
         e = e->parent ? e->parent->shared_from_this() : ElementPtr()) {
        // Typed into a field, a key is still one its events, and those around it, hear of.
        if (isEditable(*e)) {
            if (_textSelected && (key == kBackspace || uint8_t(key) >= ' '))
                e->text.clear();
            else if (key == kBackspace && !e->text.empty())
                e->text.pop_back();
            if (uint8_t(key) >= ' ')
                e->text += key;
            _textSelected = false;
            invalidate();
        }
        if (execute(*e, matches, {_mouseX, _mouseY, {}}))
            break;
    }
    refresh();
}

// Events.

bool Runtime::execute(Element &element, const Match &match, const Args &args) {
    return execute(element, element.object->get("Events").list, match, args);
}

bool Runtime::execute(Element &element, const std::vector<Value> &events, const Match &match, const Args &args) {
    if (_depth >= kDeepest) {
        report("events running events without end, from " + element.object->name);
        return false;
    }
    const ElementPtr kept = element.shared_from_this();
    // The first that answers is the only one run.
    for (const Value &event : events) {
        if (!event.object || !match(*event.object))
            continue;
        if (!event.object->flag("Commented")) {
            _depth++;
            runCommands(element, event.object->get("Commands").list, args);
            _depth--;
        }
        return true;
    }
    return false;
}

bool Runtime::execute(Element &element, const char *type) {
    return execute(element, type, Args());
}

bool Runtime::execute(Element &element, const char *type, const Args &args) {
    return execute(
        element,
        [&](const Object &event) {
            if (event.type != type)
                return false;
            // Some are only for a button let go over the element, or away from it.
            return event.get("Flag").kind == Value::Kind::kNone || event.flag("Flag") == args.inside;
        },
        args);
}

Runtime::Match Runtime::ofType(const char *type) {
    return [type](const Object &event) { return event.type == type; };
}

void Runtime::changeNode(Element &element, int action) {
    const Match match = [action](const Object &event) {
        return event.type == "cVRToChangeEvent" && event.number("Action", kEntering) == action;
    };
    // The node's own event, else the element's.
    if (!executeNode(element, 0, match, {}))
        execute(element, match, {});
}

bool Runtime::executeNode(Element &element, int hotSpot, const Match &match, const Args &args) {
    const int node = element.panorama->node();
    for (const Value &item : listItems(*element.object, "NodeList")) {
        if (!item.object || item.object->number("NodeID") != node)
            continue;
        if (hotSpot)
            for (const Value &spot : listItems(*item.object, "HotSpots"))
                if (spot.object && spot.object->number("HSID") == hotSpot && spot.object->flag("HSEnabled", true) &&
                    execute(element, spot.object->get("Events").list, match, args))
                    return true;
        // The node's own are for what isn't on a hot spot, or on one with none of its own if it takes those.
        if ((!hotSpot || item.object->flag("HandleOrphan")) &&
            execute(element, item.object->get("Events").list, match, args))
            return true;
        break;
    }
    return false;
}

void Runtime::followLink(Element &element, int hotSpot) {
    const SceneHotSpot *spot = element.panorama->findHotSpot(hotSpot);
    if (!spot || !spot->toNode)
        return;
    const SceneHotSpot link = *spot;
    goToNode(element, link.toNode, [&](Panorama &panorama) {
        if (link.toFov)
            panorama.setAngle(2, double(*link.toFov), false);
        if (link.toTilt)
            panorama.setAngle(1, double(*link.toTilt), false);
        if (link.toPan)
            panorama.setAngle(0, double(*link.toPan), false);
    });
}

void Runtime::goToNode(Element &element, int node, const std::function<void(Panorama &)> &arrive) {
    if (!element.panorama->hasNode(node)) {
        report("no node " + std::to_string(node));
        return;
    }
    changeNode(element, kLeaving);
    if (!element.panorama)
        return;
    if (Error err = element.panorama->goToNode(node))
        report("node " + std::to_string(node) + ": " + err.message);
    if (arrive)
        arrive(*element.panorama);
    changeNode(element, kEntering);
    invalidate();
}

void Runtime::pointInPanorama(Element &element, int x, int y) {
    int left = 0;
    int top = 0;
    origin(element, left, top);
    Panorama &panorama = *element.panorama;
    const int spot = panorama.hotSpotAt(x - left, y - top);
    const int was = panorama.hotSpot();
    if (spot == was)
        return;
    if (was)
        executeNode(element, was, ofType("cMouseLeaveEvent"), {x, y, {}});
    panorama.setHotSpot(spot);
    if (spot && element.alive)
        executeNode(element, spot, ofType("cMouseEnterEvent"), {x, y, {}});
}

void Runtime::pressPanorama(Element &element, int x, int y) {
    const std::shared_ptr<Panorama> panorama = element.panorama;
    pointInPanorama(element, x, y);
    executeNode(element, panorama->hotSpot(), ofType("cMouseDownEvent"), {x, y, {}});
    int left = 0;
    int top = 0;
    origin(element, left, top);
    panorama->press(x - left, y - top, now());
}

bool Runtime::executeToken(Element &element, const std::string &name) {
    return execute(
        element, [&](const Object &event) { return event.type == "cTokenEvent" && event.text("MessageData") == name; },
        {});
}

void Runtime::broadcast(const ElementPtr &element, const std::function<void(Element &)> &each) {
    if (!element || !element->alive)
        return;
    each(*element);
    const std::vector<ElementPtr> children = element->children;
    for (const ElementPtr &child : children)
        broadcast(child, each);
}

void Runtime::broadcastToken(const ElementPtr &element, const std::string &name) {
    broadcast(element, [&](Element &e) { executeToken(e, name); });
}

Runtime::ElementPtr Runtime::target(Element &element, const Object &command, std::string_view property) const {
    const std::string name = command.text(property, "oTargetSelf");
    if (name == "oTargetSelf")
        return element.shared_from_this();
    for (const auto &[its, held] : element.scope->elements)
        if (its == name)
            return held.lock();
    return nullptr;
}

} // namespace reluva::ishell
