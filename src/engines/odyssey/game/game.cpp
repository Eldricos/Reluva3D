// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/game/game.h"

#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/formats/sound.h"
#include "engines/odyssey/formats/talk_table.h"
#include "engines/odyssey/game/area_play.h"
#include "engines/odyssey/game/film.h"
#include "engines/odyssey/game/main_menu.h"
#include "engines/odyssey/game/chargen_menu.h"
#include "engines/odyssey/game/loading_screen.h"
#include "engines/odyssey/game/options_menu.h"
#include "engines/odyssey/gui/painter.h"
#include "engines/odyssey/kotor/controls.h"
#include "engines/odyssey/kotor/options.h"
#include "engines/odyssey/kotor/resources.h"
#include "engines/odyssey/render/scene.h"

#include "audio/mixer.h"
#include "audio/sound.h"
#include "common/fs.h"
#include "common/log.h"
#include "common/save_replace.h"
#include "common/settings.h"
#include "graphics/cursor.h"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>

namespace reluva::odyssey {

namespace {

constexpr int kFrameDelayMs = 5;

int numberOf(const kotor::GameIni &ini, std::string_view section, std::string_view key, int otherwise) {
    const std::optional<std::string> v = ini.value(section, key);
    int n = 0;
    if (!v || std::from_chars(v->data(), v->data() + v->size(), n).ec != std::errc())
        return otherwise;
    return n;
}

// The pointer's picture, its tip the top left (guessed).
Cursor pointerOf(const GUIPicture &p) {
    Cursor c;
    if (!p.read)
        return c;
    c.w = p.image.w;
    c.h = p.image.h;
    c.rgba = p.image.rgba;
    return c;
}

// What a frame ends with when only the overlay shows.
void present(gfx::Renderer3D &renderer, const Surface &overlay) {
    renderer.beginFrame(gfx::identity(), {0, 0, 0}, {0, 0, 0});
    renderer.endFrame(&overlay);
}

struct Session {
    Session(System &system, const GameTarget &game) : sys(system), target(game) {}

    System &sys;
    const GameTarget &target;
    kotor::Resources resources;
    TalkTable talk;
    bool talking = false;
    kotor::GameIni ini;
    std::filesystem::path iniFile; // where swkotor.ini is, or is written
    std::string iniText;           // as read, or as last written
    WindowSize window;
    gfx::Renderer3D *renderer = nullptr;
    audio::Mixer *mixer = nullptr;
    Surface overlay;
};

enum class Ending { kGoOn, kQuit };

// Whether the player asked to leave the game.
bool quitting(const Event &ev) {
    return ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher;
}

// A film over the whole window until it ends; a key or a click ends it
// (guessed). One that isn't there or won't play is passed over.
Ending playFilm(Session &s, const std::string &name) {
    FilmPlayer film;
    std::vector<uint8_t> bytes;
    if (s.resources.read(name, resourceTypeOf("bik"), bytes) ||
        film.start(std::move(bytes), s.mixer, s.sys.getMillis())) {
        log::warning("The film %s can't be played", name.c_str());
        return Ending::kGoOn;
    }
    while (!film.ended()) {
        Event ev;
        while (s.sys.pollEvent(ev)) {
            if (quitting(ev)) {
                film.stop();
                return Ending::kQuit;
            }
            if ((ev.type == EventType::kKeyDown && !ev.repeat) || ev.type == EventType::kMouseDown)
                film.stop();
        }
        film.update(s.sys.getMillis());
        film.draw(s.overlay);
        present(*s.renderer, s.overlay);
        s.sys.delayMillis(kFrameDelayMs);
    }
    return Ending::kGoOn;
}

// The logos' films in turn.
Ending playLogos(Session &s) {
    s.sys.setMouseCursorVisible(false);
    for (const char *name : kLogoFilms)
        if (playFilm(s, name) == Ending::kQuit)
            return Ending::kQuit;
    return Ending::kGoOn;
}

// The main menu's music, looping, by 0x5f5e21: `mus_theme_cult` as the
// menu's own callers ask (inferred), `mus_theme_rep` the other.
audio::SoundHandle startMusic(Session &s, const char *name) {
    if (!s.mixer)
        return audio::kNoSound;
    std::vector<uint8_t> bytes;
    auto sound = std::make_shared<audio::Sound>();
    if (s.resources.read(name, resourceTypeOf("wav"), bytes) || decodeGameSound(bytes, *sound))
        return audio::kNoSound;
    return s.mixer->play(std::move(sound), audio::SoundType::kMusic, audio::kMaxVolume, 0, true);
}

// The options written into swkotor.ini as the menu closes, those changed
// alone (guessed: when the program writes them isn't traced).
void saveOptions(Session &s, const OptionsMenu &menu) {
    std::string text = kotor::withControlKeys(menu.options().writeTo(s.iniText), menu.keys());
    // A window's size chosen, for the next start (Reluva's: the program
    // changes the display's mode at once, 0x5ea180).
    const WindowSize was = windowSizeOf(s.ini);
    const auto [w, h] = menu.resolution();
    if (w != was.width || h != was.height) {
        text = kotor::withIniValue(text, "Graphics Options", "Width", std::to_string(w));
        text = kotor::withIniValue(text, "Graphics Options", "Height", std::to_string(h));
    }
    if (text == s.iniText)
        return;
    const std::vector<uint8_t> bytes(text.begin(), text.end());
    if (!replaceSaveFile(s.iniFile, bytes)) {
        log::warning("%s can't be written", s.iniFile.string().c_str());
        return;
    }
    s.iniText = text;
    s.ini = kotor::GameIni(text);
}

Error runMainMenu(Session &s, GUIPictures &pictures) {
    TextureCache textures(s.resources, *s.renderer);
    GUIPainter painter(pictures, s.talking ? &s.talk : nullptr);
    MainMenu menu;
    if (Error err = menu.open(s.resources, painter, *s.renderer, textures, s.window.width, s.window.height))
        return err;
    const Cursor up = pointerOf(pictures.get("gui_mp_defaultu"));
    const Cursor down = pointerOf(pictures.get("gui_mp_defaultd"));
    s.sys.setMouseCursor(&up);
    s.sys.setMouseCursorVisible(true);
    const audio::SoundHandle music = startMusic(s, "mus_theme_cult");
    const uint64_t start = s.sys.getMillis();
    Ending ending = Ending::kGoOn;
    OptionsMenu options;
    bool inOptions = false;
    CharacterCreation creation;
    bool creating = false;
    LoadingScreen loading;
    LoadingHints hints;
    bool inLoading = false;
    AreaPlay play;
    bool playing = false;
    // The module to play after the loading screen, and the tag of where the
    // player arrives in it from a door's link.
    std::string module = kFirstModule;
    std::string arriving;
    uint64_t lastMs = s.sys.getMillis();
    while (ending == Ending::kGoOn) {
        Event ev;
        while (s.sys.pollEvent(ev)) {
            if (quitting(ev)) {
                ending = Ending::kQuit;
                break;
            }
            if (ev.type == EventType::kMouseDown)
                s.sys.setMouseCursor(&down);
            else if (ev.type == EventType::kMouseUp)
                s.sys.setMouseCursor(&up);
            if (inOptions) {
                if (options.event(ev)) {
                    inOptions = false;
                    saveOptions(s, options);
                }
                continue;
            }
            if (playing) {
                play.event(ev);
                continue;
            }
            if (inLoading) {
                // The module's loading screen holds until a key or click
                // (Reluva's, while it loads at once), then it's played.
                if (ev.type == EventType::kKeyDown || ev.type == EventType::kMouseUp) {
                    inLoading = false;
                    play.setMixer(s.mixer);
                    play.setPainter(&painter);
                    play.setTutorialPopups(kotor::GameOptions(s.ini).get("tutorial_popups") != 0);
                    play.setSubtitles(kotor::GameOptions(s.ini).get("subtitles") != 0);
                    if (Error err = play.open(s.resources, s.talking ? &s.talk : nullptr, *s.renderer, module,
                                              s.window.width, s.window.height, kotor::controlKeys(s.ini),
                                              {creation.character().portrait,
                                               creation.character().classRow,
                                               {creation.character().skills.begin(), creation.character().skills.end()},
                                               creation.character().name},
                                              arriving)) {
                        log::warning("%s can't be played: %s", module.c_str(), err.message.c_str());
                        s.resources.unloadModule();
                    } else {
                        playing = true;
                        if (s.mixer && music != audio::kNoSound)
                            s.mixer->stop(music);
                    }
                }
                continue;
            }
            if (creating) {
                const CreationResult r = creation.event(ev);
                if (r == CreationResult::kDone) {
                    log::debug(1, "Character creation made %s; the game can't start yet",
                               creation.character().name.c_str());
                    if (Error err = s.resources.loadModule(kFirstModule))
                        log::warning("The first module doesn't load: %s", err.message.c_str());
                    else if (Error err2 = loading.open(s.resources, painter, HintKind::kGameplay, hints))
                        log::warning("No loading screen: %s", err2.message.c_str());
                    else
                        inLoading = true;
                    loading.setProgress(100);
                }
                if (r != CreationResult::kOpen)
                    creating = false;
                s.sys.setTextInput(creating && creation.typing());
                continue;
            }
            const MainMenuChoice choice = menu.event(ev);
            if (choice == MainMenuChoice::kExit) {
                ending = Ending::kQuit;
            } else if (choice == MainMenuChoice::kNewGame) {
                if (Error err = creation.open(s.resources, painter, s.window.width, s.window.height,
                                              uint32_t(s.sys.getMillis()),
                                              kotor::GameOptions(s.ini).get("tutorial_popups") != 0))
                    log::warning("No character creation: %s", err.message.c_str());
                else
                    creating = true;
            } else if (choice == MainMenuChoice::kOptions) {
                if (Error err = options.open(s.resources, painter, kotor::GameOptions(s.ini), kotor::controlKeys(s.ini),
                                             s.window.width, s.window.height))
                    log::warning("No options menu: %s", err.message.c_str());
                else
                    inOptions = true;
                const WindowSize size = windowSizeOf(s.ini);
                options.setResolution(size.width, size.height);
            }
        }
        const uint64_t nowMs = s.sys.getMillis();
        const float seconds = std::min(0.1f, float(nowMs - lastMs) / 1000.0f);
        lastMs = nowMs;
        // The options' screens over the menu's 3D view, in place of its layout (guessed).
        // A door to another module: its loading screen, then it's played
        // (guessed: modulesave.2da's keeping of the area left isn't done).
        if (playing && play.transition()) {
            const AreaPlay::Transition next = *play.transition();
            // The party and the globals go on to the next module (inferred: they're the game's, not the module's).
            if (const std::optional<World::Kept> kept = play.kept())
                play.carry(*kept);
            play.close();
            playing = false;
            module = next.module;
            arriving = next.arriving;
            if (Error err = s.resources.loadModule(module))
                log::warning("%s doesn't load: %s", module.c_str(), err.message.c_str());
            else if (Error err2 = loading.open(s.resources, painter, HintKind::kGameplay, hints))
                log::warning("No loading screen: %s", err2.message.c_str());
            else
                inLoading = true;
            loading.setProgress(100);
        }
        if (playing) {
            play.update(seconds);
            // A script's films, the area waiting, before its next frame
            // (guessed: as the logos' are played).
            for (const std::string &name : play.takeFilms())
                if (playFilm(s, name) == Ending::kQuit)
                    ending = Ending::kQuit;
            if (ending != Ending::kGoOn)
                break;
            lastMs = s.sys.getMillis();
            play.draw();
            std::fill(s.overlay.pixels.begin(), s.overlay.pixels.end(), uint8_t(0));
            play.drawOverlay(s.overlay);
        } else if (creating || inLoading) {
            // Character creation's screens and the loading screen on black (guessed).
            s.renderer->beginFrame(gfx::identity(), {0, 0, 0}, {0, 0, 0});
            std::fill(s.overlay.pixels.begin(), s.overlay.pixels.end(), uint8_t(0));
            if (inLoading)
                loading.draw(s.overlay);
            else
                creation.draw(s.overlay);
        } else {
            menu.draw(*s.renderer, s.overlay, float(s.sys.getMillis() - start) / 1000.0f, !inOptions);
            if (inOptions)
                options.draw(s.overlay);
        }
        s.renderer->endFrame(&s.overlay);
        s.sys.delayMillis(kFrameDelayMs);
    }
    if (s.mixer && music != audio::kNoSound)
        s.mixer->stop(music);
    s.sys.setMouseCursor(nullptr);
    return Error::success();
}

} // namespace

WindowSize windowSizeOf(const kotor::GameIni &ini) {
    const int w = numberOf(ini, "Graphics Options", "Width", 0);
    const int h = numberOf(ini, "Graphics Options", "Height", 0);
    const bool wide = w == 800 || w == 1024 || w == 1280 || w == 1600;
    const bool high = h == 600 || h == 768 || h == 960 || h == 1200;
    if (!wide || !high)
        return {};
    return {w, h};
}

Error runGame(System &sys, const GameTarget &target) {
    Session s(sys, target);
    std::string iniText;
    if (const std::optional<std::filesystem::path> p = fs::findFile(target.path, "swkotor.ini")) {
        std::ifstream in(*p, std::ios::binary);
        iniText.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    s.iniFile = fs::findFile(target.path, "swkotor.ini").value_or(target.path / "swkotor.ini");
    s.iniText = iniText;
    s.ini = kotor::GameIni(iniText);
    if (Error err = s.resources.open(target.path, iniText))
        return err;
    if (const std::optional<std::filesystem::path> tlk = fs::findFile(target.path, "dialog.tlk"))
        s.talking = !s.talk.open(*tlk);
    s.window = windowSizeOf(s.ini);
    if (Error err = sys.init3D(s.window.width, s.window.height, s.renderer))
        return err;
    s.overlay.create(s.window.width, s.window.height, PixelFormat::kRGBA32);

    audio::Mixer mixer(sys.audioRate());
    mixer.setMasterVolume(settings::volume(target.settings, settings::kMasterVolume));
    const bool audioOut = !audio::startMixerOutput(sys, mixer);
    struct AudioOff { // stops the output before the mixer goes
        System &sys;
        ~AudioOff() { sys.stopAudio(); }
    } audioOff{sys};
    s.mixer = audioOut ? &mixer : nullptr;

    GUIPictures pictures(s.resources);
    if (playLogos(s) == Ending::kQuit)
        return Error::success();
    return runMainMenu(s, pictures);
}

} // namespace reluva::odyssey
