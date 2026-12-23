// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "common/types.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <vector>

namespace reluva::quicktime {

/** How a picture is stored: a video track's sample description, or a PICT's. */
struct ImageDescription {
    uint32_t codec = 0; ///< A tag as tagBE makes it: 'cvid', 'SVQ1', 'jpeg'...
    int width = 0;
    int height = 0;
    int depth = 0; ///< Bits a pixel; 33 to 40 are 1 to 8-bit greys.
    std::array<Color, 256> palette{};
    bool hasPalette = false;

    /** Reads one, its size first; false if it's cut short. */
    bool parse(const uint8_t *data, size_t size);
};

/** Decodes a track's pictures in turn, whatever their codec. */
class PictureDecoder {
public:
    virtual ~PictureDecoder() = default;

    /**
     * Decodes a frame onto the last one; false if it's damaged or needs a
     * frame before it.
     */
    virtual bool decode(const uint8_t *data, uint32_t size) = 0;
    /** The picture: RGBA32. */
    virtual const Surface &surface() const = 0;
    /** The picture's palette indices (CLUT8), of a codec that has them; else null. */
    virtual const Surface *indices() const { return nullptr; }

    /** A decoder for the codec; null for one that isn't read. */
    static std::unique_ptr<PictureDecoder> create(const ImageDescription &image);
};

/** One frame, or another track's one piece of data. */
struct Sample {
    uint64_t offset = 0; ///< In the file.
    uint32_t size = 0;
    int64_t time = 0; ///< In the track's own units, as is its duration.
    uint32_t duration = 0;
    bool key = true;     ///< It needs no frame before it.
    int description = 0; ///< Which of the track's descriptions it's as.
};

/** A stretch of a movie, and what of a track it shows. */
struct Edit {
    uint64_t duration = 0; ///< In the movie's units.
    int64_t start = 0;     ///< In the track's own units; -1 for nothing.
    double rate = 1;
};

/** A track of a movie. */
struct Track {
    uint32_t id = 0;
    bool enabled = false;
    uint32_t type = 0; ///< 'vide', 'soun', 'qtvr', 'pano'...
    int width = 0;
    int height = 0;
    int layer = 0;     ///< The lower is drawn over the higher.
    double volume = 1; ///< 1 is as recorded.
    uint32_t timeScale = 0;
    uint64_t duration = 0;
    uint32_t mode = 0; ///< QuickDraw's transfer mode for its pictures.
    std::vector<Edit> edits;
    std::vector<std::vector<uint8_t>> descriptions;       ///< Each whole, its size first.
    std::vector<Sample> samples;                          ///< None for a sound track: see Movie::readSound.
    std::map<uint32_t, std::vector<uint32_t>> references; ///< Other tracks' ids, by kind ('imgt', 'hott'...).

    /** The sample at a time in the track's own units: the last to begin by then; -1 without one. */
    int sampleAt(int64_t time) const;

private:
    friend class Movie;
    struct Chunk {
        uint64_t offset;
        uint32_t samples;
        int description;
    };
    std::vector<Chunk> _chunks; // a sound track's
};

/**
 * A QuickTime movie file (docs/common/video/quicktime.md): its tracks, and
 * their samples read from the file as they're asked for.
 */
class Movie {
public:
    /** Opens a movie, reading its header; the file stays open. */
    Error open(const std::filesystem::path &file);

    /** Its units of time in a second, and its length in them. */
    ///@{
    uint32_t timeScale() const { return _timeScale; }
    uint64_t duration() const { return _duration; }
    ///@}
    /** Every track, disabled ones too, in the file's order. */
    const std::vector<Track> &tracks() const { return _tracks; }
    /** The first enabled track of a type; null if none. */
    const Track *first(uint32_t type) const;
    /** The track with an id; null if none. */
    const Track *track(uint32_t id) const;

    /** A sample's bytes. */
    Error read(const Sample &sample, std::vector<uint8_t> &out);
    /**
     * All of a sound track, decoded ('twos', 'sowt', 'raw ' or 'ima4'), as
     * its edits lay it out in the movie.
     */
    Error readSound(const Track &track, audio::Sound &out);
    /**
     * Where a track is at a time of the movie, by its edits.
     * @return A time in the track's own units; -1 where it shows nothing.
     */
    int64_t trackTime(const Track &track, uint64_t movieTime) const;

private:
    Error readAt(uint64_t offset, uint64_t size, std::vector<uint8_t> &out);
    Error parseMovie(const uint8_t *data, size_t size, int depth);
    Error parseTrack(const uint8_t *data, size_t size);

    std::ifstream _file;
    uint64_t _fileSize = 0;
    uint32_t _timeScale = 600;
    uint64_t _duration = 0;
    std::vector<Track> _tracks;
};

} // namespace reluva::quicktime
