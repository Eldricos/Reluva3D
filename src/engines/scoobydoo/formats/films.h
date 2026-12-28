// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "common/types.h"
#include "engines/scoobydoo/formats/mmfw.h"
#include "engines/scoobydoo/formats/sounds.h"
#include "image/image.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace reluva::scoobydoo {

/** A film's sound track's bits, as the films' table gives them (docs/engines/scoobydoo/games/jinx/formats/mmf.md, The table). */
///@{
constexpr uint8_t kFilmTrackRate = 0x03;       // a code for its rate: 1 in every track, 22,050 a second
constexpr uint8_t kFilmTrack16Bit = 0x04;      // 16-bit samples, or SoundBytes ones decoded to them
constexpr uint8_t kFilmTrackStereo = 0x08;     // two channels
constexpr uint8_t kFilmTrackSoundBytes = 0x10; // a byte a sample, looked up as the SoundBytes sounds are
constexpr uint8_t kFilmTrackUsed = 0x40;       // the track is there: the tracks are those up to the first without it
///@}

/** What the films' table says of one film. */
struct FilmInfo {
    uint8_t kind = 0;   // bit 0 a palette; bits 1 and 2 how it's clicked on, as a picture's are: 0 or 4
    uint8_t field2 = 0; // where its colours come from, as a picture's last byte: 0 in every film
    int top = 0;        // its frame: 0, 0, 480, 640 in every film
    int left = 0;
    int bottom = 0;
    int right = 0;
    /** The size of the game's buffer for a frame's packed bytes (0x40a813): at least the biggest frame's. */
    uint32_t field5 = 0;
    std::array<uint8_t, 4> tracks{}; // each sound track's kFilmTrack* bits
    uint16_t field7 = 0;             // its sound's lead in ms, 1500 in every film
    uint32_t field8 = 0;             // bytes the game reads before it starts, with field7's lead (0x408108)
    uint16_t field9 = 0;             // a rate to read field7's lead at, 500 in every film (0x408280)

    int width() const { return right - left; }
    int height() const { return bottom - top; }
    /** How many sound tracks it has: those up to the first without kFilmTrackUsed. */
    size_t trackCount() const;
};

/** `Mummy_HD.MMF`, or one of the CD's `Mummy*.MMF`: its films' table and entries. */
class FilmFile {
public:
    /** Opens the file and reads its table. */
    Error open(const std::filesystem::path &path);

    const ResourceFile &resources() const { return _file; }
    const std::vector<FilmInfo> &films() const { return _films; }
    /** The number the header holds at 0x18, as the scripts name the file by: 0, 1000, 2000 or 3000. */
    uint16_t fileNumber() const { return _file.field18(); }

private:
    ResourceFile _file;
    std::vector<FilmInfo> _films;
};

/**
 * Shows a film's frames one after another, from its entry's bytes: a
 * whole first frame, then the changes from each frame to the next
 * (docs/engines/scoobydoo/games/jinx/formats/mmf.md, The entries).
 */
class FilmDecoder {
public:
    /** Starts on film `info`'s bytes; next() then reads its first frame. */
    Error open(const FilmInfo &info, std::vector<uint8_t> bytes);
    /**
     * Reads on to the next frame shown.
     * @param shown Set to false, with no error, at the film's end.
     */
    Error next(bool &shown);
    /** When the frame read last is shown, in milliseconds from the film's start. */
    uint32_t time() const { return _time; }
    /** The frame read last, as RGBA. */
    void picture(image::Image &out) const;

private:
    // Applies a frame's changes: runs of bytes copied in, or of a colour.
    Error change(const std::vector<uint8_t> &changes);

    std::vector<uint8_t> _bytes;
    size_t _at = 0;
    int _width = 0;
    int _height = 0;
    std::vector<uint8_t> _frame; // 4 bytes a pixel, as the pictures' are
    uint32_t _time = 0;
};

/** A film's frame at a time as it plays on, its frames read in turn up to it. */
class FilmPlayer {
public:
    /** Starts on film `info`'s bytes, showing its first frame. */
    Error open(const FilmInfo &info, std::vector<uint8_t> bytes);
    /** Shows the last frame due by `ms` into the film; it goes on, never back. */
    Error seek(uint32_t ms);
    /** The frame shown, as RGBA. */
    const image::Image &frame() const { return _frame; }
    /** Whether the last frame is shown. */
    bool ended() const { return !_more; }

private:
    FilmDecoder _decoder;
    image::Image _frame;
    bool _more = false; // the decoder holds the next frame, not shown yet
};

/** How long a film plays, in milliseconds: when its last frame is shown. */
Error readFilmLength(const std::vector<uint8_t> &bytes, uint32_t &out);

/** Each of a film's four tracks' share of its loudness in a mix: 1 as recorded, 0 silent. */
using FilmTrackGains = std::array<double, 4>;

/**
 * Decodes a film's sound: its tracks mixed, from its start, in two
 * channels at 22,050 samples a second. `table` is for the SoundBytes
 * tracks.
 */
Error decodeFilmSound(const FilmInfo &info, const std::vector<uint8_t> &bytes, const SoundBytesTable &table,
                      audio::Sound &out, const FilmTrackGains &gains = {1.0, 1.0, 1.0, 1.0});

} // namespace reluva::scoobydoo
