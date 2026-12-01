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
