// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/content_folder_layer.h"
#include "common/text.h"
#include "common/types.h"
#include "engines/ishell/formats/media_db.h"
#include "engines/ishell/game/cookies.h"
#include "engines/ishell/game/element.h"
#include "graphics/draw.h"
#include "graphics/standard_fonts.h"
#include "graphics/truetype.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::ishell {

/** What the runtime needs of the machine: a screen, a clock, and to wait, as a script or an effect does. */
class Host {
public:
    virtual ~Host() = default;
    /** Shows the runtime's picture. */
    virtual void present(const Surface &screen) = 0;
    /** Milliseconds, never going back. */
    virtual double now() = 0;
    /** Waits, keeping the window alive; what the player does meanwhile is dropped. */
    virtual void wait(int milliseconds) = 0;
    /** Whether the player has asked to leave, so nothing waits any longer. */
    virtual bool leaving() = 0;
};

/**
 * Runs an iShell title (docs/engines/ishell/games/crystalkey/systems/runtime.md):
 * loads its documents, shows their elements, and runs the commands their
 * events have. The engine gives it the mouse and the keys and calls idle()
 * over and over.
 */
class Runtime {
public:
    /** The mouse and the event an element's commands were started by. */
    struct Args {
        int x = 0;
        int y = 0;
        std::optional<bool> inside; ///< For a mouse button let go: whether it was over the element.
    };

    static constexpr int kWidth = 640;
    static constexpr int kHeight = 480;

    /** Runs nothing until open() and start(); `host` must outlive it. */
    explicit Runtime(Host &host) : _host(host) {}
    ~Runtime();
    Runtime(const Runtime &) = delete;
    Runtime &operator=(const Runtime &) = delete;

    /**
     * The game's folder, before start(), with a mod profile's `layers` over
     * it, the highest last; its saved games are kept in `saves` when it has
     * one.
     */
    Error open(const std::filesystem::path &folder, const std::filesystem::path &saves = {},
               std::vector<ContentFolderLayer> layers = {});
    /** A file by its name from the game's folder (`Content/...`), the layers' first, any case. */
    std::optional<std::filesystem::path> find(const std::string &relative) const;
    /**
     * The code page the documents' and saved games' bytes are letters of
     * (Windows-1252 until told, the English release's), and a translation's
     * TrueType font for the letters the built-in faces lack; null for none.
     */
    void setLetters(text::CodePage codePage, std::shared_ptr<ttf::Font> fallback);
    /** The code page the documents' bytes are letters of. */
    text::CodePage codePage() const { return _codePage; }
    /** Calls `found` with each file find() finds from now on, for the tools to see what a run reads. */
    void watch(std::function<void(const std::filesystem::path &)> found) { _found = std::move(found); }
    /** Sound goes to it; null for none. */
    void setMixer(audio::Mixer *mixer) { _mixer = mixer; }
    /** Loads the document a title begins with. */
    void start(const std::string &document);
    /** Goes to another document, as a script's cBrowseCommand would, and sends every element a message. */
    ///@{
    void browse(const std::string &url);
    void sendToken(const std::string &name) { broadcastToken(_root, name); }
    ///@}

    /** One turn of its loop: loads what was asked for, moves its clocks on, and shows what changed. */
    void idle();
    /** The mouse, in the screen's pixels: moved without a button, and its button. */
    ///@{
    void mouseOver(int x, int y);
    void mouseDown(int x, int y);
    void mouseDragged(int x, int y);
    void mouseUp(int x, int y);
    ///@}
    /** A key struck, or a character typed: the keys that aren't one are Escape, Return and Backspace, as in ASCII. */
    void keyDown(char key);

    /** Whether a field has the keys. */
    bool typing() const;
    /** Zooms the panorama shown in (1) or out (-1) until told to stop (0). */
    void zoom(int direction);

    /** Whether a script has ended the title. */
    bool ended() const { return _ended; }
    /** The pointer's name now ("oArrowCursor"), and whether it's shown. */
    ///@{
    const std::string &cursor() const { return _cursor; }
    bool cursorShown() const { return _cursorShown; }
    /** The element the mouse is over; null for none. */
    std::shared_ptr<Element> underMouse() const { return _cursorElement.lock(); }
    ///@}

    /** For tools and tests: what it holds, and what it has reported since the last time. */
    ///@{
    Cookies &cookies() { return _cookies; }
    const Element *root() const { return _root.get(); }
    const std::string &document() const { return _url; }
    const Surface &screen() const { return _screen; }
    std::vector<std::string> takeReports();
    ///@}
    /** Each command run, by its class, for a tool's trace. */
    void setTrace(std::function<void(const Element &, const Object &)> trace) { _trace = std::move(trace); }

private:
    using ElementPtr = std::shared_ptr<Element>;
    using Match = std::function<bool(const Object &)>;
    using Handler = void (Runtime::*)(Element &, const Object &, const Args &);

    enum class Status { kEmpty, kLoading, kReady, kOffscreen, kOnscreen };

    // What cVRToChangeEvent tells of, by its Action.
    static constexpr int kEntering = 1;
    static constexpr int kLeaving = 2;

    // Loading.
    void load(const std::string &url);
    void loadPending();
    void loadRoot(const std::string &url);
    ElementPtr build(const std::string &url);
    ElementPtr create(const std::shared_ptr<const Object> &object, const std::shared_ptr<Scope> &scope,
                      Element *parent);
    // All of an element's own before any is initialized, as one's load may send the later ones tokens.
    void wake(Element &element);
    void initialize(Element &element);
    void loadMedia(Element &element);
    void loadDocument(Element &element);
    void mediaReady(Element &element);
    void terminate(Element &element);
    void setUrl(Element &element, const std::string &url, const std::string &option);
    void setDocumentUrl(Element &element, const std::string &url, const std::string &option);
    void backDocument(Element &element);
    void backRoot();
    void markReady(Element &element);
    std::shared_ptr<const Document> readDocument(const std::string &url);
    std::optional<std::filesystem::path> findFile(const std::string &url, const std::string &option) const;
    std::shared_ptr<const image::Image> readPicture(const std::filesystem::path &file);

    // Showing.
    void refresh();
    void adjust(Element &element, int parentWidth, int parentHeight);
    void dataSize(const Element &element, int &width, int &height) const;
    void beforeDisplay(const ElementPtr &element);
    void afterDisplay(const ElementPtr &element);
    void draw(Surface &out);
    void drawElement(Element &element, Surface &out, int originX, int originY, Rect clip);
    void showScreen();
    void dissolve(const Surface &from, const Surface &to);
    ttf::Font &font(ttf::StandardFont which);
    static double filterBrightness(const Value &description);

    // Clocks, sound.
    double now() const { return _now; }
    void collectClocks(const ElementPtr &element, std::vector<ElementPtr> &out) const;
    void runClock(Element &element, bool on);
    void goTo(Element &element, double time);
    void stepClock(const ElementPtr &element);
    void finished(const ElementPtr &element);
    void startSound(Element &element);
    void stopSound(Element &element);

    // The mouse and events.
    bool hit(Element &element, int x, int y, int originX, int originY);
    bool hitSelf(const Element &element, int x, int y) const;
    void origin(const Element &element, int &x, int &y) const;
    void updateCursor();
    void holdMouse();
    void giveKeys(const ElementPtr &element);
    // To the next field that can be typed into, or the first; the root when there is none.
    void giveNextKeys(const Element *after);
    // To a field that can be typed into and has just been shown, itself or in the element shown.
    void keysToShown(const ElementPtr &element);
    bool execute(Element &element, const Match &match, const Args &args);
    bool execute(Element &element, const char *type);
    bool execute(Element &element, const char *type, const Args &args);
    bool execute(Element &element, const std::vector<Value> &events, const Match &match, const Args &args);
    static Match ofType(const char *type);
    bool executeNode(Element &element, int hotSpot, const Match &match, const Args &args);
    void changeNode(Element &element, int action);
    void followLink(Element &element, int hotSpot);
    void goToNode(Element &element, int node, const std::function<void(Panorama &)> &arrive = {});
    void pointInPanorama(Element &element, int x, int y);
    void pressPanorama(Element &element, int x, int y);
    bool executeToken(Element &element, const std::string &name);
    void broadcast(const ElementPtr &element, const std::function<void(Element &)> &each);
    void broadcastToken(const ElementPtr &element, const std::string &name);
    void runCommands(Element &element, const std::vector<Value> &commands, const Args &args);
    void runCommand(Element &element, const Object &command, const Args &args);
    void invalidate() { _dirty = true; }
    void report(const std::string &text);
    ElementPtr target(Element &element, const Object &command, std::string_view property = "Target") const;

    // Commands (commands.cpp, scripts.cpp).
    static const std::map<std::string, Handler, std::less<>> &handlers();
    bool testCookie(const Object &command);
    std::string valueText(const Object &command);
    void doCookie(Element &element, const Object &command, const Args &args);
    void repeat(Element &element, const Object &command, const Args &args);
    void token(Element &element, const Object &command, const Args &args);
    void showCommand(Element &element, const Object &command, const Args &args);
    void enableCommand(Element &element, const Object &command, const Args &args);
    void runClockCommand(Element &element, const Object &command, const Args &args);
    void setTime(Element &element, const Object &command, const Args &args);
    void setRate(Element &element, const Object &command, const Args &args);
    void browse(Element &element, const Object &command, const Args &args);
    void back(Element &element, const Object &command, const Args &args);
    void switchUrl(Element &element, const Object &command, const Args &args);
    void switchPlus(Element &element, const Object &command, const Args &args);
    void urlVariable(Element &element, const Object &command, const Args &args);
    void urlCompute(Element &element, const Object &command, const Args &args);
    void setCursors(Element &element, const Object &command, const Args &args);
    void setElementCursor(Element &element, const Object &command, const Args &args);
    void setBox(Element &element, const Object &command, const Args &args);
    void setFlipbook(Element &element, const Object &command, const Args &args);
    void fieldText(Element &element, const Object &command, const Args &args);
    void fieldCookie(Element &element, const Object &command, const Args &args);
    void timeCookie(Element &element, const Object &command, const Args &args);
    void mouseCookie(Element &element, const Object &command, const Args &args);
    void positionCookie(Element &element, const Object &command, const Args &args);
    void propertyCookie(Element &element, const Object &command, const Args &args);
    void mouseCommand(Element &element, const Object &command, const Args &args);
    void focus(Element &element, const Object &command, const Args &args);
    void effect(Element &element, const Object &command, const Args &args);
    void refreshCommand(Element &element, const Object &command, const Args &args);
    void pause(Element &element, const Object &command, const Args &args);
    void quit(Element &element, const Object &command, const Args &args);
    void ambientSwitch(Element &element, const Object &command, const Args &args);
    void ambientRun(Element &element, const Object &command, const Args &args);
    void ambientVolume(Element &element, const Object &command, const Args &args);
    void diskChange(Element &element, const Object &command, const Args &args);
    void nothing(Element &element, const Object &command, const Args &args);
    void listItem(Element &element, const Object &command, const Args &args);
    void collection(Element &element, const Object &command, const Args &args);
    void script(Element &element, const Object &command, const Args &args);
    void tableRow(Element &element, const Object &command, const Args &args);
    void tableFile(Element &element, const Object &command, const Args &args);
    void rowDone(Element &table, const std::string &mode);
    void getVr(Element &element, const Object &command, const Args &args);
    void setVr(Element &element, const Object &command, const Args &args);
    void swingVr(Element &element, const Object &command, const Args &args);

    Host &_host;
    audio::Mixer *_mixer = nullptr;
    MediaDb _db;
    std::filesystem::path _folder;
    std::vector<ContentFolderLayer> _layers; // the lowest first
    std::function<void(const std::filesystem::path &)> _found;
    std::filesystem::path _saves;
    std::map<std::string, std::shared_ptr<const Document>> _documents;
    std::map<std::string, std::weak_ptr<const image::Image>> _pictures;
    Cookies _cookies;

    Status _status = Status::kEmpty;
    std::string _url; // the root document's
    std::vector<std::string> _historic;
    std::shared_ptr<Element> _root;
    std::optional<std::string> _pendingRoot;
    std::vector<std::weak_ptr<Element>> _pendingDocuments;
    std::vector<std::function<void()>> _delayed; // run once each at the next idle

    double _now = 0;
    bool _dirty = false;
    bool _ended = false;
    int _depth = 0; // of events run by commands of events
    Surface _screen;
    std::map<ttf::StandardFont, ttf::Font> _fonts;
    text::CodePage _codePage = text::CodePage::kWindows1252;
    std::shared_ptr<ttf::Font> _fallback;

    // The effect the next picture is brought in with, in milliseconds; below 0 for none.
    double _effect = -1;

    std::string _cursor;
    std::string _inCursor;
    std::string _outCursor;
    std::string _busyCursor;
    bool _cursorShown = true;
    bool _mouseEnabled = false;
    int _mouseX = 0;
    int _mouseY = 0;
    double _heldAt = 0;                    // when the mouse last did something, the button held
    std::weak_ptr<Element> _mouseElement;  // being pressed
    std::weak_ptr<Element> _cursorElement; // under the pointer
    std::weak_ptr<Element> _keyElement;    // given the keys
    bool _textSelected = false;            // all of its text, which the next character typed replaces

    // The background sound: one, whatever document is shown.
    std::shared_ptr<const audio::Sound> _ambient;
    audio::SoundHandle _ambientHandle = audio::kNoSound;
    bool _ambientLoops = true;
    bool _ambientRunning = false;
    double _ambientAt = 0; // where it was stopped, in its frames
    int _ambientVolume = audio::kMaxVolume;

    std::vector<std::string> _reports;
    std::function<void(const Element &, const Object &)> _trace;
};

} // namespace reluva::ishell
