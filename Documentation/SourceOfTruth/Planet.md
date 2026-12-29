# Planet

One generated island in the [ocean](Ocean.md). It is step 1 of the [Planet and Island System](../Specifications/PlanetData.md), which describes the full plan. There is no second island, wrapping, detail levels or streaming by distance yet.

Press Play in the default map. The planet opens and you start flying next to the island.

## Change the island

1. Open the island preset `Content/Planet/IP_Default` and change something, also during Play.
2. Run `SuperFlight.Island.Generate` in the console. The old island stays until the new one is ready.

`Config/DefaultPlanet.ini` sets which preset, seed, material and voxel size are used. The command reads this file again too.

Most preset values are a range, and the island seed picks a value inside it. The same preset and seed always give the same island. **Modifiers** are a list, and each works on the result of the one before:

| Modifier | Effect |
|---|---|
| Base | Land mass: outline, hills, terraces and bumps |
| Overhangs | Pushes the upper part of slopes outward |
| Caves | Cuts tunnels and chambers, above and below water |
| Arches, Spires, Floating formations | Add shapes |

- The seed of a modifier depends on its type, not its place in the list. Adding caves does not move the arches.
- An island never reaches farther than 1,300 m from its center.
- Preset defaults are in C++ (`IslandPreset.cpp`, `IslandModifiers.h`). **Changing them also changes presets that still use the default value.**

## Parts

All in `Source/SuperFlight/Planet/`. Positions are in meters, and sea level is height 0.

| File | Job |
|---|---|
| `PlanetSettings` | Values from `Config/DefaultPlanet.ini` |
| `IslandPreset`, `IslandModifiers` | The preset asset and its modifiers |
| `IslandDefinition` | Final numbers of one island. Never changes, so background tasks can read it |
| `IslandTerrain` | Density and color of one island |
| `PlanetTerrain` | Seabed and island together. **The one density function**: negative is rock, positive is air or water |
| `TerrainMesher` | Marching cubes: turns density into triangles, in chunks of 32 voxels per side |
| `TerrainStreaming` | Builds chunks in the background and swaps the finished island in one frame, with collision |
| `PlanetActor` | Owns terrain, ocean, sky and light. Moves the player up if they are inside rock |
| `PlanetSubsystem` | Opens the planet on Play. `SampleTerrain` and the console command |

Meshes store their color. The material `Content/Planet/M_Terrain` adds height (wet and dark near and below water) and surface direction (roughness). Everything in `Content/Planet/` is always packaged, because C++ loads it by name.

## Checking

- The text at the bottom left shows island, chunks, position and speed. `SuperFlight.Debug.Info 0` hides it.
- The log shows how long each generated island and its chunks took.
- Automated tests are under `SuperFlight.Planet`.

## Performance

Default preset with seed 1 and 4 m voxels, in a packaged Development build with 28 logical cores, measured on 2026-12-30:

| What | Time |
|---|---|
| Whole island: 858 chunks, 2 million triangles | 3.6 s |
| Mesh of one chunk, in the background | 43 ms average, 120 ms longest |
| Adding one chunk, on the game thread | 0.2 ms average, 0.6 ms longest |
| Collision of one chunk, in the background | 3 ms average, 22 ms longest |

The mesh time does not include waiting for a free thread; the collision time does. In an editor window in the background, generation takes much longer because Unreal lowers the frame rate.
