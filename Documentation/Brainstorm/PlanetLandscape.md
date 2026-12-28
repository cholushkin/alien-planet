# Planet Landscape

An idea for a streamed, wrapping world of hexagonal cells, each with an alien island surrounded by ocean. Explosions change the terrain while the game runs.

All numbers are starting values to tune.

## Prototype

A test version of the planet is in `Source/SuperFlight/Planet/`. It covers terrain, wrapping, detail levels, collision near the player and an [ocean](../SourceOfTruth/Ocean.md). Explosions, saving, objects and editable island presets are not included.

To try it, press Play in the default map. You start flying over an island. `Config/DefaultPlanet.ini` sets the start island and which debug options are on at start. It is read again on every Play.

Console commands, available while playing:

| Command | Result |
|---|---|
| `SuperFlight.Planet 2 2` | Open a tiny planet, to check wrapping quickly |
| `SuperFlight.Planet 12 14 5` | Open the full planet with seed 5 |
| `SuperFlight.Debug.Chunks 1` | Boxes around chunks. Red is the finest level, then orange, yellow, green, cyan, blue |
| `SuperFlight.Debug.ChunkLabels 1` | Detail level and triangle count of each chunk |
| `SuperFlight.Debug.ChunkLevel 0` | Show only one detail level, 0 to 5. `-1` shows all |
| `SuperFlight.Debug.ChunkDistance 400` | How far boxes and labels are drawn, in meters |
| `SuperFlight.Debug.Collision 1` | Boxes around chunks that have collision |
| `SuperFlight.Debug.Hexagons 1` | Hexagon borders and numbers |
| `SuperFlight.Debug.PlanetEdges 1` | Walls where the planet wraps |
| `SuperFlight.Debug.Ocean 1` | Points on the water height that gameplay uses |
| `SuperFlight.Debug.FreezeStreaming 1` | Stop loading, to look at detail levels from outside |
| `SuperFlight.Debug.Info 0`, `SuperFlight.Debug.Map 0` | Hide the text or the map |
| `SuperFlight.Debug.Reset` | Go back to the values in the config |

`PlanetLandscape` can also be placed in an empty map to change its settings. Automated tests are under `SuperFlight.Planet`.

What differs from the plan below:

- **Seams between detail levels** are hidden by short skirts, not Transvoxel.
- **Six detail levels**, not five. The coarsest uses 32 m voxels and 1,024 m chunks.
- **The terrain material is created in code** and works only in the editor. A packaged game needs a real material asset.
- **The seabed is loaded only within 1.5 km.**

On the development PC (RTX 4080 SUPER, 1600 × 900), it took about 5 ms per frame, also when moving at 300 m/s.

## Goals

- The planet is flat and wraps around. The player never reaches an edge.
- The planet is split into large hexagons. Each has one island in the center and ocean around it.
- The terrain is generated from noise, above and below sea level, with caves, arches and overhangs.
- Explosions can dig, grow, erode, inflate or smooth the terrain.
- The player mostly plays on one island, but can fly up, see others in low detail and travel to them without loading screens.

## Main idea

Terrain is a **density field**: a function that gives a number for any 3D point. Negative means rock, positive means air or water, and zero is the surface. **Marching cubes** turns the field into triangles.

```text
seed → density field → + saved edits → marching cubes → mesh and collision
```

The seed describes the whole planet, so only the seed and the player's edits need saving.

## World layout

| Value | Start with |
|---|---|
| World size | 36,864 × 36,864 m |
| Hexagons | 12 columns × 14 rows = 168 |
| Distance between hexagon centers | about 3 km |
| Island radius | up to 1 km, leaving at least 1 km of ocean between islands |
| Terrain height | −200 m to +600 m, with sea level at 0 |

- **Even number of rows.** Every second row is shifted by half a hexagon, so an odd number would not line up when wrapped.
- **World size is a multiple of the largest chunk** (512 m), so chunks also line up. This makes the hexagons about 1% shorter than regular ones, which should not be noticeable.

### Hexagons and chunks

These are two separate grids:

- **Hexagon:** a design unit. It decides which island is here, its style, its objects and its saved state.
- **Chunk:** a technical unit. It is a cube of 32 × 32 × 32 voxels that is generated, drawn and edited as one piece.

Chunks use one grid for the whole planet and ignore hexagon borders. An explosion on a border therefore needs no special case.

## Wrapping

**The planet wraps left to right and top to bottom.** This is an assumption: only the sides were discussed, but without top to bottom there would still be two edges.

**The player is never teleported. The content moves instead.** Player coordinates keep growing, and each chunk or hexagon is placed at its copy nearest to the player.

```text
Real position:     where the player is, can grow without limit
Planet position:   real position wrapped into 0 … 36,864 m
```

Terrain, edits and saves use the planet position. Rendering and physics use the real position. Teleporting at the edge would be simpler to explain, but can break trails, the camera, physics and motion blur.

Rules that follow from this:

- **Noise must repeat exactly at the world size.** Otherwise there is a visible cliff at the seam.
- **View distance must stay below half the world size** (18.4 km). Otherwise an island would have to appear in two places. Fog hides the limit.
- **Distance and direction between objects must use the shortest wrapped path**, for example for markers, AI and the map.
- **Everything that belongs to a hexagon moves with it.** Its position is saved relative to the hexagon center.

## Terrain generation

The field is built in layers:

1. **Seabed:** low, wide noise that covers the whole planet.
2. **Island mass:** a large shape in the hexagon center, fading out before the border.
3. **Alien shapes:** arches, spires, floating rocks, sponge-like patterns. Bending the space before sampling noise makes them look less natural.
4. **Caves:** tunnels and chambers cut out of the result, above and below water.
5. **Saved edits.**

Each hexagon selects an **island preset** from the seed. A preset is a set of editable values: which shapes, how large, how twisted, how many caves. New island types then need new data, not new code.

The same seed must always give the same planet. Save files also store a generator version, because changing the noise later would leave old edits floating or buried.

## Explosions and other edits

Every edit has a position, radius, strength and falloff.

| Edit | Effect on the field |
|---|---|
| Dig | Cuts a shape out of the rock |
| Grow | Adds a shape, blended into nearby rock |
| Erode / inflate | Moves the existing surface in or out |
| Smooth | Averages each value with its neighbors |

Noise on the edge of the shape makes craters look rough. A large edit can be spread over several frames, so the terrain visibly grows or melts.

### What happens on an explosion

1. Find all chunks the edit touches, including neighbors that share a border.
2. Change their voxel values.
3. Rebuild their meshes and collision on background threads.
4. Replace all affected meshes in the same frame, so no cracks appear.
5. Remove or drop objects that lost their ground.
6. Mark the lower-detail versions for rebuilding.

The explosion effect covers the short delay. Goal: the new shape appears within 0.1 s.

### How edits are stored

**Edited chunks store their voxel values. Untouched chunks store nothing** and are generated from the seed again.

The alternative is to save a list of explosions and replay it. That is smaller at first, but gets slower with every explosion, and smoothing depends on all edits before it.

One chunk at 2 bytes per voxel is 64 KB before compression. An explosion with a 20 m radius touches up to 27 chunks, so up to about 1.7 MB. Compression should reduce this a lot, but it needs measuring.

## Streaming and detail levels

Each detail level doubles the voxel size, so a chunk covers twice the distance at the same cost.

| Level | Voxel | Chunk | Used up to | Collision |
|---|---|---|---|---|
| 0 | 1 m | 32 m | 200 m | Yes |
| 1 | 2 m | 64 m | 500 m | No |
| 2 | 4 m | 128 m | 1 km | No |
| 3 | 8 m | 256 m | 3 km | No |
| 4 | 16 m | 512 m | 12 km | No |

Only chunks that contain a surface get a mesh. Solid rock and empty air are skipped.

- **Order of loading:** chunks in the flight direction first, and collision before distant visuals.
- **Seams:** neighboring chunks with different detail levels do not match and leave cracks. Transvoxel, an extension of marching cubes, adds special connecting triangles for this.
- **Thin shapes** disappear at low detail. Arches and spires that should be visible from far away must be several 16 m voxels thick.
- **Edits must be visible at every level.** Lower levels of an edited chunk are made from its edited voxels, so a large crater can still be seen from another island.

### Why not World Partition

World Partition streams saved actors on a grid that does not wrap. Our terrain is generated, and its position depends on the player. A small streaming manager of our own is a better fit. It has two jobs:

- load and unload chunks by distance;
- turn hexagon content on and off: full on the current island, large objects only on neighbors, nothing farther away.

This replaces World Partition as the streaming solution, so [GameEngine.md](../Decisions/GameEngine.md) should be updated if we approve it.

## Ocean

- One water surface at sea level that follows the player. How it works now: [Ocean.md](../SourceOfTruth/Ocean.md). It needs no wrapping, because waves use the real position.
- Everything below sea level is flooded, including caves. Dry underwater caves would need special "no water here" volumes.
- An explosion that opens a cave below sea level floods it instantly. There is no water simulation.
- Underwater needs its own fog, color and sound.

## Objects on the terrain

- Rocks, plants and props are scattered from the seed, per chunk, and drawn as instanced Nanite meshes.
- After an edit, only objects in the changed chunks are checked again.
- Removed objects are saved, so they do not return.
- Small objects appear only near the player. Large landmarks are visible from far away.

## Technical approach

| Part | Start with | Reason |
|---|---|---|
| Generation and marching cubes | C++ on background threads | Easier to debug than the GPU, and collision needs the data on the CPU |
| Chunk mesh | Unreal's Dynamic Mesh Component | Built in. Replace it if updates are too slow |
| Terrain Nanite | No | We found no documented way to build it while the game runs |
| Chunk collision | Built from the triangles of level 0 | Correct for caves and overhangs |
| Material | Based on world direction, height and a rock type per voxel | Generated meshes have no texture coordinates |

The field also gives an approximate distance to the nearest rock. This may be useful for [proximity scoring](../SourceOfTruth/OriginalGame.md#distance-to-walls) and as a safety check if the player is faster than collision loading.

Ready-made options do not fit well now. Epic's Mesh Terrain is experimental and appears to work only in the editor. The Voxel Plugin 2 documentation lists only Unreal 5.6 and 5.7. Checked in December 2026.

## Risks

| Risk | How to check early |
|---|---|
| Terrain or collision loads too late at flight speed | Fly at maximum speed through caves in step 2 |
| Explosions cause frame drops, mostly from collision | Trigger many explosions in one place in step 3 |
| Lumen lighting looks wrong on changing meshes | Look at cave lighting in step 1 |
| Detail levels visibly pop | Fly up from an island and back in step 4 |
| Edits use too much memory or disk space | Measure after 1,000 explosions in step 3 |

## Suggested steps

Each step should be playable before the next one starts.

1. **One island.** Field, marching cubes, one detail level, caves and simple water.
2. **Flight.** Chunk loading and collision around a fast player.
3. **Explosions.** All edits, plus saving and loading them.
4. **Detail levels.** See the whole island and its neighbors from above.
5. **Wrapping planet.** All 168 hexagons. Fly in one direction until the starting island returns, with its craters still there.
6. **Content.** Island presets, objects and underwater look.

For step 5, start with a tiny world of 2 × 2 hexagons and a short view distance. Wrapping errors then show up in minutes.

## Open questions

- Does the planet wrap in both directions, as assumed here?
- How fast should the player fly between islands? This sets the island size and loading distances. The fastest [flight controller](../SourceOfTruth/Flight.md) now reaches 15 m/s:

  | Distance | At 15 m/s | At 50 m/s |
  |---|---|---|
  | Across a 2 km island | 2.2 min | 40 s |
  | Ocean between two islands (1 km) | 1.2 min | 21 s |
  | Around the planet | 41 min | 12 min |
- Can the player enter the water, or does touching it end the run?
- What causes explosions: the player, enemies, events, or all of them?
- Do edits stay forever, or does an island recover over time?
- Can pieces of rock be left floating after an explosion? Leaving them is the simplest and fits the alien look. Falling pieces are a separate feature.
- What happens when terrain grows into the player?
- Will the game stay single-player? Flight is written for single player now. Multiplayer would also need terrain edits to be synchronized.
