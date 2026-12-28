# Quick Ideas

- **Flight prototype.** Wingsuit movement in C++, based on how the [original](../SourceOfTruth/OriginalGame.md#flight) works.
- **World streaming test.** Run across several streaming cells, pick up an item, leave until its cell unloads, then return. The item must stay collected. Add an automated test and list which cells loaded and unloaded. First check that streaming is on in the map: the Third Person template may have it off.
- **Remove the template variants** (Combat, Platforming, SideScrolling) if we don't need them.
- **Recover the original tuning values** from the game's data files, for example with AssetRipper, to use as a starting point for flight feel.
