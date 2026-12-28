// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/content_session.h"
#include "common/content_set_scripts.h"
#include "common/translation_files.h"
#include "graphics/text_letters.h"
#include "engines/stharbinger/formats/archive.h"
#include "engines/stharbinger/formats/dialogue.h"
#include "engines/stharbinger/formats/graphics.h"
#include "engines/stharbinger/formats/script.h"

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::stharbinger {

/** One scene slot of CC.ALL with its name lists and cross-references. */
struct Scene {
    int slot = 0;
    std::string name; // from the .CCG source file names, e.g. BRIDGE
    int number = -1;  // argument of the SCENE command
    DirectiveList script;
    std::vector<NameEntry> lists[kListKindCount];
    std::vector<XrefEntry> xref;
};

/**
 * Finds game files across the game directories, wherever they are:
 *   - a CD (or a copy of one): DS9/... for data, SSE/SSE.ALL for the scripts;
 *   - the DS9 directory itself;
 *   - an installed or extracted SSE directory holding CC.ALL, CA.ALL ...
 * Data files are looked up relative to the DS9 directory ("ART/B/R/BRDG0000.CMP"),
 * script archives by bare name ("CC.ALL").
 */
class Resources {
public:
    /** Adds a game directory; earlier directories take precedence. */
    void addGamePath(const std::string &nativePath);

    /**
     * Mounts a mod profile's layers above the game's folders (after
     * addGamePath, before anything is read): each a folder of loose files
     * by the same names, a script archive's CC.ALL among them, a mod's
     * script's files just above its mod's. The profile's per-resource
     * choices are met by the release's files too.
     * @param unmet Where the choices left as they were are told, if given.
     */
    Error mountContent(const ContentSession &session, std::vector<std::string> *unmet = nullptr,
                       const ContentScriptFolders &scripts = {});
    /**
     * Run the scripts the player let `session`'s mods run, each over the
     * game's files in `paths` (addGamePath) as they are under its mod
     * (runContentSetScripts), for mountContent.
     */
    static Error runContentScripts(const ContentSession &session, const std::vector<std::string> &paths,
                                   const ContentFolderScripts &run, ContentScriptFolders &out,
                                   std::vector<std::string> &log);

    /**
     * Reads a folder of loose files over all the rest, mods' too, the last
     * added on top: a translation's (T13).
     */
    void addTopFolder(const std::filesystem::path &folder);
    /**
     * What the fonts read from now on need for a translation's text (T24),
     * `made` its pack's font.ttf, where it has one.
     */
    void useLettering(TranslationLettering lettering, std::shared_ptr<ttf::Font> made) {
        _lettering = std::move(lettering);
        _made = std::move(made);
    }
    /** The code page the game's text is given in: the pack's (useLettering); none without one. */
    std::optional<text::CodePage> textCodePage() const {
        return _lettering.adapter ? std::optional(_lettering.codePage()) : std::nullopt;
    }
    /** What the font `file` ("ART/SHORT.FNT") needs to draw the game's text, as useLettering says. */
    FontLettering lettering(std::string_view file) const { return fontLettering(_lettering, _made, file); }

    /** Every file of the game directories, by the names above. */
    const SearchSet &getSearchSet() const { return _search; }
    /** Whether a file is there, and a stream over it (nullptr if not). */
    ///@{
    bool hasFile(const std::string &name) const { return _search.has(name); }
    std::unique_ptr<SeekableReadStream> openFile(const std::string &name) const;
    ///@}

    /** NAME.ALL/.LST(/.CAT), cached (a missing one too); nullptr if missing. */
    std::shared_ptr<LstArchive> getArchive(const std::string &name);

    /** Whether the file a scene's list of this kind names is there. */
    bool hasResource(ListKind kind, const std::string &name) const;

    /**
     * Loads a background. If PALETTES/NAME.PAL exists it is loaded into `palette`
     * and `paletteLoaded` is set; otherwise the current palette stays, as in the game.
     * `paletteLoaded` is also set by a palette in the .CMP itself.
     */
    bool loadBackground(const std::string &name, Surface &surface, Palette &palette, bool &paletteLoaded) const;
    /** Loads a scene animation by its list name; false if it's missing or doesn't read. */
    bool loadAnimation(const std::string &name, RleAnimation &anim) const;
    /** A sound's .RAW data by its list name; false if it's missing or empty. */
    bool loadSound(const std::string &name, std::vector<uint8_t> &data) const;

    /** Loads dialogue `index` (CCB.ALL order) with its text (CCQ, CCF, CCR). */
    bool loadDialogue(int index, Dialogue &dialogue, std::string &error);
    /**
     * Opens the speech and lip-sync archives of a dialogue (DIALOGUE/NAME/NAME
     * and PHONEMES/NAME/NAME), keeping only the last dialogue's. The game
     * skips a conversation without them.
     */
    bool openSpeech(const std::string &dialogueName);
    /** Entry `line` of the open speech / lip-sync archive; false (and empty) if none. */
    ///@{
    bool loadSpeech(int line, std::vector<uint8_t> &data);
    bool loadPhonemes(int line, std::vector<uint8_t> &data);
    ///@}

    /**
     * The linker's tables (DS9.LCC, DS9.LVM, DS9.LDM): scene names in link order,
     * global variable names (their index is the slot in saved games) and the
     * dialogue slot names. Empty if the files are missing.
     */
    ///@{
    const std::vector<std::string> &getLinkScenes();
    const std::vector<std::string> &getLinkVariables();
    const std::vector<std::string> &getLinkDialogues();
    ///@}

    /**
     * The 269 credits lines, read from DEEP.EXE (pointer table at 0x55464 in its
     * data object). Empty if the executable is not found.
     */
    std::vector<std::string> loadCredits() const;

    /**
     * Reads every scene slot that has a script. Returns false (with `error`) if the
     * script archives cannot be found.
     */
    bool loadScenes(std::vector<Scene> &scenes, std::string &error);

private:
    SearchSet _search;
    int _nextPriority = 0;
    int _nextTopPriority = 1000000;
    std::map<std::string, std::shared_ptr<LstArchive>> _archives;
    void loadLinkTables();
    bool _linkLoaded = false;
    std::vector<std::string> _linkScenes;
    std::vector<std::string> _linkVariables;
    std::vector<std::string> _linkDialogues;
    std::string _speechName;
    std::shared_ptr<LstArchive> _speechArchive;
    std::shared_ptr<LstArchive> _phonemeArchive;
    TranslationLettering _lettering;
    std::shared_ptr<ttf::Font> _made;
};

} // namespace reluva::stharbinger
