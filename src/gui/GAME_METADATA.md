# Game details metadata

When adding a new supported game, create
`src/engines/<engine-id>/metadata/<game-id>.ini`, using the stable IDs returned
by detection. Example:

```ini
[game]
developer=
publisher=
release_year=
genre=
theme=
esrb=
game_modes=
max_players=
input_devices=
languages=
original_platforms=
series=
description=
compatibility=
compatibility_notes=
known_issues=
```

Use original computer-release credits and release year rather than a later
port or reissue. Genre describes gameplay; theme describes subject or setting.
Use original ESRB letter codes (EC, E, E10+, T, M, AO, or historical K-A).
Leave unverified fields empty, not a guessed rating. The launcher displays
Unknown for missing fields. Record source URLs in comments where available.

CMake embeds these plain-text records in the launcher automatically. No
original executable, artwork, proprietary data or runtime metadata download
is necessary. Multiple installed copies of a game share the same record.
Generic engine entries without a specific game ID have no metadata.

## Extended fields and compatibility

Game modes, maximum players, input devices, languages and original platforms
refer to the original game, not a promise that Reluva implements every feature.
Use semicolon-separated lists and an integer for the verified maximum number of
players. Write a short original description; do not copy marketing text or assets.
Leave unknown fields blank and cite sources in comments.

Compatibility describes the current Reluva implementation, independently of
whether a particular installation is present. Set one of these values:

| Value | Meaning |
|---|---|
| complete | Major known features implemented and verified |
| playable | Normal gameplay works, with documented limitations |
| partial | Some gameplay or major systems work, but completion is unverified |
| experimental | Early gameplay with significant missing functionality |
| detection_only | Recognized or viewable, not playable |
| viewer_only | Not started from the launcher; its data can be explored in reluva-viewer |
| diagnostic | A built-in test engine, not a game (the testbed) |

`known_issues` names the game's KNOWN_DIFFERENCES.md, as a path from the
repository's root (`docs/engines/<engine>/...`); the details panel links to it
on the project's site. Only `docs/` pages ending in `.md` are accepted.

Use an empty value when not assessed. Record limitations in compatibility_notes
and reference the engine's testing or status docs in comments. Update these fields
when the implementation changes. Installed patch/expansion state and version come
from MetaEngine::addons and titleInfo, not these static files. Play statistics
are maintained by the player, not the data viewer; launches count attempts to
run an engine, and historical launch counts cannot be reconstructed.
