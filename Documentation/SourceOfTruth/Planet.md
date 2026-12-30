# Planet

One generated island in the [ocean](Ocean.md). It is step 1 of the [Planet and Island System](../Specifications/PlanetData.md), which describes the full plan. There is no second island, wrapping, detail levels or streaming by distance yet.

Press Play in the default map. The planet opens and you start flying next to the island.

## Change the island

**An island preset is a template with everything about one island**: seed, voxel size, material, shape and SynTex layers.

1. Open the island preset `Content/Planet/IP_Default` and change something, also during Play.
2. Run `SuperFlight.Island.Generate` in the console. The old island stays until the new one is ready.

To make another island, duplicate `IP_Default` in `Content/Planet/` and change its values. The command can also change the template or the seed until Play ends:

| Command | Result |
|---|---|
| `SuperFlight.Island.Generate` | Same template, with its own seed |
| `SuperFlight.Island.Generate IP_Spires` | Template `Content/Planet/IP_Spires` |
| `SuperFlight.Island.Generate IP_Spires 7` | The same with seed 7, without changing the template |

Which template opens on Play is **Island Preset** in `BP_ThirdPersonGameMode`, category Planet. The map that opens the planet, the sector width and the time per frame for adding chunks are there too.

Most preset values are a range, and the island seed picks a value inside it. The same preset and seed always give the same island. **Modifiers** are a list, and each works on the result of the one before:

| Modifier | Effect |
|---|---|
| Base | Land mass: outline, hills, terraces and bumps |
| Noise land | Other land mass, used in place of Base. Layered noise and a round mask decide where land is, so there can be bays and several small islands. A higher threshold leaves less land |
| Overhangs | Pushes the upper part of slopes outward |
| Caves | Cuts tunnels and chambers, above and below water |
| Arches, Spires, Floating formations | Add shapes |

- The seed of a modifier depends on its type, not its place in the list. Adding caves does not move the arches.
- An island never reaches farther than 1,300 m from its center.
- Preset defaults are in C++ (`IslandPreset.cpp`, `IslandModifiers.h`). **Changing them also changes presets that still use the default value.**

## SynTex layers

A SynTex layer is separate geometry on the island, such as a city. The preset has a list of them. The method comes from [island-generator-prototype-io](https://github.com/cholushkin/island-generator-prototype-io):

1. The algorithm makes a new image from pieces of a small **texture**. WFC (wave function collapse) is the only algorithm so far.
2. A round mask removes the edges.
3. Marching cubes turns the image into geometry. **Black is the tallest, white is empty.** `GridSize` is its resolution and does not depend on `VoxelSize`.
4. The center of the layer is placed on the highest rock below the sky at `Position`. This can also be an arch or a floating rock.

- Layers are not in the density function, so terrain edits will not change them. They have their own collision.
- A layer is not fitted to slopes. `Foundation` continues its walls below the ground point.
- Seed 0 follows the island seed. Any other seed gives the same image as in the prototype, if texture, tile size and image size are the same too.
- Another island seed moves the ground, so a layer can end up under water. The log warns about this and shows the height and triangles of each layer.
- Any texture works. Sample textures are in `Content/Planet/Patterns/`. The preset stores a copy of the pixels when it is saved, because packaged games cannot read textures. **After importing a texture again, save the presets that use it.**

## Parts

All in `Source/SuperFlight/Planet/`. Positions are in meters, and sea level is height 0.

| File | Job |
|---|---|
| `IslandPreset`, `IslandModifiers` | The preset asset and its modifiers |
| `IslandDefinition` | Final numbers of one island. Never changes, so background tasks can read it |
| `IslandSynTex` | One SynTex layer: settings, place on the ground and color |
| `IslandTerrain` | Density and color of one island |
| `PlanetTerrain` | Seabed and island together. **The one density function**: negative is rock, positive is air or water |
| `TerrainMesher` | Marching cubes: turns density into triangles, in chunks of 32 voxels per side. Each triangle has one normal and one color |
| `TerrainStreaming` | Builds chunks in the background and swaps the finished island in one frame, with collision |
| `SectorGrid` | Hexagonal world tiles: finds the tile at a position, and draws the borders |
| `PlanetActor` | Owns terrain, ocean, sky and light. Moves the player up if they are inside rock |
| `PlanetSubsystem` | Opens the planet on Play. `SampleTerrain` and the console command |

SynTex itself is a separate module in `Source/SynTex/`, which knows nothing about islands: `SynTexWfc` makes the image, `SynTexMesher` the geometry.

The island has a low poly look: triangles are flat with hard edges. `VoxelSize` in the preset sets how large they are. **Shapes thinner than about one voxel can disappear**, such as the narrowest caves.

Meshes store their color. The material `Content/Planet/M_Terrain` adds height (wet and dark near and below water) and surface direction (roughness). Everything in `Content/Planet/` is always packaged, because C++ loads it by name.

## Checking

- The text at the bottom left shows island, chunks, memory, position and speed. `SuperFlight.Debug.Info 0` hides it.
- `SuperFlight.Debug.Chunks 1` draws a box around each chunk that has a surface. Green chunks are shown, yellow ones wait for the new island to be ready.
- `SuperFlight.Debug.IslandBox 1` draws an orange box around the whole marching cubes grid, and shows its size, position, voxels and chunks at the top left. Chunks that cannot contain a surface are skipped.
- `SuperFlight.Debug.Sectors 1` draws red borders of the hexagonal world tiles (sectors) around the player, and shows the current tile at the top left. The island is in the middle of column 0, row 0. The other tiles are still empty, and the grid has no end because the planet size is not decided. `SectorWidth` in `BP_ThirdPersonGameMode` sets the tile width.
- **Island memory** is an estimate for the finished island: the editable mesh, the copy for rendering (in RAM and on the GPU) and collision. It leaves out ray tracing data. **Whole game memory** comes from Windows; in the editor it includes the editor itself.
- The log shows how long each generated island and its chunks took.
- Automated tests are under `SuperFlight.Planet` and `SuperFlight.SynTex`.

## Performance

Default preset with seed 1 and 4 m voxels, in a packaged Development build with 28 logical cores, measured on 2026-12-30 **before the low poly look**. 12 m voxels make about 9 times fewer triangles:

| What | Time |
|---|---|
| Whole island: 858 chunks, 2 million triangles | 3.6 s |
| Mesh of one chunk, in the background | 43 ms average, 120 ms longest |
| Adding one chunk, on the game thread | 0.2 ms average, 0.6 ms longest |
| Collision of one chunk, in the background | 3 ms average, 22 ms longest |

The mesh time does not include waiting for a free thread; the collision time does. In an editor window in the background, generation takes much longer because Unreal lowers the frame rate.
