# Ocean

The ocean of the [planet prototype](../Brainstorm/PlanetLandscape.md#prototype): a violet, slightly glowing sea with real waves. It does not react to the player yet. What comes next: [Alien Ocean plan](../Specifications/AlienOcean.md).

## Parts

| File | Job |
|---|---|
| `Ocean/OceanWaves` | Wave formula in C++ |
| `Ocean/OceanRockMap` | Distance from the water level to the nearest rock around the player |
| `Ocean/OceanMesh` | Builds the surface mesh |
| `Ocean/OceanSurfaceComponent` | Moves the mesh with the player and sends waves to the materials. Created by `APlanetLandscape` |
| `Shaders/Ocean.ush` | The same wave formula for the GPU, plus surface normals |
| `Content/Ocean/M_Ocean` | The sea from above. Single Layer Water |
| `Content/Ocean/M_OceanBelow` | The sea from below. Used while the camera is underwater |

Unreal maps the project's `Shaders/` folder to `/Project` when it starts. The materials include `/Project/Ocean.ush`. After changing that file, run the console command `recompileshaders changed`.

## Waves

- 18 Gerstner waves in four groups: swell, chop, sync (parallel waves, off for now) and ripples. Ripples are too short for the mesh and only change the lighting.
- The table of waves is in `OceanWaves.cpp`. **The wave count and finest cell size are also in `Ocean.ush`. Change both together.**
- C++ calculates wave phases in double precision every frame, so waves stay exact far from the start.
- Total sharpness is limited, so waves cannot fold over.
- `GetWaterHeight` returns the height at a position, in meters. It matches the mesh near the player, not the simplified mesh far away.

## Mesh

Square rings that follow the player in 2 m steps, about 208,000 triangles. Cells are 2 m in the middle and double 7 times, up to 16 km from the player. A flat border continues to the horizon. Each wave fades out where cells become too large for it.

## Near rock

Wave height is limited to half the distance to rock, so waves do not rise through cave ceilings or beaches. The rock map covers 4 × 4 km in 16 m cells and is rebuilt in the background as the player moves.

## Tuning

- **Waves:** heights, sharpness and speed are in the **Ocean** category of the `Ocean` component on `PlanetLandscape`.
- **Look:** `Scattering`, `Absorption`, `Roughness`, `GlowColor`, `GlowStrength` and `GlowFocus` are parameters in `M_Ocean`; `DeepColor` and `WindowColor` in `M_OceanBelow`.

## Checking

- `SuperFlight.Debug.Ocean 1` draws points at `GetWaterHeight`. They must sit on the surface.
- Automated tests are under `SuperFlight.Ocean`.
