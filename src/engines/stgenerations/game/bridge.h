// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <vector>

#include "engines/stgenerations/audio.h"
#include "engines/stgenerations/canvas.h"
#include "engines/stgenerations/platform.h"
#include "engines/stgenerations/game/random.h"
#include "engines/stgenerations/game/campaign.h"
#include "engines/stgenerations/formats/font.h"
#include "engines/stgenerations/formats/ini.h"
#include "engines/stgenerations/formats/resources.h"
#include "engines/stgenerations/formats/rgbimage.h"

namespace reluva::stgenerations {

/**
 * The bridge: sgens.exe's strategic star map (module 0x47557D), where
 * Picard takes the Enterprise from star to star, scans for Soran and
 * beams down or engages.
 *
 * Above, the map of the ten stars of DESIGN/UNIVERSE.INI, with the fleets,
 * the Nexus and Picard and Data at the rail; below, the panel: the text
 * and scanner display, the stardate, and the buttons. Time passes only as
 * the player acts: a warp takes a stardate, a scan a tenth.
 *
 * The campaign runs it through its script commands (CampaignWorld); what
 * the player does comes back as events. It draws in true colour, as the
 * original's 16-bit screen did, every bitmap in its own palette.
 */
class Bridge : public CampaignWorld {
public:
    static const int kWidth = 640;
    static const int kHeight = 480;
    static const int kSuns = 10;
    static const int kFleets = 25;
    /** How wide a subtitle's line is, in pixels: the status line's, less a margin. */
    static const int kSubtitleWidth = kWidth - 8;
    /** How wide the scanner's text is, in pixels: its box from the panel's x 100 to 253. */
    static const int kScanTextWidth = 153;

    /** What the player did that the campaign must act on. */
    struct Event {
        /** What it was: beam down, engage, a fleet to fight, or the menu. */
        enum Type { kNone, kTransport, kTactical, kCombat, kOptions };
        Type type = kNone;
        // The fleet to fight (kCombat).
        int fleet = 0;
    };

    /**
     * The bridge, with STELLAR.DAT's data. The resources, the campaign and
     * the random numbers must outlive it; the mixer may be null, for no
     * sound.
     */
    Bridge(const ResourceManager &resources, Mixer *mixer, Campaign &campaign, RandomSource &random);
    ~Bridge() override;

    /** Reads UNIVERSE.INI and the pictures; false if STELLAR.DAT lacks them. */
    bool load();
    /** A new game: everything as UNIVERSE.INI starts it (0x4199F8). */
    void reset();

    // CampaignWorld
    void bridgeCommand(const std::string &command, const std::vector<std::string> &args) override;
    bool isBridgeShown() const override { return _shown; }
    bool isEnterpriseAt(const std::string &sun) const override;
    bool getObjectFlag(const std::string &object, int flag) const override;
    double getStardate() const override { return _stardate; }
    bool isAudioQueueEmpty() const override { return _queue.empty(); }
    bool isWarping() const override;
    bool isZooming() const override { return _zoomLeft > 0; }
    bool isEnterpriseIdle() const override;

    /** Whether a star of the map has that name, in any case. */
    bool isSun(const std::string &name) const { return findSun(name) >= 0; }

    /** Another activity takes the screen: the bridge goes, with its sounds. */
    void hide();
    /** Whether the bridge is up. */
    bool isShown() const { return _shown; }

    /** Runs by ms. */
    void update(uint32_t ms);
    /** Draws on a 640 x 480 ARGB8888 surface. */
    void draw(Canvas &screen);

    /** The mouse and keys on the bridge. */
    ///@{
    void mouseMove(int x, int y);
    void mouseDown(int x, int y);
    void mouseUp(int x, int y);
    /** Cancel a pressed control without triggering its action. */
    void cancelInput() { _pressed = -1; }
    void keyDown(const KeyState &key);
    ///@}
    /** The oldest event not yet taken, or one of type kNone. */
    Event takeEvent();

    /** Subtitles on or off. */
    void setSubtitles(bool on) { _subtitles = on; }

    /** Saves or loads the map's state (0x565AC0..), not the pictures. */
    void sync(Serializer &s);
    /** After loading: fleets that were warping are gone (0x419703). */
    void afterLoad();

private:
    struct Sun;
    struct Planet;
    struct Fleet;
    struct QueueItem {
        std::string path;
        // 1 effect, 2 music, 3 voice.
        int type;
    };
    struct Button;
    enum MapMode { kZoomingIn = 0, kZoomingOut = 1, kSystemView = 2, kSectorView = 3 };
    enum PanelMode {
        kPanelEmpty = 0,
        kPanelScanning = 1,
        kPanelResult = 2,
        kPanelFederation = 5,
        kPanelMaleTalking = 6,
        kPanelMaleListening = 7,
        kPanelFemaleTalking = 8,
        kPanelFemaleListening = 9
    };
    enum ContextMode { kContextIdle = 0, kContextTransport = 1, kContextTactical = 2 };

    // Data.
    const RgbImage *image(const std::string &path, int frames = 1, int key = 254);
    const RgbImage *overlay(const std::string &path, int frameHeight, const std::string &palette);
    std::unique_ptr<SeekableReadStream> open(const std::string &path) const;
    int findSun(const std::string &name) const;
    // "Fleet3" is 3, "Enterprise" 0; -1 if it isn't a fleet.
    int findFleet(const std::string &name) const;
    std::set<int> &flags(const std::string &object);
    const std::set<int> *findFlags(const std::string &object) const;
    // The sun an object belongs to, or -1.
    int sunOf(const std::string &object) const;

    // Commands.
    void moveEnterprise(int sun);
    void moveFleet(int fleet, int sun);
    void moveSoran(const std::string &object);
    void warpFleetIn(int fleet, int sun, const std::string &sound);
    void warpFleetAway(int fleet, const std::string &sound);
    void hideFleet(int fleet);
    void warpAway(int sun);
    void destroySun(int sun);
    void setCourse(int sun, bool fromScript);
    void zoomIn(int sun);
    void zoomOut();
    void setControls(bool enabled);
    void setText(const std::string &kind, const std::string &object, const std::string &text);
    void setFleetAlert(int fleet, const std::string &level);

    // Sound.
    void queue(const std::string &path, int type);
    void updateQueue(uint32_t ms);
    void playEffect(const std::string &path);
    void startAmbience();

    // Simulation.
    void updateFleets(uint32_t ms);
    void arrive();
    void updateMap(uint32_t ms);
    void updateAnimations(uint32_t ms);
    void pickNexus(bool speak);
    void startScan(const std::string &object, bool shortRange);
    void finishScan();
    void simulate(int sun);
    void updateButtons();
    int contextState() const;
    void pressContext();
    // Add to the stardate (0x472A91): it climbs a tenth every half second.
    void addTime(double amount) { _targetStardate += amount; }
    void select(const std::string &object);

    // Drawing.
    struct Projected {
        int x;
        int y;
        int r;
        bool visible;
    };
    Projected project(double x, double y, double z, int size) const;
    void sunPosition(int sun, double &x, double &y, double &z) const;
    void fleetPosition(int fleet, double &x, double &y, double &z) const;
    void planetPosition(const Planet &planet, int sun, double &x, double &y, double &z) const;
    int fleetSlot(int fleet) const;
    void drawMap(Canvas &screen);
    void drawPanel(Canvas &screen);
    void drawText(Canvas &screen, const std::string &text, int x, int y, const Rect *clip = nullptr);
    void drawDisc(Canvas &screen, const RgbImage &texture, int frame, int cx, int cy, int r, double light) const;
    // The object under (x, y) on the map, or empty.
    std::string hit(int x, int y) const;
    std::vector<std::string> wrapText(const std::string &text, int width) const;

    const ResourceManager &_resources;
    Mixer *_mixer;
    Campaign &_campaign;
    RandomSource &_random;
    IniFile _ini;
    std::map<std::string, std::unique_ptr<RgbImage>> _images;
    Font _font;
    Palette _fontPalette;
    std::vector<Sun> _suns;
    std::vector<Fleet> _fleets; // [0] the Enterprise
    struct Figure;
    // Data and Picard at the rail.
    std::vector<Figure> _figures;

    // The saved state.
    double _stardate = 48623.4;
    double _targetStardate = 48623.4;
    std::map<std::string, std::set<int>> _flags;
    std::string _soran;
    std::string _clueWave;
    std::string _selected;
    int _nexusGraphic = 1;
    bool _nexusShown = false;
    int _longScans = 0;
    bool _nexusSpoken = false;
    bool _simEnabled = false;
    bool _controls = true;
    int _contextMode = kContextIdle;

    // The rest.
    bool _shown = false;
    bool _subtitles = true;
    bool _busy = false;
    MapMode _mapMode = kSectorView;
    int _system = -1;
    double _camera[3];
    double _cameraTarget[3];
    double _cameraStep[3];
    uint32_t _zoomLeft = 0;
    uint32_t _time = 0;
    uint32_t _stardateTimer = 0;
    uint32_t _stardateLit = 0;
    int _nexusWipe = 640;
    int _nexusOldGraphic = 1;
    int _nexusState = 1; // 1 shown, 2 wiping out, 3 wiping in
    std::deque<QueueItem> _queue;
    bool _queuePlaying = false;
    SoundHandle _queueHandle;
    SoundHandle _ambience;
    SoundHandle _effect;
    uint32_t _queueLeft = 0;
    uint32_t _idleMusic = 0;
    bool _idleToggle = false;
    std::string _subtitle;
    // The text and scanner panel.
    int _panelMode = kPanelEmpty;
    int _panelBeforeComm = kPanelEmpty;
    std::string _scanObject;
    bool _scanShort = false;
    uint32_t _scanTime = 0;
    std::vector<std::string> _textLines;
    int _textScroll = 0;
    uint32_t _commTime = 0;
    int _mouth = 0;
    int _eyes = 0;
    // Input.
    std::vector<Button> _buttons;
    int _pressed = -1;
    int _mouseX = 0;
    int _mouseY = 0;
    std::deque<Event> _events;
    // A combat to start once the queue is quiet.
    int _pendingCombat = 0;
};

} // namespace reluva::stgenerations
